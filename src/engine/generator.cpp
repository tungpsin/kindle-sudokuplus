#include "engine/generator.h"

#include <algorithm>

#include "engine/exact_search.h"
#include "engine/solve_path.h"
#include "engine/solver.h"
#include "engine/techniques/flags.h"
#include "engine/util.h"

namespace ksp {
namespace {

constexpr int kBoardSize = 9;
constexpr int kCellCount = kBoardSize * kBoardSize;
constexpr int kDefaultClues = 30;
constexpr int kDefaultMaxAttempts = 100;
// The node budget of one solve. The uniqueness checks and the difficulty
// classification can hit pathological search trees; the budget caps the rare
// boards at a fixed cost instead of stalling the device for seconds.
constexpr long long kSearchBudget = 50000;

struct ClueRange {
    int min = 0;
    int max = 0;
};

// The clue count ranges of the difficulties.
bool difficultyRange(const std::string& key, ClueRange* range) {
    static const std::vector<std::pair<std::string, ClueRange>> kRanges = {
        {"beginner", {38, 44}},   {"easy", {30, 36}},        {"medium", {26, 31}},
        {"hard", {24, 28}},       {"master", {22, 26}},      {"expert", {17, 22}},
        {"custom_master", {22, 26}}, {"custom_expert", {21, 26}},
    };
    for (const auto& entry : kRanges) {
        if (entry.first == key) {
            *range = entry.second;
            return true;
        }
    }
    return false;
}

// The clue target sampling weights of the difficulties with a measured yield
// curve.
const std::vector<int>* difficultyWeights(const std::string& key) {
    static const std::vector<int> kMedium = {100, 80, 60, 50, 40, 30};
    static const std::vector<int> kHard = {100, 80, 60, 50, 30};
    static const std::vector<int> kMaster = {100, 80, 60, 40, 30};
    static const std::vector<int> kCustomExpert = {100, 80, 60, 40, 30, 20};
    if (key == "medium") {
        return &kMedium;
    }
    if (key == "hard") {
        return &kHard;
    }
    if (key == "master" || key == "custom_master") {
        return &kMaster;
    }
    if (key == "custom_expert") {
        return &kCustomExpert;
    }
    return nullptr;
}

bool isKnownSymmetry(const std::string& symmetry) {
    return symmetry == "none" || symmetry == "rotational180" || symmetry == "rotational90" ||
           symmetry == "mirrorvertical" || symmetry == "mirrorhorizontal" || symmetry == "mirrordiagonal";
}

// The cells that belong to the same symmetry group as (row, col).
std::vector<std::pair<int, int>> symmetryPartners(const std::string& symmetry, int row, int col) {
    std::vector<std::pair<int, int>> cells;
    auto add = [&](int partnerRow, int partnerCol) {
        for (const auto& cell : cells) {
            if (cell.first == partnerRow && cell.second == partnerCol) {
                return;
            }
        }
        cells.emplace_back(partnerRow, partnerCol);
    };

    add(row, col);
    if (symmetry == "rotational180") {
        add(8 - row, 8 - col);
    } else if (symmetry == "rotational90") {
        add(col, 8 - row);
        add(8 - row, 8 - col);
        add(8 - col, row);
    } else if (symmetry == "mirrorvertical") {
        add(row, 8 - col);
    } else if (symmetry == "mirrorhorizontal") {
        add(8 - row, col);
    } else if (symmetry == "mirrordiagonal") {
        add(col, row);
    }

    return cells;
}

// The symmetry groups of the board, in row major order.
std::vector<std::vector<std::pair<int, int>>> symmetryGroups(const std::string& symmetry) {
    std::vector<std::vector<std::pair<int, int>>> groups;
    bool visited[kCellCount] = {};

    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            const int index = row * kBoardSize + col;
            if (visited[index]) {
                continue;
            }
            std::vector<std::pair<int, int>> group = symmetryPartners(symmetry, row, col);
            for (const auto& cell : group) {
                visited[cell.first * kBoardSize + cell.second] = true;
            }
            groups.push_back(group);
        }
    }

    return groups;
}

// The normalised options of a generation run.
struct NormalizedOptions {
    int clues = kDefaultClues;
    std::string symmetry = "none";
    std::string difficulty;
    std::string targetTier;
    std::vector<std::string> requiredTechniques;
    uint32_t allowedTechniques = 0;
    bool hasAllowedTechniques = false;
    int maxAttempts = kDefaultMaxAttempts;
    Prng rng;
    bool hasSeed = false;
    uint64_t seed = 0;
    GenerationMetrics* metrics = nullptr;
};

bool normalizeOptions(const GeneratorOptions& options, NormalizedOptions* out, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };

    NormalizedOptions normalized;
    normalized.clues = options.clues;
    if (normalized.clues < 17 || normalized.clues > kCellCount) {
        return fail("clues must be an integer in the range 17..81");
    }
    normalized.symmetry = options.symmetry;
    if (!isKnownSymmetry(normalized.symmetry)) {
        return fail("unknown symmetry: " + normalized.symmetry);
    }
    if (!options.difficulty.empty() && !isDifficultyName(options.difficulty)) {
        return fail("unknown difficulty: " + options.difficulty);
    }
    normalized.difficulty = options.difficulty;

    if (normalized.difficulty == "custom") {
        uint32_t allowed = 0;
        std::vector<std::string> validated;
        std::string validationError;
        if (!customAllowedTechniques(options.targetTier, options.requiredTechniques, &allowed, &validationError,
                                     &validated)) {
            return fail("custom difficulty requires " + validationError);
        }
        normalized.targetTier = options.targetTier;
        normalized.requiredTechniques = validated;
        normalized.allowedTechniques = allowed;
        normalized.hasAllowedTechniques = true;
    } else if (!options.targetTier.empty() || !options.requiredTechniques.empty() || options.hasAllowedTechniques) {
        return fail(
            "non-custom difficulty must not specify target_tier, required_techniques, or allowed_techniques");
    }

    normalized.maxAttempts = options.maxAttempts;
    if (normalized.maxAttempts < 1) {
        return fail("max_attempts must be an integer in the range 1..");
    }

    normalized.rng = options.rng;
    // The generation seed: recorded so the exact puzzle can be reproduced.
    if (options.hasSeed) {
        normalized.hasSeed = true;
        normalized.seed = options.seed;
    } else {
        normalized.hasSeed = true;
        normalized.seed = options.rng.state();
    }
    normalized.metrics = options.metrics;

    *out = normalized;
    return true;
}

// A solver whose random source is derived from the generator's PRNG.
Solver newSolver(const Board& board, NormalizedOptions& options, uint32_t techniques) {
    Solver::Options solverOptions;
    solverOptions.techniques = techniques;
    solverOptions.rng.setState(options.rng.next());
    solverOptions.searchBudget = kSearchBudget;
    solverOptions.metrics = options.metrics != nullptr ? &options.metrics->aic : nullptr;
    Solver solver;
    std::string error;
    Solver::create(board, solverOptions, &solver, &error);
    return solver;
}

// A solved board.
bool sampleSolution(NormalizedOptions& options, Board* out) {
    Solver solver = newSolver(Board(), options, 0);
    Solution solution;
    if (!solver.solveAny(&solution)) {
        // An empty board is always solvable, so a missing first solution can
        // only mean the search hit the node budget.
        return false;
    }
    *out = solution.board;
    return true;
}

// The result of a uniqueness check.
enum class Uniqueness { Unique, NotUnique, Inconclusive, Error };

// Checks that the puzzle is still uniquely solvable after a removal.
Uniqueness isUnique(ExactSearch* workspace, const std::vector<std::pair<int, int>>& removed,
                    NormalizedOptions& options) {
    if (options.metrics != nullptr) {
        ++options.metrics->uniqueness.calls;
    }

    bool forced = false;
    if (removed.size() == 1) {
        bool alternative = false;
        std::string error;
        if (!workspace->hasAlternative(removed.front().first, removed.front().second, &alternative, &forced, &error)) {
            return Uniqueness::Error;
        }
        if (workspace->searchCapped()) {
            if (options.metrics != nullptr) {
                ++options.metrics->uniqueness.caps;
            }
            return Uniqueness::Inconclusive;
        }
        if (options.metrics != nullptr) {
            options.metrics->uniqueness.nodes += workspace->searchNodes();
            if (forced) {
                ++options.metrics->removals.forced;
            }
        }
        return alternative ? Uniqueness::NotUnique : Uniqueness::Unique;
    }

    const int count = workspace->countSolutions(2);
    if (workspace->searchCapped()) {
        if (options.metrics != nullptr) {
            options.metrics->uniqueness.caps += 1;
        }
        return Uniqueness::Inconclusive;
    }
    if (options.metrics != nullptr) {
        options.metrics->uniqueness.nodes += workspace->searchNodes();
    }
    return count == 1 ? Uniqueness::Unique : Uniqueness::NotUnique;
}

// Removes the clues of the solution until the puzzle has the target number of
// clues, keeping it uniquely solvable.
bool removeClues(const Board& solution, NormalizedOptions& options, int targetClues, Board* out,
                 std::string* error) {
    ExactSearch workspace;
    if (!ExactSearch::create(solution, solution, kSearchBudget, &workspace, error)) {
        return false;
    }

    std::vector<std::vector<std::pair<int, int>>> groups = symmetryGroups(options.symmetry);
    options.rng.shuffle(&groups);

    int clues = kCellCount;
    for (const std::vector<std::pair<int, int>>& group : groups) {
        if (clues <= targetClues) {
            break;
        }
        if (static_cast<int>(group.size()) > clues - targetClues) {
            continue;
        }

        std::vector<std::pair<int, int>> removed;
        for (const auto& cell : group) {
            const int index = cell.first * kBoardSize + cell.second;
            if (workspace.board().cells()[static_cast<size_t>(index)] != 0) {
                int removedValue = 0;
                std::string removeError;
                if (!workspace.remove(cell.first, cell.second, &removedValue, &removeError)) {
                    if (error) {
                        *error = removeError;
                    }
                    return false;
                }
                removed.push_back(cell);
            }
        }

        if (removed.empty()) {
            continue;
        }
        if (options.metrics != nullptr) {
            ++options.metrics->removals.tried;
        }
        const Uniqueness uniqueness = isUnique(&workspace, removed, options);
        if (uniqueness == Uniqueness::Error) {
            if (error) {
                *error = "uniqueness check failed";
            }
            return false;
        }
        if (uniqueness == Uniqueness::Unique) {
            clues -= static_cast<int>(removed.size());
            if (options.metrics != nullptr) {
                ++options.metrics->removals.accepted;
            }
            continue;
        }
        // Not unique, or inconclusive: restore the group.
        for (const auto& cell : removed) {
            std::string restoreError;
            if (!workspace.restore(cell.first, cell.second, &restoreError)) {
                if (error) {
                    *error = restoreError;
                }
                return false;
            }
        }
    }

    *out = workspace.board();
    return true;
}

// A puzzle with the target number of clues and its solution.
bool generateSingle(NormalizedOptions& options, int targetClues, Board* outBoard, Board* outSolution,
                    std::string* error) {
    Board solution;
    if (!sampleSolution(options, &solution)) {
        // The search hit its node budget: a retryable failed attempt, not an
        // error.
        return false;
    }
    Board puzzle;
    if (!removeClues(solution, options, targetClues, &puzzle, error)) {
        return false;
    }
    *outBoard = puzzle;
    *outSolution = solution;
    return true;
}

// Rates a puzzle with the techniques of its tier. Returns false when the
// puzzle is not solvable with the allowed techniques (a failed attempt, not
// an error).
bool classifyPuzzle(const Board& puzzle, NormalizedOptions& options, const std::string& difficulty,
                    bool hasCustomMask, uint32_t customMask, Classification* out) {
    if (options.metrics != nullptr) {
        ++options.metrics->classification.calls;
    }

    uint32_t techniques = flags::kAll;
    if (hasCustomMask) {
        techniques = customMask;
    } else if (!difficulty.empty()) {
        techniques = flags::cumulativeTierFlags(difficulty);
    }

    Solver solver = newSolver(puzzle, options, techniques);
    SolvePath path;
    std::string status;
    const bool propagated = solver.propagate(&path, &status);
    if (!status.empty()) {
        // The advanced techniques may cap their own bounded searches. An
        // incomplete pass is not a difficulty verdict.
        if (options.metrics != nullptr && status == "search_capped") {
            ++options.metrics->classification.capped;
        }
        return false;
    }
    if (!propagated || !solver.isSolved()) {
        return false;
    }

    *out = classifyPath(path, puzzle.countClues());
    return true;
}

// A puzzle of the requested tier needs at least two non single deductions.
bool meetsDensityCriteria(const Classification& classification, const std::string& targetDifficulty) {
    if (targetDifficulty == "medium" || targetDifficulty == "hard" || targetDifficulty == "master") {
        return classification.nonSingleCount >= 2;
    }
    return true;
}

// True when the puzzle needed at least one of the required techniques.
bool containsAnyRequired(const std::vector<std::string>& classificationTechniques,
                         const std::vector<std::string>& requiredTechniques) {
    for (const std::string& id : requiredTechniques) {
        for (const std::string& used : classificationTechniques) {
            if (used == id) {
                return true;
            }
        }
    }
    return false;
}

// Picks the clue count target of one attempt: weighted for the difficulties
// with a measured yield curve, uniform otherwise.
int pickTargetClues(NormalizedOptions& options, const ClueRange& range, const std::string& weightsKey) {
    const std::vector<int>* weights = difficultyWeights(weightsKey);
    if (weights == nullptr) {
        return range.min + options.rng.intn(range.max - range.min + 1) - 1;
    }

    int total = 0;
    for (const int weight : *weights) {
        total += weight;
    }
    int roll = options.rng.intn(total);
    for (size_t index = 0; index < weights->size(); ++index) {
        roll -= (*weights)[index];
        if (roll <= 0) {
            // The weight index is one based in the Lua reference.
            return range.min + static_cast<int>(index);
        }
    }
    return range.max;
}

// One difficulty targeted attempt.
bool attemptPuzzle(NormalizedOptions& options, const ClueRange& range, Board* outBoard, Board* outSolution,
                   Classification* outClassification, std::string* error) {
    const int target = pickTargetClues(options, range, options.difficulty);
    if (!generateSingle(options, target, outBoard, outSolution, error)) {
        return false;
    }
    return classifyPuzzle(*outBoard, options, options.difficulty, false, 0, outClassification);
}

// One custom difficulty targeted attempt.
bool attemptCustomPuzzle(NormalizedOptions& options, const ClueRange& range, const std::string& weightsKey,
                         Board* outBoard, Board* outSolution, Classification* outClassification, std::string* error) {
    const int target = pickTargetClues(options, range, weightsKey);
    if (!generateSingle(options, target, outBoard, outSolution, error)) {
        return false;
    }
    // Classify strictly with the allowed techniques: the puzzle must be
    // solvable without guessing and without a technique the player cannot use.
    return classifyPuzzle(*outBoard, options, std::string(), true, options.allowedTechniques, outClassification);
}

GeneratedGame gamePayload(const Board& board, const Board& solution, const Classification& classification,
                           NormalizedOptions& options) {
    GeneratedGame game;
    game.board = board;
    game.solution = solution;
    game.difficulty = options.difficulty == "custom" ? "custom" : classification.difficulty;
    game.customTier = options.targetTier;
    game.customTechniques = options.requiredTechniques;
    game.allowedTechniques = options.allowedTechniques;
    game.hasAllowedTechniques = options.hasAllowedTechniques;
    game.clues = board.countClues();
    game.hasSeed = options.hasSeed;
    game.seed = options.seed;
    game.techniques = classification.techniques;
    return game;
}

}  // namespace

bool Generator::generateBoard(const GeneratorOptions& options, Board* out, std::string* error) {
    NormalizedOptions normalized;
    if (!normalizeOptions(options, &normalized, error)) {
        return false;
    }

    if (normalized.difficulty == "custom") {
        const std::string rangeKey = "custom_" + normalized.targetTier;
        ClueRange range;
        if (!difficultyRange(rangeKey, &range)) {
            difficultyRange(normalized.targetTier, &range);
        }
        const std::string weightsKey = difficultyWeights(rangeKey) != nullptr ? rangeKey : normalized.targetTier;
        for (int attempt = 0; attempt < normalized.maxAttempts; ++attempt) {
            if (normalized.metrics != nullptr) {
                ++normalized.metrics->attempts.started;
            }
            Board board;
            Board solution;
            Classification classification;
            std::string attemptError;
            if (!attemptCustomPuzzle(normalized, range, weightsKey, &board, &solution, &classification,
                                     &attemptError)) {
                if (!attemptError.empty()) {
                    if (error) {
                        *error = attemptError;
                    }
                    return false;
                }
                continue;
            }
            const bool accepted = !classification.requiresGuessing &&
                                  containsAnyRequired(classification.techniques, normalized.requiredTechniques);
            if (accepted) {
                *out = board;
                return true;
            }
        }
        if (error) {
            *error = "failed to generate a custom " + normalized.targetTier + " puzzle";
        }
        return false;
    }

    if (normalized.difficulty.empty()) {
        if (normalized.metrics != nullptr) {
            ++normalized.metrics->attempts.started;
        }
        Board board;
        Board solution;
        if (!generateSingle(normalized, normalized.clues, &board, &solution, error)) {
            return false;
        }
        *out = board;
        return true;
    }

    // A requested difficulty is an exact match contract: exhaustion is an
    // error, never a nearby tier.
    ClueRange range;
    difficultyRange(normalized.difficulty, &range);
    for (int attempt = 0; attempt < normalized.maxAttempts; ++attempt) {
        if (normalized.metrics != nullptr) {
            ++normalized.metrics->attempts.started;
        }
        Board board;
        Board solution;
        Classification classification;
        std::string attemptError;
        if (!attemptPuzzle(normalized, range, &board, &solution, &classification, &attemptError)) {
            if (!attemptError.empty()) {
                if (error) {
                    *error = attemptError;
                }
                return false;
            }
            continue;
        }
        const bool accepted = !classification.requiresGuessing && classification.difficulty == normalized.difficulty &&
                              meetsDensityCriteria(classification, normalized.difficulty);
        if (accepted) {
            *out = board;
            return true;
        }
    }
    if (error) {
        *error = "failed to generate a " + normalized.difficulty + " puzzle";
    }
    return false;
}

bool Generator::generateGame(const GeneratorOptions& options, GeneratedGame* out, std::string* error) {
    NormalizedOptions normalized;
    if (!normalizeOptions(options, &normalized, error)) {
        return false;
    }

    if (normalized.difficulty == "custom") {
        const std::string rangeKey = "custom_" + normalized.targetTier;
        ClueRange range;
        if (!difficultyRange(rangeKey, &range)) {
            difficultyRange(normalized.targetTier, &range);
        }
        const std::string weightsKey = difficultyWeights(rangeKey) != nullptr ? rangeKey : normalized.targetTier;
        for (int attempt = 0; attempt < normalized.maxAttempts; ++attempt) {
            if (normalized.metrics != nullptr) {
                ++normalized.metrics->attempts.started;
            }
            Board board;
            Board solution;
            Classification classification;
            std::string attemptError;
            if (!attemptCustomPuzzle(normalized, range, weightsKey, &board, &solution, &classification,
                                     &attemptError)) {
                if (!attemptError.empty()) {
                    if (error) {
                        *error = attemptError;
                    }
                    return false;
                }
                continue;
            }
            const bool accepted = !classification.requiresGuessing &&
                                  containsAnyRequired(classification.techniques, normalized.requiredTechniques);
            if (accepted) {
                *out = gamePayload(board, solution, classification, normalized);
                return true;
            }
        }
        if (error) {
            *error = "failed to generate a custom " + normalized.targetTier +
                     " game with the requested techniques";
        }
        return false;
    }

    if (normalized.difficulty.empty()) {
        std::string lastError;
        for (int attempt = 0; attempt < normalized.maxAttempts; ++attempt) {
            if (normalized.metrics != nullptr) {
                ++normalized.metrics->attempts.started;
            }
            Board board;
            Board solution;
            std::string generateError;
            if (generateSingle(normalized, normalized.clues, &board, &solution, &generateError)) {
                Classification classification;
                if (classifyPuzzle(board, normalized, std::string(), false, 0, &classification) &&
                    !classification.requiresGuessing) {
                    *out = gamePayload(board, solution, classification, normalized);
                    return true;
                }
            } else {
                lastError = generateError;
            }
        }
        if (error) {
            *error = lastError.empty() ? "failed to generate a non-guessing game" : lastError;
        }
        return false;
    }

    ClueRange range;
    difficultyRange(normalized.difficulty, &range);
    for (int attempt = 0; attempt < normalized.maxAttempts; ++attempt) {
        if (normalized.metrics != nullptr) {
            ++normalized.metrics->attempts.started;
        }
        Board board;
        Board solution;
        Classification classification;
        std::string attemptError;
        if (!attemptPuzzle(normalized, range, &board, &solution, &classification, &attemptError)) {
            if (!attemptError.empty()) {
                if (error) {
                    *error = attemptError;
                }
                return false;
            }
            continue;
        }
        const bool accepted = !classification.requiresGuessing && classification.difficulty == normalized.difficulty &&
                              meetsDensityCriteria(classification, normalized.difficulty);
        if (accepted) {
            *out = gamePayload(board, solution, classification, normalized);
            return true;
        }
    }
    if (error) {
        *error = "failed to generate a " + normalized.difficulty + " game";
    }
    return false;
}

}  // namespace ksp

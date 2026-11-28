#include "oracle.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/candidates.h"
#include "engine/exact_search.h"
#include "engine/generator.h"
#include "engine/hints.h"
#include "game/game_serialize.h"
#include "game/game_state.h"
#include "game/stats.h"
#include "engine/masks.h"
#include "engine/prng.h"
#include "engine/solve_path.h"
#include "engine/techniques/flags.h"
#include "engine/solver.h"
#include "engine/util.h"
#include "game/json.h"

namespace ksp {
namespace oracle {
namespace {

std::string trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool readCases(const std::string& path, std::vector<std::string>* cases) {
    std::ifstream input(path);
    if (!input) {
        std::fprintf(stderr, "oracle: cannot open %s\n", path.c_str());
        return false;
    }
    std::string line;
    while (std::getline(input, line)) {
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }
        cases->push_back(trimmed);
    }
    return true;
}

bool emit(const JsonValue& value) {
    std::string encoded;
    if (!json::encode(value, &encoded)) {
        std::fprintf(stderr, "oracle: cannot encode result\n");
        return false;
    }
    std::fwrite(encoded.data(), 1, encoded.size(), stdout);
    std::fputc('\n', stdout);
    return true;
}

JsonValue intArray(const std::vector<long long>& values) {
    JsonValue array = json::makeArray();
    for (const long long value : values) {
        array.arrayValue.push_back(json::makeInt(value));
    }
    return array;
}

JsonValue maskArray(const std::array<uint16_t, 9>& values) {
    JsonValue array = json::makeArray();
    for (size_t i = 0; i < values.size(); ++i) {
        array.arrayValue.push_back(json::makeInt(values[i]));
    }
    return array;
}

int runPrng(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        const uint64_t seed = std::strtoull(line.c_str(), nullptr, 10);
        Prng rng(static_cast<uint32_t>(seed));

        std::vector<long long> nextValues;
        for (int i = 0; i < 20; ++i) {
            nextValues.push_back(static_cast<long long>(rng.next()));
        }

        std::vector<long long> ints;
        for (int i = 0; i < 20; ++i) {
            ints.push_back(rng.intn(9));
        }

        std::vector<long long> list = {1, 2, 3, 4, 5, 6, 7, 8, 9};
        rng.shuffle(&list);

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("prng:" + line));
        json::set(&result, "ints", intArray(ints));
        json::set(&result, "next", intArray(nextValues));
        json::set(&result, "shuffle", intArray(list));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runBoard(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        Board puzzle;
        std::string error;
        if (!Board::fromString(line, &puzzle, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }
        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("board:" + line));
        json::set(&result, "clues", json::makeInt(puzzle.countClues()));
        json::set(&result, "roundtrip", json::makeString(puzzle.toString()));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runMasks(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        Board puzzle;
        std::string error;
        if (!Board::fromString(line, &puzzle, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }
        const Masks masks = constraintMasksFor(puzzle);

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("masks:" + line));
        json::set(&result, "box", maskArray(masks.boxMask));
        json::set(&result, "col", maskArray(masks.colMask));
        json::set(&result, "row", maskArray(masks.rowMask));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runCandidates(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        Board puzzle;
        std::string error;
        if (!Board::fromString(line, &puzzle, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }
        const Masks masks = constraintMasksFor(puzzle);
        CandidateGrid grid;
        for (int row = 0; row < 9; ++row) {
            for (int col = 0; col < 9; ++col) {
                if (puzzle.isEmpty(row, col)) {
                    grid.assign(row, col, masks.computeCandidates(row, col));
                }
            }
        }

        JsonValue rows = json::makeArray();
        for (int row = 0; row < 9; ++row) {
            JsonValue rowValues = json::makeArray();
            for (int col = 0; col < 9; ++col) {
                rowValues.arrayValue.push_back(json::makeInt(grid.get(row, col)));
            }
            rows.arrayValue.push_back(rowValues);
        }

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("candidates:" + line));
        json::set(&result, "grid", rows);
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runSolve(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        Board puzzle;
        std::string error;
        if (!Board::fromString(line, &puzzle, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        Solver solver;
        if (!Solver::create(puzzle, Solver::Options(), &solver, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        // The count is capped at two: a full count of a board with many
        // solutions would never finish.
        const int count = solver.countSolutions(2);
        const std::vector<Solution> solutions = solver.solveUntil(1);

        JsonValue classification = json::makeObject();
        std::string solutionBoard;
        SolvePath emptyPath;
        const SolvePath& rated_path = solutions.empty() ? emptyPath : solutions.front().path;
        const Classification rated = classifyPath(rated_path, puzzle.countClues());
        json::set(&classification, "difficulty", json::makeString(rated.difficulty));
        json::set(&classification, "hardest_flags", json::makeInt(rated.hardestFlags));
        if (rated.hasHardestStep) {
            json::set(&classification, "hardest_step_number", json::makeInt(rated.hardestStepNumber));
        }
        json::set(&classification, "non_single_count", json::makeInt(rated.nonSingleCount));
        json::set(&classification, "requires_guessing", json::makeBool(rated.requiresGuessing));
        json::set(&classification, "score", json::makeInt(rated.score));
        JsonValue techniqueIds = json::makeArray();
        for (const std::string& id : rated.techniques) {
            techniqueIds.arrayValue.push_back(json::makeString(id));
        }
        json::set(&classification, "techniques", techniqueIds);
        if (!solutions.empty()) {
            solutionBoard = solutions.front().board.toString();
        }

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("solve:" + line));
        json::set(&result, "classification", classification);
        json::set(&result, "count", json::makeInt(count));
        json::set(&result, "solution", json::makeString(solutionBoard));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runExact(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        // The case holds the puzzle, the known solution and the cell the
        // alternative search looks at.
        std::istringstream stream(line);
        std::string puzzleText;
        std::string solutionText;
        int row = 0;
        int col = 0;
        if (!(stream >> puzzleText >> solutionText >> row >> col)) {
            std::fprintf(stderr, "oracle: malformed case: %s\n", line.c_str());
            return 1;
        }

        Board puzzle;
        Board solution;
        std::string error;
        if (!Board::fromString(puzzleText, &puzzle, &error) || !Board::fromString(solutionText, &solution, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        ExactSearch search;
        if (!ExactSearch::create(puzzle, solution, -1, &search, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        const int count = search.countSolutions(2);
        const long long nodes = search.searchNodes();

        bool alternative = false;
        bool forced = false;
        if (!search.hasAlternative(row, col, &alternative, &forced, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        JsonValue result = json::makeObject();
        json::set(&result, "alternative", json::makeBool(alternative));
        json::set(&result, "case", json::makeString("exact:" + puzzleText));
        json::set(&result, "count", json::makeInt(count));
        json::set(&result, "nodes", json::makeInt(nodes));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runTechniques(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        Board puzzle;
        std::string error;
        if (!Board::fromString(line, &puzzle, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        Solver::Options options;
        options.techniques = flags::kAll;
        Solver solver;
        if (!Solver::create(puzzle, options, &solver, &error)) {
            // The board is invalid: the reference reports the same error, so
            // both streams stay aligned.
            JsonValue result = json::makeObject();
            json::set(&result, "case", json::makeString("techniques:" + line));
            json::set(&result, "error", json::makeString(error));
            if (!emit(result)) {
                return 1;
            }
            continue;
        }

        SolvePath path;
        solver.propagate(&path);

        JsonValue steps = json::makeArray();
        for (const SolveStep& step : path.steps()) {
            JsonValue entry = json::makeObject();
            json::set(&entry, "col", json::makeInt(step.col));
            json::set(&entry, "deduction_id", json::makeInt(step.deductionId));
            json::set(&entry, "flags", json::makeInt(step.flags));
            json::set(&entry, "row", json::makeInt(step.row));
            json::set(&entry, "step_number", json::makeInt(step.stepNumber));
            json::set(&entry, "type", json::makeString(step.type == SolveStep::Type::Place ? "place" : "elim"));
            json::set(&entry, "value", json::makeInt(step.value));
            steps.arrayValue.push_back(entry);
        }

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("techniques:" + line));
        json::set(&result, "steps", steps);
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runGenerate(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        // The case holds the seed and the requested difficulty.
        std::istringstream stream(line);
        uint64_t seed = 0;
        std::string difficulty;
        if (!(stream >> seed >> difficulty)) {
            std::fprintf(stderr, "oracle: malformed case: %s\n", line.c_str());
            return 1;
        }

        GeneratorOptions options;
        options.rng = Prng(static_cast<uint32_t>(seed));
        options.hasSeed = true;
        options.seed = seed;
        options.difficulty = difficulty;
        GenerationMetrics metrics;
        options.metrics = &metrics;

        GeneratedGame game;
        std::string error;
        const std::string caseId = "generate:" + std::to_string(seed) + ":" + difficulty;
        if (!Generator::generateGame(options, &game, &error)) {
            JsonValue result = json::makeObject();
            json::set(&result, "case", json::makeString(caseId));
            json::set(&result, "error", json::makeString(error));
            if (!emit(result)) {
                return 1;
            }
            continue;
        }

        JsonValue techniques = json::makeArray();
        for (const std::string& id : game.techniques) {
            techniques.arrayValue.push_back(json::makeString(id));
        }

        JsonValue result = json::makeObject();
        json::set(&result, "attempts", json::makeInt(metrics.attempts.started));
        json::set(&result, "case", json::makeString(caseId));
        json::set(&result, "classification_calls", json::makeInt(metrics.classification.calls));
        json::set(&result, "clues", json::makeInt(game.clues));
        json::set(&result, "difficulty", json::makeString(game.difficulty));
        json::set(&result, "puzzle", json::makeString(game.board.toString()));
        json::set(&result, "removals_accepted", json::makeInt(metrics.removals.accepted));
        json::set(&result, "removals_tried", json::makeInt(metrics.removals.tried));
        json::set(&result, "solution", json::makeString(game.solution.toString()));
        json::set(&result, "techniques", techniques);
        json::set(&result, "uniqueness_calls", json::makeInt(metrics.uniqueness.calls));
        json::set(&result, "uniqueness_nodes", json::makeInt(metrics.uniqueness.nodes));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runHints(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        Board puzzle;
        std::string error;
        if (!Board::fromString(line, &puzzle, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        // The pencil marks of the player: the legal candidates of every empty
        // cell.
        Masks masks;
        if (!Solver::validate(puzzle, &masks, &error)) {
            JsonValue output = json::makeObject();
            json::set(&output, "case", json::makeString("hints:" + line));
            json::set(&output, "error", json::makeString(error));
            if (!emit(output)) {
                return 1;
            }
            continue;
        }
        HintState state;
        state.board = puzzle;
        for (int row = 0; row < 9; ++row) {
            for (int col = 0; col < 9; ++col) {
                if (puzzle.isEmpty(row, col)) {
                    state.notes.assign(row, col, masks.computeCandidates(row, col));
                }
            }
        }

        HintOptions options;
        options.techniques = flags::kAll;
        HintResult result;
        if (!hints::next(state, options, &result, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        JsonValue output = json::makeObject();
        json::set(&output, "case", json::makeString("hints:" + line));
        json::set(&output, "status",
                  json::makeString(result.status == HintResult::Status::Available
                                       ? "available"
                                       : (result.status == HintResult::Status::NoteError ? "note_error" : "none")));
        if (result.status == HintResult::Status::Available) {
            json::set(&output, "hint_id", json::makeString(result.hintId));
            json::set(&output, "technique", json::makeString(result.technique.id));
            JsonValue pattern = json::makeObject();
            json::set(&pattern, "kind", json::makeString(result.pattern.kind));
            JsonValue cells = json::makeArray();
            for (const auto& cell : result.pattern.cells) {
                JsonValue pair = json::makeArray();
                pair.arrayValue.push_back(json::makeInt(cell.first));
                pair.arrayValue.push_back(json::makeInt(cell.second));
                cells.arrayValue.push_back(pair);
            }
            json::set(&pattern, "cells", cells);
            json::set(&output, "pattern", pattern);
            JsonValue actions = json::makeArray();
            for (const HintAction& action : result.actions) {
                JsonValue entry = json::makeObject();
                json::set(&entry, "col", json::makeInt(action.col));
                json::set(&entry, "revision", json::makeInt(action.revision));
                json::set(&entry, "row", json::makeInt(action.row));
                json::set(&entry, "type", json::makeString(action.type));
                json::set(&entry, "value", json::makeInt(action.value));
                actions.arrayValue.push_back(entry);
            }
            json::set(&output, "actions", actions);
        } else if (result.status == HintResult::Status::None) {
            json::set(&output, "reason", json::makeString(result.reason));
        }
        if (!emit(output)) {
            return 1;
        }
    }
    return 0;
}

// The clock of the oracle: a fixed time, so both sides agree.
double oracleNow() { return 1000.0; }

int runGame(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        // The case holds the puzzle, the solution, the difficulty and the
        // moves to play.
        std::istringstream stream(line);
        std::string puzzleText;
        std::string solutionText;
        std::string difficulty;
        if (!(stream >> puzzleText >> solutionText >> difficulty)) {
            std::fprintf(stderr, "oracle: malformed case: %s\n", line.c_str());
            return 1;
        }

        Board puzzle;
        Board solution;
        std::string error;
        if (!Board::fromString(puzzleText, &puzzle, &error) ||
            !Board::fromString(solutionText, &solution, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        Game::Options options;
        options.puzzle = puzzle;
        options.solution = solution;
        options.difficulty = difficulty;
        options.now = []() { return oracleNow(); };
        options.autofillNotes = true;

        Game game;
        if (!Game::create(options, &game, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        JsonValue errors = json::makeArray();
        std::string move;
        while (stream >> move) {
            std::string failure;
            bool ok = true;
            if (move.rfind("place:", 0) == 0) {
                int row = 0;
                int col = 0;
                int value = 0;
                std::sscanf(move.c_str(), "place:%d:%d:%d", &row, &col, &value);
                ok = game.place(row, col, value, &failure);
            } else if (move.rfind("erase:", 0) == 0) {
                int row = 0;
                int col = 0;
                std::sscanf(move.c_str(), "erase:%d:%d", &row, &col);
                ok = game.erase(row, col, &failure);
            } else if (move.rfind("note:", 0) == 0) {
                int row = 0;
                int col = 0;
                int value = 0;
                std::sscanf(move.c_str(), "note:%d:%d:%d", &row, &col, &value);
                ok = game.toggleNote(row, col, value, &failure);
            } else if (move.rfind("clearnotes:", 0) == 0) {
                int row = 0;
                int col = 0;
                std::sscanf(move.c_str(), "clearnotes:%d:%d", &row, &col);
                ok = game.clearNotes(row, col, &failure);
            } else if (move == "undo") {
                ok = game.undo(&failure);
            } else if (move == "redo") {
                ok = game.redo(&failure);
            } else if (move == "check") {
                game.checkForErrors(&failure);
                ok = true;
            } else if (move == "fillnotes") {
                ok = game.fillAllNotes(&failure);
            } else if (move == "hint") {
                HintResult result;
                ok = game.hint(&result, &failure);
            } else {
                failure = "unknown move: " + move;
                ok = false;
            }
            if (!ok) {
                JsonValue entry = json::makeObject();
                json::set(&entry, "error", json::makeString(failure));
                json::set(&entry, "move", json::makeString(move));
                errors.arrayValue.push_back(entry);
            }
        }

        JsonValue notes = json::makeArray();
        for (int row = 0; row < 9; ++row) {
            JsonValue values = json::makeArray();
            for (int col = 0; col < 9; ++col) {
                values.arrayValue.push_back(json::makeInt(game.getNotes(row, col)));
            }
            notes.arrayValue.push_back(values);
        }

        JsonValue result = json::makeObject();
        json::set(&result, "board", json::makeString(game.board().toString()));
        json::set(&result, "can_redo", json::makeBool(game.canRedo()));
        json::set(&result, "can_undo", json::makeBool(game.canUndo()));
        json::set(&result, "case", json::makeString("game:" + puzzleText));
        json::set(&result, "check_errors", json::makeInt(game.checkErrors()));
        json::set(&result, "errors", errors);
        json::set(&result, "mistakes", json::makeInt(game.mistakes()));
        json::set(&result, "moves", json::makeInt(game.moveCount()));
        json::set(&result, "notes", notes);
        json::set(&result, "revision", json::makeInt(game.revision()));
        json::set(&result, "started", json::makeBool(game.isStarted()));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runSave(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        std::istringstream stream(line);
        std::string puzzleText;
        std::string solutionText;
        std::string difficulty;
        if (!(stream >> puzzleText >> solutionText >> difficulty)) {
            std::fprintf(stderr, "oracle: malformed case: %s\n", line.c_str());
            return 1;
        }

        Board puzzle;
        Board solution;
        std::string error;
        if (!Board::fromString(puzzleText, &puzzle, &error) ||
            !Board::fromString(solutionText, &solution, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        Game::Options options;
        options.puzzle = puzzle;
        options.solution = solution;
        options.difficulty = difficulty;
        options.now = []() { return oracleNow(); };
        options.autofillNotes = true;
        options.hasSeed = true;
        options.seed = 4242;
        options.hasId = true;
        options.id = 7;

        Game game;
        if (!Game::create(options, &game, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        std::string move;
        while (stream >> move) {
            std::string failure;
            if (move.rfind("place:", 0) == 0) {
                int row = 0;
                int col = 0;
                int value = 0;
                std::sscanf(move.c_str(), "place:%d:%d:%d", &row, &col, &value);
                game.place(row, col, value, &failure);
            } else if (move.rfind("note:", 0) == 0) {
                int row = 0;
                int col = 0;
                int value = 0;
                std::sscanf(move.c_str(), "note:%d:%d:%d", &row, &col, &value);
                game.toggleNote(row, col, value, &failure);
            } else if (move.rfind("erase:", 0) == 0) {
                int row = 0;
                int col = 0;
                std::sscanf(move.c_str(), "erase:%d:%d", &row, &col);
                game.erase(row, col, &failure);
            } else if (move == "hint") {
                HintResult result;
                game.hint(&result, &failure);
            } else if (move == "check") {
                game.checkForErrors(&failure);
            } else if (move == "fillnotes") {
                game.fillAllNotes(&failure);
            }
        }

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("save:" + puzzleText));
        json::set(&result, "save", serializeGame(game));
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

int runStats(const std::vector<std::string>& cases) {
    for (const std::string& line : cases) {
        // The case holds a puzzle, a solution, a difficulty and the moves.
        std::istringstream stream(line);
        std::string puzzleText;
        std::string solutionText;
        std::string difficulty;
        if (!(stream >> puzzleText >> solutionText >> difficulty)) {
            std::fprintf(stderr, "oracle: malformed case: %s\n", line.c_str());
            return 1;
        }

        Board puzzle;
        Board solution;
        std::string error;
        if (!Board::fromString(puzzleText, &puzzle, &error) ||
            !Board::fromString(solutionText, &solution, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        Game::Options options;
        options.puzzle = puzzle;
        options.solution = solution;
        options.difficulty = difficulty;
        options.now = []() { return oracleNow(); };
        options.autofillNotes = true;

        Game game;
        if (!Game::create(options, &game, &error)) {
            std::fprintf(stderr, "oracle: %s\n", error.c_str());
            return 1;
        }

        Stats stats;
        std::string move;
        while (stream >> move) {
            std::string failure;
            if (move.rfind("place:", 0) == 0) {
                int row = 0;
                int col = 0;
                int value = 0;
                std::sscanf(move.c_str(), "place:%d:%d:%d", &row, &col, &value);
                game.place(row, col, value, &failure);
            } else if (move == "track") {
                StatsEntry entry = Stats::entryFromRecord(game.startedRecord());
                entry.hasId = true;
                entry.id = stats.reserveId();
                stats.track(entry, &failure);
            } else if (move == "finish") {
                GameRecord record;
                if (game.finish(&record, &failure)) {
                    StatsEntry entry = Stats::entryFromRecord(record);
                    entry.hasId = true;
                    entry.id = 1;
                    stats.add(entry, &failure);
                }
            }
        }

        JsonValue result = json::makeObject();
        json::set(&result, "case", json::makeString("stats:" + puzzleText));
        json::set(&result, "stats", stats.toJson());
        if (!emit(result)) {
            return 1;
        }
    }
    return 0;
}

}  // namespace

int run(const std::string& mode, const std::string& casesPath) {
    std::vector<std::string> cases;
    if (!readCases(casesPath, &cases)) {
        return 1;
    }
    if (mode == "prng") {
        return runPrng(cases);
    }
    if (mode == "board") {
        return runBoard(cases);
    }
    if (mode == "masks") {
        return runMasks(cases);
    }
    if (mode == "candidates") {
        return runCandidates(cases);
    }
    if (mode == "solve") {
        return runSolve(cases);
    }
    if (mode == "exact") {
        return runExact(cases);
    }
    if (mode == "techniques") {
        return runTechniques(cases);
    }
    if (mode == "generate") {
        return runGenerate(cases);
    }
    if (mode == "hints") {
        return runHints(cases);
    }
    if (mode == "game") {
        return runGame(cases);
    }
    if (mode == "save") {
        return runSave(cases);
    }
    if (mode == "stats") {
        return runStats(cases);
    }
    std::fprintf(stderr, "oracle: unknown mode %s\n", mode.c_str());
    return 2;
}

}  // namespace oracle
}  // namespace ksp

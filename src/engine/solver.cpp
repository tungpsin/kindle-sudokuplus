#include "engine/solver.h"

#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"

namespace ksp {

bool Solver::validate(const Board& board, Masks* outMasks, std::string* error) {
    Masks masks;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint8_t value = board.get(row, col);
            if (value != 0) {
                if (value < 1 || value > 9) {
                    if (error) {
                        *error = "cell value out of range";
                    }
                    return false;
                }
                if (!masks.isSafe(row, col, value)) {
                    if (error) {
                        *error = "initial board contains duplicates";
                    }
                    return false;
                }
                masks.addNumber(row, col, value);
            }
        }
    }
    *outMasks = masks;
    return true;
}

bool Solver::create(const Board& board, const Options& options, Solver* out, std::string* error) {
    Masks masks;
    if (!validate(board, &masks, error)) {
        return false;
    }

    Solver solver;
    solver.board_ = board;
    solver.masks_ = masks;
    solver.options_ = options;

    // The candidate grid starts empty: only the empty cells carry candidates.
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board.isEmpty(row, col)) {
                solver.candidates_.assign(row, col, masks.computeCandidates(row, col));
            }
        }
    }

    *out = solver;
    return true;
}

bool Solver::validateCandidateCache(const Board& board, const Masks& masks, const CandidateGrid& candidates,
                                     std::string* error) {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint16_t mask = candidates.get(row, col);
            if (mask > Masks::kFullMask) {
                if (error) {
                    *error = "candidate masks must be integers in the range 0..511";
                }
                return false;
            }
            if (board.isEmpty(row, col)) {
                const uint16_t legal = masks.computeCandidates(row, col);
                if ((mask & static_cast<uint16_t>(~legal)) != 0) {
                    if (error) {
                        *error = "candidate cache contains an illegal candidate";
                    }
                    return false;
                }
            } else if (mask != 0) {
                if (error) {
                    *error = "given cells must not have candidates";
                }
                return false;
            }
        }
    }
    return true;
}

bool Solver::createCandidateState(const Board& board, const CandidateGrid& candidates, const Options& options,
                                   Solver* out, std::string* error) {
    Masks masks;
    if (!validate(board, &masks, error)) {
        return false;
    }
    if (!validateCandidateCache(board, masks, candidates, error)) {
        return false;
    }

    Solver solver;
    solver.board_ = board;
    solver.masks_ = masks;
    solver.candidates_ = candidates;
    solver.options_ = options;
    solver.candidateState_ = true;
    *out = solver;
    return true;
}

void Solver::placeNumber(SearchState* state, int row, int col, int value) {
    state->board.set(row, col, static_cast<uint8_t>(value));
    state->masks.addNumber(row, col, value);
    candidatesUpdateAffected(&state->candidates, row, col, value, state->masks, state->board, &state->trail);
}

void Solver::removeNumber(SearchState* state, int row, int col, int value) {
    state->board.set(row, col, 0);
    state->masks.removeNumber(row, col, value);
}

bool Solver::findNextEmptyCell(const SearchState& state, int* row, int* col) const {
    int minCount = 10;
    int bestRow = -1;
    int bestCol = -1;
    for (const int cell : state.emptyCells) {
        const int cellRow = cell / 9;
        const int cellCol = cell % 9;
        if (!state.board.isEmpty(cellRow, cellCol)) {
            continue;
        }
        const int count = candidatesCount(state.candidates.get(cellRow, cellCol));
        if (count < minCount) {
            minCount = count;
            bestRow = cellRow;
            bestCol = cellCol;
            if (count == 1) {
                break;
            }
        }
    }
    if (bestRow < 0) {
        return false;
    }
    *row = bestRow;
    *col = bestCol;
    return true;
}

bool Solver::searchNodeEntered(SearchState* state) {
    if (options_.searchBudget >= 0) {
        ++state->nodes;
        if (state->nodes > options_.searchBudget) {
            state->capped = true;
            return true;
        }
    }
    return false;
}

void Solver::searchUntilRecursive(SearchState* state, std::vector<Solution>* solutions, SolvePath* path,
                                  int bound) {
    if (searchNodeEntered(state)) {
        return;
    }
    int row = 0;
    int col = 0;
    if (!findNextEmptyCell(*state, &row, &col)) {
        Solution solution;
        solution.board = state->board;
        solution.path = *path;
        solutions->push_back(solution);
        return;
    }

    std::vector<int> numbers = candidatesFromMask(state->candidates.get(row, col));
    state->rng.shuffle(&numbers);
    for (const int value : numbers) {
        const size_t marker = state->trail.mark();
        placeNumber(state, row, col, value);
        path->push(SolvePath::placementStep(row, col, value, 0, nullptr));
        searchUntilRecursive(state, solutions, path, bound);
        path->resize(path->size() - 1);
        removeNumber(state, row, col, value);
        state->trail.rollbackTo(&state->candidates, marker);
        if (bound > 0 && static_cast<int>(solutions->size()) >= bound) {
            return;
        }
    }
}

int Solver::countSolutionsRecursive(SearchState* state, int count, int limit) {
    if (limit > 0 && count >= limit) {
        return count;
    }
    if (searchNodeEntered(state)) {
        return count;
    }

    int row = 0;
    int col = 0;
    if (!findNextEmptyCell(*state, &row, &col)) {
        return count + 1;
    }

    const uint16_t mask = state->candidates.get(row, col);
    for (int value = 1; value <= 9; ++value) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
        if ((mask & valueBit) != 0) {
            const size_t marker = state->trail.mark();
            placeNumber(state, row, col, value);
            count = countSolutionsRecursive(state, count, limit);
            removeNumber(state, row, col, value);
            state->trail.rollbackTo(&state->candidates, marker);
            if (limit > 0 && count >= limit) {
                return count;
            }
        }
    }
    return count;
}

std::vector<Solution> Solver::solveUntil(int bound) {
    if (candidateState_) {
        return {};
    }
    SearchState state;
    state.board = board_;
    state.masks = masks_;
    state.candidates = boardCandidates(board_, masks_);
    state.rng.setState(options_.rng.state());

    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (state.board.isEmpty(row, col)) {
                state.emptyCells.push_back(row * 9 + col);
            }
        }
    }

    std::vector<Solution> solutions;
    SolvePath path;
    if (options_.techniques != 0) {
        Propagator::Options propagatorOptions;
        propagatorOptions.aicMaxDepth = options_.aicMaxDepth;
        propagatorOptions.aicMaxExpansions = options_.aicMaxExpansions;
        propagatorOptions.metrics = options_.metrics;
        Propagator propagator(&state.board, &state.masks, &state.candidates, &state.trail, options_.techniques,
                              propagatorOptions);
        // A propagation dead end is rolled back to the pre-propagation state;
        // falling through to plain backtracking means a technique dead end
        // can never hide real solutions.
        propagator.propagateConstraints(&path, 0);
    }
    searchUntilRecursive(&state, &solutions, &path, bound);

    searchNodes_ = state.nodes;
    searchCapped_ = state.capped;
    return solutions;
}

int Solver::countSolutions(int limit) {
    if (candidateState_) {
        return 0;
    }
    SearchState state;
    state.board = board_;
    state.masks = masks_;
    state.candidates = boardCandidates(board_, masks_);
    state.rng.setState(options_.rng.state());

    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (state.board.isEmpty(row, col)) {
                state.emptyCells.push_back(row * 9 + col);
            }
        }
    }

    if (options_.techniques != 0) {
        SolvePath path;
        Propagator::Options propagatorOptions;
        propagatorOptions.aicMaxDepth = options_.aicMaxDepth;
        propagatorOptions.aicMaxExpansions = options_.aicMaxExpansions;
        propagatorOptions.metrics = options_.metrics;
        Propagator propagator(&state.board, &state.masks, &state.candidates, &state.trail, options_.techniques,
                              propagatorOptions);
        propagator.propagateConstraints(&path, 0);
    }

    const int count = countSolutionsRecursive(&state, 0, limit);
    searchNodes_ = state.nodes;
    searchCapped_ = state.capped;
    return count;
}

bool Solver::propagate(SolvePath* path, std::string* status) {
    if (options_.techniques == 0) {
        return true;
    }
    Propagator::Options propagatorOptions;
    propagatorOptions.aicMaxDepth = options_.aicMaxDepth;
    propagatorOptions.aicMaxExpansions = options_.aicMaxExpansions;
    propagatorOptions.metrics = options_.metrics;
    Propagator propagator(&board_, &masks_, &candidates_, &trail_, options_.techniques, propagatorOptions);
    const bool propagated = propagator.propagateConstraints(path, path->size());
    if (status != nullptr) {
        *status = propagator.searchStatus();
    }
    return propagated;
}

bool Solver::propagateNext(SolvePath* path, std::string* status) {
    if (options_.techniques == 0) {
        return true;
    }
    SearchState state;
    state.board = board_;
    state.masks = masks_;
    // A candidate state keeps the trusted candidates of the player.
    state.candidates = candidateState_ ? candidates_ : boardCandidates(board_, masks_);
    state.rng.setState(options_.rng.state());

    Propagator::Options propagatorOptions;
    propagatorOptions.aicMaxDepth = options_.aicMaxDepth;
    propagatorOptions.aicMaxExpansions = options_.aicMaxExpansions;
    propagatorOptions.metrics = options_.metrics;
    Propagator propagator(&state.board, &state.masks, &state.candidates, &state.trail, options_.techniques,
                          propagatorOptions);
    const bool propagated = propagator.propagateConstraints(path, path->size(), true);
    if (status != nullptr) {
        *status = propagator.searchStatus();
    }
    return propagated;
}

CandidateGrid Solver::boardCandidates(const Board& board, const Masks& masks) {
    CandidateGrid grid;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board.isEmpty(row, col)) {
                grid.assign(row, col, masks.computeCandidates(row, col));
            }
        }
    }
    return grid;
}

bool Solver::solveAny(Solution* out) {
    std::vector<Solution> solutions = solveUntil(1);
    if (solutions.empty()) {
        return false;
    }
    *out = solutions.front();
    return true;
}

bool Solver::isSolved() const {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board_.isEmpty(row, col)) {
                return false;
            }
        }
    }
    Masks masks;
    std::string error;
    return validate(board_, &masks, &error);
}

}  // namespace ksp

#include "engine/exact_search.h"

#include "engine/techniques/flags.h"
#include "engine/solver.h"
#include "engine/util.h"

namespace ksp {

bool ExactSearch::create(const Board& puzzle, const Board& solution, long long searchBudget, ExactSearch* out,
                         std::string* error) {
    Masks puzzleMasks;
    if (!Solver::validate(puzzle, &puzzleMasks, error)) {
        return false;
    }
    Masks solutionMasks;
    if (!Solver::validate(solution, &solutionMasks, error)) {
        return false;
    }
    if (solution.countClues() != 81) {
        if (error) {
            *error = "known solution must be complete";
        }
        return false;
    }
    for (int index = 0; index < Board::kSize; ++index) {
        const uint8_t clue = puzzle.cells()[static_cast<size_t>(index)];
        if (clue != 0 && clue != solution.cells()[static_cast<size_t>(index)]) {
            if (error) {
                *error = "known solution must agree with every puzzle clue";
            }
            return false;
        }
    }
    if (searchBudget < -1) {
        if (error) {
            *error = "search_budget must be a non-negative integer";
        }
        return false;
    }

    out->board_ = puzzle;
    out->solution_ = solution;
    out->masks_ = puzzleMasks;
    out->searchBudget_ = searchBudget;
    return true;
}

bool ExactSearch::remove(int row, int col, int* removedValue, std::string* error) {
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        if (error) {
            *error = "row and col must be integers in the range 0..8";
        }
        return false;
    }
    const int index = Board::index(row, col);
    const uint8_t value = board_.cells()[static_cast<size_t>(index)];
    if (value == 0) {
        if (error) {
            *error = "cannot remove an empty cell";
        }
        return false;
    }
    if (value != solution_.cells()[static_cast<size_t>(index)]) {
        if (error) {
            *error = "puzzle clue does not match the known solution";
        }
        return false;
    }
    board_.set(row, col, 0);
    masks_.removeNumber(row, col, value);
    if (removedValue) {
        *removedValue = value;
    }
    return true;
}

bool ExactSearch::restore(int row, int col, std::string* error) {
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        if (error) {
            *error = "row and col must be integers in the range 0..8";
        }
        return false;
    }
    const int index = Board::index(row, col);
    if (board_.cells()[static_cast<size_t>(index)] != 0) {
        if (error) {
            *error = "cannot restore a non-empty cell";
        }
        return false;
    }
    const uint8_t value = solution_.cells()[static_cast<size_t>(index)];
    if (!masks_.isSafe(row, col, value)) {
        if (error) {
            *error = "known solution cannot be restored into the current puzzle";
        }
        return false;
    }
    board_.set(row, col, value);
    masks_.addNumber(row, col, value);
    return true;
}

bool ExactSearch::findNextEmpty(const SearchState& state, int excludedIndex, uint16_t excludedBit, int* index,
                                uint16_t* mask) const {
    int bestIndex = -1;
    uint16_t bestMask = 0;
    int minCount = 10;
    for (int cell = 0; cell < Board::kSize; ++cell) {
        if (state.board.cells()[static_cast<size_t>(cell)] != 0) {
            continue;
        }
        const int row = cell / 9;
        const int col = cell % 9;
        uint16_t cellMask = state.masks.computeCandidates(row, col);
        if (cell == excludedIndex) {
            cellMask = static_cast<uint16_t>(cellMask & static_cast<uint16_t>(~excludedBit));
        }
        const int count = flags::count(cellMask);
        if (count < minCount) {
            bestIndex = cell;
            bestMask = cellMask;
            minCount = count;
            if (count <= 1) {
                break;
            }
        }
    }
    if (bestIndex < 0) {
        return false;
    }
    *index = bestIndex;
    *mask = bestMask;
    return true;
}

bool ExactSearch::searchNodeEntered(SearchState* state) {
    ++state->nodes;
    if (searchBudget_ >= 0 && state->nodes > searchBudget_) {
        state->capped = true;
        return true;
    }
    return false;
}

int ExactSearch::countRecursive(SearchState* state, int count, int limit, int excludedIndex,
                                uint16_t excludedBit) {
    if ((limit > 0 && count >= limit) || state->capped || searchNodeEntered(state)) {
        return count;
    }
    int index = 0;
    uint16_t mask = 0;
    if (!findNextEmpty(*state, excludedIndex, excludedBit, &index, &mask)) {
        return count + 1;
    }
    if (mask == 0) {
        return count;
    }

    const int row = index / 9;
    const int col = index % 9;
    for (int value = 1; value <= 9; ++value) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
        if ((mask & valueBit) != 0) {
            state->board.set(row, col, static_cast<uint8_t>(value));
            state->masks.addNumber(row, col, value);
            count = countRecursive(state, count, limit, excludedIndex, excludedBit);
            state->board.set(row, col, 0);
            state->masks.removeNumber(row, col, value);
            if (state->capped || (limit > 0 && count >= limit)) {
                return count;
            }
        }
    }
    return count;
}

int ExactSearch::countSolutions(int limit) {
    SearchState state;
    state.board = board_;
    state.masks = masks_;
    const int count = countRecursive(&state, 0, limit, -1, 0);
    searchNodes_ = state.nodes;
    searchCapped_ = state.capped;
    return count;
}

bool ExactSearch::hasAlternative(int row, int col, bool* alternative, bool* forced, std::string* error) {
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        if (error) {
            *error = "row and col must be integers in the range 0..8";
        }
        return false;
    }
    const int index = Board::index(row, col);
    if (board_.cells()[static_cast<size_t>(index)] != 0) {
        if (error) {
            *error = "alternative search requires the removed cell to be empty";
        }
        return false;
    }

    const uint8_t knownValue = solution_.cells()[static_cast<size_t>(index)];
    const uint16_t knownBit = static_cast<uint16_t>(1u << (knownValue - 1));
    const uint16_t legal = masks_.computeCandidates(row, col);
    if ((legal & knownBit) == 0) {
        if (error) {
            *error = "known solution is incompatible with the current puzzle";
        }
        return false;
    }
    if ((legal & static_cast<uint16_t>(~knownBit)) == 0) {
        // No other digit fits the cell: the solution is forced.
        searchNodes_ = 0;
        searchCapped_ = false;
        *alternative = false;
        *forced = true;
        return true;
    }

    SearchState state;
    state.board = board_;
    state.masks = masks_;
    const int count = countRecursive(&state, 0, 1, index, knownBit);
    searchNodes_ = state.nodes;
    searchCapped_ = state.capped;
    *forced = false;
    if (state.capped) {
        // The search ran into its budget: the answer is not conclusive.
        return true;
    }
    *alternative = count > 0;
    return true;
}

}  // namespace ksp

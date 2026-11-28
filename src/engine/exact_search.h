// Exact search: counts the solutions of a puzzle that has a known solution.
//
// A port of sudokuplus.koplugin/sudokuplus/core/exact_search.lua.
//
// The generator removes the clues of a solved board one by one and asks this
// workspace whether the puzzle still has a unique solution. Unlike the
// solver, it derives the candidates from the board on the fly and needs no
// candidate grid.

#pragma once

#include <cstdint>
#include <string>

#include "engine/board.h"
#include "engine/masks.h"

namespace ksp {

class ExactSearch {
public:
    // Builds a workspace for a puzzle with a known solution. Returns false and
    // fills `error` when the inputs do not agree.
    static bool create(const Board& puzzle, const Board& solution, long long searchBudget, ExactSearch* out,
                       std::string* error);

    // Removes a clue (the cell must hold the solution's digit).
    bool remove(int row, int col, int* removedValue, std::string* error);

    // Puts a removed clue back.
    bool restore(int row, int col, std::string* error);

    // Counts the solutions of the current puzzle, stopping at `limit`
    // (0 = count them all).
    int countSolutions(int limit);

    // Looks for a second solution that does not use the digit of the known
    // solution in the given cell. `alternative` is only set when the search
    // was conclusive; `forced` is true when the cell has no other candidate
    // left. Returns false on an error.
    bool hasAlternative(int row, int col, bool* alternative, bool* forced, std::string* error);

    // The puzzle the workspace holds.
    const Board& board() const { return board_; }

    long long searchNodes() const { return searchNodes_; }
    bool searchCapped() const { return searchCapped_; }

private:
    struct SearchState {
        Board board;
        Masks masks;
        long long nodes = 0;
        bool capped = false;
    };

    bool findNextEmpty(const SearchState& state, int excludedIndex, uint16_t excludedBit, int* index,
                       uint16_t* mask) const;
    bool searchNodeEntered(SearchState* state);
    int countRecursive(SearchState* state, int count, int limit, int excludedIndex, uint16_t excludedBit);

    Board board_;
    Board solution_;
    Masks masks_;
    long long searchBudget_ = -1;
    long long searchNodes_ = 0;
    bool searchCapped_ = false;
};

}  // namespace ksp

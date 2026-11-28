// Board: the 81-cell Sudoku grid.
//
// A port of sudokuplus.koplugin/sudokuplus/core/board.lua. Cells are stored
// row-major (index = row * 9 + column); the value 0 means "empty".
//
// The engine never validates cell coordinates on the hot path: callers work
// with in-range 0..8 coordinates only. The public entry points that accept
// outside input (save restore, generator options) validate before calling in.

#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace ksp {

class Board {
public:
    static constexpr int kSize = 81;

    Board() { cells_.fill(0); }

    // Parses an 81 character puzzle string. '.' and '_' mean empty, '1'-'9'
    // are the digits. Returns false and fills `error` on malformed input.
    static bool fromString(const std::string& text, Board* out, std::string* error);

    // Renders the board back into its 81 character form ('0' for empty).
    std::string toString() const;

    uint8_t get(int row, int col) const { return cells_[index(row, col)]; }
    void set(int row, int col, uint8_t value) { cells_[index(row, col)] = value; }
    bool isEmpty(int row, int col) const { return get(row, col) == 0; }

    int countClues() const;

    // True when every given of this puzzle is preserved in `solution`.
    bool preservesGivens(const Board& solution) const;

    const std::array<uint8_t, kSize>& cells() const { return cells_; }
    std::array<uint8_t, kSize>& cells() { return cells_; }

    static constexpr int index(int row, int col) { return row * 9 + col; }

private:
    std::array<uint8_t, kSize> cells_;
};

}  // namespace ksp

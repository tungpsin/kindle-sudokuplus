// Constraint masks: which digits already appear in each row, column and box.
//
// A port of sudokuplus.koplugin/sudokuplus/core/masks.lua. Each unit holds a
// 9 bit mask where bit (digit - 1) is set when that digit is present.
//
// The masks are presence sets, not occurrence counts: removing a digit that is
// still present in another cell of the same unit would wrongly clear the bit.
// Callers must uphold the no-duplicate-in-unit invariant (checked by the
// solver when a board enters the engine).

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ksp {

struct Masks {
    static constexpr uint16_t kFullMask = 0x1FF;

    std::array<uint16_t, 9> rowMask{};
    std::array<uint16_t, 9> colMask{};
    std::array<uint16_t, 9> boxMask{};

    static uint16_t bitFor(int digit) { return static_cast<uint16_t>(1u << (digit - 1)); }

    static int boxIndex(int row, int col) { return (row / 3) * 3 + (col / 3); }
    static int boxStartRow(int boxIndex) { return (boxIndex / 3) * 3; }
    static int boxStartCol(int boxIndex) { return (boxIndex % 3) * 3; }

    void addNumber(int row, int col, int digit);
    void removeNumber(int row, int col, int digit);
    bool isSafe(int row, int col, int digit) const;

    // Candidate mask of an empty cell: every digit not used in its units.
    uint16_t computeCandidates(int row, int col) const;
};

}  // namespace ksp

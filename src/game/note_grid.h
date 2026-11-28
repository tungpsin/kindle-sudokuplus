// The note grids of the game.
//
// A 9x9 grid of candidate masks: the pencil marks of the player, the digits
// the player removed by hand and the digits the game removed automatically.

#pragma once

#include <array>
#include <cstdint>

namespace ksp {

struct NoteGrid {
    std::array<std::array<uint16_t, 9>, 9> cell{};

    uint16_t get(int row, int col) const { return cell[static_cast<size_t>(row)][static_cast<size_t>(col)]; }
    void assign(int row, int col, uint16_t mask) { cell[static_cast<size_t>(row)][static_cast<size_t>(col)] = mask; }
    bool sameAs(const NoteGrid& other) const { return cell == other.cell; }
};

// A cell of a note grid with the digit it refers to.
struct NoteCell {
    int row = 0;
    int col = 0;
    int value = 0;
};

// A change of a note grid between two states.
struct NoteChange {
    int row = 0;
    int col = 0;
    uint16_t oldMask = 0;
    uint16_t newMask = 0;
};

}  // namespace ksp

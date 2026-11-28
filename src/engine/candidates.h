// Candidate grid: the pencil-mark masks of every empty cell.
//
// A port of sudokuplus.koplugin/sudokuplus/core/candidates.lua. A cell's
// candidate mask is a 9 bit set of possible digits (bit (digit - 1)).
//
// Writes can be trailed so a failed technique application can be rolled back
// to a marker without copying the whole grid.

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "engine/board.h"
#include "engine/masks.h"

namespace ksp {

struct CandidateGrid {
    std::array<std::array<uint16_t, 9>, 9> cell{};

    uint16_t get(int row, int col) const { return cell[static_cast<size_t>(row)][static_cast<size_t>(col)]; }
    void assign(int row, int col, uint16_t mask) {
        cell[static_cast<size_t>(row)][static_cast<size_t>(col)] = mask;
    }
};

// Undo log for candidate writes.
struct CandidateTrail {
    struct Entry {
        uint8_t row;
        uint8_t col;
        uint16_t previous;
    };

    std::vector<Entry> entries;

    size_t mark() const { return entries.size(); }

    void rollbackTo(CandidateGrid* grid, size_t marker) {
        while (entries.size() > marker) {
            const Entry& entry = entries.back();
            grid->cell[static_cast<size_t>(entry.row)][static_cast<size_t>(entry.col)] = entry.previous;
            entries.pop_back();
        }
    }
};

// Writes `mask` into a cell. Returns true when the value actually changed.
// When `trail` is given the previous value is recorded for rollback.
bool candidatesSet(CandidateGrid* grid, int row, int col, uint16_t mask, CandidateTrail* trail);

// Digits contained in a candidate mask, ascending.
std::vector<int> candidatesFromMask(uint16_t mask);

int candidatesCount(uint16_t mask);

// Recomputes the candidate masks of the cells affected by (re)placing the
// digit at (row, col).
//
// `placedDigit` >= 1 means the cell now holds that digit (subtractive
// propagation); `placedDigit` == 0 means the cell became empty again and its
// neighbours are recomputed from the constraint masks.
void candidatesUpdateAffected(CandidateGrid* grid, int row, int col, int placedDigit, const Masks& masks,
                              const Board& board, CandidateTrail* trail);

}  // namespace ksp

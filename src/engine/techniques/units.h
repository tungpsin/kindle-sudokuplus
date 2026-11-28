// Unit helpers: rows, columns, boxes and the relations between cells.
//
// A port of sudokuplus.koplugin/sudokuplus/core/techniques/units.lua.
//
// A unit is a row, a column or a box. The helpers give the cells of a unit,
// the peers of a cell and the combinations of cells the subset techniques
// need.

#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/candidates.h"

namespace ksp {
namespace units {

struct Cell {
    int row = 0;
    int col = 0;

    bool operator==(const Cell& other) const { return row == other.row && col == other.col; }
};

struct Unit {
    std::string type;  // "row", "col" or "box"
    int index = 0;
};

const std::array<Cell, 9>& rowCells(int row);
const std::array<Cell, 9>& colCells(int col);
const std::array<Cell, 9>& boxCells(int boxIndex);

Unit rowUnit(int row);
Unit colUnit(int col);
Unit boxUnit(int boxIndex);

// Calls `fn(unit, cells)` for every row, then every column, then every box.
void forEachUnit(const std::function<void(const Unit&, const std::array<Cell, 9>&)>& fn);

// True when two cells share a row, a column or a box.
bool sees(int row1, int col1, int row2, int col2);

// Calls `fn(indices)` for every combination of `size` indices out of
// `count`, in lexicographic order. The indices are zero based.
void forEachCombination(int count, int size, const std::function<void(const std::vector<int>&)>& fn);

// Every empty cell with exactly two candidates: { row, col, mask }.
std::vector<std::array<int, 3>> bivalueCells(const CandidateGrid& candidates, const Board& board);

// Calls `visitor(row, col)` for every peer of the cell, each exactly once.
void eachPeer(int row, int col, const std::function<void(int, int)>& visitor);

// Every peer of the cell as a list.
std::vector<Cell> peersOf(int row, int col);

// The candidate positions of every digit inside a unit: posMask[digit - 1]
// holds the bits of the unit cell indices (0 based) that allow the digit.
std::array<uint16_t, 9> buildPosMask(const CandidateGrid& candidates, const Board& board,
                                     const std::array<Cell, 9>& unitCells);

// Clears the bit of the cell index for every digit of the elimination mask.
void updatePosMask(std::array<uint16_t, 9>* posMask, int cellIndex, uint16_t eliminationMask);

// The units (rows or columns) that hold the candidate in `minCount` to
// `maxCount` positions: { line index, positions }.
struct UnitPositions {
    int index = 0;
    std::vector<int> positions;
};

std::vector<UnitPositions> findUnitsWithCandidateCountRange(uint16_t candidateBit, int minCount, int maxCount,
                                                             const CandidateGrid& candidates, const Board& board,
                                                             const std::string& unitType);

}  // namespace units
}  // namespace ksp

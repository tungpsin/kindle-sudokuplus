// Locked candidates: pointing and claiming.
//
// A port of the plugin's locked_candidates.lua.
//
// Pointing: a candidate is confined to a single box within a row or column,
// so it can be eliminated from the rest of that box. The unit is the row or
// column, the target is the box.
//
// Claiming: a candidate is confined to a single row or column within a box,
// so it can be eliminated from the rest of that row or column. The unit is
// the box, the target is the row or column.

#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {
namespace {

// The cells of a row or column that hold the candidate.
std::vector<Pattern::Cell> collectLineConfined(Propagator* propagator, bool isRow, int index, uint16_t valueBit) {
    std::vector<Pattern::Cell> confined;
    for (int position = 0; position < 9; ++position) {
        const int row = isRow ? index : position;
        const int col = isRow ? position : index;
        if (propagator->isEmpty(row, col) && (propagator->cand(row, col) & valueBit) != 0) {
            confined.push_back(Pattern::Cell{row, col});
        }
    }
    return confined;
}

// The cells of a box that hold the candidate.
std::vector<Pattern::Cell> collectBoxConfined(Propagator* propagator, int startRow, int startCol,
                                               uint16_t valueBit) {
    std::vector<Pattern::Cell> confined;
    for (int row = startRow; row < startRow + 3; ++row) {
        for (int col = startCol; col < startCol + 3; ++col) {
            if (propagator->isEmpty(row, col) && (propagator->cand(row, col) & valueBit) != 0) {
                confined.push_back(Pattern::Cell{row, col});
            }
        }
    }
    return confined;
}

bool pointingFromLine(Propagator* propagator, SolvePath* path, const units::Unit& unit, bool isRow) {
    bool changed = false;
    const int index = unit.index;
    for (int value = 1; value <= 9; ++value) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
        uint16_t boxMask = 0;
        for (int position = 0; position < 9; ++position) {
            const int row = isRow ? index : position;
            const int col = isRow ? position : index;
            if (!propagator->isEmpty(row, col) || (propagator->cand(row, col) & valueBit) == 0) {
                continue;
            }
            const int boxIndex = isRow ? ((index / 3) * 3 + (position / 3)) : ((position / 3) * 3 + (index / 3));
            boxMask = static_cast<uint16_t>(boxMask | (1u << boxIndex));
        }
        if (boxMask == 0 || flags::count(boxMask) != 1) {
            continue;
        }

        const std::vector<Pattern::Cell> confined = collectLineConfined(propagator, isRow, index, valueBit);
        const int boxIndex = flags::lowestBit(boxMask);
        const int startRow = (boxIndex / 3) * 3;
        const int startCol = (boxIndex % 3) * 3;

        auto pattern = std::make_shared<Pattern>();
        pattern->kind = "pointing";
        pattern->cells = confined;
        pattern->values.push_back(value);
        pattern->hasUnit = true;
        pattern->unit.type = unit.type;
        pattern->unit.index = unit.index;
        pattern->hasTarget = true;
        pattern->target.type = "box";
        pattern->target.index = boxIndex;

        for (int row = startRow; row < startRow + 3; ++row) {
            for (int col = startCol; col < startCol + 3; ++col) {
                const bool skip = isRow ? (row == index) : (col == index);
                if (skip) {
                    continue;
                }
                if (!propagator->isEmpty(row, col) || (propagator->cand(row, col) & valueBit) == 0) {
                    continue;
                }
                changed = propagator->eliminateCandidate(row, col, valueBit, flags::kLockedCandidates, path, pattern) ||
                          changed;
            }
        }
    }
    return changed;
}

bool claimingFromBox(Propagator* propagator, SolvePath* path, int boxIndex) {
    bool changed = false;
    const int startRow = (boxIndex / 3) * 3;
    const int startCol = (boxIndex % 3) * 3;
    for (int value = 1; value <= 9; ++value) {
        const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
        uint16_t rowMask = 0;
        uint16_t colMask = 0;
        for (int row = startRow; row < startRow + 3; ++row) {
            for (int col = startCol; col < startCol + 3; ++col) {
                if (!propagator->isEmpty(row, col) || (propagator->cand(row, col) & valueBit) == 0) {
                    continue;
                }
                rowMask = static_cast<uint16_t>(rowMask | (1u << row));
                colMask = static_cast<uint16_t>(colMask | (1u << col));
            }
        }
        const bool rowSingle = rowMask != 0 && flags::count(rowMask) == 1;
        const bool colSingle = colMask != 0 && flags::count(colMask) == 1;
        if (!rowSingle && !colSingle) {
            continue;
        }

        const std::vector<Pattern::Cell> confined = collectBoxConfined(propagator, startRow, startCol, valueBit);

        if (rowSingle) {
            const int row = flags::lowestBit(rowMask);
            auto pattern = std::make_shared<Pattern>();
            pattern->kind = "claiming";
            pattern->cells = confined;
            pattern->values.push_back(value);
            pattern->hasUnit = true;
            pattern->unit.type = "box";
            pattern->unit.index = boxIndex;
            pattern->hasTarget = true;
            pattern->target.type = "row";
            pattern->target.index = row;

            for (int col = 0; col < 9; ++col) {
                if (col >= startCol && col < startCol + 3) {
                    continue;
                }
                if (!propagator->isEmpty(row, col) || (propagator->cand(row, col) & valueBit) == 0) {
                    continue;
                }
                changed = propagator->eliminateCandidate(row, col, valueBit, flags::kLockedCandidates, path, pattern) ||
                          changed;
            }
        }

        if (colSingle) {
            const int col = flags::lowestBit(colMask);
            auto pattern = std::make_shared<Pattern>();
            pattern->kind = "claiming";
            pattern->cells = confined;
            pattern->values.push_back(value);
            pattern->hasUnit = true;
            pattern->unit.type = "box";
            pattern->unit.index = boxIndex;
            pattern->hasTarget = true;
            pattern->target.type = "col";
            pattern->target.index = col;

            for (int row = 0; row < 9; ++row) {
                if (row >= startRow && row < startRow + 3) {
                    continue;
                }
                if (!propagator->isEmpty(row, col) || (propagator->cand(row, col) & valueBit) == 0) {
                    continue;
                }
                changed = propagator->eliminateCandidate(row, col, valueBit, flags::kLockedCandidates, path, pattern) ||
                          changed;
            }
        }
    }
    return changed;
}

}  // namespace

bool applyLockedCandidates(Propagator* propagator, SolvePath* path, std::string* status) {
    bool changed = false;
    for (int row = 0; row < 9; ++row) {
        if (pointingFromLine(propagator, path, units::rowUnit(row), true)) {
            changed = true;
        }
    }
    for (int col = 0; col < 9; ++col) {
        if (pointingFromLine(propagator, path, units::colUnit(col), false)) {
            changed = true;
        }
    }
    for (int boxIndex = 0; boxIndex < 9; ++boxIndex) {
        if (claimingFromBox(propagator, path, boxIndex)) {
            changed = true;
        }
    }
    return changed;
}

}  // namespace ksp

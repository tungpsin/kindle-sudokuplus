// The wing techniques: W-Wing, XY-Wing and XYZ-Wing.
//
// A port of the plugin's w_wing.lua, xy_wing.lua and xyz_wing.lua.

#include "engine/candidates.h"
#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {
namespace {

bool sameCell(const Pattern::Cell& cell, int row, int col) { return cell.row == row && cell.col == col; }

// W-Wing: two identical bivalue cells {X, Y} connected by a strong link on
// one of the candidates (say X): X appears exactly twice in a unit, one
// pincer seeing each end. Then at least one pincer must be Y, so Y can be
// eliminated from any cell seeing both pincers.
bool checkPincerPair(Propagator* propagator, SolvePath* path, const Pattern::Cell& p1, const Pattern::Cell& p2,
                      int bridgeValue, int otherValue) {
    const uint16_t bridgeBit = static_cast<uint16_t>(1u << (bridgeValue - 1));
    const uint16_t otherBit = static_cast<uint16_t>(1u << (otherValue - 1));
    bool changed = false;

    units::forEachUnit([&](const units::Unit& unit, const std::array<units::Cell, 9>& cells) {
        if (changed) {
            return;
        }
        std::vector<units::Cell> ends;
        for (const units::Cell& cell : cells) {
            if (propagator->isEmpty(cell.row, cell.col) &&
                (propagator->cand(cell.row, cell.col) & bridgeBit) != 0) {
                ends.push_back(cell);
            }
        }
        if (ends.size() != 2) {
            return;
        }
        const units::Cell& s1 = ends[0];
        const units::Cell& s2 = ends[1];

        const bool linked = (units::sees(p1.row, p1.col, s1.row, s1.col) && units::sees(p2.row, p2.col, s2.row, s2.col)) ||
                            (units::sees(p1.row, p1.col, s2.row, s2.col) && units::sees(p2.row, p2.col, s1.row, s1.col));
        if (!linked) {
            return;
        }

        const bool p1IsEnd = sameCell({s1.row, s1.col}, p1.row, p1.col) || sameCell({s2.row, s2.col}, p1.row, p1.col);
        const bool p2IsEnd = sameCell({s1.row, s1.col}, p2.row, p2.col) || sameCell({s2.row, s2.col}, p2.row, p2.col);
        if (p1IsEnd || p2IsEnd) {
            return;
        }

        auto pattern = std::make_shared<Pattern>();
        pattern->kind = "w_wing";
        pattern->cells.push_back(p1);
        pattern->cells.push_back(p2);
        pattern->cells.push_back(Pattern::Cell{s1.row, s1.col});
        pattern->cells.push_back(Pattern::Cell{s2.row, s2.col});
        pattern->values.push_back(otherValue);
        pattern->bridgeValue = bridgeValue;
        pattern->pincers.push_back(p1);
        pattern->pincers.push_back(p2);
        pattern->baseCells.push_back(Pattern::Cell{s1.row, s1.col});
        pattern->baseCells.push_back(Pattern::Cell{s2.row, s2.col});

        for (const units::Cell& cell : units::peersOf(p1.row, p1.col)) {
            if (cell.row == p2.row && cell.col == p2.col) {
                continue;
            }
            if (!units::sees(cell.row, cell.col, p2.row, p2.col)) {
                continue;
            }
            if (!propagator->isEmpty(cell.row, cell.col)) {
                continue;
            }
            if ((propagator->cand(cell.row, cell.col) & otherBit) == 0) {
                continue;
            }
            changed = propagator->eliminateCandidate(cell.row, cell.col, otherBit, flags::kWWing, path, pattern) ||
                      changed;
        }
    });

    return changed;
}

// Removes a digit from the cells that see both wings.
bool eliminateFromBothWings(Propagator* propagator, SolvePath* path, const Pattern::Cell& p1,
                            const Pattern::Cell& p2, uint16_t valueBit, PatternPtr pattern, uint32_t techniqueFlags) {
    bool changed = false;
    for (const units::Cell& cell : units::peersOf(p1.row, p1.col)) {
        if (cell.row == p2.row && cell.col == p2.col) {
            continue;
        }
        if (!units::sees(cell.row, cell.col, p2.row, p2.col)) {
            continue;
        }
        if (!propagator->isEmpty(cell.row, cell.col)) {
            continue;
        }
        if ((propagator->cand(cell.row, cell.col) & valueBit) == 0) {
            continue;
        }
        changed = propagator->eliminateCandidate(cell.row, cell.col, valueBit, techniqueFlags, path, pattern) || changed;
    }
    return changed;
}

}  // namespace

bool applyWWing(Propagator* propagator, SolvePath* path, std::string* status) {
    bool changed = false;
    const std::vector<std::array<int, 3>> bivalue = units::bivalueCells(*propagator->candidates(), *propagator->board());
    for (size_t i = 0; i < bivalue.size(); ++i) {
        for (size_t j = i + 1; j < bivalue.size(); ++j) {
            const Pattern::Cell p1{bivalue[i][0], bivalue[i][1]};
            const Pattern::Cell p2{bivalue[j][0], bivalue[j][1]};
            if (bivalue[i][2] != bivalue[j][2] || units::sees(p1.row, p1.col, p2.row, p2.col)) {
                continue;
            }
            const std::vector<int> digits = candidatesFromMask(static_cast<uint16_t>(bivalue[i][2]));
            if (digits.size() != 2) {
                continue;
            }
            if (checkPincerPair(propagator, path, p1, p2, digits[0], digits[1])) {
                changed = true;
            }
            if (checkPincerPair(propagator, path, p1, p2, digits[1], digits[0])) {
                changed = true;
            }
        }
    }
    return changed;
}

bool applyXYWing(Propagator* propagator, SolvePath* path, std::string* status) {
    bool changed = false;
    const std::vector<std::array<int, 3>> bivalue = units::bivalueCells(*propagator->candidates(), *propagator->board());
    for (const std::array<int, 3>& pivot : bivalue) {
        const int pivotRow = pivot[0];
        const int pivotCol = pivot[1];
        const uint16_t pivotMask = static_cast<uint16_t>(pivot[2]);

        const uint16_t lowest = static_cast<uint16_t>(pivotMask & static_cast<uint16_t>(~(pivotMask - 1)));
        const int xValue = flags::lowestBit(lowest) + 1;
        const int yValue = flags::lowestBit(static_cast<uint16_t>(pivotMask ^ lowest)) + 1;

        struct Wing {
            Pattern::Cell cell;
            int zValue = 0;
        };
        std::vector<Wing> xWings;
        std::vector<Wing> yWings;
        for (const std::array<int, 3>& wing : bivalue) {
            const int wingRow = wing[0];
            const int wingCol = wing[1];
            if ((wingRow == pivotRow && wingCol == pivotCol) || !units::sees(pivotRow, pivotCol, wingRow, wingCol)) {
                continue;
            }
            const uint16_t wingMask = static_cast<uint16_t>(wing[2]);
            const uint16_t shared = static_cast<uint16_t>(wingMask & pivotMask);
            if (flags::count(shared) != 1) {
                continue;
            }
            const int sharedValue = flags::lowestBit(shared) + 1;
            const int zValue = flags::lowestBit(static_cast<uint16_t>(wingMask ^ shared)) + 1;
            if (sharedValue == xValue) {
                xWings.push_back(Wing{Pattern::Cell{wingRow, wingCol}, zValue});
            } else if (sharedValue == yValue) {
                yWings.push_back(Wing{Pattern::Cell{wingRow, wingCol}, zValue});
            }
        }

        for (const Wing& xWing : xWings) {
            for (const Wing& yWing : yWings) {
                if (xWing.zValue != yWing.zValue) {
                    continue;
                }
                auto pattern = std::make_shared<Pattern>();
                pattern->kind = "xy_wing";
                pattern->cells.push_back(Pattern::Cell{pivotRow, pivotCol});
                pattern->cells.push_back(xWing.cell);
                pattern->cells.push_back(yWing.cell);
                pattern->values.push_back(xWing.zValue);
                pattern->hasPivot = true;
                pattern->pivot = Pattern::Cell{pivotRow, pivotCol};
                pattern->pincers.push_back(xWing.cell);
                pattern->pincers.push_back(yWing.cell);

                const uint16_t zBit = static_cast<uint16_t>(1u << (xWing.zValue - 1));
                if (eliminateFromBothWings(propagator, path, xWing.cell, yWing.cell, zBit, pattern, flags::kXYWing)) {
                    changed = true;
                }
            }
        }
    }
    return changed;
}

bool applyXYZWing(Propagator* propagator, SolvePath* path, std::string* status) {
    bool changed = false;

    struct CellMask {
        int row = 0;
        int col = 0;
        uint16_t mask = 0;
    };
    std::vector<CellMask> bivalue;
    std::vector<CellMask> trivalue;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (!propagator->isEmpty(row, col)) {
                continue;
            }
            const uint16_t mask = propagator->cand(row, col);
            const int count = flags::count(mask);
            if (count == 3) {
                trivalue.push_back(CellMask{row, col, mask});
            } else if (count == 2) {
                bivalue.push_back(CellMask{row, col, mask});
            }
        }
    }

    for (const CellMask& pivot : trivalue) {
        std::vector<CellMask> pincers;
        for (const CellMask& cell : bivalue) {
            if (!units::sees(pivot.row, pivot.col, cell.row, cell.col)) {
                continue;
            }
            if ((cell.mask & static_cast<uint16_t>(~pivot.mask)) != 0) {
                continue;
            }
            pincers.push_back(cell);
        }

        for (size_t i = 0; i < pincers.size(); ++i) {
            for (size_t j = i + 1; j < pincers.size(); ++j) {
                const CellMask& p1 = pincers[i];
                const CellMask& p2 = pincers[j];
                if (static_cast<uint16_t>(p1.mask | p2.mask) != pivot.mask) {
                    continue;
                }
                const uint16_t shared = static_cast<uint16_t>(p1.mask & p2.mask);
                if (flags::count(shared) != 1) {
                    continue;
                }
                const int zValue = flags::lowestBit(shared) + 1;

                auto pattern = std::make_shared<Pattern>();
                pattern->kind = "xyz_wing";
                pattern->cells.push_back(Pattern::Cell{pivot.row, pivot.col});
                pattern->cells.push_back(Pattern::Cell{p1.row, p1.col});
                pattern->cells.push_back(Pattern::Cell{p2.row, p2.col});
                pattern->values.push_back(zValue);
                pattern->hasPivot = true;
                pattern->pivot = Pattern::Cell{pivot.row, pivot.col};
                pattern->pincers.push_back(Pattern::Cell{p1.row, p1.col});
                pattern->pincers.push_back(Pattern::Cell{p2.row, p2.col});

                // The digit is removed from the cells that see the pivot and
                // both pincers.
                const uint16_t zBit = static_cast<uint16_t>(1u << (zValue - 1));
                bool progressed = false;
                for (const units::Cell& cell : units::peersOf(pivot.row, pivot.col)) {
                    if ((cell.row == p1.row && cell.col == p1.col) || (cell.row == p2.row && cell.col == p2.col)) {
                        continue;
                    }
                    if (!units::sees(cell.row, cell.col, p1.row, p1.col)) {
                        continue;
                    }
                    if (!units::sees(cell.row, cell.col, p2.row, p2.col)) {
                        continue;
                    }
                    if (!propagator->isEmpty(cell.row, cell.col)) {
                        continue;
                    }
                    if ((propagator->cand(cell.row, cell.col) & zBit) == 0) {
                        continue;
                    }
                    progressed = propagator->eliminateCandidate(cell.row, cell.col, zBit, flags::kXYZWing, path, pattern) ||
                                 progressed;
                }
                if (progressed) {
                    changed = true;
                }
            }
        }
    }

    return changed;
}

}  // namespace ksp

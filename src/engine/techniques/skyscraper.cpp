// Skyscraper.
//
// A port of the plugin's skyscraper.lua.
//
// Two lines (rows or columns) each hold a candidate in exactly two positions
// and share exactly one of them (the "base"). The two non shared positions
// (the "roof") cannot both be false, so any cell seeing both roof cells
// cannot hold the candidate.

#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {
namespace {

const std::array<units::Cell, 9>& lineCells(const std::string& unitType, int index) {
    return unitType == "row" ? units::rowCells(index) : units::colCells(index);
}

int linePosition(const std::string& unitType, const units::Cell& cell) {
    return unitType == "row" ? cell.col : cell.row;
}

bool processOrientation(Propagator* propagator, SolvePath* path, uint16_t candidateBit,
                        const std::string& unitType) {
    bool changed = false;

    struct Line {
        int index = 0;
        std::vector<units::Cell> cells;
    };
    std::vector<Line> eligible;
    for (int index = 0; index < 9; ++index) {
        Line line;
        line.index = index;
        for (const units::Cell& cell : lineCells(unitType, index)) {
            if (propagator->isEmpty(cell.row, cell.col) &&
                (propagator->cand(cell.row, cell.col) & candidateBit) != 0) {
                line.cells.push_back(cell);
            }
        }
        if (line.cells.size() == 2) {
            eligible.push_back(line);
        }
    }

    for (size_t i = 0; i < eligible.size(); ++i) {
        for (size_t j = i + 1; j < eligible.size(); ++j) {
            const Line& a = eligible[i];
            const Line& b = eligible[j];

            int shared = -1;
            int sharedCount = 0;
            for (const units::Cell& cellA : a.cells) {
                for (const units::Cell& cellB : b.cells) {
                    if (linePosition(unitType, cellA) == linePosition(unitType, cellB)) {
                        shared = linePosition(unitType, cellA);
                        ++sharedCount;
                    }
                }
            }
            if (sharedCount != 1) {
                continue;
            }

            units::Cell roofA;
            units::Cell roofB;
            for (const units::Cell& cell : a.cells) {
                if (linePosition(unitType, cell) != shared) {
                    roofA = cell;
                }
            }
            for (const units::Cell& cell : b.cells) {
                if (linePosition(unitType, cell) != shared) {
                    roofB = cell;
                }
            }

            std::vector<Pattern::Cell> elimCells;
            units::eachPeer(roofA.row, roofA.col, [&](int row, int col) {
                if (row == roofB.row && col == roofB.col) {
                    return;
                }
                if (!units::sees(row, col, roofB.row, roofB.col)) {
                    return;
                }
                if (!propagator->isEmpty(row, col)) {
                    return;
                }
                if ((propagator->cand(row, col) & candidateBit) == 0) {
                    return;
                }
                elimCells.push_back(Pattern::Cell{row, col});
            });

            if (elimCells.empty()) {
                continue;
            }

            Pattern::Cell baseA;
            Pattern::Cell baseB;
            if (unitType == "row") {
                baseA = Pattern::Cell{a.index, shared};
                baseB = Pattern::Cell{b.index, shared};
            } else {
                baseA = Pattern::Cell{shared, a.index};
                baseB = Pattern::Cell{shared, b.index};
            }

            auto pattern = std::make_shared<Pattern>();
            pattern->kind = "skyscraper";
            pattern->cells.push_back(baseA);
            pattern->cells.push_back(baseB);
            pattern->cells.push_back(Pattern::Cell{roofA.row, roofA.col});
            pattern->cells.push_back(Pattern::Cell{roofB.row, roofB.col});
            pattern->values.push_back(flags::lowestBit(candidateBit) + 1);
            pattern->baseCells.push_back(baseA);
            pattern->baseCells.push_back(baseB);
            pattern->roofCells.push_back(Pattern::Cell{roofA.row, roofA.col});
            pattern->roofCells.push_back(Pattern::Cell{roofB.row, roofB.col});

            for (const Pattern::Cell& target : elimCells) {
                changed = propagator->eliminateCandidate(target.row, target.col, candidateBit, flags::kSkyscraper,
                                                          path, pattern) ||
                          changed;
            }
        }
    }

    return changed;
}

}  // namespace

bool applySkyscraper(Propagator* propagator, SolvePath* path, std::string* status) {
    bool changed = false;
    for (int candidate = 1; candidate <= 9; ++candidate) {
        const uint16_t candidateBit = static_cast<uint16_t>(1u << (candidate - 1));
        if (processOrientation(propagator, path, candidateBit, "row")) {
            changed = true;
        }
        if (processOrientation(propagator, path, candidateBit, "col")) {
            changed = true;
        }
    }
    return changed;
}

}  // namespace ksp

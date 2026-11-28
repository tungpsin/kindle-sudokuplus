// The fish family: X-Wing, Swordfish and Jellyfish.
//
// A port of the plugin's fish.lua and the thin modules that parametrise it.
//
// For a candidate digit, if it appears in 2..size positions across exactly
// `size` lines (all rows or all columns) and those positions collectively
// span exactly `size` crossing lines, the digit can be eliminated from those
// crossing lines in every other line. The pattern metadata carries the
// defining lines as `base` and the crossing lines as `cover`.

#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {
namespace {

Pattern::Unit lineUnit(const std::string& unitType, int index) {
    Pattern::Unit unit;
    unit.type = unitType;
    unit.index = index;
    return unit;
}

std::string crossingType(const std::string& unitType) { return unitType == "row" ? "col" : "row"; }

bool processOrientation(Propagator* propagator, SolvePath* path, uint16_t candidateBit, const std::string& unitType,
                        int size, uint32_t techniqueFlags, const char* kind) {
    bool changed = false;
    const std::vector<units::UnitPositions> eligible = units::findUnitsWithCandidateCountRange(
        candidateBit, 2, size, *propagator->candidates(), *propagator->board(), unitType);

    units::forEachCombination(static_cast<int>(eligible.size()), size, [&](const std::vector<int>& combo) {
        uint16_t baseMask = 0;
        uint16_t coverMask = 0;
        for (const int index : combo) {
            const units::UnitPositions& entry = eligible[static_cast<size_t>(index)];
            baseMask = static_cast<uint16_t>(baseMask | (1u << entry.index));
            for (const int position : entry.positions) {
                coverMask = static_cast<uint16_t>(coverMask | (1u << position));
            }
        }
        if (flags::count(coverMask) != size) {
            return;
        }

        std::vector<Pattern::Cell> targets;
        for (int position = 0; position < 9; ++position) {
            if ((coverMask & (1u << position)) == 0) {
                continue;
            }
            for (int index = 0; index < 9; ++index) {
                if ((baseMask & (1u << index)) != 0) {
                    continue;
                }
                const int row = unitType == "row" ? index : position;
                const int col = unitType == "row" ? position : index;
                if (!propagator->isEmpty(row, col) || (propagator->cand(row, col) & candidateBit) == 0) {
                    continue;
                }
                targets.push_back(Pattern::Cell{row, col});
            }
        }
        if (targets.empty()) {
            return;
        }

        auto pattern = std::make_shared<Pattern>();
        pattern->kind = kind;
        pattern->values.push_back(flags::lowestBit(candidateBit) + 1);
        for (int index = 0; index < 9; ++index) {
            if ((baseMask & (1u << index)) != 0) {
                pattern->baseUnits.push_back(lineUnit(unitType, index));
            }
        }
        for (int position = 0; position < 9; ++position) {
            if ((coverMask & (1u << position)) != 0) {
                pattern->coverUnits.push_back(lineUnit(crossingType(unitType), position));
            }
        }
        for (const int index : combo) {
            const units::UnitPositions& entry = eligible[static_cast<size_t>(index)];
            for (const int position : entry.positions) {
                const int row = unitType == "row" ? entry.index : position;
                const int col = unitType == "row" ? position : entry.index;
                pattern->cells.push_back(Pattern::Cell{row, col});
            }
        }

        for (const Pattern::Cell& target : targets) {
            changed = propagator->eliminateCandidate(target.row, target.col, candidateBit, techniqueFlags, path,
                                                      pattern) ||
                      changed;
        }
    });

    return changed;
}

bool applyFish(Propagator* propagator, SolvePath* path, int size, uint32_t techniqueFlags, const char* kind) {
    bool changed = false;
    for (int candidate = 1; candidate <= 9; ++candidate) {
        const uint16_t candidateBit = static_cast<uint16_t>(1u << (candidate - 1));
        if (processOrientation(propagator, path, candidateBit, "row", size, techniqueFlags, kind)) {
            changed = true;
        }
        if (processOrientation(propagator, path, candidateBit, "col", size, techniqueFlags, kind)) {
            changed = true;
        }
    }
    return changed;
}

}  // namespace

bool applyXWing(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyFish(propagator, path, 2, flags::kXWing, "x_wing");
}

bool applySwordfish(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyFish(propagator, path, 3, flags::kSwordfish, "swordfish");
}

bool applyJellyfish(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyFish(propagator, path, 4, flags::kJellyfish, "jellyfish");
}

}  // namespace ksp

// The single candidate techniques.
//
// A port of the plugin's naked_singles.lua and hidden_singles.lua.

#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {

bool applyNakedSingles(Propagator* propagator, SolvePath* path, std::string* status) {
    bool placementsMade = false;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (!propagator->isEmpty(row, col)) {
                continue;
            }
            const uint16_t mask = propagator->cand(row, col);
            if (flags::count(mask) != 1) {
                continue;
            }
            const int value = flags::lowestBit(mask) + 1;

            auto pattern = std::make_shared<Pattern>();
            pattern->kind = "naked_single";
            pattern->cells.push_back(Pattern::Cell{row, col});
            pattern->values.push_back(value);

            propagator->placeAndUpdate(row, col, value, flags::kNakedSingles, path, pattern);
            placementsMade = true;
        }
    }
    return placementsMade;
}

bool applyHiddenSingles(Propagator* propagator, SolvePath* path, std::string* status) {
    bool placed = false;
    units::forEachUnit([&](const units::Unit& unit, const std::array<units::Cell, 9>& unitCells) {
        for (int value = 1; value <= 9; ++value) {
            const uint16_t valueBit = static_cast<uint16_t>(1u << (value - 1));
            int occurrences = 0;
            units::Cell cell;
            bool found = false;
            for (const units::Cell& unitCell : unitCells) {
                if (propagator->isEmpty(unitCell.row, unitCell.col) &&
                    (propagator->cand(unitCell.row, unitCell.col) & valueBit) != 0) {
                    ++occurrences;
                    cell = unitCell;
                    found = true;
                }
            }
            if (occurrences != 1 || !found || !propagator->isEmpty(cell.row, cell.col)) {
                continue;
            }

            auto pattern = std::make_shared<Pattern>();
            pattern->kind = "hidden_single";
            pattern->cells.push_back(Pattern::Cell{cell.row, cell.col});
            pattern->values.push_back(value);
            pattern->hasUnit = true;
            pattern->unit.type = unit.type;
            pattern->unit.index = unit.index;

            propagator->placeAndUpdate(cell.row, cell.col, value, flags::kHiddenSingles, path, pattern);
            placed = true;
        }
    });
    return placed;
}

}  // namespace ksp

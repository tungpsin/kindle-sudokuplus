// The subset techniques: naked and hidden pairs, triples and quads.
//
// A port of the plugin's naked_pairs.lua, naked_triples.lua, naked_quads.lua,
// hidden_pairs.lua, hidden_triples.lua and hidden_quads.lua.

#include <functional>

#include "engine/candidates.h"
#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "engine/techniques/units.h"

namespace ksp {
namespace {

// The naked subsets: a group of cells in a unit whose candidates together
// hold exactly `size` digits. Those digits can be removed from the rest of
// the unit.
bool applyNakedSubset(Propagator* propagator, SolvePath* path, int size, int minCount, uint32_t techniqueFlags,
                       const char* kind) {
    bool changed = false;
    units::forEachUnit([&](const units::Unit& unit, const std::array<units::Cell, 9>& unitCells) {
        struct Eligible {
            units::Cell cell;
            uint16_t mask;
        };
        std::vector<Eligible> eligible;
        for (const units::Cell& cell : unitCells) {
            if (!propagator->isEmpty(cell.row, cell.col)) {
                continue;
            }
            const uint16_t mask = propagator->cand(cell.row, cell.col);
            const int count = flags::count(mask);
            // A valid naked subset can include cells with fewer candidates
            // than the subset size (a singleton inside a triple for example);
            // the union check below still requires exactly `size` digits. The
            // pairs only accept cells with exactly two candidates.
            if (count >= minCount && count <= size) {
                eligible.push_back(Eligible{cell, mask});
            }
        }

        units::forEachCombination(static_cast<int>(eligible.size()), size,
                                  [&](const std::vector<int>& combo) {
                                      uint16_t unionMask = 0;
                                      for (const int index : combo) {
                                          unionMask =
                                              static_cast<uint16_t>(unionMask | eligible[static_cast<size_t>(index)].mask);
                                      }
                                      if (flags::count(unionMask) != size) {
                                          return;
                                      }

                                      std::vector<Pattern::Cell> patternCells;
                                      for (const int index : combo) {
                                          patternCells.push_back(
                                              Pattern::Cell{eligible[static_cast<size_t>(index)].cell.row,
                                                            eligible[static_cast<size_t>(index)].cell.col});
                                      }

                                      // One pattern object for the whole
                                      // application: the steps of one
                                      // deduction share it.
                                      auto pattern = std::make_shared<Pattern>();
                                      pattern->kind = kind;
                                      pattern->cells = patternCells;
                                      pattern->values = candidatesFromMask(unionMask);
                                      pattern->hasUnit = true;
                                      pattern->unit.type = unit.type;
                                      pattern->unit.index = unit.index;

                                      for (const units::Cell& cell : unitCells) {
                                          bool isPatternCell = false;
                                          for (const Pattern::Cell& patternCell : patternCells) {
                                              if (patternCell.row == cell.row && patternCell.col == cell.col) {
                                                  isPatternCell = true;
                                                  break;
                                              }
                                          }
                                          if (isPatternCell) {
                                              continue;
                                          }
                                          if (!propagator->isEmpty(cell.row, cell.col)) {
                                              continue;
                                          }
                                          if ((propagator->cand(cell.row, cell.col) & unionMask) == 0) {
                                              continue;
                                          }

                                          changed = propagator->eliminateMultipleCandidates(cell.row, cell.col, unionMask,
                                                                                        techniqueFlags, path, pattern) ||
                                                    changed;
                                      }
                                  });
    });
    return changed;
}

// The hidden subsets: a group of digits that can only live in a few cells of
// a unit. The other candidates of those cells can be removed.
bool applyHiddenSubset(Propagator* propagator, SolvePath* path, int size, uint32_t techniqueFlags,
                       const char* kind) {
    bool changed = false;
    units::forEachUnit([&](const units::Unit& unit, const std::array<units::Cell, 9>& unitCells) {
        std::array<uint16_t, 9> posMask = units::buildPosMask(*propagator->candidates(), *propagator->board(), unitCells);

        std::vector<int> chosen;
        std::function<void(int)> recurse = [&](int start) {
            if (static_cast<int>(chosen.size()) == size) {
                uint16_t unionMask = 0;
                uint16_t keepMask = 0;
                for (const int digit : chosen) {
                    unionMask = static_cast<uint16_t>(unionMask | posMask[static_cast<size_t>(digit - 1)]);
                    keepMask = static_cast<uint16_t>(keepMask | (1u << (digit - 1)));
                }
                if (flags::count(unionMask) != size) {
                    return;
                }

                std::vector<units::Cell> all;
                std::vector<int> indices;
                for (size_t index = 0; index < unitCells.size(); ++index) {
                    if ((unionMask & (1u << index)) != 0) {
                        all.push_back(unitCells[index]);
                        indices.push_back(static_cast<int>(index));
                    }
                }

                auto pattern = std::make_shared<Pattern>();
                pattern->kind = kind;
                for (const units::Cell& cell : all) {
                    pattern->cells.push_back(Pattern::Cell{cell.row, cell.col});
                }
                pattern->values = chosen;
                pattern->hasUnit = true;
                pattern->unit.type = unit.type;
                pattern->unit.index = unit.index;

                for (size_t position = 0; position < all.size(); ++position) {
                    const units::Cell& cell = all[position];
                    const int index = indices[position];
                    const uint16_t elimMask = static_cast<uint16_t>(
                        propagator->cand(cell.row, cell.col) & static_cast<uint16_t>(~keepMask));
                    if (elimMask == 0) {
                        continue;
                    }
                    propagator->eliminateMultipleCandidates(cell.row, cell.col, elimMask, techniqueFlags, path, pattern);
                    changed = true;
                    units::updatePosMask(&posMask, index, elimMask);
                }
                return;
            }
            for (int digit = start; digit <= 10 - size + static_cast<int>(chosen.size()); ++digit) {
                const uint16_t mask = posMask[static_cast<size_t>(digit - 1)];
                if (mask == 0 || flags::count(mask) > size) {
                    continue;
                }
                chosen.push_back(digit);
                recurse(digit + 1);
                chosen.pop_back();
            }
        };
        recurse(1);
    });
    return changed;
}

}  // namespace

bool applyNakedPairs(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyNakedSubset(propagator, path, 2, 2, flags::kNakedPairs, "naked_pair");
}

bool applyNakedTriples(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyNakedSubset(propagator, path, 3, 1, flags::kNakedTriples, "naked_triple");
}

bool applyNakedQuads(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyNakedSubset(propagator, path, 4, 1, flags::kNakedQuads, "naked_quad");
}

bool applyHiddenPairs(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyHiddenSubset(propagator, path, 2, flags::kHiddenPairs, "hidden_pair");
}

bool applyHiddenTriples(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyHiddenSubset(propagator, path, 3, flags::kHiddenTriples, "hidden_triple");
}

bool applyHiddenQuads(Propagator* propagator, SolvePath* path, std::string* status) {
    return applyHiddenSubset(propagator, path, 4, flags::kHiddenQuads, "hidden_quad");
}

}  // namespace ksp

#include "game/note_suppression.h"

#include "engine/masks.h"
#include "engine/util.h"

namespace ksp {
namespace suppression {

std::vector<NoteCell> restoreAvailable(Grids* grids) {
    std::vector<NoteCell> restored;
    const Masks constraints = constraintMasksFor(*grids->board);
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (!grids->board->isEmpty(row, col)) {
                continue;
            }
            const uint16_t pending = grids->autoRemoved->get(row, col);
            const uint16_t legal = constraints.computeCandidates(row, col);
            const uint16_t available = static_cast<uint16_t>(pending & legal);
            grids->autoRemoved->assign(row, col, static_cast<uint16_t>(pending & static_cast<uint16_t>(~available)));
            const uint16_t add = static_cast<uint16_t>(available &
                                                       static_cast<uint16_t>(~grids->manualRemoved->get(row, col)) &
                                                       static_cast<uint16_t>(~grids->notes->get(row, col)));
            grids->notes->assign(row, col, static_cast<uint16_t>(grids->notes->get(row, col) | add));
            for (int value = 1; value <= 9; ++value) {
                if ((add & (1u << (value - 1))) != 0) {
                    restored.push_back(NoteCell{row, col, value});
                }
            }
        }
    }
    return restored;
}

std::vector<NoteChange> diff(const NoteGrid& before, const NoteGrid& after) {
    std::vector<NoteChange> changes;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (before.get(row, col) != after.get(row, col)) {
                changes.push_back(NoteChange{row, col, before.get(row, col), after.get(row, col)});
            }
        }
    }
    return changes;
}

NoteGrid fromHistory(const std::vector<HistoryEntry>& history, size_t undoPtr, const NoteGrid& notes) {
    NoteGrid grid;
    for (size_t index = 0; index < undoPtr && index < history.size(); ++index) {
        const HistoryEntry& entry = history[index];
        if (entry.hasSuppression) {
            for (const NoteChange& change : entry.suppression) {
                grid.assign(change.row, change.col, change.newMask);
            }
        } else {
            for (const NoteCell& cell : entry.restored) {
                grid.assign(cell.row, cell.col,
                            static_cast<uint16_t>(grid.get(cell.row, cell.col) &
                                                 static_cast<uint16_t>(~(1u << (cell.value - 1)))));
            }
            for (const NoteCell& cell : entry.cleaned) {
                grid.assign(cell.row, cell.col,
                            static_cast<uint16_t>(grid.get(cell.row, cell.col) | (1u << (cell.value - 1))));
            }
        }
    }
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            grid.assign(row, col, static_cast<uint16_t>(grid.get(row, col) &
                                                        static_cast<uint16_t>(~notes.get(row, col))));
        }
    }
    return grid;
}

void applyHistory(Grids* grids, const std::vector<HistoryEntry>& history, const HistoryEntry& entry, bool forward,
                  size_t undoPtr) {
    if (entry.hasSuppression) {
        for (const NoteChange& change : entry.suppression) {
            grids->autoRemoved->assign(change.row, change.col, forward ? change.newMask : change.oldMask);
        }
        return;
    }
    if (entry.kind == HistoryEntry::Kind::Place || entry.kind == HistoryEntry::Kind::Erase) {
        // The prefix of the history the Lua reference rebuilds from.
        const size_t pointer = forward ? undoPtr + 1 : (undoPtr > 0 ? undoPtr - 1 : 0);
        *grids->autoRemoved = fromHistory(history, pointer, *grids->notes);
    }
}

}  // namespace suppression
}  // namespace ksp

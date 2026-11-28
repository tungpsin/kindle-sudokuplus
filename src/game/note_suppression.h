// Note suppression.
//
// A port of sudokuplus.koplugin/sudokuplus/note_suppression.lua.
//
// A suppressed bit belongs to the noted cell, not to the first placement that
// hid it. It survives until all blockers disappear or the player removes it.

#pragma once

#include <vector>

#include "engine/board.h"
#include "game/history.h"
#include "game/note_grid.h"

namespace ksp {
namespace suppression {

// The mutable state the suppression works on.
struct Grids {
    Board* board = nullptr;
    NoteGrid* notes = nullptr;
    NoteGrid* manualRemoved = nullptr;
    NoteGrid* autoRemoved = nullptr;
};

// Brings back the notes whose blockers disappeared and returns the cells it
// touched.
std::vector<NoteCell> restoreAvailable(Grids* grids);

// The cells that differ between two note grids.
std::vector<NoteChange> diff(const NoteGrid& before, const NoteGrid& after);

// Rebuilds the outstanding suppression from the applied prefix of the history.
NoteGrid fromHistory(const std::vector<HistoryEntry>& history, size_t undoPtr, const NoteGrid& notes);

// Applies (or undoes) the suppression of a history entry. `undoPtr` is the
// current position of the undo stack.
void applyHistory(Grids* grids, const std::vector<HistoryEntry>& history, const HistoryEntry& entry, bool forward,
                  size_t undoPtr);

}  // namespace suppression
}  // namespace ksp

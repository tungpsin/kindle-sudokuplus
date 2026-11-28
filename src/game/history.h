// The history of a game: the moves the player made.
//
// A port of the history entries of the plugin's game.lua. The entries hold
// everything an undo needs to restore the board, the pencil marks and the
// automatic note suppression.

#pragma once

#include <cstdint>
#include <vector>

#include "game/note_grid.h"

namespace ksp {

// One candidate elimination of a hint.
struct Elimination {
    int row = 0;
    int col = 0;
    int value = 0;
    uint16_t oldManualRemoved = 0;
    bool hasOldManualRemoved = false;
    bool hasOldNotes = false;
    uint16_t oldNotes = 0;
    bool hasNewNotes = false;
    uint16_t newNotes = 0;
};

struct HistoryEntry {
    enum class Kind { Place, Erase, Note, NotesClear, NotesElim, FillAllNotes };

    Kind kind = Kind::Place;
    int row = 0;
    int col = 0;
    int value = 0;
    int old = 0;  // the value the cell held before the move
    uint16_t oldNotes = 0;
    bool added = false;  // a note was added (not removed)
    uint16_t oldManualRemoved = 0;
    uint16_t oldMask = 0;  // the notes of a cleared cell
    std::vector<NoteCell> cleaned;
    std::vector<NoteCell> restored;
    std::vector<NoteChange> suppression;
    bool hasSuppression = false;  // a legacy entry has no suppression field
    std::vector<Elimination> eliminations;
    NoteGrid oldNotesGrid;          // fill_all_notes: the notes before
    NoteGrid oldManualRemovedGrid;  // fill_all_notes: the manual removals before
    NoteGrid newNotesGrid;          // fill_all_notes: the notes after
};

}  // namespace ksp

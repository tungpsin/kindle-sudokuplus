// Unit tests for the game state: the moves, the undo history, the checks and
// the timer.
//
// The expected values are the ones the Lua reference produces; the parity
// oracle checks the same behaviour over a corpus of move scripts.

#include <string>

#include "engine/hints.h"
#include "game/game_state.h"
#include "test_harness.h"

namespace {

const char* kPuzzle = "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
const char* kSolution = "534678912672195348198342567859761423426853791713924856961537284287419635345286179";

double nowSeconds = 1000.0;

ksp::Game makeGame(bool autofill = true) {
    ksp::Game::Options options;
    ksp::Board puzzle;
    ksp::Board solution;
    std::string error;
    ksp::Board::fromString(kPuzzle, &puzzle, &error);
    ksp::Board::fromString(kSolution, &solution, &error);
    options.puzzle = puzzle;
    options.solution = solution;
    options.difficulty = "easy";
    options.now = []() { return nowSeconds; };
    options.autofillNotes = autofill;
    ksp::Game game;
    ksp::Game::create(options, &game, &error);
    return game;
}

void testPlaceAndErase() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(game.place(0, 2, 1, &error));
    KSP_CHECK_EQ(game.get(0, 2), 1);
    KSP_CHECK_EQ(game.revision(), 1ll);
    KSP_CHECK(game.isStarted());
    KSP_CHECK_EQ(game.moveCount(), 1);
    KSP_CHECK_EQ(game.mistakes(), 0);

    // The digit 5 is already in the row and in the box: the mistake counter
    // grows and three cells conflict.
    KSP_CHECK(game.place(0, 3, 5, &error));
    KSP_CHECK_EQ(game.mistakes(), 1);
    KSP_CHECK_EQ(game.conflicts().size(), static_cast<size_t>(3));

    KSP_CHECK(game.erase(0, 3, &error));
    KSP_CHECK_EQ(game.get(0, 3), 0);
    KSP_CHECK_EQ(game.moveCount(), 3);
}

void testGivenCellsAreProtected() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(!game.place(0, 0, 1, &error));
    KSP_CHECK(!error.empty());
    KSP_CHECK(!game.toggleNote(0, 0, 1, &error));
}

void testUndoRedo() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(game.place(0, 2, 5, &error));
    KSP_CHECK(game.canUndo());
    KSP_CHECK(!game.canRedo());

    KSP_CHECK(game.undo(&error));
    KSP_CHECK_EQ(game.get(0, 2), 0);
    KSP_CHECK(!game.canUndo());
    KSP_CHECK(game.canRedo());

    KSP_CHECK(game.redo(&error));
    KSP_CHECK_EQ(game.get(0, 2), 5);
    KSP_CHECK(game.canUndo());
    KSP_CHECK(!game.canRedo());

    // The history is empty now: nothing to undo.
    KSP_CHECK(game.undo(&error));
    KSP_CHECK(!game.undo(&error));
}

void testNotes() {
    ksp::Game game = makeGame(false);
    std::string error;
    // Without the auto fill the cells start without notes.
    KSP_CHECK_EQ(game.getNotes(0, 2), 0);

    KSP_CHECK(game.toggleNote(0, 2, 1, &error));
    KSP_CHECK_EQ(game.getNotes(0, 2), 1);
    KSP_CHECK(game.toggleNote(0, 2, 1, &error));
    KSP_CHECK_EQ(game.getNotes(0, 2), 0);

    // A digit that is already in the row cannot be a note.
    KSP_CHECK(!game.toggleNote(0, 2, 3, &error));

    KSP_CHECK(game.toggleNote(0, 2, 4, &error));
    KSP_CHECK(game.clearNotes(0, 2, &error));
    KSP_CHECK_EQ(game.getNotes(0, 2), 0);
    KSP_CHECK_EQ(game.notesNeeded().size(), static_cast<size_t>(1));
}

void testCheckAndWin() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(game.place(0, 2, 1, &error));  // wrong on purpose
    const std::vector<std::pair<int, int>> wrong = game.checkForErrors(&error);
    KSP_CHECK_EQ(wrong.size(), static_cast<size_t>(1));
    KSP_CHECK_EQ(game.checkErrors(), 1);
    KSP_CHECK_EQ(game.revealed().size(), static_cast<size_t>(1));

    // A hint is refused while the board has conflicts.
    ksp::HintResult result;
    KSP_CHECK(!game.hint(&result, &error));
}

void testTimer() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK_EQ(game.elapsed(), 0.0);
    nowSeconds = 1060.0;
    KSP_CHECK_EQ(game.elapsed(), 60.0);
    KSP_CHECK(game.pause(&error));
    KSP_CHECK_EQ(game.elapsed(), 60.0);
    nowSeconds = 2000.0;
    KSP_CHECK_EQ(game.elapsed(), 60.0);
    KSP_CHECK(game.resume(&error));
    KSP_CHECK_EQ(game.elapsed(), 60.0);
    nowSeconds = 1000.0;
}

void testFillAllNotesAndReset() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(game.fillAllNotes(&error));
    KSP_CHECK(game.getNotes(0, 2) != 0);

    KSP_CHECK(game.place(0, 2, 5, &error));
    KSP_CHECK(game.reset(&error));
    KSP_CHECK_EQ(game.get(0, 2), 0);
    KSP_CHECK_EQ(game.moveCount(), 0);
    KSP_CHECK(!game.isStarted());
}

void testUndoRedoBounce() {
    // place x3, undo x2, then redo/undo bounces: the applied window moves
    // without corrupting the history (the regression of the redo-tail
    // truncation in commit).
    ksp::Game game = makeGame(false);
    std::string error;
    const int rows[3] = {0, 0, 0};
    const int cols[3] = {2, 3, 5};
    const int digits[3] = {1, 6, 8};
    for (int index = 0; index < 3; ++index) {
        KSP_CHECK(game.place(rows[index], cols[index], digits[index], &error));
        KSP_CHECK_EQ(game.get(rows[index], cols[index]), digits[index]);
    }
    KSP_CHECK_EQ(game.moveCount(), 3);
    KSP_CHECK_EQ(game.undoPointer(), 3ll);

    KSP_CHECK(game.undo(&error));
    KSP_CHECK(game.undo(&error));
    KSP_CHECK_EQ(game.undoPointer(), 1ll);
    KSP_CHECK_EQ(game.moveCount(), 3);
    KSP_CHECK_EQ(game.get(0, 5), 0);
    KSP_CHECK_EQ(game.get(0, 3), 0);
    KSP_CHECK_EQ(game.get(0, 2), 1);

    // The redo/undo bounces move the applied window one entry at a time.
    KSP_CHECK(game.redo(&error));
    KSP_CHECK_EQ(game.undoPointer(), 2ll);
    KSP_CHECK_EQ(game.get(0, 3), 6);
    KSP_CHECK(game.undo(&error));
    KSP_CHECK_EQ(game.undoPointer(), 1ll);
    KSP_CHECK_EQ(game.get(0, 3), 0);
    KSP_CHECK(game.redo(&error));
    KSP_CHECK_EQ(game.undoPointer(), 2ll);
    KSP_CHECK(game.redo(&error));
    KSP_CHECK_EQ(game.undoPointer(), 3ll);
    KSP_CHECK_EQ(game.get(0, 5), 8);
    KSP_CHECK_EQ(game.get(0, 3), 6);
    KSP_CHECK_EQ(game.get(0, 2), 1);

    // Undoing everything and placing again restarts the history: no stale
    // entry of the undone prefix may survive as applied.
    KSP_CHECK(game.undo(&error));
    KSP_CHECK(game.undo(&error));
    KSP_CHECK(game.undo(&error));
    KSP_CHECK_EQ(game.undoPointer(), 0ll);
    KSP_CHECK(game.place(0, 2, 4, &error));
    KSP_CHECK_EQ(game.moveCount(), 1);
    KSP_CHECK_EQ(game.undoPointer(), 1ll);
    KSP_CHECK_EQ(game.get(0, 2), 4);
    KSP_CHECK_EQ(game.get(0, 3), 0);
    KSP_CHECK_EQ(game.get(0, 5), 0);
}

}  // namespace

int main() {
    testPlaceAndErase();
    testUndoRedoBounce();
    testGivenCellsAreProtected();
    testUndoRedo();
    testNotes();
    testCheckAndWin();
    testTimer();
    testFillAllNotesAndReset();
    return ksp::test::summary("game");
}

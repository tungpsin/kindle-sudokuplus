// The tests of the touch flow of the app layer: the arming, the writing,
// the erasing gesture and the notes mode.
//
// The app needs the GTK headers (for cairo) but no display server: a touch
// is a call into appTouch and the screen is never drawn. The storage of the
// app is pointed at a temporary folder, so the test never touches real data.

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "app.h"
#include "test_harness.h"

namespace {

// A fresh temporary data folder for the storage of the app.
struct TempHome {
    TempHome() {
        path = "/tmp/kindlesudokuplus_app_test";
        const std::string command = "rm -rf " + path;
        std::system(command.c_str());
        setenv("KINDLESUDOKUPLUS_HOME", path.c_str(), 1);
    }
    std::string path;
};

std::pair<int, int> center(const ksp::layout::Rect& rect) {
    return {rect.x + rect.w / 2, rect.y + rect.h / 2};
}

void tap(ksp::App& app, int x, int y) {
    ksp::appTouch(&app, x, y);
}

void tapCell(ksp::App& app, int row, int col) {
    const ksp::layout::Rect rect = ksp::layout::cellRect(app.gameLayout, row, col);
    const auto point = center(rect);
    tap(app, point.first, point.second);
}

void armDigit(ksp::App& app, int digit) {
    const ksp::layout::Rect& rect = app.gameLayout.numberButtons[static_cast<size_t>(digit - 1)];
    const auto point = center(rect);
    tap(app, point.first, point.second);
}

void tapTool(ksp::App& app, const char* id) {
    for (size_t index = 0; index < ksp::layout::kToolCount; ++index) {
        if (std::string(ksp::layout::kToolIds[index]) == id) {
            const auto point = center(app.gameLayout.toolButtons[index]);
            tap(app, point.first, point.second);
            return;
        }
    }
    KSP_CHECK(false);
}

// A fresh app with a generated easy game.
ksp::App makeApp() {
    static TempHome home;
    ksp::App app;
    ksp::appResize(&app, 1236, 1648);
    std::string error;
    KSP_CHECK(ksp::appStartGame(&app, "easy", &error));
    return app;
}

std::pair<int, int> firstEmptyCell(const ksp::App& app) {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (app.game.get(row, col) == 0) {
                return {row, col};
            }
        }
    }
    return {-1, -1};
}

std::pair<int, int> firstGivenCell(const ksp::App& app) {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (app.game.isGiven(row, col)) {
                return {row, col};
            }
        }
    }
    return {-1, -1};
}

// The digits that are not yet present in the row, the column or the box of
// the cell: the notes mode refuses the others.
std::vector<int> safeDigits(const ksp::App& app, int row, int col) {
    std::vector<int> result;
    for (int digit = 1; digit <= 9; ++digit) {
        bool used = false;
        for (int index = 0; index < 9 && !used; ++index) {
            used = app.game.get(row, index) == digit || app.game.get(index, col) == digit;
        }
        const int boxRow = (row / 3) * 3;
        const int boxCol = (col / 3) * 3;
        for (int r = boxRow; r < boxRow + 3 && !used; ++r) {
            for (int c = boxCol; c < boxCol + 3 && !used; ++c) {
                used = app.game.get(r, c) == digit;
            }
        }
        if (!used) {
            result.push_back(digit);
        }
    }
    return result;
}

// The digits that are already present in the row, the column or the box of
// the cell: writing one of them into the cell is a conflict.
std::vector<int> usedDigits(const ksp::App& app, int row, int col) {
    std::vector<int> result;
    for (int digit = 1; digit <= 9; ++digit) {
        bool used = false;
        for (int index = 0; index < 9 && !used; ++index) {
            used = app.game.get(row, index) == digit || app.game.get(index, col) == digit;
        }
        const int boxRow = (row / 3) * 3;
        const int boxCol = (col / 3) * 3;
        for (int r = boxRow; r < boxRow + 3 && !used; ++r) {
            for (int c = boxCol; c < boxCol + 3 && !used; ++c) {
                used = app.game.get(r, c) == digit;
            }
        }
        if (used) {
            result.push_back(digit);
        }
    }
    return result;
}

bool hasNote(const ksp::App& app, int row, int col, int digit) {
    return (app.game.getNotes(row, col) & (1 << (digit - 1))) != 0;
}

// The first empty cell with at least `count` safe digits: the notes mode
// refuses the others.
std::pair<int, int> cellWithSafeDigits(const ksp::App& app, size_t count) {
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (app.game.get(row, col) != 0) {
                continue;
            }
            if (safeDigits(app, row, col).size() >= count) {
                return {row, col};
            }
        }
    }
    return {-1, -1};
}

void testArmAndWrite() {
    ksp::App app = makeApp();
    const auto cell = firstEmptyCell(app);
    KSP_CHECK(cell.first >= 0);

    armDigit(app, 5);
    KSP_CHECK_EQ(app.armedDigit, 5);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 5);
    // The selection follows the written cell.
    KSP_CHECK_EQ(app.selectedRow, cell.first);
    KSP_CHECK_EQ(app.selectedCol, cell.second);
}

void testEraseMode() {
    ksp::App app = makeApp();
    const auto cell = firstEmptyCell(app);
    KSP_CHECK(cell.first >= 0);
    armDigit(app, 5);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 5);

    // The erase mode clears the tapped cells and stays on until it is
    // toggled off; the armed digit is not needed.
    tapTool(app, "erase");
    KSP_CHECK(app.eraseMode);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 0);

    // Turning the erase mode off writes values again: a different digit
    // replaces the value of a filled cell as usual.
    tapTool(app, "erase");
    KSP_CHECK(!app.eraseMode);
    const auto other = firstEmptyCell(app);
    KSP_CHECK(other.first >= 0);
    armDigit(app, 7);
    tapCell(app, other.first, other.second);
    KSP_CHECK_EQ(app.game.get(other.first, other.second), 7);
    armDigit(app, 4);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 4);
}

void testEraseModeRefusesGiven() {
    ksp::App app = makeApp();
    const auto given = firstGivenCell(app);
    KSP_CHECK(given.first >= 0);
    const int value = app.game.get(given.first, given.second);

    tapTool(app, "erase");
    KSP_CHECK(app.eraseMode);
    tapCell(app, given.first, given.second);
    // The given cell keeps its value: the engine refuses the erase.
    KSP_CHECK_EQ(app.game.get(given.first, given.second), value);
}

void testNotesMode() {
    ksp::App app = makeApp();
    const auto cell = cellWithSafeDigits(app, 2);
    KSP_CHECK(cell.first >= 0);
    const std::vector<int> digits = safeDigits(app, cell.first, cell.second);
    KSP_CHECK(digits.size() >= 2);
    const int firstDigit = digits[0];
    const int secondDigit = digits[1];

    // The notes mode toggles marks instead of writing values, and a
    // repeated tap of the same digit removes its mark again.
    tapTool(app, "notes");
    KSP_CHECK(app.notesMode);
    armDigit(app, firstDigit);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 0);
    KSP_CHECK(hasNote(app, cell.first, cell.second, firstDigit));

    armDigit(app, secondDigit);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK(hasNote(app, cell.first, cell.second, secondDigit));

    armDigit(app, firstDigit);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK(!hasNote(app, cell.first, cell.second, firstDigit));
    KSP_CHECK(hasNote(app, cell.first, cell.second, secondDigit));

    // Leaving the notes mode writes values again.
    tapTool(app, "notes");
    KSP_CHECK(!app.notesMode);
    armDigit(app, firstDigit);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), firstDigit);
    // The marks of the cell are gone: a value replaces them.
    KSP_CHECK_EQ(app.game.getNotes(cell.first, cell.second), 0);
}

void testUndoRedoTools() {
    ksp::App app = makeApp();
    const auto cell = firstEmptyCell(app);
    KSP_CHECK(cell.first >= 0);

    armDigit(app, 4);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 4);

    tapTool(app, "undo");
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 0);
    tapTool(app, "redo");
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 4);
}

void testEraseModeUndo() {
    ksp::App app = makeApp();
    const auto cell = firstEmptyCell(app);
    KSP_CHECK(cell.first >= 0);
    armDigit(app, 5);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 5);

    tapTool(app, "erase");
    KSP_CHECK(app.eraseMode);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 0);

    // The undo brings the erased digit back, the redo removes it again.
    tapTool(app, "undo");
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 5);
    tapTool(app, "redo");
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 0);
}

void testNotesUndo() {
    ksp::App app = makeApp();
    const auto cell = firstEmptyCell(app);
    KSP_CHECK(cell.first >= 0);
    const std::vector<int> digits = safeDigits(app, cell.first, cell.second);
    KSP_CHECK(digits.size() >= 1);

    tapTool(app, "notes");
    armDigit(app, digits[0]);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK(hasNote(app, cell.first, cell.second, digits[0]));

    // The undo removes the mark, the redo brings it back.
    tapTool(app, "undo");
    KSP_CHECK(!hasNote(app, cell.first, cell.second, digits[0]));
    tapTool(app, "redo");
    KSP_CHECK(hasNote(app, cell.first, cell.second, digits[0]));
}

void testResumeThenUndo() {
    // The first app instance saves the game; a second one resumes it, plays
    // a move and undoes it.
    ksp::App first = makeApp();
    const auto cell = firstEmptyCell(first);
    KSP_CHECK(cell.first >= 0);
    armDigit(first, 6);
    tapCell(first, cell.first, cell.second);
    KSP_CHECK_EQ(first.game.get(cell.first, cell.second), 6);

    ksp::App second;
    ksp::appResize(&second, 1236, 1648);
    std::string error;
    KSP_CHECK(ksp::appLoadGame(&second, &error));
    KSP_CHECK_EQ(second.game.get(cell.first, cell.second), 6);

    armDigit(second, 8);
    tapCell(second, cell.first, cell.second);
    KSP_CHECK_EQ(second.game.get(cell.first, cell.second), 8);
    tapTool(second, "undo");
    KSP_CHECK_EQ(second.game.get(cell.first, cell.second), 6);
}

void testRepeatPlaceUndoCycles() {
    // The player fills three cells, undoes three times, fills them again and
    // undoes again: every undo of the cycle must revert one move.
    ksp::App app = makeApp();
    const auto first = firstEmptyCell(app);
    KSP_CHECK(first.first >= 0);
    // Three empty cells, scanning row by row.
    std::vector<std::pair<int, int>> cells;
    for (int row = 0; row < 9 && static_cast<int>(cells.size()) < 3; ++row) {
        for (int col = 0; col < 9 && static_cast<int>(cells.size()) < 3; ++col) {
            if (app.game.get(row, col) == 0) {
                cells.push_back({row, col});
            }
        }
    }
    KSP_CHECK_EQ(cells.size(), static_cast<size_t>(3));

    const int digits[3] = {4, 6, 8};
    for (int cycle = 0; cycle < 2; ++cycle) {
        for (int index = 0; index < 3; ++index) {
            armDigit(app, digits[index]);
            tapCell(app, cells[static_cast<size_t>(index)].first, cells[static_cast<size_t>(index)].second);
            KSP_CHECK_EQ(app.game.get(cells[static_cast<size_t>(index)].first,
                                      cells[static_cast<size_t>(index)].second),
                         digits[index]);
        }
        for (int index = 0; index < 3; ++index) {
            tapTool(app, "undo");
            const auto cell = cells[static_cast<size_t>(2 - index)];
            KSP_CHECK_EQ(app.game.get(cell.first, cell.second), 0);
        }
    }
}

void testConflictStatusMessage() {
    ksp::App app = makeApp();
    const auto cell = firstEmptyCell(app);
    KSP_CHECK(cell.first >= 0);
    const auto used = usedDigits(app, cell.first, cell.second);
    KSP_CHECK(!used.empty());
    const auto safe = safeDigits(app, cell.first, cell.second);
    KSP_CHECK(!safe.empty());

    // A conflicting write is allowed (the engine counts the mistake) but is
    // reported right away in the status line.
    armDigit(app, used[0]);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), used[0]);
    KSP_CHECK(!app.statusText.empty());

    // A safe write clears the status line again.
    armDigit(app, safe[0]);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), safe[0]);
    KSP_CHECK(app.statusText.empty());
}

void testUndoRedoBounce() {
    // place x3, undo x2, then redo/undo bounces through the tool row: the
    // board must follow the applied window exactly.
    ksp::App app = makeApp();
    std::vector<std::pair<int, int>> cells;
    for (int row = 0; row < 9 && static_cast<int>(cells.size()) < 3; ++row) {
        for (int col = 0; col < 9 && static_cast<int>(cells.size()) < 3; ++col) {
            if (app.game.get(row, col) == 0) {
                cells.push_back({row, col});
            }
        }
    }
    KSP_CHECK_EQ(cells.size(), static_cast<size_t>(3));
    const int digits[3] = {4, 6, 8};

    for (int index = 0; index < 3; ++index) {
        armDigit(app, digits[index]);
        tapCell(app, cells[static_cast<size_t>(index)].first, cells[static_cast<size_t>(index)].second);
    }
    tapTool(app, "undo");
    tapTool(app, "undo");
    KSP_CHECK_EQ(app.game.get(cells[2].first, cells[2].second), 0);
    KSP_CHECK_EQ(app.game.get(cells[1].first, cells[1].second), 0);
    KSP_CHECK_EQ(app.game.get(cells[0].first, cells[0].second), 4);

    tapTool(app, "redo");
    KSP_CHECK_EQ(app.game.get(cells[1].first, cells[1].second), 6);
    KSP_CHECK_EQ(app.game.get(cells[2].first, cells[2].second), 0);
    tapTool(app, "undo");
    KSP_CHECK_EQ(app.game.get(cells[1].first, cells[1].second), 0);
    tapTool(app, "redo");
    KSP_CHECK_EQ(app.game.get(cells[1].first, cells[1].second), 6);
    tapTool(app, "redo");
    KSP_CHECK_EQ(app.game.get(cells[2].first, cells[2].second), 8);
    KSP_CHECK_EQ(app.game.get(cells[1].first, cells[1].second), 6);
    KSP_CHECK_EQ(app.game.get(cells[0].first, cells[0].second), 4);
}

void testWinCompletionMessage() {
    // The player fills the board with the solution: the app must announce
    // the end of the game, and the message must survive the next taps (on
    // an e-ink screen the player taps twice because the answer is slow).
    ksp::App app = makeApp();
    const ksp::Board& solution = app.game.solution();
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (app.game.isGiven(row, col)) {
                continue;
            }
            armDigit(app, solution.get(row, col));
            tapCell(app, row, col);
        }
    }

    KSP_CHECK(app.game.isFinished());
    KSP_CHECK(app.completedText.find("Solved!") != std::string::npos);

    // A tap on a cell after the end of the game keeps the message.
    armDigit(app, 5);
    tapCell(app, 1, 1);
    KSP_CHECK(app.completedText.find("Solved!") != std::string::npos);
    KSP_CHECK(app.statusText.find("game is finished") == std::string::npos);

    // The check on a finished game repeats the message of the end of the
    // game instead of claiming that no cell is wrong.
    tapTool(app, "check");
    KSP_CHECK(app.statusText.find("Solved!") != std::string::npos);
}

void testCheckReportsWrongCells() {
    ksp::App app = makeApp();
    const auto cell = cellWithSafeDigits(app, 1);
    KSP_CHECK(cell.first >= 0);
    const auto digits = safeDigits(app, cell.first, cell.second);
    KSP_CHECK(!digits.empty());
    const int solutionDigit = app.game.solution().get(cell.first, cell.second);
    // The safe digit that is not the solution digit: wrong, but the place
    // still allows it (it is not in the row, the column or the box).
    int wrongDigit = -1;
    for (const int digit : digits) {
        if (digit != solutionDigit) {
            wrongDigit = digit;
            break;
        }
    }
    KSP_CHECK(wrongDigit > 0);

    // A fresh board: the check finds nothing and marks nothing.
    tapTool(app, "check");
    KSP_CHECK_EQ(app.revealedCells.size(), 0u);
    KSP_CHECK(app.statusText == ksp::tr("No mistakes"));

    // The wrong digit: the check marks its cell and reports the count.
    armDigit(app, wrongDigit);
    tapCell(app, cell.first, cell.second);
    KSP_CHECK_EQ(app.game.get(cell.first, cell.second), wrongDigit);
    tapTool(app, "check");
    KSP_CHECK_EQ(app.revealedCells.size(), 1u);
    KSP_CHECK(app.statusText.find(std::to_string(wrongDigit)) != std::string::npos);
    KSP_CHECK(app.statusText != ksp::tr("No mistakes"));
}

}  // namespace

int main() {
    testArmAndWrite();
    testEraseMode();
    testEraseModeRefusesGiven();
    testNotesMode();
    testUndoRedoTools();
    testEraseModeUndo();
    testNotesUndo();
    testResumeThenUndo();
    testConflictStatusMessage();
    testWinCompletionMessage();
    testCheckReportsWrongCells();
    testRepeatPlaceUndoCycles();
    testUndoRedoBounce();
    return ksp::test::summary("app");
}

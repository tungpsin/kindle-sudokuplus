// Unit tests for the save format, the statistics and the file storage.
//
// The save format is the JSON version 3 of the plugin: the parity oracle
// compares the serialised documents byte for byte.

#include <cstdio>
#include <string>

#include "game/game_serialize.h"
#include "game/game_state.h"
#include "game/stats.h"
#include "storage/storage.h"
#include "test_harness.h"

namespace {

const char* kPuzzle = "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
const char* kSolution = "534678912672195348198342567859761423426853791713924856961537284287419635345286179";

double nowSeconds = 1000.0;

ksp::Game makeGame(bool autofillNotes = true) {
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
    options.autofillNotes = autofillNotes;
    options.hasSeed = true;
    options.seed = 4242;
    options.hasId = true;
    options.id = 7;
    ksp::Game game;
    ksp::Game::create(options, &game, &error);
    return game;
}

void testSaveRoundTrip() {
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(game.place(0, 2, 1, &error));
    KSP_CHECK(game.toggleNote(1, 1, 4, &error));
    KSP_CHECK(game.undo(&error));

    const ksp::JsonValue save = ksp::serializeGame(game);
    const ksp::JsonValue* version = ksp::json::find(save, "version");
    KSP_CHECK(version != nullptr && version->integerValue == 3);

    // The save carries the state only: the move history lives in the undo
    // file.
    KSP_CHECK(ksp::json::find(save, "history") == nullptr);
    KSP_CHECK(ksp::json::find(save, "undo_ptr") == nullptr);

    ksp::Game restored;
    KSP_CHECK(ksp::restoreGame(save, []() { return 1000.0; }, &restored, &error));
    KSP_CHECK_EQ(restored.get(0, 2), 1);
    KSP_CHECK_EQ(restored.moveCount(), 0);
    KSP_CHECK_EQ(restored.revision(), game.revision());

    // The second save is identical to the first.
    std::string first;
    std::string second;
    KSP_CHECK(ksp::json::encode(save, &first));
    KSP_CHECK(ksp::json::encode(ksp::serializeGame(restored), &second));
    KSP_CHECK_EQ(first, second);
}

void testHistoryFileTail() {
    ksp::Game game = makeGame();
    std::string error;
    // 25 alternating placements on one cell: every move creates an entry.
    for (int i = 0; i < 25; ++i) {
        KSP_CHECK(game.place(0, 2, 1 + (i % 2), &error));
    }
    KSP_CHECK_EQ(game.moveCount(), 25);
    KSP_CHECK_EQ(game.get(0, 2), 1);

    const ksp::JsonValue history = ksp::serializeHistory(game);
    const ksp::JsonValue* version = ksp::json::find(history, "version");
    KSP_CHECK(version != nullptr && version->integerValue == ksp::kUndoVersion);
    const ksp::JsonValue* revision = ksp::json::find(history, "revision");
    KSP_CHECK(revision != nullptr && revision->integerValue == game.revision());
    const ksp::JsonValue* entries = ksp::json::find(history, "history");
    KSP_CHECK(entries != nullptr && entries->arrayValue.size() == ksp::kUndoTail);
    const ksp::JsonValue* undoPtr = ksp::json::find(history, "undo_ptr");
    KSP_CHECK(undoPtr != nullptr && undoPtr->integerValue == static_cast<long long>(ksp::kUndoTail));

    // A game restored from the state-only save takes the tail back: the
    // undone moves walk through the tail and then stop.
    ksp::Game restored;
    KSP_CHECK(ksp::restoreGame(ksp::serializeGame(game), []() { return 1000.0; }, &restored, &error));
    KSP_CHECK_EQ(restored.moveCount(), 0);
    KSP_CHECK(ksp::restoreHistory(history, &restored, &error));
    KSP_CHECK_EQ(restored.moveCount(), static_cast<int>(ksp::kUndoTail));
    KSP_CHECK_EQ(restored.undoPointer(), ksp::kUndoTail);
    for (size_t i = 0; i < ksp::kUndoTail; ++i) {
        KSP_CHECK(restored.undo(&error));
    }
    KSP_CHECK(!restored.canUndo());
    KSP_CHECK(!restored.undo(&error));
    // The cell holds the value of the move right before the tail.
    KSP_CHECK_EQ(restored.get(0, 2), 1);
}

void testHistoryFileRevisionMismatch() {
    std::string error;
    ksp::Game game = makeGame();
    KSP_CHECK(game.place(0, 2, 1, &error));
    const ksp::JsonValue history = ksp::serializeHistory(game);

    // A game with another revision refuses the history and stays untouched.
    ksp::Game other = makeGame();
    KSP_CHECK(!ksp::restoreHistory(history, &other, &error));
    KSP_CHECK_EQ(other.moveCount(), 0);

    // The same revision goes through.
    ksp::Game same = makeGame();
    KSP_CHECK(same.place(0, 2, 1, &error));
    KSP_CHECK(ksp::restoreHistory(history, &same, &error));
    KSP_CHECK_EQ(same.moveCount(), 1);
}

void testSaveSizeStaysConstant() {
    std::string error;
    ksp::Game game = makeGame();

    // Every pair of moves fills and clears one cell, so each move creates a
    // history entry.
    auto playMoves = [&game, &error](int pairs) {
        const int value = game.solution().get(0, 2);
        for (int i = 0; i < pairs; ++i) {
            KSP_CHECK(game.place(0, 2, value, &error));
            KSP_CHECK(game.erase(0, 2, &error));
        }
    };

    playMoves(10);
    std::string smallSave;
    std::string smallUndo;
    KSP_CHECK(ksp::json::encode(ksp::serializeGame(game), &smallSave));
    KSP_CHECK(ksp::json::encode(ksp::serializeHistory(game), &smallUndo));

    playMoves(200);
    std::string bigSave;
    std::string bigUndo;
    KSP_CHECK(ksp::json::encode(ksp::serializeGame(game), &bigSave));
    KSP_CHECK(ksp::json::encode(ksp::serializeHistory(game), &bigUndo));

    // Neither file grows with the moves: the save carries the state, the
    // history file carries the tail.
    KSP_CHECK(bigSave.size() < 8192);
    KSP_CHECK(bigUndo.size() < 32768);
    KSP_CHECK(bigSave.size() < smallSave.size() + 2048);
    KSP_CHECK(bigUndo.size() < smallUndo.size() + 2048);
}

void testRestoreAcceptsOldSaveWithHistory() {
    // A save written by an older build carries the move history in the save
    // itself; it still loads, including the undo stack.
    ksp::Game game = makeGame();
    std::string error;
    KSP_CHECK(game.place(0, 2, 1, &error));
    KSP_CHECK(game.erase(0, 2, &error));

    ksp::JsonValue save = ksp::serializeGame(game);
    const ksp::JsonValue history = ksp::serializeHistory(game);
    ksp::json::set(&save, "history", *ksp::json::find(history, "history"));
    ksp::json::set(&save, "undo_ptr", *ksp::json::find(history, "undo_ptr"));

    ksp::Game restored;
    KSP_CHECK(ksp::restoreGame(save, []() { return 1000.0; }, &restored, &error));
    KSP_CHECK_EQ(restored.moveCount(), 2);
    KSP_CHECK_EQ(restored.undoPointer(), 2u);
    // Undoing the erase brings the digit back, undoing the place clears it.
    KSP_CHECK(restored.undo(&error));
    KSP_CHECK_EQ(restored.get(0, 2), 1);
    KSP_CHECK(restored.undo(&error));
    KSP_CHECK_EQ(restored.get(0, 2), 0);
    KSP_CHECK(!restored.canUndo());
}

void testNotesSaveResume() {
    // The player writes several pencil marks into one cell, the game is
    // saved and resumed, and the marks are still there and writable.
    ksp::Game game = makeGame(false);
    std::string error;
    KSP_CHECK(game.toggleNote(1, 2, 2, &error));
    KSP_CHECK(game.toggleNote(1, 2, 4, &error));
    KSP_CHECK(game.toggleNote(1, 2, 7, &error));
    KSP_CHECK_EQ(game.getNotes(1, 2), 2 | 8 | 64);

    const ksp::JsonValue save = ksp::serializeGame(game);
    ksp::Game restored;
    KSP_CHECK(ksp::restoreGame(save, []() { return 1000.0; }, &restored, &error));
    KSP_CHECK_EQ(restored.getNotes(1, 2), 2 | 8 | 64);

    // The resumed game keeps taking marks in the same cell.
    KSP_CHECK(restored.toggleNote(1, 2, 2, &error));
    KSP_CHECK(restored.toggleNote(1, 2, 2, &error));
    KSP_CHECK_EQ(restored.getNotes(1, 2), 2 | 8 | 64);
}

void testSaveRejectsBrokenData() {
    ksp::Game restored;
    std::string error;
    ksp::JsonValue broken = ksp::json::makeObject();
    KSP_CHECK(!ksp::restoreGame(broken, []() { return 1000.0; }, &restored, &error));
    KSP_CHECK(!error.empty());
}

void testStats() {
    ksp::Stats stats;
    KSP_CHECK_EQ(stats.streak(), 0ll);

    ksp::Game game = makeGame();
    std::string error;
    game.place(0, 2, 1, &error);

    ksp::StatsEntry entry = ksp::Stats::entryFromRecord(game.startedRecord());
    entry.hasId = true;
    entry.id = stats.reserveId();
    KSP_CHECK(stats.track(entry, &error));
    KSP_CHECK_EQ(stats.list().size(), static_cast<size_t>(1));

    // A second live game is refused.
    ksp::StatsEntry second = entry;
    second.hasId = true;
    second.id = stats.reserveId();
    KSP_CHECK(!stats.track(second, &error));

    ksp::StatsEntry finished = ksp::Stats::entryFromRecord(game.startedRecord());
    finished.status = "finished";
    finished.hasId = true;
    finished.id = entry.id;
    KSP_CHECK(stats.add(finished, &error));
    KSP_CHECK_EQ(stats.streak(), 1ll);
    KSP_CHECK_EQ(stats.bestStreak(), 1ll);

    const ksp::StatsSummary summary = stats.summary();
    KSP_CHECK_EQ(summary.finishedCount, 1ll);
    KSP_CHECK_EQ(summary.gamesStarted, 1ll);

    // The statistics file survives a round trip.
    std::string encoded;
    KSP_CHECK(ksp::json::encode(stats.toJson(), &encoded));
    ksp::JsonValue decoded;
    KSP_CHECK(ksp::json::decode(encoded, &decoded, &error));
    ksp::Stats restored;
    KSP_CHECK(ksp::Stats::fromJson(decoded, &restored, &error));
    KSP_CHECK_EQ(restored.streak(), 1ll);
    KSP_CHECK_EQ(restored.list().size(), static_cast<size_t>(1));
}

void testStorage() {
    const std::string directory = "/tmp/kindlesudokuplus_test";
    const std::string path = directory + "/save.json";
    std::remove(path.c_str());

    ksp::JsonValue value = ksp::json::makeObject();
    ksp::json::set(&value, "hello", ksp::json::makeString("world"));
    std::string error;
    KSP_CHECK(ksp::storage::saveJson(path, value, &error));

    ksp::JsonValue loaded;
    bool backedUp = false;
    std::string backupPath;
    KSP_CHECK(ksp::storage::loadJson(path, &loaded, &backedUp, &backupPath, &error));
    KSP_CHECK(!backedUp);
    const ksp::JsonValue* hello = ksp::json::find(loaded, "hello");
    KSP_CHECK(hello != nullptr && hello->stringValue == "world");

    // A broken file is renamed to a backup.
    KSP_CHECK(ksp::storage::writeFile(path, "{not json", &error));
    KSP_CHECK(!ksp::storage::loadJson(path, &loaded, &backedUp, &backupPath, &error));
    KSP_CHECK(backedUp);
    KSP_CHECK(ksp::storage::fileExists(backupPath));
    KSP_CHECK(!ksp::storage::fileExists(path));

    std::remove(backupPath.c_str());
}

}  // namespace

int main() {
    testSaveRoundTrip();
    testNotesSaveResume();
    testHistoryFileTail();
    testHistoryFileRevisionMismatch();
    testSaveSizeStaysConstant();
    testRestoreAcceptsOldSaveWithHistory();
    testSaveRejectsBrokenData();
    testStats();
    testStorage();
    return ksp::test::summary("persistence");
}

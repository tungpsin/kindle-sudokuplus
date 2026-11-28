// The game: the board, the pencil marks and the move history of one puzzle.
//
// A port of sudokuplus.koplugin/sudokuplus/game.lua.
//
// The game owns the board the player works on, the pencil marks, the history
// of the moves, the timer and the hints that were asked for. The engine
// (solver, techniques, hints) stays outside: the game only calls into it.
//
// Every method that can fail returns false and fills the error message, like
// the Lua reference does.

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/hints.h"
#include "game/history.h"
#include "game/note_grid.h"

namespace ksp {

// A record of a game for the statistics.
struct GameRecord {
    std::string status;  // "in_progress", "finished" or "give_up"
    bool hasId = false;
    long long id = 0;
    bool hasSeed = false;
    uint64_t seed = 0;
    std::string difficulty;
    std::string customTier;
    std::vector<std::string> customTechniques;
    double duration = 0;
    std::vector<std::string> hints;
    int mistakes = 0;
    int checkErrors = 0;
    bool hasStartedAt = false;
    double startedAt = 0;
    bool hasEndedAt = false;
    double endedAt = 0;
    int moves = 0;
    int filled = 0;
    int correct = 0;
    std::string puzzle;
    std::string solution;
    std::string board;
    std::vector<std::string> techniques;
};

// A hint the player asked for.
struct HintRecord {
    std::string id;
    std::string technique;
    uint32_t flag = 0;
};

// An action of a hint the player can apply.
struct GameAction {
    enum class Type { Place, Elim };

    Type type = Type::Place;
    int row = 0;
    int col = 0;
    int value = 0;
    bool hasRevision = false;
    long long revision = 0;
};

class Game {
public:
    struct Options {
        Board puzzle;
        Board solution;
        std::string difficulty;
        // The clock: a function that returns the current time in seconds.
        std::function<double()> now;
        bool autofillNotes = false;
        bool hasSeed = false;
        uint64_t seed = 0;
        bool hasId = false;
        long long id = 0;
        std::string customTier;
        std::vector<std::string> customTechniques;
        bool hasAllowedTechniques = false;
        uint32_t allowedTechniques = 0;
        bool hasTechniques = false;
        std::vector<std::string> techniques;
    };

    static bool create(const Options& options, Game* out, std::string* error);

    // --- the board ---------------------------------------------------------
    uint8_t get(int row, int col) const { return board_.get(row, col); }
    bool isGiven(int row, int col) const { return puzzle_.get(row, col) != 0; }
    bool isEmpty(int row, int col) const { return board_.get(row, col) == 0; }
    uint16_t getNotes(int row, int col) const { return notes_.get(row, col); }
    const NoteGrid& notesGrid() const { return notes_; }
    const NoteGrid& manualRemovedGrid() const { return manualRemoved_; }
    const NoteGrid& autoRemovedGrid() const { return autoRemoved_; }
    const Board& board() const { return board_; }
    const Board& puzzle() const { return puzzle_; }
    const Board& solution() const { return solution_; }

    // The cells that show a digit, as a placed digit or as a candidate.
    std::vector<int> digitCells(int value) const;

    // The cells that hold a placed digit (the match highlight).
    std::vector<int> placedDigitCells(int value) const;
    // The digits whose nine placements are already on the board.
    std::vector<int> completedDigits() const;
    // The empty cells whose notes the player cleared.
    std::vector<std::pair<int, int>> notesNeeded() const;
    // The cells that hold a digit twice in a unit.
    std::vector<std::pair<int, int>> conflicts() const;

    // The cells whose paint can change when a digit is placed or erased.
    std::vector<int> affectedCells(int row, int col, int value) const;
    std::vector<int> undoAffectedCells() const;
    std::vector<int> redoAffectedCells() const;

    // --- the state ---------------------------------------------------------
    const std::string& difficulty() const { return difficulty_; }
    long long revision() const { return revision_; }
    int mistakes() const { return mistakes_; }
    int checkErrors() const { return checkErrors_; }
    bool isFinished() const { return finished_; }
    bool isStarted() const { return started_; }
    bool hasStartedAt() const { return hasStartedAt_; }
    double startedAt() const { return startedAt_; }
    int moveCount() const { return static_cast<int>(history_.size()); }

    struct Progress {
        int filled = 0;
        int correct = 0;
        int clues = 0;
        int total = 81;
    };
    Progress progress() const;

    std::vector<HintRecord> hints() const { return hints_; }

    // The state the save format needs.
    const std::vector<HistoryEntry>& history() const { return history_; }
    size_t undoPointer() const { return undoPtr_; }
    bool autofillNotes() const { return autofillNotes_; }
    bool timerRunning() const { return timer_.running; }
    double timerElapsed() const { return timer_.elapsed; }
    double timerStarted() const { return timer_.started; }
    bool hasSeed() const { return hasSeed_; }
    uint64_t seed() const { return seed_; }
    bool hasId() const { return hasId_; }
    long long id() const { return id_; }
    const std::string& customTier() const { return customTier_; }
    const std::vector<std::string>& customTechniques() const { return customTechniques_; }
    bool hasTechniques() const { return hasTechniques_; }

    // Puts a restored state into the game (the save format).
    void restoreState(const Board& board, const NoteGrid& notes, const NoteGrid& manualRemoved,
                      const NoteGrid& autoRemoved, const std::vector<HistoryEntry>& history, size_t undoPtr,
                      long long revision, int mistakes, int checkErrors, const std::vector<int>& revealed,
                      const std::vector<HintRecord>& hints, bool finished, double elapsed, bool timerRunning,
                      double timerStarted, bool hasStartedAt, double startedAt);

    // Replaces the move history of the game (the undo history file).
    void restoreHistoryEntries(const std::vector<HistoryEntry>& history, size_t undoPtr) {
        history_ = history;
        undoPtr_ = undoPtr <= history_.size() ? undoPtr : history_.size();
    }

    // Clears every pencil mark of the player. The migration of the saves of
    // the earlier builds: they carried the candidate numbers of every empty
    // cell (the old auto-fill), which the hint numbers replace.
    void clearPencilMarks() { notes_ = NoteGrid(); }
    const std::vector<std::string>& techniques() const { return techniques_; }
    bool hasAllowedTechniques() const { return hasAllowedTechniques_; }
    uint32_t allowedTechniques() const { return allowedTechniques_; }

    // --- the moves ---------------------------------------------------------
    bool place(int row, int col, int value, std::string* error);
    bool erase(int row, int col, std::string* error);
    bool toggleNote(int row, int col, int value, std::string* error);
    bool clearNotes(int row, int col, std::string* error);
    bool undo(std::string* error);
    bool redo(std::string* error);
    bool canUndo() const { return undoPtr_ > 0; }
    bool canRedo() const { return undoPtr_ < history_.size(); }
    bool reset(std::string* error);
    bool fillAllNotes(std::string* error);

    // --- the clock ---------------------------------------------------------
    double elapsed() const;
    bool pause(std::string* error);
    bool resume(std::string* error);

    // --- the checks --------------------------------------------------------
    std::vector<std::pair<int, int>> checkForErrors(std::string* error);
    std::vector<std::pair<int, int>> revealed() const;
    bool isWon() const;

    // --- the end of the game ----------------------------------------------
    GameRecord startedRecord() const;
    bool finish(GameRecord* out, std::string* error);
    bool giveUp(GameRecord* out, std::string* error);
    bool solve(GameRecord* out, std::string* error);

    // --- the hints ---------------------------------------------------------
    bool hint(HintResult* out, std::string* error);
    bool applyAction(const std::vector<GameAction>& actions, std::string* error);

private:
    NoteGrid buildNotesGrid(const Board& board, const Masks& masks, bool autofill) const;
    void commit(HistoryEntry entry);
    void clearFixedRevealed();
    bool isSafeBoard(int row, int col, int value) const;
    bool conflictsBoard(int row, int col) const;
    std::vector<NoteCell> autoClean(int row, int col, int value);
    void addNoteDigit(int row, int col, int value);
    void removeNoteDigit(int row, int col, int value);
    void toggleNoteDigit(int row, int col, int value, bool add);
    const HistoryEntry* lastPlaceEntry(int row, int col) const;
    uint16_t restoredCellNotes(int row, int col) const;
    std::vector<int> entryAffected(const HistoryEntry& entry) const;
    void undoEntry(HistoryEntry& entry);
    void redoEntry(HistoryEntry& entry);
    GameRecord makeRecord(const std::string& status, bool hasEndedAt, double endedAt) const;
    bool finalizeGame(const std::string& status, GameRecord* out, const Progress* progress, std::string* error);
    double finishTimer();

    Board puzzle_;
    Board solution_;
    Board board_;
    NoteGrid notes_;
    NoteGrid manualRemoved_;
    NoteGrid autoRemoved_;
    std::string difficulty_;
    std::string customTier_;
    std::vector<std::string> customTechniques_;
    bool hasAllowedTechniques_ = false;
    uint32_t allowedTechniques_ = 0;
    bool hasTechniques_ = false;
    std::vector<std::string> techniques_;
    std::function<double()> now_;
    bool autofillNotes_ = false;

    struct Timer {
        bool running = true;
        double started = 0;
        double elapsed = 0;
    } timer_;

    long long revision_ = 0;
    std::vector<HistoryEntry> history_;
    size_t undoPtr_ = 0;
    int mistakes_ = 0;
    int checkErrors_ = 0;
    std::vector<int> revealed_;
    std::vector<HintRecord> hints_;
    std::vector<std::string> hintIds_;
    bool started_ = false;
    bool hasStartedAt_ = false;
    double startedAt_ = 0;
    bool finished_ = false;
    bool hasSeed_ = false;
    uint64_t seed_ = 0;
    bool hasId_ = false;
    long long id_ = 0;
    bool hasRecord_ = false;
    GameRecord record_;
};

}  // namespace ksp

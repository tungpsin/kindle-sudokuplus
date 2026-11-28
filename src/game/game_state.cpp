#include "game/game_state.h"

#include <algorithm>

#include "engine/candidates.h"
#include "engine/hints.h"
#include "engine/masks.h"
#include "engine/solver.h"
#include "engine/techniques/units.h"
#include "engine/util.h"
#include "game/note_suppression.h"

namespace ksp {
namespace {

constexpr uint16_t kFullCandidateMask = 0x1FF;

uint16_t digitBit(int value) { return static_cast<uint16_t>(1u << (value - 1)); }

uint16_t legalMaskFor(const Board& board, int row, int col) {
    return constraintMasksFor(board).computeCandidates(row, col);
}

}  // namespace

bool Game::create(const Options& options, Game* out, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };

    Masks puzzleMasks;
    if (!Solver::validate(options.puzzle, &puzzleMasks, error)) {
        return fail("invalid puzzle: " + *error);
    }
    if (options.puzzle.countClues() == 0) {
        return fail("puzzle must contain at least one given");
    }

    Masks solutionMasks;
    if (!Solver::validate(options.solution, &solutionMasks, error)) {
        return fail("invalid solution: " + *error);
    }
    if (options.solution.countClues() != 81) {
        return fail("solution must contain 81 values");
    }
    if (!options.puzzle.preservesGivens(options.solution)) {
        return fail("solution does not preserve the puzzle givens");
    }

    if (!isDifficultyName(options.difficulty)) {
        return fail("difficulty must be one of beginner, easy, medium, hard, master, expert, custom");
    }
    if (!options.now) {
        return fail("now must be a function returning the current time in seconds");
    }

    Game game;
    game.puzzle_ = options.puzzle;
    game.solution_ = options.solution;
    game.board_ = options.puzzle;
    game.notes_ = game.buildNotesGrid(options.puzzle, puzzleMasks, options.autofillNotes);
    game.difficulty_ = options.difficulty;
    game.now_ = options.now;
    game.autofillNotes_ = options.autofillNotes;
    game.hasSeed_ = options.hasSeed;
    game.seed_ = options.seed;
    game.hasId_ = options.hasId;
    game.id_ = options.id;
    game.hasAllowedTechniques_ = options.hasAllowedTechniques;
    game.allowedTechniques_ = options.allowedTechniques;
    game.hasTechniques_ = options.hasTechniques;
    game.techniques_ = options.techniques;

    if (options.difficulty == "custom") {
        std::vector<std::string> validated;
        std::string validationError;
        if (!validateCustomTierAndTechniques(options.customTier, options.customTechniques, &validationError,
                                             &validated)) {
            return fail(validationError);
        }
        game.customTier_ = options.customTier;
        game.customTechniques_ = validated;
        if (!options.hasAllowedTechniques) {
            return fail("allowed_techniques must be an integer bitmask");
        }
    } else if (!options.customTier.empty() || !options.customTechniques.empty() || options.hasAllowedTechniques) {
        return fail(
            "non-custom difficulty must not specify custom_tier, custom_techniques, or allowed_techniques");
    }

    game.timer_.running = true;
    game.timer_.started = options.now();
    game.timer_.elapsed = 0;

    *out = game;
    return true;
}

NoteGrid Game::buildNotesGrid(const Board& board, const Masks& masks, bool autofill) const {
    NoteGrid grid;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            uint16_t mask = 0;
            if (autofill && board.isEmpty(row, col)) {
                mask = masks.computeCandidates(row, col);
            }
            grid.assign(row, col, mask);
        }
    }
    return grid;
}

bool Game::isSafeBoard(int row, int col, int value) const {
    bool safe = true;
    units::eachPeer(row, col, [&](int peerRow, int peerCol) {
        if (board_.get(peerRow, peerCol) == value) {
            safe = false;
        }
    });
    return safe;
}

bool Game::conflictsBoard(int row, int col) const {
    const uint8_t value = board_.get(row, col);
    if (value == 0) {
        return false;
    }
    bool conflict = false;
    units::eachPeer(row, col, [&](int peerRow, int peerCol) {
        if (board_.get(peerRow, peerCol) == value) {
            conflict = true;
        }
    });
    return conflict;
}

std::vector<NoteCell> Game::autoClean(int row, int col, int value) {
    std::vector<NoteCell> cleaned;
    const uint16_t bit = digitBit(value);
    units::eachPeer(row, col, [&](int peerRow, int peerCol) {
        if (!board_.isEmpty(peerRow, peerCol)) {
            return;
        }
        const uint16_t cellNotes = notes_.get(peerRow, peerCol);
        if ((cellNotes & bit) != 0) {
            notes_.assign(peerRow, peerCol, static_cast<uint16_t>(cellNotes & static_cast<uint16_t>(~bit)));
            autoRemoved_.assign(peerRow, peerCol, static_cast<uint16_t>(autoRemoved_.get(peerRow, peerCol) | bit));
            cleaned.push_back(NoteCell{peerRow, peerCol, value});
        }
    });
    return cleaned;
}

void Game::addNoteDigit(int row, int col, int value) {
    if (board_.isEmpty(row, col) && (manualRemoved_.get(row, col) & digitBit(value)) == 0) {
        notes_.assign(row, col, static_cast<uint16_t>(notes_.get(row, col) | digitBit(value)));
    }
}

void Game::removeNoteDigit(int row, int col, int value) {
    if (board_.isEmpty(row, col)) {
        notes_.assign(row, col, static_cast<uint16_t>(notes_.get(row, col) & static_cast<uint16_t>(~digitBit(value))));
    }
}

void Game::toggleNoteDigit(int row, int col, int value, bool add) {
    const uint16_t mask = notes_.get(row, col);
    if (add) {
        notes_.assign(row, col, static_cast<uint16_t>(mask | digitBit(value)));
    } else {
        notes_.assign(row, col, static_cast<uint16_t>(mask & static_cast<uint16_t>(~digitBit(value))));
    }
}

const HistoryEntry* Game::lastPlaceEntry(int row, int col) const {
    for (size_t index = undoPtr_; index > 0; --index) {
        const HistoryEntry& entry = history_[index - 1];
        if (entry.kind == HistoryEntry::Kind::Place && entry.row == row && entry.col == col) {
            return &entry;
        }
    }
    return nullptr;
}

void Game::clearFixedRevealed() {
    std::vector<int> kept;
    for (const int key : revealed_) {
        const int index = key + 1;
        if (board_.cells()[static_cast<size_t>(index)] == 0 ||
            board_.cells()[static_cast<size_t>(index)] == solution_.cells()[static_cast<size_t>(index)]) {
            continue;
        }
        kept.push_back(key);
    }
    revealed_ = kept;
}

void Game::commit(HistoryEntry entry) {
    // The overwrite semantics of the Lua reference: the new entry replaces
    // the redo tail at the undo position, and everything after it is
    // dropped. The applied prefix keeps its entries untouched.
    undoPtr_ += 1;
    if (history_.size() < undoPtr_) {
        history_.resize(undoPtr_);
    }
    history_[undoPtr_ - 1] = entry;
    history_.resize(undoPtr_);
    ++revision_;
    // A game is "started" once the player places a digit, adds a note, fills
    // all notes or applies a hint elimination.
    if (!started_ && (entry.kind == HistoryEntry::Kind::Place ||
                      (entry.kind == HistoryEntry::Kind::Note && entry.added) ||
                      entry.kind == HistoryEntry::Kind::FillAllNotes ||
                      entry.kind == HistoryEntry::Kind::NotesElim)) {
        started_ = true;
        hasStartedAt_ = true;
        startedAt_ = now_();
    }
    clearFixedRevealed();
}

std::vector<int> Game::digitCells(int value) const {
    std::vector<int> cells;
    const uint16_t bit = digitBit(value);
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board_.get(row, col) == value || (notes_.get(row, col) & bit) != 0) {
                cells.push_back(row * 9 + col);
            }
        }
    }
    return cells;
}

std::vector<int> Game::placedDigitCells(int value) const {
    std::vector<int> cells;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board_.get(row, col) == value) {
                cells.push_back(row * 9 + col);
            }
        }
    }
    return cells;
}

std::vector<int> Game::completedDigits() const {
    int counts[10] = {};
    for (int index = 0; index < 81; ++index) {
        const uint8_t value = board_.cells()[static_cast<size_t>(index)];
        if (value != 0) {
            ++counts[value];
        }
    }
    std::vector<int> result;
    for (int value = 1; value <= 9; ++value) {
        if (counts[value] == 9) {
            result.push_back(value);
        }
    }
    return result;
}

std::vector<std::pair<int, int>> Game::notesNeeded() const {
    std::vector<std::pair<int, int>> result;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board_.get(row, col) == 0 && notes_.get(row, col) == 0 && manualRemoved_.get(row, col) != 0) {
                result.emplace_back(row, col);
            }
        }
    }
    return result;
}

std::vector<std::pair<int, int>> Game::conflicts() const {
    std::vector<std::pair<int, int>> result;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (conflictsBoard(row, col)) {
                result.emplace_back(row, col);
            }
        }
    }
    return result;
}

std::vector<int> Game::entryAffected(const HistoryEntry& entry) const {
    std::vector<int> affected;
    auto add = [&affected](int key) {
        if (std::find(affected.begin(), affected.end(), key) == affected.end()) {
            affected.push_back(key);
        }
    };

    if (entry.kind == HistoryEntry::Kind::FillAllNotes) {
        for (int row = 0; row < 9; ++row) {
            for (int col = 0; col < 9; ++col) {
                if (board_.get(row, col) == 0) {
                    add(row * 9 + col);
                }
            }
        }
        return affected;
    }
    if (entry.kind == HistoryEntry::Kind::NotesElim) {
        for (const Elimination& elimination : entry.eliminations) {
            add(elimination.row * 9 + elimination.col);
        }
        return affected;
    }

    add(entry.row * 9 + entry.col);
    auto peersWith = [&](int value) {
        if (value == 0) {
            return;
        }
        units::eachPeer(entry.row, entry.col, [&](int peerRow, int peerCol) {
            if (board_.get(peerRow, peerCol) == value) {
                add(peerRow * 9 + peerCol);
            }
        });
    };
    if (entry.kind == HistoryEntry::Kind::Place) {
        peersWith(entry.value);
        peersWith(entry.old);
    } else if (entry.kind == HistoryEntry::Kind::Erase) {
        peersWith(entry.old);
    }
    for (const NoteCell& cell : entry.cleaned) {
        add(cell.row * 9 + cell.col);
    }
    for (const NoteCell& cell : entry.restored) {
        add(cell.row * 9 + cell.col);
    }
    return affected;
}

std::vector<int> Game::affectedCells(int row, int col, int value) const {
    std::vector<NoteCell> cleaned;
    const uint16_t bit = digitBit(value);
    units::eachPeer(row, col, [&](int peerRow, int peerCol) {
        if ((notes_.get(peerRow, peerCol) & bit) != 0) {
            cleaned.push_back(NoteCell{peerRow, peerCol, value});
        }
    });
    std::vector<NoteCell> restored;
    const HistoryEntry* entry = lastPlaceEntry(row, col);
    if (entry != nullptr) {
        restored = entry->cleaned;
    }

    HistoryEntry probe;
    probe.kind = HistoryEntry::Kind::Place;
    probe.row = row;
    probe.col = col;
    probe.value = value;
    probe.old = board_.get(row, col);
    probe.cleaned = cleaned;
    probe.restored = restored;
    return entryAffected(probe);
}

std::vector<int> Game::undoAffectedCells() const {
    if (undoPtr_ >= history_.size()) {
        return {};
    }
    return entryAffected(history_[undoPtr_]);
}

std::vector<int> Game::redoAffectedCells() const {
    if (undoPtr_ == 0) {
        return {};
    }
    return entryAffected(history_[undoPtr_ - 1]);
}

Game::Progress Game::progress() const {
    Progress progress;
    for (int index = 0; index < 81; ++index) {
        const uint8_t clue = puzzle_.cells()[static_cast<size_t>(index)];
        const uint8_t value = board_.cells()[static_cast<size_t>(index)];
        if (clue != 0) {
            ++progress.clues;
        } else if (value != 0) {
            ++progress.filled;
            if (value == solution_.cells()[static_cast<size_t>(index)]) {
                ++progress.correct;
            }
        }
    }
    return progress;
}

void Game::restoreState(const Board& board, const NoteGrid& notes, const NoteGrid& manualRemoved,
                         const NoteGrid& autoRemoved, const std::vector<HistoryEntry>& history, size_t undoPtr,
                         long long revision, int mistakes, int checkErrors, const std::vector<int>& revealed,
                         const std::vector<HintRecord>& hints, bool finished, double elapsed, bool timerRunning,
                         double timerStarted, bool hasStartedAt, double startedAt) {
    board_ = board;
    notes_ = notes;
    manualRemoved_ = manualRemoved;
    autoRemoved_ = autoRemoved;
    history_ = history;
    undoPtr_ = undoPtr;
    revision_ = revision;
    mistakes_ = mistakes;
    checkErrors_ = checkErrors;
    revealed_ = revealed;
    hints_ = hints;
    hintIds_.clear();
    for (const HintRecord& hint : hints) {
        hintIds_.push_back(hint.id);
    }
    finished_ = finished;
    timer_.elapsed = elapsed;
    timer_.running = timerRunning;
    timer_.started = timerRunning ? timerStarted : now_();
    started_ = hasStartedAt;
    hasStartedAt_ = hasStartedAt;
    startedAt_ = startedAt;
    hasRecord_ = false;
}

bool Game::place(int row, int col, int value, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        return fail("row must be an integer in the range 0..8");
    }
    if (value < 1 || value > 9) {
        return fail("value must be an integer in the range 1..9");
    }
    if (finished_) {
        return fail("game is finished");
    }
    if (puzzle_.get(row, col) != 0) {
        return fail("cannot modify a given cell");
    }
    if (board_.get(row, col) == value) {
        return true;
    }

    const NoteGrid oldSuppression = autoRemoved_;
    const int old = board_.get(row, col);
    const uint16_t oldNotes = notes_.get(row, col);
    // Restore against the final board: a replacement leaves this cell filled,
    // so its own pending notes must wait for an actual erase.
    board_.set(row, col, static_cast<uint8_t>(value));
    std::vector<NoteCell> restored;
    if (old != 0) {
        suppression::Grids grids{&board_, &notes_, &manualRemoved_, &autoRemoved_};
        restored = suppression::restoreAvailable(&grids);
    }
    std::vector<NoteCell> cleaned = autoClean(row, col, value);
    notes_.assign(row, col, 0);
    if (conflictsBoard(row, col)) {
        ++mistakes_;
    }

    HistoryEntry entry;
    entry.kind = HistoryEntry::Kind::Place;
    entry.row = row;
    entry.col = col;
    entry.value = value;
    entry.old = old;
    entry.oldNotes = oldNotes;
    entry.restored = restored;
    entry.cleaned = cleaned;
    entry.suppression = suppression::diff(oldSuppression, autoRemoved_);
    entry.hasSuppression = true;
    commit(entry);
    return true;
}

uint16_t Game::restoredCellNotes(int row, int col) const {
    const HistoryEntry* entry = lastPlaceEntry(row, col);
    const uint16_t previous = entry != nullptr ? entry->oldNotes : 0;
    return static_cast<uint16_t>(previous & legalMaskFor(board_, row, col));
}

bool Game::erase(int row, int col, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        return fail("row must be an integer in the range 0..8");
    }
    if (finished_) {
        return fail("game is finished");
    }
    if (puzzle_.get(row, col) != 0) {
        return fail("cannot modify a given cell");
    }
    if (board_.get(row, col) == 0) {
        return true;
    }

    const NoteGrid oldSuppression = autoRemoved_;
    const int old = board_.get(row, col);
    board_.set(row, col, 0);
    suppression::Grids grids{&board_, &notes_, &manualRemoved_, &autoRemoved_};
    std::vector<NoteCell> restored = suppression::restoreAvailable(&grids);
    notes_.assign(row, col, static_cast<uint16_t>(notes_.get(row, col) | restoredCellNotes(row, col)));

    HistoryEntry entry;
    entry.kind = HistoryEntry::Kind::Erase;
    entry.row = row;
    entry.col = col;
    entry.old = old;
    entry.restored = restored;
    entry.suppression = suppression::diff(oldSuppression, autoRemoved_);
    entry.hasSuppression = true;
    commit(entry);
    return true;
}

bool Game::toggleNote(int row, int col, int value, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        return fail("row must be an integer in the range 0..8");
    }
    if (value < 1 || value > 9) {
        return fail("value must be an integer in the range 1..9");
    }
    if (finished_) {
        return fail("game is finished");
    }
    if (board_.get(row, col) != 0) {
        return fail("cannot edit notes on a filled cell");
    }

    const uint16_t bit = digitBit(value);
    const bool has = (notes_.get(row, col) & bit) != 0;
    if (!has && !isSafeBoard(row, col, value)) {
        return fail("digit already present in the same row, column or box");
    }

    toggleNoteDigit(row, col, value, !has);
    const uint16_t oldManualRemoved = manualRemoved_.get(row, col);
    if (has) {
        manualRemoved_.assign(row, col, static_cast<uint16_t>(oldManualRemoved | bit));
    } else {
        manualRemoved_.assign(row, col, static_cast<uint16_t>(oldManualRemoved & static_cast<uint16_t>(~bit)));
    }

    HistoryEntry entry;
    entry.kind = HistoryEntry::Kind::Note;
    entry.row = row;
    entry.col = col;
    entry.value = value;
    entry.added = !has;
    entry.oldManualRemoved = oldManualRemoved;
    commit(entry);
    return true;
}

bool Game::clearNotes(int row, int col, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (row < 0 || row > 8 || col < 0 || col > 8) {
        return fail("row must be an integer in the range 0..8");
    }
    if (finished_) {
        return fail("game is finished");
    }
    if (board_.get(row, col) != 0) {
        return fail("cannot edit notes on a filled cell");
    }

    const uint16_t old = notes_.get(row, col);
    if (old == 0 && autoRemoved_.get(row, col) == 0) {
        return true;
    }
    notes_.assign(row, col, 0);
    const uint16_t oldManualRemoved = manualRemoved_.get(row, col);
    manualRemoved_.assign(row, col, kFullCandidateMask);

    HistoryEntry entry;
    entry.kind = HistoryEntry::Kind::NotesClear;
    entry.row = row;
    entry.col = col;
    entry.oldMask = old;
    entry.oldManualRemoved = oldManualRemoved;
    commit(entry);
    return true;
}

void Game::undoEntry(HistoryEntry& entry) {
    switch (entry.kind) {
        case HistoryEntry::Kind::Place: {
            board_.set(entry.row, entry.col, static_cast<uint8_t>(entry.old));
            notes_.assign(entry.row, entry.col, entry.oldNotes);
            for (const NoteCell& restored : entry.restored) {
                removeNoteDigit(restored.row, restored.col, restored.value);
            }
            for (const NoteCell& cleaned : entry.cleaned) {
                addNoteDigit(cleaned.row, cleaned.col, cleaned.value);
            }
            break;
        }
        case HistoryEntry::Kind::Erase: {
            board_.set(entry.row, entry.col, static_cast<uint8_t>(entry.old));
            notes_.assign(entry.row, entry.col, 0);
            for (const NoteCell& restored : entry.restored) {
                removeNoteDigit(restored.row, restored.col, restored.value);
            }
            break;
        }
        case HistoryEntry::Kind::Note: {
            manualRemoved_.assign(entry.row, entry.col, entry.oldManualRemoved);
            toggleNoteDigit(entry.row, entry.col, entry.value, !entry.added);
            break;
        }
        case HistoryEntry::Kind::NotesClear: {
            notes_.assign(entry.row, entry.col, entry.oldMask);
            manualRemoved_.assign(entry.row, entry.col, entry.oldManualRemoved);
            break;
        }
        case HistoryEntry::Kind::NotesElim: {
            for (size_t index = entry.eliminations.size(); index > 0; --index) {
                const Elimination& elimination = entry.eliminations[index - 1];
                if (elimination.hasOldManualRemoved) {
                    manualRemoved_.assign(elimination.row, elimination.col, elimination.oldManualRemoved);
                }
                if (elimination.hasOldNotes) {
                    notes_.assign(elimination.row, elimination.col, elimination.oldNotes);
                } else {
                    toggleNoteDigit(elimination.row, elimination.col, elimination.value, true);
                }
            }
            break;
        }
        case HistoryEntry::Kind::FillAllNotes: {
            notes_ = entry.oldNotesGrid;
            manualRemoved_ = entry.oldManualRemovedGrid;
            break;
        }
    }
    suppression::Grids grids{&board_, &notes_, &manualRemoved_, &autoRemoved_};
    suppression::applyHistory(&grids, history_, entry, false, undoPtr_);
}

void Game::redoEntry(HistoryEntry& entry) {
    switch (entry.kind) {
        case HistoryEntry::Kind::Place: {
            const NoteGrid before = autoRemoved_;
            board_.set(entry.row, entry.col, static_cast<uint8_t>(entry.value));
            if (entry.old != 0) {
                suppression::Grids grids{&board_, &notes_, &manualRemoved_, &autoRemoved_};
                entry.restored = suppression::restoreAvailable(&grids);
            } else {
                entry.restored.clear();
            }
            notes_.assign(entry.row, entry.col, 0);
            entry.cleaned = autoClean(entry.row, entry.col, entry.value);
            entry.suppression = suppression::diff(before, autoRemoved_);
            entry.hasSuppression = true;
            break;
        }
        case HistoryEntry::Kind::Erase: {
            const NoteGrid before = autoRemoved_;
            board_.set(entry.row, entry.col, 0);
            suppression::Grids grids{&board_, &notes_, &manualRemoved_, &autoRemoved_};
            entry.restored = suppression::restoreAvailable(&grids);
            notes_.assign(entry.row, entry.col,
                          static_cast<uint16_t>(notes_.get(entry.row, entry.col) |
                                                restoredCellNotes(entry.row, entry.col)));
            entry.suppression = suppression::diff(before, autoRemoved_);
            entry.hasSuppression = true;
            break;
        }
        case HistoryEntry::Kind::Note: {
            const uint16_t bit = digitBit(entry.value);
            const uint16_t oldManualRemoved = entry.oldManualRemoved;
            if (entry.added) {
                manualRemoved_.assign(entry.row, entry.col,
                                     static_cast<uint16_t>(oldManualRemoved & static_cast<uint16_t>(~bit)));
            } else {
                manualRemoved_.assign(entry.row, entry.col, static_cast<uint16_t>(oldManualRemoved | bit));
            }
            toggleNoteDigit(entry.row, entry.col, entry.value, entry.added);
            break;
        }
        case HistoryEntry::Kind::NotesClear: {
            notes_.assign(entry.row, entry.col, 0);
            manualRemoved_.assign(entry.row, entry.col, kFullCandidateMask);
            break;
        }
        case HistoryEntry::Kind::NotesElim: {
            for (const Elimination& elimination : entry.eliminations) {
                const uint16_t bit = digitBit(elimination.value);
                const uint16_t oldManualRemoved = elimination.oldManualRemoved;
                manualRemoved_.assign(elimination.row, elimination.col,
                                     static_cast<uint16_t>(oldManualRemoved | bit));
                if (elimination.hasNewNotes) {
                    notes_.assign(elimination.row, elimination.col, elimination.newNotes);
                } else {
                    toggleNoteDigit(elimination.row, elimination.col, elimination.value, false);
                }
            }
            break;
        }
        case HistoryEntry::Kind::FillAllNotes: {
            notes_ = entry.newNotesGrid;
            manualRemoved_ = NoteGrid();
            break;
        }
    }
    suppression::Grids grids{&board_, &notes_, &manualRemoved_, &autoRemoved_};
    suppression::applyHistory(&grids, history_, entry, true, undoPtr_);
}

bool Game::undo(std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is finished";
        }
        return false;
    }
    if (undoPtr_ == 0) {
        if (error) {
            *error = "nothing to undo";
        }
        return false;
    }
    undoEntry(history_[undoPtr_ - 1]);
    undoPtr_ -= 1;
    ++revision_;
    clearFixedRevealed();
    return true;
}

bool Game::redo(std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is finished";
        }
        return false;
    }
    if (undoPtr_ >= history_.size()) {
        if (error) {
            *error = "nothing to redo";
        }
        return false;
    }
    redoEntry(history_[undoPtr_]);
    undoPtr_ += 1;
    ++revision_;
    clearFixedRevealed();
    return true;
}

double Game::elapsed() const {
    double elapsed = timer_.elapsed;
    if (timer_.running) {
        elapsed += std::max(0.0, now_() - timer_.started);
    }
    return elapsed;
}

bool Game::pause(std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is finished";
        }
        return false;
    }
    if (!timer_.running) {
        return true;
    }
    timer_.elapsed += std::max(0.0, now_() - timer_.started);
    timer_.running = false;
    return true;
}

bool Game::resume(std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is finished";
        }
        return false;
    }
    if (timer_.running) {
        return true;
    }
    timer_.started = now_();
    timer_.running = true;
    return true;
}

std::vector<std::pair<int, int>> Game::checkForErrors(std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is finished";
        }
        return {};
    }
    std::vector<int> wrong;
    for (int index = 0; index < 81; ++index) {
        const uint8_t value = board_.cells()[static_cast<size_t>(index)];
        if (value != 0 && value != solution_.cells()[static_cast<size_t>(index)]) {
            wrong.push_back(index);
        }
    }

    std::vector<int> kept;
    for (const int key : revealed_) {
        if (std::find(wrong.begin(), wrong.end(), key) == wrong.end()) {
            kept.push_back(key);
        }
    }
    revealed_ = kept;
    for (const int key : wrong) {
        if (std::find(revealed_.begin(), revealed_.end(), key) == revealed_.end()) {
            revealed_.push_back(key);
            ++checkErrors_;
        }
    }

    std::vector<std::pair<int, int>> result;
    for (const int key : wrong) {
        result.emplace_back(key / 9, key % 9);
    }
    return result;
}

std::vector<std::pair<int, int>> Game::revealed() const {
    std::vector<std::pair<int, int>> result;
    for (const int key : revealed_) {
        result.emplace_back(key / 9, key % 9);
    }
    return result;
}

bool Game::isWon() const {
    for (int index = 0; index < 81; ++index) {
        if (board_.cells()[static_cast<size_t>(index)] != solution_.cells()[static_cast<size_t>(index)]) {
            return false;
        }
    }
    return true;
}

GameRecord Game::makeRecord(const std::string& status, bool hasEndedAt, double endedAt) const {
    GameRecord record;
    record.status = status;
    record.hasId = hasId_;
    record.id = id_;
    record.hasSeed = hasSeed_;
    record.seed = seed_;
    record.difficulty = difficulty_;
    record.customTier = customTier_;
    record.customTechniques = customTechniques_;
    record.duration = elapsed();
    for (const HintRecord& hint : hints_) {
        record.hints.push_back(hint.technique);
    }
    record.mistakes = mistakes_;
    record.checkErrors = checkErrors_;
    record.hasStartedAt = hasStartedAt_;
    record.startedAt = startedAt_;
    record.hasEndedAt = hasEndedAt;
    record.endedAt = endedAt;
    record.moves = moveCount();
    const Progress progress = this->progress();
    record.filled = progress.filled;
    record.correct = progress.correct;
    record.puzzle = puzzle_.toString();
    record.solution = solution_.toString();
    record.board = board_.toString();
    if (hasTechniques_) {
        record.techniques = techniques_;
    }
    return record;
}

GameRecord Game::startedRecord() const { return makeRecord("in_progress", false, 0); }

double Game::finishTimer() {
    const double timestamp = now_();
    if (timer_.running) {
        timer_.elapsed += std::max(0.0, timestamp - timer_.started);
        timer_.running = false;
    }
    return timestamp;
}

bool Game::finalizeGame(const std::string& status, GameRecord* out, const Progress* progress, std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is already finished";
        }
        return false;
    }
    const double timestamp = finishTimer();
    GameRecord record = makeRecord(status, true, timestamp);
    if (progress != nullptr) {
        record.filled = progress->filled;
        record.correct = progress->correct;
    }
    finished_ = true;
    record_ = record;
    hasRecord_ = true;
    if (out != nullptr) {
        *out = record;
    }
    return true;
}

bool Game::finish(GameRecord* out, std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is already finished";
        }
        return false;
    }
    if (!isWon()) {
        if (error) {
            *error = "board is not solved";
        }
        return false;
    }
    return finalizeGame("finished", out, nullptr, error);
}

bool Game::giveUp(GameRecord* out, std::string* error) {
    return finalizeGame("give_up", out, nullptr, error);
}

bool Game::solve(GameRecord* out, std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is already finished";
        }
        return false;
    }
    const Progress progress = this->progress();
    if (!started_) {
        started_ = true;
        hasStartedAt_ = true;
        startedAt_ = now_();
    }
    board_ = solution_;
    notes_ = NoteGrid();
    manualRemoved_ = NoteGrid();
    autoRemoved_ = NoteGrid();
    revealed_.clear();
    ++revision_;
    return finalizeGame("give_up", out, &progress, error);
}

bool Game::hint(HintResult* out, std::string* error) {
    if (finished_) {
        if (error) {
            *error = "game is finished";
        }
        return false;
    }
    if (!conflicts().empty()) {
        if (error) {
            *error = "board has conflicts";
        }
        return false;
    }
    for (int index = 0; index < 81; ++index) {
        const uint8_t value = board_.cells()[static_cast<size_t>(index)];
        if (value != 0 && value != solution_.cells()[static_cast<size_t>(index)]) {
            if (error) {
                *error = "board does not match the solution";
            }
            return false;
        }
    }

    // The game layer permits sparse notes: completely unannotated empty cells
    // are substituted with their board legal candidates.
    const Masks constraintMasks = constraintMasksFor(board_);
    HintState state;
    state.board = board_;
    state.hasSolution = true;
    state.solution = solution_;
    state.revision = revision_;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            uint16_t mask = notes_.get(row, col);
            if (board_.get(row, col) == 0 && mask == 0 && manualRemoved_.get(row, col) == 0) {
                mask = constraintMasks.computeCandidates(row, col);
            }
            state.notes.assign(row, col, mask);
        }
    }

    HintOptions options;
    options.techniques = hasAllowedTechniques_ ? allowedTechniques_ : 0xFFFFFFFFu;
    HintResult result;
    if (!hints::next(state, options, &result, error)) {
        return false;
    }
    if (result.status == HintResult::Status::Available) {
        // Deduplicate the hints of the session: a repeated request counts as a
        // single missed strategy in the statistics.
        if (std::find(hintIds_.begin(), hintIds_.end(), result.hintId) == hintIds_.end()) {
            hintIds_.push_back(result.hintId);
            HintRecord record;
            record.id = result.hintId;
            record.technique = result.technique.id;
            record.flag = result.technique.flag;
            hints_.push_back(record);
        }
    }
    *out = result;
    return true;
}

bool Game::applyAction(const std::vector<GameAction>& actions, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (finished_) {
        return fail("game is finished");
    }
    if (actions.empty()) {
        return fail("action list must not be empty");
    }

    for (const GameAction& action : actions) {
        if (action.hasRevision && action.revision != revision_) {
            return fail("action is stale");
        }
        if (action.type == GameAction::Type::Place) {
            if (action.row < 0 || action.row > 8 || action.col < 0 || action.col > 8) {
                return fail("row must be an integer in the range 0..8");
            }
            if (action.value < 1 || action.value > 9) {
                return fail("value must be an integer in the range 1..9");
            }
            return place(action.row, action.col, action.value, error);
        }
    }

    Masks constraintMasks;
    bool hasConstraintMasks = false;
    std::vector<Elimination> appliedElims;
    for (const GameAction& action : actions) {
        if (action.type != GameAction::Type::Elim) {
            return fail("batch actions only support elimination type");
        }
        if (action.hasRevision && action.revision != revision_) {
            return fail("action is stale");
        }
        if (action.row < 0 || action.row > 8 || action.col < 0 || action.col > 8) {
            return fail("row must be an integer in the range 0..8");
        }
        if (action.value < 1 || action.value > 9) {
            return fail("value must be an integer in the range 1..9");
        }
        if (board_.get(action.row, action.col) != 0) {
            return fail("cannot edit notes on a filled cell");
        }
    }

    for (const GameAction& action : actions) {
        const uint16_t bit = digitBit(action.value);
        const uint16_t oldManualRemoved = manualRemoved_.get(action.row, action.col);
        const uint16_t currentNotes = notes_.get(action.row, action.col);

        Elimination elimination;
        elimination.row = action.row;
        elimination.col = action.col;
        elimination.value = action.value;
        elimination.oldManualRemoved = oldManualRemoved;
        elimination.hasOldManualRemoved = true;

        if (currentNotes == 0) {
            if (!hasConstraintMasks) {
                constraintMasks = constraintMasksFor(board_);
                hasConstraintMasks = true;
            }
            const uint16_t legal = constraintMasks.computeCandidates(action.row, action.col);
            const bool alreadyAbsent = (legal & bit) == 0 || (oldManualRemoved & bit) != 0;
            if (!alreadyAbsent) {
                const uint16_t newNotes =
                    static_cast<uint16_t>(legal & static_cast<uint16_t>(~(bit | oldManualRemoved)));
                elimination.hasOldNotes = true;
                elimination.oldNotes = 0;
                elimination.hasNewNotes = true;
                elimination.newNotes = newNotes;
                appliedElims.push_back(elimination);
                notes_.assign(action.row, action.col, newNotes);
                manualRemoved_.assign(action.row, action.col, static_cast<uint16_t>(oldManualRemoved | bit));
            }
        } else {
            const bool alreadyAbsent = (currentNotes & bit) == 0;
            if (!alreadyAbsent) {
                const uint16_t newNotes = static_cast<uint16_t>(currentNotes & static_cast<uint16_t>(~bit));
                elimination.hasOldNotes = true;
                elimination.oldNotes = currentNotes;
                elimination.hasNewNotes = true;
                elimination.newNotes = newNotes;
                appliedElims.push_back(elimination);
                notes_.assign(action.row, action.col, newNotes);
                manualRemoved_.assign(action.row, action.col, static_cast<uint16_t>(oldManualRemoved | bit));
            }
        }
    }

    if (appliedElims.empty()) {
        return fail("candidate is already absent");
    }

    HistoryEntry entry;
    entry.kind = HistoryEntry::Kind::NotesElim;
    entry.eliminations = appliedElims;
    commit(entry);
    return true;
}

bool Game::reset(std::string* error) {
    (void)error;
    board_ = puzzle_;
    const Masks masks = constraintMasksFor(puzzle_);
    notes_ = buildNotesGrid(puzzle_, masks, autofillNotes_);
    manualRemoved_ = NoteGrid();
    autoRemoved_ = NoteGrid();
    history_.clear();
    undoPtr_ = 0;
    ++revision_;
    mistakes_ = 0;
    checkErrors_ = 0;
    revealed_.clear();
    hints_.clear();
    hintIds_.clear();
    started_ = false;
    hasStartedAt_ = false;
    timer_.started = now_();
    timer_.elapsed = 0;
    finished_ = false;
    hasRecord_ = false;
    record_ = GameRecord();
    return true;
}

bool Game::fillAllNotes(std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (finished_) {
        return fail("game is finished");
    }
    if (!conflicts().empty()) {
        return fail("board has conflicts");
    }
    for (int index = 0; index < 81; ++index) {
        const uint8_t value = board_.cells()[static_cast<size_t>(index)];
        if (value != 0 && value != solution_.cells()[static_cast<size_t>(index)]) {
            return fail("board does not match the solution");
        }
    }
    const Masks masks = constraintMasksFor(board_);
    const NoteGrid newNotes = buildNotesGrid(board_, masks, true);
    bool changed = false;
    for (int row = 0; row < 9 && !changed; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (notes_.get(row, col) != newNotes.get(row, col) || manualRemoved_.get(row, col) != 0) {
                changed = true;
                break;
            }
        }
    }
    if (!changed) {
        return true;
    }
    const NoteGrid oldNotes = notes_;
    const NoteGrid oldManualRemoved = manualRemoved_;
    notes_ = newNotes;
    manualRemoved_ = NoteGrid();

    HistoryEntry entry;
    entry.kind = HistoryEntry::Kind::FillAllNotes;
    entry.oldNotesGrid = oldNotes;
    entry.oldManualRemovedGrid = oldManualRemoved;
    entry.newNotesGrid = newNotes;
    commit(entry);
    return true;
}

}  // namespace ksp

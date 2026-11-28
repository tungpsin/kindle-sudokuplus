#include "game/game_serialize.h"

#include <algorithm>

#include "engine/candidates.h"
#include "engine/masks.h"
#include "engine/solver.h"
#include "engine/util.h"
#include "game/note_suppression.h"

namespace ksp {
namespace {

constexpr uint16_t kFullCandidateMask = 0x1FF;
// A save claiming a running timer must have a start timestamp close to now;
// anything further out is a corrupted or edited save.
constexpr double kMaxTimerStartedDrift = 7 * 24 * 3600;

JsonValue maskGridToJson(const NoteGrid& grid) {
    JsonValue rows = json::makeArray();
    for (int row = 0; row < 9; ++row) {
        JsonValue values = json::makeArray();
        for (int col = 0; col < 9; ++col) {
            values.arrayValue.push_back(json::makeInt(grid.get(row, col)));
        }
        rows.arrayValue.push_back(values);
    }
    return rows;
}

bool maskGridFromJson(const JsonValue& value, const char* name, NoteGrid* out, std::string* error) {
    if (value.type != JsonValue::Type::Array || value.arrayValue.size() != 9) {
        if (error) {
            *error = std::string(name) + " must be a 9x9 table";
        }
        return false;
    }
    for (int row = 0; row < 9; ++row) {
        const JsonValue& rowValue = value.arrayValue[static_cast<size_t>(row)];
        if (rowValue.type != JsonValue::Type::Array || rowValue.arrayValue.size() != 9) {
            if (error) {
                *error = std::string(name) + " must be a 9x9 table";
            }
            return false;
        }
        for (int col = 0; col < 9; ++col) {
            const JsonValue& cell = rowValue.arrayValue[static_cast<size_t>(col)];
            long long mask = 0;
            if (!json::asInt(cell, &mask) || mask < 0 || mask > kFullCandidateMask) {
                if (error) {
                    *error = std::string(name) + " masks must be integers in the range 0..511";
                }
                return false;
            }
            out->assign(row, col, static_cast<uint16_t>(mask));
        }
    }
    return true;
}

bool validCell(int row, int col) { return row >= 0 && row <= 8 && col >= 0 && col <= 8; }

bool validValue(int value) { return value >= 1 && value <= 9; }

bool validMask(long long mask) { return mask >= 0 && mask <= kFullCandidateMask; }

JsonValue cellListToJson(const std::vector<NoteCell>& cells) {
    JsonValue list = json::makeArray();
    for (const NoteCell& cell : cells) {
        JsonValue entry = json::makeArray();
        entry.arrayValue.push_back(json::makeInt(cell.row));
        entry.arrayValue.push_back(json::makeInt(cell.col));
        entry.arrayValue.push_back(json::makeInt(cell.value));
        list.arrayValue.push_back(entry);
    }
    return list;
}

bool cellListFromJson(const JsonValue& value, const char* name, std::vector<NoteCell>* out, std::string* error) {
    if (value.type == JsonValue::Type::Null) {
        return true;
    }
    if (value.type != JsonValue::Type::Array) {
        if (error) {
            *error = std::string("invalid history entry ") + name + " list";
        }
        return false;
    }
    for (const JsonValue& entry : value.arrayValue) {
        if (entry.type != JsonValue::Type::Array || entry.arrayValue.size() != 3) {
            if (error) {
                *error = std::string("invalid history entry ") + name + " cell";
            }
            return false;
        }
        long long row = 0;
        long long col = 0;
        long long digit = 0;
        if (!json::asInt(entry.arrayValue[0], &row) || !json::asInt(entry.arrayValue[1], &col) ||
            !json::asInt(entry.arrayValue[2], &digit)) {
            if (error) {
                *error = std::string("invalid history entry ") + name + " cell";
            }
            return false;
        }
        if (!validCell(static_cast<int>(row), static_cast<int>(col)) || !validValue(static_cast<int>(digit))) {
            if (error) {
                *error = std::string("invalid history entry ") + name + " cell";
            }
            return false;
        }
        out->push_back(NoteCell{static_cast<int>(row), static_cast<int>(col), static_cast<int>(digit)});
    }
    return true;
}

const char* historyKindName(HistoryEntry::Kind kind) {
    switch (kind) {
        case HistoryEntry::Kind::Place:
            return "place";
        case HistoryEntry::Kind::Erase:
            return "erase";
        case HistoryEntry::Kind::Note:
            return "note";
        case HistoryEntry::Kind::NotesClear:
            return "notes_clear";
        case HistoryEntry::Kind::NotesElim:
            return "notes_elim";
        case HistoryEntry::Kind::FillAllNotes:
            return "fill_all_notes";
    }
    return "place";
}

JsonValue historyEntryToJson(const HistoryEntry& entry) {
    JsonValue value = json::makeObject();
    json::set(&value, "kind", json::makeString(historyKindName(entry.kind)));
    switch (entry.kind) {
        case HistoryEntry::Kind::Place:
            json::set(&value, "r", json::makeInt(entry.row));
            json::set(&value, "c", json::makeInt(entry.col));
            json::set(&value, "value", json::makeInt(entry.value));
            json::set(&value, "old", json::makeInt(entry.old));
            json::set(&value, "old_notes", json::makeInt(entry.oldNotes));
            json::set(&value, "cleaned", cellListToJson(entry.cleaned));
            json::set(&value, "restored", cellListToJson(entry.restored));
            break;
        case HistoryEntry::Kind::Erase:
            json::set(&value, "r", json::makeInt(entry.row));
            json::set(&value, "c", json::makeInt(entry.col));
            json::set(&value, "old", json::makeInt(entry.old));
            json::set(&value, "restored", cellListToJson(entry.restored));
            break;
        case HistoryEntry::Kind::Note:
            json::set(&value, "r", json::makeInt(entry.row));
            json::set(&value, "c", json::makeInt(entry.col));
            json::set(&value, "value", json::makeInt(entry.value));
            json::set(&value, "added", json::makeBool(entry.added));
            json::set(&value, "old_manual_removed", json::makeInt(entry.oldManualRemoved));
            break;
        case HistoryEntry::Kind::NotesClear:
            json::set(&value, "r", json::makeInt(entry.row));
            json::set(&value, "c", json::makeInt(entry.col));
            json::set(&value, "old_mask", json::makeInt(entry.oldMask));
            json::set(&value, "old_manual_removed", json::makeInt(entry.oldManualRemoved));
            break;
        case HistoryEntry::Kind::NotesElim: {
            JsonValue eliminations = json::makeArray();
            for (const Elimination& elimination : entry.eliminations) {
                JsonValue item = json::makeObject();
                json::set(&item, "c", json::makeInt(elimination.col));
                json::set(&item, "old_manual_removed", json::makeInt(elimination.oldManualRemoved));
                if (elimination.hasOldNotes) {
                    json::set(&item, "old_notes", json::makeInt(elimination.oldNotes));
                }
                if (elimination.hasNewNotes) {
                    json::set(&item, "new_notes", json::makeInt(elimination.newNotes));
                }
                json::set(&item, "r", json::makeInt(elimination.row));
                json::set(&item, "value", json::makeInt(elimination.value));
                eliminations.arrayValue.push_back(item);
            }
            json::set(&value, "eliminations", eliminations);
            break;
        }
        case HistoryEntry::Kind::FillAllNotes:
            json::set(&value, "old_manual_removed", maskGridToJson(entry.oldManualRemovedGrid));
            json::set(&value, "old_notes", maskGridToJson(entry.oldNotesGrid));
            json::set(&value, "new_notes", maskGridToJson(entry.newNotesGrid));
            break;
    }
    if (entry.hasSuppression) {
        JsonValue changes = json::makeArray();
        for (const NoteChange& change : entry.suppression) {
            JsonValue item = json::makeObject();
            json::set(&item, "c", json::makeInt(change.col));
            json::set(&item, "new", json::makeInt(change.newMask));
            json::set(&item, "old", json::makeInt(change.oldMask));
            json::set(&item, "r", json::makeInt(change.row));
            changes.arrayValue.push_back(item);
        }
        json::set(&value, "suppression", changes);
    }
    return value;
}

bool historyFromJson(const JsonValue& value, std::vector<HistoryEntry>* out, std::string* error) {
    if (value.type != JsonValue::Type::Array) {
        if (error) {
            *error = "history must be a table";
        }
        return false;
    }
    for (const JsonValue& entryValue : value.arrayValue) {
        if (entryValue.type != JsonValue::Type::Object) {
            if (error) {
                *error = "history entries must be tables";
            }
            return false;
        }
        const JsonValue* kindValue = json::find(entryValue, "kind");
        if (kindValue == nullptr || kindValue->type != JsonValue::Type::String) {
            if (error) {
                *error = "unknown history entry kind";
            }
            return false;
        }
        const std::string& kind = kindValue->stringValue;
        HistoryEntry entry;

        auto readInt = [&](const char* name, long long* out2) {
            const JsonValue* found = json::find(entryValue, name);
            return found != nullptr && json::asInt(*found, out2);
        };

        if (kind == "fill_all_notes") {
            entry.kind = HistoryEntry::Kind::FillAllNotes;
            const JsonValue* oldNotesValue = json::find(entryValue, "old_notes");
            const JsonValue* oldManualRemovedValue = json::find(entryValue, "old_manual_removed");
            const JsonValue* newNotesValue = json::find(entryValue, "new_notes");
            if (oldNotesValue == nullptr || oldManualRemovedValue == nullptr || newNotesValue == nullptr ||
                !maskGridFromJson(*oldNotesValue, "history old_notes", &entry.oldNotesGrid, error) ||
                !maskGridFromJson(*oldManualRemovedValue, "history old_manual_removed", &entry.oldManualRemovedGrid,
                                  error) ||
                !maskGridFromJson(*newNotesValue, "history new_notes", &entry.newNotesGrid, error)) {
                return false;
            }
        } else if (kind == "notes_elim") {
            entry.kind = HistoryEntry::Kind::NotesElim;
            const JsonValue* eliminations = json::find(entryValue, "eliminations");
            if (eliminations == nullptr || eliminations->type != JsonValue::Type::Array ||
                eliminations->arrayValue.empty()) {
                if (error) {
                    *error = "invalid history entry eliminations list";
                }
                return false;
            }
            for (const JsonValue& item : eliminations->arrayValue) {
                Elimination elimination;
                long long row = 0;
                long long col = 0;
                long long digit = 0;
                if (!readInt("r", &row) || !readInt("c", &col) || !validCell(static_cast<int>(row),
                                                                              static_cast<int>(col))) {
                    if (error) {
                        *error = "invalid history entry elimination cell";
                    }
                    return false;
                }
                if (!readInt("value", &digit) || !validValue(static_cast<int>(digit))) {
                    if (error) {
                        *error = "invalid history entry elimination value";
                    }
                    return false;
                }
                elimination.row = static_cast<int>(row);
                elimination.col = static_cast<int>(col);
                elimination.value = static_cast<int>(digit);
                long long mask = 0;
                const JsonValue* oldManualRemoved = json::find(item, "old_manual_removed");
                if (oldManualRemoved != nullptr && json::asInt(*oldManualRemoved, &mask)) {
                    if (!validMask(mask)) {
                        if (error) {
                            *error = "invalid history entry elimination manual note mask";
                        }
                        return false;
                    }
                    elimination.oldManualRemoved = static_cast<uint16_t>(mask);
                    elimination.hasOldManualRemoved = true;
                }
                const JsonValue* oldNotes = json::find(item, "old_notes");
                if (oldNotes != nullptr && json::asInt(*oldNotes, &mask)) {
                    if (!validMask(mask)) {
                        if (error) {
                            *error = "invalid history entry elimination old notes mask";
                        }
                        return false;
                    }
                    elimination.oldNotes = static_cast<uint16_t>(mask);
                    elimination.hasOldNotes = true;
                }
                const JsonValue* newNotes = json::find(item, "new_notes");
                if (newNotes != nullptr && json::asInt(*newNotes, &mask)) {
                    if (!validMask(mask)) {
                        if (error) {
                            *error = "invalid history entry elimination new notes mask";
                        }
                        return false;
                    }
                    elimination.newNotes = static_cast<uint16_t>(mask);
                    elimination.hasNewNotes = true;
                }
                entry.eliminations.push_back(elimination);
            }
        } else {
            long long row = 0;
            long long col = 0;
            if (!readInt("r", &row) || !readInt("c", &col) || !validCell(static_cast<int>(row),
                                                                          static_cast<int>(col))) {
                if (error) {
                    *error = "invalid history entry: row and col must be integers in the range 0..8";
                }
                return false;
            }
            entry.row = static_cast<int>(row);
            entry.col = static_cast<int>(col);
            long long number = 0;
            if (kind == "place") {
                entry.kind = HistoryEntry::Kind::Place;
                if (!readInt("value", &number) || !validValue(static_cast<int>(number))) {
                    if (error) {
                        *error = "invalid history entry value";
                    }
                    return false;
                }
                entry.value = static_cast<int>(number);
                if (!readInt("old", &number) || number < 0 || number > 9) {
                    if (error) {
                        *error = "invalid history entry old value";
                    }
                    return false;
                }
                entry.old = static_cast<int>(number);
                long long mask = 0;
                if (!readInt("old_notes", &mask) || !validMask(mask)) {
                    if (error) {
                        *error = "invalid history entry note mask";
                    }
                    return false;
                }
                entry.oldNotes = static_cast<uint16_t>(mask);
            } else if (kind == "erase") {
                entry.kind = HistoryEntry::Kind::Erase;
                if (!readInt("old", &number) || !validValue(static_cast<int>(number))) {
                    if (error) {
                        *error = "invalid history entry old value";
                    }
                    return false;
                }
                entry.old = static_cast<int>(number);
            } else if (kind == "note") {
                entry.kind = HistoryEntry::Kind::Note;
                if (!readInt("value", &number) || !validValue(static_cast<int>(number))) {
                    if (error) {
                        *error = "invalid history entry value";
                    }
                    return false;
                }
                entry.value = static_cast<int>(number);
                const JsonValue* added = json::find(entryValue, "added");
                if (added == nullptr || added->type != JsonValue::Type::Boolean) {
                    if (error) {
                        *error = "invalid history entry flag";
                    }
                    return false;
                }
                entry.added = added->booleanValue;
            } else if (kind == "notes_clear") {
                entry.kind = HistoryEntry::Kind::NotesClear;
                long long mask = 0;
                if (!readInt("old_mask", &mask) || !validMask(mask)) {
                    if (error) {
                        *error = "invalid history entry note mask";
                    }
                    return false;
                }
                entry.oldMask = static_cast<uint16_t>(mask);
            } else {
                if (error) {
                    *error = "unknown history entry kind";
                }
                return false;
            }

            long long mask = 0;
            const JsonValue* oldManualRemoved = json::find(entryValue, "old_manual_removed");
            if (oldManualRemoved != nullptr && json::asInt(*oldManualRemoved, &mask)) {
                if (!validMask(mask)) {
                    if (error) {
                        *error = "invalid history entry manual note mask";
                    }
                    return false;
                }
                entry.oldManualRemoved = static_cast<uint16_t>(mask);
            }
            const JsonValue* cleaned = json::find(entryValue, "cleaned");
            if (cleaned != nullptr &&
                !cellListFromJson(*cleaned, "cleaned", &entry.cleaned, error)) {
                return false;
            }
            const JsonValue* restored = json::find(entryValue, "restored");
            if (restored != nullptr &&
                !cellListFromJson(*restored, "restored", &entry.restored, error)) {
                return false;
            }
        }

        const JsonValue* changes = json::find(entryValue, "suppression");
        if (changes != nullptr) {
            if (changes->type != JsonValue::Type::Array) {
                if (error) {
                    *error = "invalid history suppression changes";
                }
                return false;
            }
            entry.hasSuppression = true;
            for (const JsonValue& item : changes->arrayValue) {
                NoteChange change;
                long long row = 0;
                long long col = 0;
                long long oldMask = 0;
                long long newMask = 0;
                if (!json::readInt(item, "r", &row) || !json::readInt(item, "c", &col) ||
                    !validCell(static_cast<int>(row), static_cast<int>(col)) || !json::readInt(item, "old", &oldMask) ||
                    !validMask(oldMask) || !json::readInt(item, "new", &newMask) || !validMask(newMask)) {
                    if (error) {
                        *error = "invalid history suppression change";
                    }
                    return false;
                }
                change.row = static_cast<int>(row);
                change.col = static_cast<int>(col);
                change.oldMask = static_cast<uint16_t>(oldMask);
                change.newMask = static_cast<uint16_t>(newMask);
                entry.suppression.push_back(change);
            }
        }

        out->push_back(entry);
    }
    return true;
}

}  // namespace

JsonValue serializeGame(const Game& game) {
    JsonValue value = json::makeObject();
    json::set(&value, "version", json::makeInt(kSaveVersion));
    json::set(&value, "difficulty", json::makeString(game.difficulty()));
    json::set(&value, "puzzle", json::makeString(game.puzzle().toString()));
    json::set(&value, "solution", json::makeString(game.solution().toString()));
    json::set(&value, "board", json::makeString(game.board().toString()));

    JsonValue notes = json::makeArray();
    for (int row = 0; row < 9; ++row) {
        JsonValue rowValues = json::makeArray();
        for (int col = 0; col < 9; ++col) {
            rowValues.arrayValue.push_back(json::makeInt(game.getNotes(row, col)));
        }
        notes.arrayValue.push_back(rowValues);
    }
    json::set(&value, "notes", notes);
    json::set(&value, "manual_removed", maskGridToJson(game.manualRemovedGrid()));
    json::set(&value, "auto_removed", maskGridToJson(game.autoRemovedGrid()));

    json::set(&value, "revision", json::makeInt(game.revision()));
    json::set(&value, "mistakes", json::makeInt(game.mistakes()));
    json::set(&value, "check_errors", json::makeInt(game.checkErrors()));
    json::set(&value, "finished", json::makeBool(game.isFinished()));
    json::set(&value, "autofill_notes", json::makeBool(game.autofillNotes()));

    JsonValue revealed = json::makeArray();
    for (const auto& cell : game.revealed()) {
        revealed.arrayValue.push_back(json::makeInt(cell.first * 9 + cell.second));
    }
    json::set(&value, "revealed", revealed);

    JsonValue timer = json::makeObject();
    json::set(&timer, "running", json::makeBool(game.timerRunning()));
    json::set(&timer, "elapsed", json::makeDouble(game.timerElapsed()));
    json::set(&timer, "started", json::makeDouble(game.timerStarted()));
    json::set(&value, "timer", timer);

    JsonValue hints = json::makeArray();
    for (const HintRecord& hint : game.hints()) {
        JsonValue entry = json::makeObject();
        json::set(&entry, "flag", json::makeInt(hint.flag));
        json::set(&entry, "id", json::makeString(hint.id));
        json::set(&entry, "technique", json::makeString(hint.technique));
        hints.arrayValue.push_back(entry);
    }
    json::set(&value, "hints", hints);

    if (game.hasSeed()) {
        json::set(&value, "seed", json::makeInt(static_cast<long long>(game.seed())));
    }
    if (game.hasId()) {
        json::set(&value, "id", json::makeInt(game.id()));
    }
    if (game.hasStartedAt()) {
        json::set(&value, "started_at", json::makeDouble(game.startedAt()));
    }
    if (game.hasTechniques()) {
        JsonValue techniques = json::makeArray();
        for (const std::string& technique : game.techniques()) {
            techniques.arrayValue.push_back(json::makeString(technique));
        }
        json::set(&value, "techniques", techniques);
    }
    if (!game.customTier().empty()) {
        json::set(&value, "custom_tier", json::makeString(game.customTier()));
    }
    if (!game.customTechniques().empty()) {
        JsonValue techniques = json::makeArray();
        for (const std::string& technique : game.customTechniques()) {
            techniques.arrayValue.push_back(json::makeString(technique));
        }
        json::set(&value, "custom_techniques", techniques);
    }
    if (game.hasAllowedTechniques()) {
        json::set(&value, "allowed_techniques", json::makeInt(game.allowedTechniques()));
    }
    return value;
}

bool restoreGame(const JsonValue& data, const std::function<double()>& now, Game* out, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };

    long long version = 0;
    if (!json::readInt(data, "version", &version) || (version != 2 && version != kSaveVersion)) {
        return fail("unsupported save version: " + std::to_string(version));
    }

    const JsonValue* puzzleText = json::find(data, "puzzle");
    const JsonValue* solutionText = json::find(data, "solution");
    const JsonValue* boardText = json::find(data, "board");
    if (puzzleText == nullptr || solutionText == nullptr || boardText == nullptr ||
        puzzleText->type != JsonValue::Type::String || solutionText->type != JsonValue::Type::String ||
        boardText->type != JsonValue::Type::String) {
        return fail("invalid puzzle: missing board string");
    }
    if (puzzleText == nullptr || solutionText == nullptr || boardText == nullptr) {
        return fail("invalid puzzle: missing board string");
    }
    Board puzzle;
    Board solution;
    Board current;
    std::string parseError;
    if (!Board::fromString(puzzleText->stringValue, &puzzle, &parseError)) {
        return fail("invalid puzzle: " + parseError);
    }
    if (!Board::fromString(solutionText->stringValue, &solution, &parseError)) {
        return fail("invalid solution: " + parseError);
    }
    if (!Board::fromString(boardText->stringValue, &current, &parseError)) {
        return fail("invalid board: " + parseError);
    }

    Masks puzzleMasks;
    if (!Solver::validate(puzzle, &puzzleMasks, &parseError)) {
        return fail("invalid puzzle: " + parseError);
    }
    Masks solutionMasks;
    if (!Solver::validate(solution, &solutionMasks, &parseError)) {
        return fail("invalid solution: " + parseError);
    }
    if (solution.countClues() != 81) {
        return fail("solution must contain 81 values");
    }
    if (!puzzle.preservesGivens(solution)) {
        return fail("solution does not preserve the puzzle givens");
    }
    if (!puzzle.preservesGivens(current)) {
        return fail("board does not preserve the puzzle givens");
    }

    const JsonValue* difficultyValue = json::find(data, "difficulty");
    if (difficultyValue == nullptr || difficultyValue->type != JsonValue::Type::String ||
        !isDifficultyName(difficultyValue->stringValue)) {
        return fail("invalid difficulty");
    }

    NoteGrid notes;
    const JsonValue* notesValue = json::find(data, "notes");
    if (notesValue == nullptr) {
        return fail("notes must be a 9x9 candidate mask table");
    }
    if (!maskGridFromJson(*notesValue, "notes", &notes, error)) {
        return false;
    }

    NoteGrid manualRemoved;
    const JsonValue* manualRemovedValue = json::find(data, "manual_removed");
    if (manualRemovedValue != nullptr &&
        !maskGridFromJson(*manualRemovedValue, "manual_removed", &manualRemoved, error)) {
        return false;
    }

    const Masks restoreMasks = constraintMasksFor(current);
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            const uint16_t mask = notes.get(row, col);
            if (current.get(row, col) == 0) {
                const uint16_t legal = restoreMasks.computeCandidates(row, col);
                if ((mask & static_cast<uint16_t>(~legal)) != 0) {
                    return fail("notes contain an illegal candidate");
                }
            } else if (mask != 0) {
                return fail("filled cells must not have notes");
            }
        }
    }

    // The move history is optional: the app keeps it in a separate undo
    // file, while older saves (and the plugin) carry it in the save.
    std::vector<HistoryEntry> history;
    const JsonValue* historyValue = json::find(data, "history");
    if (historyValue != nullptr && !historyFromJson(*historyValue, &history, error)) {
        return false;
    }

    long long undoPtr = 0;
    if (historyValue != nullptr &&
        (!json::readInt(data, "undo_ptr", &undoPtr) || undoPtr < 0 ||
         static_cast<size_t>(undoPtr) > history.size())) {
        return fail("invalid undo position");
    }

    NoteGrid autoRemoved;
    const JsonValue* autoRemovedValue = json::find(data, "auto_removed");
    if (autoRemovedValue != nullptr) {
        if (!maskGridFromJson(*autoRemovedValue, "auto_removed", &autoRemoved, error)) {
            return false;
        }
    } else {
        autoRemoved = suppression::fromHistory(history, static_cast<size_t>(undoPtr), notes);
    }

    long long revision = 0;
    if (!json::readInt(data, "revision", &revision) || revision < 0) {
        return fail("revision must be a non-negative integer");
    }
    long long mistakes = 0;
    if (!json::readInt(data, "mistakes", &mistakes) || mistakes < 0) {
        return fail("mistakes must be a non-negative integer");
    }
    long long checkErrors = 0;
    if (!json::readInt(data, "check_errors", &checkErrors) || checkErrors < 0) {
        return fail("check_errors must be a non-negative integer");
    }

    const JsonValue* revealedValue = json::find(data, "revealed");
    if (revealedValue == nullptr || revealedValue->type != JsonValue::Type::Array) {
        return fail("revealed must be a table");
    }
    std::vector<int> revealed;
    for (const JsonValue& item : revealedValue->arrayValue) {
        long long key = 0;
        if (!json::asInt(item, &key) || key < 0 || key > 80) {
            return fail("revealed entries must be cell indices in the range 0..80");
        }
        revealed.push_back(static_cast<int>(key));
    }

    const JsonValue* timerValue = json::find(data, "timer");
    if (timerValue == nullptr || timerValue->type != JsonValue::Type::Object) {
        return fail("invalid timer state");
    }
    const JsonValue* runningValue = json::find(*timerValue, "running");
    if (runningValue == nullptr || runningValue->type != JsonValue::Type::Boolean) {
        return fail("invalid timer state");
    }
    double elapsed = 0;
    const JsonValue* elapsedValue = json::find(*timerValue, "elapsed");
    if (elapsedValue == nullptr || !json::asDouble(*elapsedValue, &elapsed) || !isFinite(elapsed) || elapsed < 0) {
        return fail("invalid timer state");
    }
    bool hasStarted = false;
    double started = 0;
    const JsonValue* startedValue = json::find(*timerValue, "started");
    if (startedValue != nullptr) {
        if (!json::asDouble(*startedValue, &started) || !isFinite(started)) {
            return fail("invalid timer state");
        }
        hasStarted = true;
    }

    const JsonValue* hintsValue = json::find(data, "hints");
    if (hintsValue == nullptr || hintsValue->type != JsonValue::Type::Array) {
        return fail("hints must be a table");
    }
    std::vector<HintRecord> hints;
    for (const JsonValue& item : hintsValue->arrayValue) {
        const JsonValue* id = json::find(item, "id");
        const JsonValue* technique = json::find(item, "technique");
        const JsonValue* flag = json::find(item, "flag");
        long long flagValue = 0;
        if (id == nullptr || id->type != JsonValue::Type::String || technique == nullptr ||
            technique->type != JsonValue::Type::String || flag == nullptr || !json::asInt(*flag, &flagValue)) {
            return fail("invalid hint record");
        }
        HintRecord record;
        record.id = id->stringValue;
        record.technique = technique->stringValue;
        record.flag = static_cast<uint32_t>(flagValue);
        hints.push_back(record);
    }

    const JsonValue* finishedValue = json::find(data, "finished");
    if (finishedValue == nullptr || finishedValue->type != JsonValue::Type::Boolean) {
        return fail("invalid finished flag");
    }

    bool hasSeed = false;
    uint64_t seed = 0;
    const JsonValue* seedValue = json::find(data, "seed");
    if (seedValue != nullptr) {
        long long seedNumber = 0;
        if (!json::asInt(*seedValue, &seedNumber) || seedNumber < 0) {
            return fail("invalid seed");
        }
        hasSeed = true;
        seed = static_cast<uint64_t>(seedNumber);
    }

    bool hasId = false;
    long long id = 0;
    const JsonValue* idValue = json::find(data, "id");
    if (idValue != nullptr) {
        long long idNumber = 0;
        if (!json::asInt(*idValue, &idNumber) || idNumber < 0) {
            return fail("invalid id");
        }
        hasId = true;
        id = idNumber;
    }

    bool hasStartedAt = false;
    double startedAt = 0;
    const JsonValue* startedAtValue = json::find(data, "started_at");
    if (startedAtValue != nullptr) {
        if (!json::asDouble(*startedAtValue, &startedAt) || !isFinite(startedAt)) {
            return fail("invalid started_at");
        }
        hasStartedAt = true;
    }

    bool hasTechniques = false;
    std::vector<std::string> techniques;
    const JsonValue* techniquesValue = json::find(data, "techniques");
    if (techniquesValue != nullptr) {
        if (techniquesValue->type != JsonValue::Type::Array) {
            return fail("invalid techniques");
        }
        for (const JsonValue& item : techniquesValue->arrayValue) {
            if (item.type != JsonValue::Type::String || item.stringValue.empty()) {
                return fail("invalid techniques");
            }
            techniques.push_back(item.stringValue);
        }
        hasTechniques = true;
    }

    std::string customTier;
    std::vector<std::string> customTechniques;
    bool hasAllowedTechniques = false;
    uint32_t allowedTechniques = 0;
    const JsonValue* allowedValue = json::find(data, "allowed_techniques");
    if (difficultyValue->stringValue == "custom") {
        const JsonValue* tierValue = json::find(data, "custom_tier");
        const JsonValue* techniquesList = json::find(data, "custom_techniques");
        std::vector<std::string> requested;
        if (techniquesList != nullptr && techniquesList->type == JsonValue::Type::Array) {
            for (const JsonValue& item : techniquesList->arrayValue) {
                if (item.type != JsonValue::Type::String) {
                    return fail("invalid custom fields");
                }
                requested.push_back(item.stringValue);
            }
        }
        std::string validationError;
        if (tierValue == nullptr || tierValue->type != JsonValue::Type::String ||
            !validateCustomTierAndTechniques(tierValue->stringValue, requested, &validationError, &customTechniques)) {
            return fail("invalid custom fields");
        }
        customTier = tierValue->stringValue;
        long long allowed = 0;
        if (allowedValue == nullptr || !json::asInt(*allowedValue, &allowed) || allowed < 0) {
            return fail("invalid allowed_techniques");
        }
        hasAllowedTechniques = true;
        allowedTechniques = static_cast<uint32_t>(allowed);
    } else if (json::find(data, "custom_tier") != nullptr || json::find(data, "custom_techniques") != nullptr ||
               allowedValue != nullptr) {
        return fail("invalid custom fields on non-custom save");
    }

    bool autofillNotes = false;
    const JsonValue* autofillValue = json::find(data, "autofill_notes");
    if (autofillValue != nullptr && autofillValue->type == JsonValue::Type::Boolean) {
        autofillNotes = autofillValue->booleanValue;
    }

    Game::Options options;
    options.puzzle = puzzle;
    options.solution = solution;
    options.difficulty = difficultyValue->stringValue;
    options.now = now;
    options.autofillNotes = autofillNotes;
    options.hasSeed = hasSeed;
    options.seed = seed;
    options.hasId = hasId;
    options.id = id;
    options.customTier = customTier;
    options.customTechniques = customTechniques;
    options.hasAllowedTechniques = hasAllowedTechniques;
    options.allowedTechniques = allowedTechniques;
    options.hasTechniques = hasTechniques;
    options.techniques = techniques;

    Game game;
    if (!Game::create(options, &game, error)) {
        return false;
    }

    game.restoreState(current, notes, manualRemoved, autoRemoved, history, static_cast<size_t>(undoPtr), revision,
                      static_cast<int>(mistakes), static_cast<int>(checkErrors), revealed, hints,
                      finishedValue->booleanValue, elapsed, runningValue->booleanValue, started, hasStartedAt,
                      startedAt);
    if (runningValue->booleanValue) {
        if (!hasStarted) {
            return fail("invalid timer state");
        }
        if (std::abs(started - now()) > kMaxTimerStartedDrift) {
            return fail("invalid timer state");
        }
    }
    *out = game;
    return true;
}

JsonValue serializeHistory(const Game& game) {
    JsonValue value = json::makeObject();
    json::set(&value, "version", json::makeInt(kUndoVersion));
    json::set(&value, "revision", json::makeInt(game.revision()));

    // The window is the applied moves that end at the undo position: undoing
    // them in reverse order walks back through consistent states.
    const std::vector<HistoryEntry>& history = game.history();
    const size_t undoPtr = std::min(game.undoPointer(), history.size());
    const size_t start = undoPtr > kUndoTail ? undoPtr - kUndoTail : 0;
    JsonValue entries = json::makeArray();
    for (size_t index = start; index < undoPtr; ++index) {
        entries.arrayValue.push_back(historyEntryToJson(history[index]));
    }
    json::set(&value, "history", entries);
    json::set(&value, "undo_ptr", json::makeInt(static_cast<long long>(undoPtr - start)));
    return value;
}

bool restoreHistory(const JsonValue& data, Game* game, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };

    long long version = 0;
    if (!json::readInt(data, "version", &version) || version != kUndoVersion) {
        return fail("unsupported history version: " + std::to_string(version));
    }
    long long revision = 0;
    if (!json::readInt(data, "revision", &revision) || revision < 0) {
        return fail("history revision must be a non-negative integer");
    }
    if (revision != static_cast<long long>(game->revision())) {
        return fail("history does not match the game revision");
    }

    std::vector<HistoryEntry> history;
    const JsonValue* entries = json::find(data, "history");
    if (entries == nullptr || !historyFromJson(*entries, &history, error)) {
        if (error != nullptr && error->empty()) {
            return fail("history must be a table");
        }
        return false;
    }
    long long undoPtr = 0;
    if (!json::readInt(data, "undo_ptr", &undoPtr) || undoPtr < 0 ||
        static_cast<size_t>(undoPtr) > history.size()) {
        return fail("invalid undo position");
    }

    game->restoreHistoryEntries(history, static_cast<size_t>(undoPtr));
    return true;
}

}  // namespace ksp

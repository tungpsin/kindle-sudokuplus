// Hints: the next deduction the player can use.
//
// A port of sudokuplus.koplugin/sudokuplus/core/hints.lua.
//
// A hint runs the techniques on a copy of the board that trusts the pencil
// marks of the player, and takes the first deduction it finds. The hint
// names the technique, shows the cells of its pattern and lists the actions
// it applies.
//
// The reveal level (the three stage reveal of the user interface) belongs to
// the user interface, not to the engine.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/candidates.h"

namespace ksp {

// The state a hint works on.
struct HintState {
    Board board;
    // The pencil marks of the player: a candidate mask per cell.
    CandidateGrid notes;
    bool hasSolution = false;
    Board solution;
    // The revision of the game the hint was asked for.
    long long revision = 0;
};

struct HintOptions {
    // The techniques the hint may use.
    uint32_t techniques = 0xFFFFFFFFu;
    int aicMaxDepth = -1;
    int aicMaxExpansions = -1;
};

// A problem with the pencil marks of the player.
struct NoteError {
    // "given_cell_has_notes", "illegal_candidate" or
    // "solution_candidate_removed".
    std::string reason;
    int row = 0;
    int col = 0;
    std::vector<int> values;
    int value = 0;
};

struct HintPattern {
    std::string kind;
    std::vector<std::pair<int, int>> cells;
};

struct HintAction {
    std::string type;  // "place" or "elim"
    int row = 0;
    int col = 0;
    int value = 0;
    long long revision = 0;
};

struct HintTechnique {
    std::string id;
    std::string name;
    uint32_t flag = 0;
    std::string difficulty;
};

struct HintResult {
    enum class Status { Available, None, NoteError };

    Status status = Status::None;
    long long revision = 0;

    // Available: the hint itself.
    std::string hintId;
    HintTechnique technique;
    std::string missedStrategyId;
    uint32_t missedStrategyFlag = 0;
    HintPattern pattern;
    HintAction action;
    std::vector<HintAction> actions;

    // None: why there is no hint.
    std::string reason;

    // NoteError: the problems with the pencil marks.
    std::vector<NoteError> errors;
};

namespace hints {

// The next hint for the state. Returns false and fills `error` when the
// request itself is invalid (an unknown technique, a broken board).
bool next(const HintState& state, const HintOptions& options, HintResult* out, std::string* error);

}  // namespace hints
}  // namespace ksp

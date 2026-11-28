// The save format of a game.
//
// A port of sudokuplus.koplugin/sudokuplus/game_serialize.lua.
//
// The state part of the format is the plugin's JSON version 3, except that a
// save carries no move history: the history of the last moves lives in a
// separate undo file of the app (see serializeHistory). A save that carries
// a history (an older build or the plugin itself) still loads.

#pragma once

#include <cstddef>
#include <functional>
#include <string>

#include "game/game_state.h"
#include "game/json.h"

namespace ksp {

// The version of the save format.
constexpr int kSaveVersion = 3;

// The version of the undo history file.
constexpr int kUndoVersion = 1;

// The number of the applied moves the undo history file keeps.
constexpr size_t kUndoTail = 10;

// The state of a game: no move history.
JsonValue serializeGame(const Game& game);

// Reads a state back into a game. Returns false and fills `error` when the
// save is broken. A save may still carry the move history of an older build;
// it is restored with the game.
bool restoreGame(const JsonValue& data, const std::function<double()>& now, Game* out, std::string* error);

// The undo history file of a game: the last kUndoTail applied moves and the
// undo position, tagged with the revision of the game state.
JsonValue serializeHistory(const Game& game);

// Reads an undo history file back into the game. Returns false and fills
// `error` when the file is broken or its revision differs from the game's
// revision; the game stays untouched then.
bool restoreHistory(const JsonValue& data, Game* game, std::string* error);

}  // namespace ksp

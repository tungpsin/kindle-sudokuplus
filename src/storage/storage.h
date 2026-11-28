// The files of the app: the save game, the statistics and the settings.
//
// The layout follows KindleChess: the data lives in a sidecar folder next to
// the executable (or in the folder named by KINDLESUDOKUPLUS_HOME).
//
// Writes are atomic (a temporary file plus a rename) and a broken file is
// renamed to a backup instead of being lost, like the plugin does.

#pragma once

#include <string>

#include "game/json.h"

namespace ksp {
namespace storage {

// The folder that holds the data of the app: the one of KINDLESUDOKUPLUS_HOME,
// the folder of the binary or one of the standard places. The first candidate
// that can be written to wins, so the app also works on a read-only mount.
std::string homeDir();

// The data folder inside the home folder.
std::string dataDir();

// The files of the app.
std::string savePath();
std::string undoPath();
std::string statsPath();
std::string settingsPath();

// Writes a file atomically.
bool writeFile(const std::string& path, const std::string& content, std::string* error);

// Reads a file.
bool readFile(const std::string& path, std::string* content, std::string* error);

bool fileExists(const std::string& path);
bool removeFile(const std::string& path);

// Writes a JSON document.
bool saveJson(const std::string& path, const JsonValue& value, std::string* error);

// Reads a JSON document. When the file cannot be parsed it is renamed to a
// backup ("<path>.<timestamp>.bak") and `backedUp` is set.
bool loadJson(const std::string& path, JsonValue* out, bool* backedUp, std::string* backupPath, std::string* error);

}  // namespace storage
}  // namespace ksp

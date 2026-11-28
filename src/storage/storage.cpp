#include "storage/storage.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace ksp {
namespace storage {
namespace {

std::string executableDir() {
    char buffer[4096];
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0) {
        return ".";
    }
    buffer[length] = '\0';
    std::string path(buffer);
    const size_t slash = path.find_last_of('/');
    if (slash == std::string::npos) {
        return ".";
    }
    return path.substr(0, slash);
}

bool makeDirectories(const std::string& path) {
    std::string current;
    for (size_t index = 0; index <= path.size(); ++index) {
        if (index == path.size() || path[index] == '/') {
            if (!current.empty() && current != ".") {
                mkdir(current.c_str(), 0777);
            }
        }
        if (index < path.size()) {
            current.push_back(path[index]);
        }
    }
    return true;
}

std::string timestamp() {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(std::time(nullptr)));
    return buffer;
}

}  // namespace

namespace {

// True when the folder can be created and written to.
bool isWritable(const std::string& path) {
    makeDirectories(path);
    return access(path.c_str(), W_OK) == 0;
}

}  // namespace

std::string homeDir() {
    const char* fromEnvironment = std::getenv("KINDLESUDOKUPLUS_HOME");
    if (fromEnvironment != nullptr && fromEnvironment[0] != '\0') {
        makeDirectories(fromEnvironment);
        return fromEnvironment;
    }

    // The data lives next to the binary when that folder can be written to.
    // Otherwise it goes to the standard places of the device, so the app also
    // starts on a read-only mount.
    const std::vector<std::string> candidates = {
        executableDir() + "/kindlesudokuplus.sdr",
        "/mnt/us/Documents/kindlesudokuplus.sdr",
        "/mnt/us/extensions/kindlesudokuplus",
        "/tmp/kindlesudokuplus.sdr",
    };
    for (const std::string& candidate : candidates) {
        if (isWritable(candidate)) {
            return candidate;
        }
    }
    return candidates.front();
}

std::string dataDir() { return homeDir() + "/data"; }

std::string savePath() { return dataDir() + "/save.json"; }
std::string undoPath() { return dataDir() + "/undo.json"; }
std::string statsPath() { return dataDir() + "/stats.json"; }
std::string settingsPath() { return dataDir() + "/settings.txt"; }

bool writeFile(const std::string& path, const std::string& content, std::string* error) {
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos) {
        makeDirectories(path.substr(0, slash));
    }
    const std::string temporary = path + ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            if (error) {
                *error = "cannot write " + temporary;
            }
            return false;
        }
        output.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!output) {
            if (error) {
                *error = "cannot write " + temporary;
            }
            return false;
        }
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        if (error) {
            *error = "cannot rename " + temporary;
        }
        return false;
    }
    return true;
}

bool readFile(const std::string& path, std::string* content, std::string* error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (error) {
            *error = "cannot read " + path;
        }
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    *content = buffer.str();
    return true;
}

bool fileExists(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

bool removeFile(const std::string& path) { return std::remove(path.c_str()) == 0; }

bool saveJson(const std::string& path, const JsonValue& value, std::string* error) {
    std::string encoded;
    if (!json::encode(value, &encoded)) {
        if (error) {
            *error = "cannot encode the document";
        }
        return false;
    }
    return writeFile(path, encoded, error);
}

bool loadJson(const std::string& path, JsonValue* out, bool* backedUp, std::string* backupPath, std::string* error) {
    if (backedUp != nullptr) {
        *backedUp = false;
    }
    std::string content;
    if (!readFile(path, &content, error)) {
        return false;
    }
    std::string parseError;
    if (!json::decode(content, out, &parseError)) {
        // Keep the broken file: the player may want to inspect it.
        const std::string backup = path + "." + timestamp() + ".bak";
        std::rename(path.c_str(), backup.c_str());
        if (backedUp != nullptr) {
            *backedUp = true;
        }
        if (backupPath != nullptr) {
            *backupPath = backup;
        }
        if (error) {
            *error = parseError;
        }
        return false;
    }
    return true;
}

}  // namespace storage
}  // namespace ksp

// Parity oracle.
//
// Prints canonical JSON for the engine primitives so that the C++ port can
// be diffed against the Lua reference in tests/reference/lua. The same script
// exists on the Lua side (tests/reference/tools/oracle.lua); both must emit
// byte identical output for the same case file.
//
// Usage: kindlesudokuplus --oracle <mode> <cases-file>

#pragma once

#include <string>

namespace ksp {
namespace oracle {

// Runs one oracle mode over a case file and writes the JSON lines to stdout.
// Returns 0 on success, 1 on a malformed case file, 2 on an unknown mode.
int run(const std::string& mode, const std::string& casesPath);

}  // namespace oracle
}  // namespace ksp

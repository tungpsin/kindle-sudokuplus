// Shared helpers for the engine layer.
//
// A port of the small utility parts of
// sudokuplus.koplugin/sudokuplus/core/util.lua. The engine stays free of GTK
// and of any global state: randomness and time are always injected.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/masks.h"

namespace ksp {

enum class Difficulty { Beginner, Easy, Medium, Hard, Master, Expert, Custom };

// Returns false for an unknown name.
bool difficultyFromName(const std::string& name, Difficulty* out);
const char* difficultyName(Difficulty difficulty);
bool isDifficultyName(const std::string& name);

// HH:MM:SS, rounding to whole seconds like the Lua reference.
std::string formatTime(double seconds);

// Groups the decimal seed into blocks of four digits ("4354 5433 ...").
std::string formatSeed(uint64_t seed);

// Builds the constraint masks that reflect the digits on `board`.
Masks constraintMasksFor(const Board& board);

// True when `value` is a finite number.
bool isFinite(double value);

// The custom tiers a custom difficulty may use.
bool isCustomTier(const std::string& tier);

// Checks the tier and the technique ids of a custom difficulty. The technique
// list is validated against the tier: every id must belong to it.
bool validateCustomTierAndTechniques(const std::string& tier, const std::vector<std::string>& techniques,
                                      std::string* error, std::vector<std::string>* validated);

// The technique mask a custom difficulty allows: the tier below plus the
// selected techniques.
bool customAllowedTechniques(const std::string& tier, const std::vector<std::string>& techniques, uint32_t* allowed,
                             std::string* error, std::vector<std::string>* validated);

}  // namespace ksp

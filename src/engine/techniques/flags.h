// Technique flags.
//
// A port of sudokuplus.koplugin/sudokuplus/core/techniques/flags.lua.
//
// Every human solving technique owns one bit. The tier masks group the bits
// by difficulty; the scores are the HoDoKu workload values (adapted, see
// THIRD_PARTY_NOTICES) used to rate a puzzle.
//
// The flags are wider than the nine candidate bits, so the counting helper
// works on any mask.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ksp {
namespace flags {

constexpr uint32_t kNakedSingles = 1u << 0;
constexpr uint32_t kHiddenSingles = 1u << 1;

constexpr uint32_t kNakedPairs = 1u << 8;
constexpr uint32_t kHiddenPairs = 1u << 9;
constexpr uint32_t kLockedCandidates = 1u << 10;
constexpr uint32_t kNakedTriples = 1u << 11;
constexpr uint32_t kHiddenTriples = 1u << 12;

constexpr uint32_t kXWing = 1u << 16;
constexpr uint32_t kNakedQuads = 1u << 17;
constexpr uint32_t kHiddenQuads = 1u << 18;
constexpr uint32_t kSwordfish = 1u << 19;
constexpr uint32_t kJellyfish = 1u << 20;
constexpr uint32_t kSkyscraper = 1u << 21;

constexpr uint32_t kWWing = 1u << 24;
constexpr uint32_t kXYWing = 1u << 25;
constexpr uint32_t kXYZWing = 1u << 26;
constexpr uint32_t kAlternatingInferenceChain = 1u << 27;
constexpr uint32_t kXChain = 1u << 28;
constexpr uint32_t kXYChain = 1u << 29;

// Beginner and Easy share the same mask (naked and hidden singles); the split
// between them is the clue count (>= 38 for beginner).
constexpr uint32_t kBeginner = 0xFF;
constexpr uint32_t kEasy = 0xFF;
constexpr uint32_t kMedium = kNakedPairs | kLockedCandidates;
constexpr uint32_t kHard = kHiddenPairs | kNakedTriples | kHiddenTriples;
constexpr uint32_t kMaster =
    kXWing | kNakedQuads | kSkyscraper | kSwordfish | kWWing | kXYWing | kXYZWing;
constexpr uint32_t kExpert =
    kHiddenQuads | kJellyfish | kAlternatingInferenceChain | kXChain | kXYChain;
constexpr uint32_t kAll = kEasy | kMedium | kHard | kMaster | kExpert;

struct Technique {
    const char* id;
    const char* name;
    uint32_t flag;
    const char* tier;
};

// The ordered technique list (the order the flags.TECHNIQUES table uses).
const std::vector<Technique>& techniques();

// Number of set bits.
int count(uint32_t mask);

// Index of the lowest set bit, or -1 when the mask is empty.
int lowestBit(uint32_t mask);

// The tier of a technique mask: expert, master, hard, medium or easy.
const char* difficulty(uint32_t mask);

// The HoDoKu workload score of a technique mask.
int score(uint32_t mask);

// The score of a single technique bit.
int difficultyPoint(uint32_t mask);

// The cumulative technique mask of a tier (the tier and everything below it).
uint32_t cumulativeTierFlags(const std::string& tier);

// The technique ids a custom tier may pick from.
std::vector<std::string> techniquesByTier(const std::string& tier);

}  // namespace flags
}  // namespace ksp

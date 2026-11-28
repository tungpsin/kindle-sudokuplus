// Generator: builds puzzles of a requested difficulty.
//
// A port of sudokuplus.koplugin/sudokuplus/core/generator.lua.
//
// The generator takes a solved board, removes its clues while the puzzle stays
// uniquely solvable and then rates the puzzle with the human techniques. A
// difficulty request is an exact match contract: the generator never
// substitutes a nearby tier.
//
// Every random decision goes through the injected PRNG, so a seed reproduces
// a puzzle exactly.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/prng.h"
#include "engine/techniques/propagator.h"

namespace ksp {

// The counters of a generation run.
struct GenerationMetrics {
    struct Attempts {
        long long started = 0;
    } attempts;
    struct Removals {
        long long tried = 0;
        long long accepted = 0;
        long long forced = 0;
    } removals;
    struct Uniqueness {
        long long calls = 0;
        long long nodes = 0;
        long long caps = 0;
    } uniqueness;
    struct Classification {
        long long calls = 0;
        long long capped = 0;
    } classification;
    PropagationMetrics aic;
};

struct GeneratorOptions {
    // The number of clues of a puzzle without a difficulty target.
    int clues = 30;
    // "none", "rotational180", "rotational90", "mirrorvertical",
    // "mirrorhorizontal" or "mirrordiagonal".
    std::string symmetry = "none";
    // The requested difficulty; empty means "no difficulty target".
    std::string difficulty;
    // The tier and the techniques of a custom difficulty.
    std::string targetTier;
    std::vector<std::string> requiredTechniques;
    uint32_t allowedTechniques = 0;
    bool hasAllowedTechniques = false;
    // How many attempts a difficulty request may take.
    int maxAttempts = 100;
    // The random source of the generation.
    Prng rng;
    // The seed of the generation: recorded so the puzzle can be reproduced.
    bool hasSeed = false;
    uint64_t seed = 0;
    // The metrics of the run (optional).
    GenerationMetrics* metrics = nullptr;
};

struct GeneratedGame {
    Board board;
    Board solution;
    std::string difficulty;
    std::string customTier;
    std::vector<std::string> customTechniques;
    uint32_t allowedTechniques = 0;
    bool hasAllowedTechniques = false;
    int clues = 0;
    bool hasSeed = false;
    uint64_t seed = 0;
    std::vector<std::string> techniques;
};

class Generator {
public:
    // Generates a puzzle and rates it. Returns false and fills `error` when
    // the generation failed.
    static bool generateGame(const GeneratorOptions& options, GeneratedGame* out, std::string* error);

    // Generates a puzzle without rating it.
    static bool generateBoard(const GeneratorOptions& options, Board* out, std::string* error);
};

}  // namespace ksp

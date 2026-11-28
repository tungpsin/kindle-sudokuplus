// The technique registry.
//
// The techniques run in a fixed order, strictly by ascending difficulty tier
// (a divergence from rustoku, documented in PLAN.md), so that a hint or a
// full solve prefers the simpler techniques.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ksp {

class Propagator;
struct SolvePath;

struct Technique {
    const char* id;
    uint32_t flags;
    // Applies the technique. Returns true when it changed something. The
    // optional status carries a diagnostic ("search_capped").
    bool (*apply)(Propagator* propagator, SolvePath* path, std::string* status);
};

const std::vector<Technique>& techniqueOrder();

// The individual techniques. Every one of them returns true when it changed
// something.
bool applyNakedSingles(Propagator* propagator, SolvePath* path, std::string* status);
bool applyHiddenSingles(Propagator* propagator, SolvePath* path, std::string* status);
bool applyLockedCandidates(Propagator* propagator, SolvePath* path, std::string* status);
bool applyNakedPairs(Propagator* propagator, SolvePath* path, std::string* status);
bool applyHiddenPairs(Propagator* propagator, SolvePath* path, std::string* status);
bool applyNakedTriples(Propagator* propagator, SolvePath* path, std::string* status);
bool applyHiddenTriples(Propagator* propagator, SolvePath* path, std::string* status);
bool applyXWing(Propagator* propagator, SolvePath* path, std::string* status);
bool applySkyscraper(Propagator* propagator, SolvePath* path, std::string* status);
bool applyXYWing(Propagator* propagator, SolvePath* path, std::string* status);
bool applyXYZWing(Propagator* propagator, SolvePath* path, std::string* status);
bool applyWWing(Propagator* propagator, SolvePath* path, std::string* status);
bool applyNakedQuads(Propagator* propagator, SolvePath* path, std::string* status);
bool applySwordfish(Propagator* propagator, SolvePath* path, std::string* status);
bool applyHiddenQuads(Propagator* propagator, SolvePath* path, std::string* status);
bool applyJellyfish(Propagator* propagator, SolvePath* path, std::string* status);
bool applyAic(Propagator* propagator, SolvePath* path, std::string* status);

}  // namespace ksp

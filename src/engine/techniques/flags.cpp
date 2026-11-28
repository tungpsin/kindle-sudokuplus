#include "engine/techniques/flags.h"

namespace ksp {
namespace flags {
namespace {

const std::vector<Technique> kTechniques = {
    {"naked_singles", "Naked Singles", kNakedSingles, "easy"},
    {"hidden_singles", "Hidden Singles", kHiddenSingles, "easy"},
    {"locked_candidates", "Locked Candidates", kLockedCandidates, "medium"},
    {"naked_pairs", "Naked Pairs", kNakedPairs, "medium"},
    {"hidden_pairs", "Hidden Pairs", kHiddenPairs, "hard"},
    {"naked_triples", "Naked Triples", kNakedTriples, "hard"},
    {"hidden_triples", "Hidden Triples", kHiddenTriples, "hard"},
    {"x_wing", "X-Wing", kXWing, "master"},
    {"swordfish", "Swordfish", kSwordfish, "master"},
    {"skyscraper", "Skyscraper", kSkyscraper, "master"},
    {"xy_wing", "XY-Wing", kXYWing, "master"},
    {"xyz_wing", "XYZ-Wing", kXYZWing, "master"},
    {"w_wing", "W-Wing", kWWing, "master"},
    {"naked_quads", "Naked Quads", kNakedQuads, "master"},
    {"x_chain", "X-Chain", kXChain, "expert"},
    {"xy_chain", "XY-Chain", kXYChain, "expert"},
    {"hidden_quads", "Hidden Quads", kHiddenQuads, "expert"},
    {"jellyfish", "Jellyfish", kJellyfish, "expert"},
    {"aic", "Alternating Inference Chain", kAlternatingInferenceChain, "expert"},
};

// The score table of the Lua reference (flags.TECHNIQUE_SCORES).
struct ScoreEntry {
    uint32_t flag;
    int score;
};

const ScoreEntry kScores[] = {
    {kNakedSingles, 10},          {kHiddenSingles, 12},      {kLockedCandidates, 40},
    {kNakedPairs, 50},            {kHiddenPairs, 60},        {kNakedTriples, 80},
    {kHiddenTriples, 100},        {kXWing, 120},             {kSkyscraper, 130},
    {kNakedQuads, 140},           {kWWing, 150},             {kXYWing, 160},
    {kXYZWing, 180},              {kSwordfish, 190},         {kHiddenQuads, 200},
    {kXChain, 220},               {kXYChain, 260},           {kJellyfish, 280},
    {kAlternatingInferenceChain, 300},
};

}  // namespace

const std::vector<Technique>& techniques() { return kTechniques; }

int count(uint32_t mask) {
    int result = 0;
    while (mask != 0) {
        mask &= mask - 1;
        ++result;
    }
    return result;
}

int lowestBit(uint32_t mask) {
    if (mask == 0) {
        return -1;
    }
    int index = 0;
    while ((mask & 1u) == 0) {
        mask >>= 1;
        ++index;
    }
    return index;
}

const char* difficulty(uint32_t mask) {
    if ((mask & kExpert) != 0) {
        return "expert";
    }
    if ((mask & kMaster) != 0) {
        return "master";
    }
    if ((mask & kHard) != 0) {
        return "hard";
    }
    if ((mask & kMedium) != 0) {
        return "medium";
    }
    return "easy";
}

int score(uint32_t mask) {
    if (mask == 0) {
        return 0;
    }
    int total = 0;
    for (const ScoreEntry& entry : kScores) {
        if ((mask & entry.flag) != 0) {
            total += entry.score;
        }
    }
    return total > 0 ? total : 10;
}

int difficultyPoint(uint32_t mask) {
    if (mask == 0) {
        return 0;
    }
    return lowestBit(mask) + 1;
}

uint32_t cumulativeTierFlags(const std::string& tier) {
    if (tier == "beginner" || tier == "easy") {
        return kEasy;
    }
    if (tier == "medium") {
        return kEasy | kMedium;
    }
    if (tier == "hard") {
        return kEasy | kMedium | kHard;
    }
    if (tier == "master") {
        return kEasy | kMedium | kHard | kMaster;
    }
    if (tier == "expert") {
        return kAll;
    }
    return 0;
}

std::vector<std::string> techniquesByTier(const std::string& tier) {
    if (tier == "medium") {
        return {"locked_candidates", "naked_pairs"};
    }
    if (tier == "hard") {
        return {"hidden_pairs", "naked_triples", "hidden_triples"};
    }
    if (tier == "master") {
        return {"x_wing", "swordfish", "skyscraper", "xy_wing", "xyz_wing", "w_wing", "naked_quads"};
    }
    if (tier == "expert") {
        return {"x_chain", "xy_chain", "aic", "jellyfish", "hidden_quads"};
    }
    return {};
}

}  // namespace flags
}  // namespace ksp

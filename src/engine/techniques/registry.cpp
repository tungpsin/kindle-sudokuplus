#include "engine/techniques/registry.h"

#include "engine/techniques/flags.h"

namespace ksp {

const std::vector<Technique>& techniqueOrder() {
    // The fixed order of the plugin: strictly by ascending difficulty tier,
    // so a hint or a full solve prefers the simpler techniques.
    static const std::vector<Technique> order = {
        {"naked_singles", flags::kNakedSingles, applyNakedSingles},
        {"hidden_singles", flags::kHiddenSingles, applyHiddenSingles},
        {"locked_candidates", flags::kLockedCandidates, applyLockedCandidates},
        {"naked_pairs", flags::kNakedPairs, applyNakedPairs},
        {"hidden_pairs", flags::kHiddenPairs, applyHiddenPairs},
        {"naked_triples", flags::kNakedTriples, applyNakedTriples},
        {"hidden_triples", flags::kHiddenTriples, applyHiddenTriples},
        {"x_wing", flags::kXWing, applyXWing},
        {"skyscraper", flags::kSkyscraper, applySkyscraper},
        {"xy_wing", flags::kXYWing, applyXYWing},
        {"xyz_wing", flags::kXYZWing, applyXYZWing},
        {"w_wing", flags::kWWing, applyWWing},
        {"naked_quads", flags::kNakedQuads, applyNakedQuads},
        {"swordfish", flags::kSwordfish, applySwordfish},
        {"hidden_quads", flags::kHiddenQuads, applyHiddenQuads},
        {"jellyfish", flags::kJellyfish, applyJellyfish},
        {"aic", flags::kAlternatingInferenceChain | flags::kXChain | flags::kXYChain, applyAic},
    };
    return order;
}

}  // namespace ksp

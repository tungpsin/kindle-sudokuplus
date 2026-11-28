#include "engine/solve_path.h"

#include <unordered_set>

#include "engine/techniques/flags.h"

namespace ksp {
namespace {

int difficultyRank(const std::string& difficulty) {
    if (difficulty == "beginner") {
        return 0;
    }
    if (difficulty == "easy") {
        return 1;
    }
    if (difficulty == "medium") {
        return 2;
    }
    if (difficulty == "hard") {
        return 3;
    }
    if (difficulty == "master") {
        return 4;
    }
    if (difficulty == "expert") {
        return 5;
    }
    return 0;
}

}  // namespace

void SolvePath::push(SolveStep step) {
    step.stepNumber = static_cast<int>(steps_.size());
    const bool continuesDeduction = step.pattern != nullptr && !steps_.empty() &&
                                    steps_.back().pattern == step.pattern &&
                                    steps_.back().flags == step.flags && steps_.back().type == step.type;
    step.deductionId = continuesDeduction ? steps_.back().deductionId : step.stepNumber;
    steps_.push_back(step);
}

SolveStep SolvePath::placementStep(int row, int col, int value, uint32_t flags, PatternPtr pattern) {
    SolveStep step;
    step.type = SolveStep::Type::Place;
    step.row = row;
    step.col = col;
    step.value = value;
    step.flags = flags;
    step.pattern = std::move(pattern);
    return step;
}

SolveStep SolvePath::eliminationStep(int row, int col, int value, uint32_t flags, PatternPtr pattern) {
    SolveStep step;
    step.type = SolveStep::Type::Elim;
    step.row = row;
    step.col = col;
    step.value = value;
    step.flags = flags;
    step.pattern = std::move(pattern);
    return step;
}

Classification classifyPath(const SolvePath& path, int clueCount) {
    Classification result;
    int hardestRank = -1;
    bool hasHardestStep = false;
    std::string peakDifficulty;
    uint32_t usedFlags = 0;
    std::unordered_set<int> scored;

    for (const SolveStep& step : path.steps()) {
        const uint32_t stepFlags = step.flags;
        if (step.type == SolveStep::Type::Place && stepFlags == 0) {
            result.requiresGuessing = true;
        }

        if (stepFlags != 0) {
            usedFlags |= stepFlags;
            const int deduction = step.deductionId;
            if (scored.find(deduction) == scored.end()) {
                scored.insert(deduction);
                result.score += flags::score(stepFlags);
                if (stepFlags != flags::kNakedSingles && stepFlags != flags::kHiddenSingles) {
                    ++result.nonSingleCount;
                }
            }

            const std::string difficulty = flags::difficulty(stepFlags);
            const int rank = difficultyRank(difficulty);
            if (rank > hardestRank || (rank == hardestRank && !hasHardestStep)) {
                hardestRank = rank;
                peakDifficulty = difficulty;
                result.hardestFlags = stepFlags;
                result.hardestStepNumber = step.stepNumber;
                hasHardestStep = true;
            }
        }
    }

    for (const flags::Technique& technique : flags::techniques()) {
        if ((usedFlags & technique.flag) != 0) {
            result.techniques.push_back(technique.id);
        }
    }

    if (peakDifficulty.empty() || peakDifficulty == "easy") {
        result.difficulty = clueCount >= 38 ? "beginner" : "easy";
    } else {
        result.difficulty = peakDifficulty;
    }

    result.hasHardestStep = hasHardestStep;

    return result;
}

}  // namespace ksp

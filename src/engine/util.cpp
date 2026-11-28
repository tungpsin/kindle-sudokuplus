#include "engine/util.h"

#include <cmath>
#include <cstdio>

#include "engine/techniques/flags.h"

namespace ksp {
namespace {

struct DifficultyEntry {
    const char* name;
    Difficulty difficulty;
};

const DifficultyEntry kDifficulties[] = {
    {"beginner", Difficulty::Beginner}, {"easy", Difficulty::Easy},   {"medium", Difficulty::Medium},
    {"hard", Difficulty::Hard},         {"master", Difficulty::Master}, {"expert", Difficulty::Expert},
    {"custom", Difficulty::Custom},
};

}  // namespace

bool difficultyFromName(const std::string& name, Difficulty* out) {
    for (const DifficultyEntry& entry : kDifficulties) {
        if (name == entry.name) {
            if (out) {
                *out = entry.difficulty;
            }
            return true;
        }
    }
    return false;
}

const char* difficultyName(Difficulty difficulty) {
    for (const DifficultyEntry& entry : kDifficulties) {
        if (entry.difficulty == difficulty) {
            return entry.name;
        }
    }
    return "custom";
}

bool isDifficultyName(const std::string& name) {
    Difficulty ignored = Difficulty::Custom;
    return difficultyFromName(name, &ignored);
}

std::string formatTime(double seconds) {
    if (!isFinite(seconds) || seconds < 0) {
        seconds = 0;
    }
    const double rounded = std::floor(seconds + 0.5);
    const long long total = static_cast<long long>(rounded);
    const long long hours = total / 3600;
    const long long minutes = (total % 3600) / 60;
    const long long secs = total % 60;

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%02lld:%02lld:%02lld", hours, minutes, secs);
    return buffer;
}

std::string formatSeed(uint64_t seed) {
    std::string digits = std::to_string(seed);
    std::string out;
    out.reserve(digits.size() + digits.size() / 4);
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && i % 4 == 0) {
            out.push_back(' ');
        }
        out.push_back(digits[i]);
    }
    return out;
}

Masks constraintMasksFor(const Board& board) {
    Masks masks;
    for (int i = 0; i < Board::kSize; ++i) {
        const uint8_t value = board.cells()[static_cast<size_t>(i)];
        if (value != 0) {
            const int row = i / 9;
            const int col = i % 9;
            masks.addNumber(row, col, value);
        }
    }
    return masks;
}

bool isFinite(double value) { return std::isfinite(value); }

bool isCustomTier(const std::string& tier) {
    return tier == "medium" || tier == "hard" || tier == "master" || tier == "expert";
}

bool validateCustomTierAndTechniques(const std::string& tier, const std::vector<std::string>& techniques,
                                      std::string* error, std::vector<std::string>* validated) {
    auto fail = [error](const char* message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (!isCustomTier(tier)) {
        return fail("custom_tier must be one of medium, hard, master, expert");
    }
    if (techniques.empty()) {
        return fail("custom_techniques must be a non-empty list of technique ids");
    }
    const std::vector<std::string> allowed = flags::techniquesByTier(tier);
    std::vector<std::string> result;
    for (const std::string& id : techniques) {
        bool found = false;
        for (const std::string& candidate : allowed) {
            if (candidate == id) {
                found = true;
                break;
            }
        }
        if (!found) {
            return fail("custom_techniques contains invalid technique id for tier");
        }
        result.push_back(id);
    }
    *validated = result;
    return true;
}

bool customAllowedTechniques(const std::string& tier, const std::vector<std::string>& techniques, uint32_t* allowed,
                             std::string* error, std::vector<std::string>* validated) {
    if (!validateCustomTierAndTechniques(tier, techniques, error, validated)) {
        return false;
    }
    std::string lowerTier;
    if (tier == "medium") {
        lowerTier = "easy";
    } else if (tier == "hard") {
        lowerTier = "medium";
    } else if (tier == "master") {
        lowerTier = "hard";
    } else {
        lowerTier = "master";
    }
    uint32_t mask = flags::cumulativeTierFlags(lowerTier);
    for (const std::string& id : *validated) {
        for (const flags::Technique& technique : flags::techniques()) {
            if (technique.id == id) {
                mask |= technique.flag;
                break;
            }
        }
    }
    *allowed = mask;
    return true;
}

}  // namespace ksp

#include "game/stats.h"

#include <algorithm>
#include <cmath>

#include "engine/util.h"

namespace ksp {
namespace {

bool isKnownStatus(const std::string& status) {
    return status == "in_progress" || status == "finished" || status == "give_up" || status == "abandoned";
}

bool sameStrings(const std::vector<std::string>& a, const std::vector<std::string>& b) { return a == b; }

}  // namespace

Stats::Stats() {}

StatsEntry* Stats::findEntry(long long id) {
    for (StatsEntry& entry : games_) {
        if (entry.hasId && entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

const StatsEntry* Stats::findEntry(long long id) const {
    for (const StatsEntry& entry : games_) {
        if (entry.hasId && entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

void Stats::advanceNextId(long long id) {
    if (nextId_ <= id) {
        nextId_ = id + 1;
    }
}

long long Stats::reserveId() {
    long long id = nextId_;
    while (findEntry(id) != nullptr) {
        ++id;
    }
    nextId_ = id + 1;
    return id;
}

bool Stats::sameGame(const StatsEntry& first, const StatsEntry& second) {
    return first.hasId == second.hasId && first.id == second.id && first.hasSeed == second.hasSeed &&
           first.seed == second.seed && first.difficulty == second.difficulty &&
           first.hasStartedAt == second.hasStartedAt && first.startedAt == second.startedAt &&
           first.puzzle == second.puzzle && first.solution == second.solution;
}

bool Stats::sameRecord(const StatsEntry& first, const StatsEntry& second) {
    return first.status == second.status && first.hasId == second.hasId && first.id == second.id &&
           first.hasSeed == second.hasSeed && first.seed == second.seed && first.difficulty == second.difficulty &&
           first.customTier == second.customTier && sameStrings(first.customTechniques, second.customTechniques) &&
           first.duration == second.duration && sameStrings(first.hints, second.hints) &&
           first.mistakes == second.mistakes && first.checkErrors == second.checkErrors &&
           first.hasStartedAt == second.hasStartedAt && first.startedAt == second.startedAt &&
           first.hasEndedAt == second.hasEndedAt && first.endedAt == second.endedAt && first.moves == second.moves &&
           first.filled == second.filled && first.correct == second.correct && first.puzzle == second.puzzle &&
           first.solution == second.solution && first.board == second.board &&
           first.hasTechniques == second.hasTechniques && sameStrings(first.techniques, second.techniques);
}

bool Stats::validateRecord(const StatsEntry& record, StatsEntry* out, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (!isKnownStatus(record.status)) {
        return fail("record status must be one of in_progress, finished, give_up, abandoned");
    }
    if (!isDifficultyName(record.difficulty)) {
        return fail("record difficulty must be one of beginner, easy, medium, hard, master, expert, custom");
    }

    StatsEntry normalized = record;
    if (record.difficulty == "custom") {
        std::vector<std::string> validated;
        std::string validationError;
        if (!validateCustomTierAndTechniques(record.customTier, record.customTechniques, &validationError,
                                             &validated)) {
            return fail(validationError);
        }
        normalized.customTechniques = validated;
    } else if (!record.customTier.empty() || !record.customTechniques.empty()) {
        return fail("non-custom record must not specify custom_tier or custom_techniques");
    }
    if (!isFinite(record.duration) || record.duration < 0) {
        return fail("record duration must be a non-negative number");
    }
    for (const std::string& hint : record.hints) {
        if (hint.empty()) {
            return fail("record hints must list valid technique id strings");
        }
    }
    for (const std::string& technique : record.techniques) {
        if (technique.empty()) {
            return fail("record techniques must list valid technique id strings");
        }
    }
    *out = normalized;
    return true;
}

bool Stats::reconcileId(const StatsEntry& record, long long* id, bool* reassigned, std::string* error) {
    *reassigned = false;
    if (!record.hasId && !record.hasStartedAt) {
        // A record without an id and without a start: nothing to reconcile.
        StatsEntry normalized;
        if (!validateRecord(record, &normalized, error)) {
            return false;
        }
        *id = reserveId();
        *reassigned = true;
        return true;
    }
    if (record.hasId && !record.hasStartedAt) {
        if (findEntry(record.id) != nullptr) {
            *id = reserveId();
            *reassigned = true;
            return true;
        }
        advanceNextId(record.id);
        *id = record.id;
        return true;
    }

    StatsEntry normalized;
    if (!validateRecord(record, &normalized, error)) {
        return false;
    }
    if (!normalized.hasId) {
        if (error) {
            *error = "continued game needs an id";
        }
        return false;
    }

    const StatsEntry* existing = findEntry(normalized.id);
    if (existing == nullptr) {
        advanceNextId(normalized.id);
        *id = normalized.id;
        return true;
    }
    if (existing->status == "in_progress" && sameGame(*existing, normalized)) {
        advanceNextId(normalized.id);
        *id = normalized.id;
        return true;
    }
    *id = reserveId();
    *reassigned = true;
    return true;
}

void Stats::appendCapped(const StatsEntry& entry) {
    games_.push_back(entry);
    if (games_.size() <= kMaxGames) {
        return;
    }
    for (size_t index = 0; index < games_.size(); ++index) {
        if (games_[index].status != "in_progress") {
            games_.erase(games_.begin() + static_cast<long>(index));
            return;
        }
    }
    games_.erase(games_.begin());
}

bool Stats::track(const StatsEntry& record, std::string* error) {
    StatsEntry normalized;
    if (!validateRecord(record, &normalized, error)) {
        return false;
    }
    if (!normalized.hasId) {
        if (error) {
            *error = "tracked game needs an id";
        }
        return false;
    }
    if (normalized.status != "in_progress") {
        if (error) {
            *error = "track requires an in_progress record";
        }
        return false;
    }

    StatsEntry* entry = findEntry(normalized.id);
    if (entry != nullptr) {
        if (entry->status != "in_progress") {
            if (error) {
                *error = "game is already finished";
            }
            return false;
        }
        if (!sameGame(*entry, normalized)) {
            if (error) {
                *error = "game id belongs to a different game";
            }
            return false;
        }
        entry->difficulty = normalized.difficulty;
        entry->duration = normalized.duration;
        entry->hints = normalized.hints;
        entry->mistakes = normalized.mistakes;
        entry->checkErrors = normalized.checkErrors;
        entry->moves = normalized.moves;
        entry->filled = normalized.filled;
        entry->correct = normalized.correct;
        entry->board = normalized.board;
        entry->hasSeed = normalized.hasSeed;
        entry->seed = normalized.seed;
        if (!normalized.customTier.empty()) {
            entry->customTier = normalized.customTier;
        }
        if (!normalized.customTechniques.empty()) {
            entry->customTechniques = normalized.customTechniques;
        }
        if (normalized.hasTechniques) {
            entry->hasTechniques = true;
            entry->techniques = normalized.techniques;
        }
        if (!entry->hasStartedAt && normalized.hasStartedAt) {
            entry->hasStartedAt = true;
            entry->startedAt = normalized.startedAt;
        }
    } else {
        for (const StatsEntry& existing : games_) {
            if (existing.status == "in_progress") {
                if (error) {
                    *error = "another game is already in progress";
                }
                return false;
            }
        }
        normalized.status = "in_progress";
        appendCapped(normalized);
    }
    advanceNextId(normalized.id);
    return true;
}

bool Stats::add(const StatsEntry& record, std::string* error) {
    StatsEntry normalized;
    if (!validateRecord(record, &normalized, error)) {
        return false;
    }
    if (normalized.status != "finished" && normalized.status != "give_up") {
        if (error) {
            *error = "add requires a finished or give_up record";
        }
        return false;
    }

    StatsEntry* entry = normalized.hasId ? findEntry(normalized.id) : nullptr;
    if (entry != nullptr) {
        if (entry->status != "in_progress") {
            if (sameRecord(*entry, normalized)) {
                return true;
            }
            if (entry->status == normalized.status && sameGame(*entry, normalized)) {
                if (error) {
                    *error = "game id belongs to a conflicting terminal record";
                }
                return false;
            }
            if (error) {
                *error = "game id belongs to a different game";
            }
            return false;
        }
        if (!sameGame(*entry, normalized)) {
            if (error) {
                *error = "game id belongs to a different game";
            }
            return false;
        }
        entry->difficulty = normalized.difficulty;
        entry->duration = normalized.duration;
        entry->hints = normalized.hints;
        entry->mistakes = normalized.mistakes;
        entry->checkErrors = normalized.checkErrors;
        entry->moves = normalized.moves;
        entry->filled = normalized.filled;
        entry->correct = normalized.correct;
        entry->board = normalized.board;
        entry->hasSeed = normalized.hasSeed;
        entry->seed = normalized.seed;
        if (!normalized.customTier.empty()) {
            entry->customTier = normalized.customTier;
        }
        if (!normalized.customTechniques.empty()) {
            entry->customTechniques = normalized.customTechniques;
        }
        if (normalized.hasTechniques) {
            entry->hasTechniques = true;
            entry->techniques = normalized.techniques;
        }
        if (!entry->hasStartedAt && normalized.hasStartedAt) {
            entry->hasStartedAt = true;
            entry->startedAt = normalized.startedAt;
        }
        entry->status = normalized.status;
        entry->hasEndedAt = normalized.hasEndedAt;
        entry->endedAt = normalized.endedAt;
    } else if (normalized.hasStartedAt) {
        appendCapped(normalized);
    } else {
        return false;
    }

    advanceNextId(normalized.id);
    // Streak: a hint free win extends it; hint used wins, give ups and
    // abandons reset it.
    if (normalized.status == "finished" && normalized.hints.empty()) {
        ++streak_;
        if (streak_ > bestStreak_) {
            bestStreak_ = streak_;
        }
    } else {
        streak_ = 0;
    }
    return true;
}

bool Stats::abandon(long long id, double endedAt, const StatsEntry* record, std::string* error) {
    if (!isFinite(endedAt) || endedAt < 0) {
        if (error) {
            *error = "ended_at must be a non-negative number";
        }
        return false;
    }
    StatsEntry* entry = findEntry(id);
    if (entry == nullptr) {
        if (error) {
            *error = "no tracked game with that id";
        }
        return false;
    }
    if (record != nullptr) {
        StatsEntry normalized;
        if (!validateRecord(*record, &normalized, error)) {
            return false;
        }
        if (!sameGame(*entry, normalized)) {
            if (error) {
                *error = "game id belongs to a different game";
            }
            return false;
        }
    }
    if (entry->status != "in_progress") {
        if (entry->status == "abandoned") {
            return true;
        }
        if (error) {
            *error = "game is already finished";
        }
        return false;
    }
    entry->status = "abandoned";
    entry->hasEndedAt = true;
    entry->endedAt = endedAt;
    streak_ = 0;
    return true;
}

void Stats::abandonInProgress(double endedAt) {
    for (StatsEntry& entry : games_) {
        if (entry.status == "in_progress") {
            entry.status = "abandoned";
            entry.hasEndedAt = true;
            entry.endedAt = endedAt;
            streak_ = 0;
        }
    }
}

bool Stats::dropInProgress(long long id, const StatsEntry* record, std::string* error) {
    for (size_t index = 0; index < games_.size(); ++index) {
        StatsEntry& entry = games_[index];
        if (entry.hasId && entry.id == id && entry.status == "in_progress") {
            if (record != nullptr) {
                StatsEntry normalized;
                if (!validateRecord(*record, &normalized, error)) {
                    return false;
                }
                if (!sameGame(entry, normalized)) {
                    if (error) {
                        *error = "game id belongs to a different game";
                    }
                    return false;
                }
            }
            games_.erase(games_.begin() + static_cast<long>(index));
            return true;
        }
    }
    return true;
}

std::vector<StatsEntry> Stats::list() const {
    std::vector<StatsEntry> result;
    result.reserve(games_.size());
    for (size_t index = games_.size(); index > 0; --index) {
        result.push_back(games_[index - 1]);
    }
    return result;
}

StatsSummary Stats::summary() const {
    StatsSummary summary;
    summary.gamesStarted = static_cast<long long>(games_.size());
    summary.gamesPlayed = summary.gamesStarted;

    double movesSum = 0;
    double finishedSum = 0;
    double finishedBest = 0;
    bool hasFinishedBest = false;
    long long finishedWithTime = 0;
    double mistakesSum = 0;
    double checkErrorsSum = 0;

    struct Bucket {
        long long finished = 0;
        long long givenUp = 0;
        double sum = 0;
        double best = 0;
        bool hasBest = false;
        double mistakesSum = 0;
    };
    std::map<std::string, Bucket> buckets;

    for (const StatsEntry& entry : games_) {
        summary.totalPlaytime += entry.duration;
        movesSum += entry.moves;
        if (entry.status != "in_progress") {
            for (const std::string& technique : entry.hints) {
                ++summary.hintsPerTechnique[technique];
            }
        }

        if (entry.status == "finished") {
            ++summary.finishedCount;
            finishedSum += entry.duration;
            if (!hasFinishedBest || entry.duration < finishedBest) {
                finishedBest = entry.duration;
                hasFinishedBest = true;
            }
            ++finishedWithTime;
            mistakesSum += entry.mistakes;
            checkErrorsSum += entry.checkErrors;
        } else if (entry.status == "give_up") {
            ++summary.givenUpCount;
            mistakesSum += entry.mistakes;
            checkErrorsSum += entry.checkErrors;
        } else if (entry.status == "abandoned") {
            ++summary.abandonedCount;
        } else {
            ++summary.inProgressCount;
        }

        Bucket& bucket = buckets[entry.difficulty];
        if (entry.status == "finished") {
            ++bucket.finished;
            bucket.sum += entry.duration;
            if (!bucket.hasBest || entry.duration < bucket.best) {
                bucket.best = entry.duration;
                bucket.hasBest = true;
            }
            bucket.mistakesSum += entry.mistakes;
        } else if (entry.status == "give_up") {
            ++bucket.givenUp;
        }
    }

    for (const auto& item : buckets) {
        const Bucket& bucket = item.second;
        summary.perDifficultyCount[item.first] = bucket.finished;
        summary.perDifficultyGivenUp[item.first] = bucket.givenUp;
        if (bucket.finished > 0) {
            summary.perDifficultyHasAvgDuration[item.first] = true;
            summary.perDifficultyAvgDuration[item.first] = bucket.sum / bucket.finished;
            summary.perDifficultyHasBestDuration[item.first] = bucket.hasBest;
            summary.perDifficultyBestDuration[item.first] = bucket.best;
            summary.perDifficultyHasAvgMistakes[item.first] = true;
            summary.perDifficultyAvgMistakes[item.first] = bucket.mistakesSum / bucket.finished;
        }
    }

    for (const auto& item : summary.hintsPerTechnique) {
        if (!summary.hasMostMissed || item.second > summary.mostMissedCount) {
            summary.hasMostMissed = true;
            summary.mostMissedTechnique = item.first;
            summary.mostMissedCount = item.second;
        }
    }

    summary.completionRate =
        summary.gamesStarted > 0 ? static_cast<double>(summary.finishedCount) / summary.gamesStarted : 0;
    const long long played = summary.finishedCount + summary.givenUpCount;
    summary.winRate = played > 0 ? static_cast<double>(summary.finishedCount) / played : 0;
    summary.completed = summary.finishedCount + summary.givenUpCount;
    if (finishedWithTime > 0) {
        summary.hasAvgDuration = true;
        summary.avgDuration = finishedSum / finishedWithTime;
        summary.hasBestDuration = hasFinishedBest;
        summary.bestDuration = finishedBest;
    }
    if (summary.completed > 0) {
        summary.hasAvgMistakes = true;
        summary.avgMistakes = mistakesSum / summary.completed;
    }
    summary.totalMistakes = static_cast<long long>(mistakesSum);
    summary.totalCheckErrors = static_cast<long long>(checkErrorsSum);
    if (summary.gamesStarted > 0) {
        summary.hasAvgMoves = true;
        summary.avgMoves = movesSum / summary.gamesStarted;
    }
    summary.streak = streak_;
    summary.bestStreak = bestStreak_;
    return summary;
}

StatsEntry Stats::entryFromRecord(const GameRecord& record) {
    StatsEntry entry;
    entry.status = record.status;
    entry.hasId = record.hasId;
    entry.id = record.id;
    entry.hasSeed = record.hasSeed;
    entry.seed = record.seed;
    entry.difficulty = record.difficulty;
    entry.customTier = record.customTier;
    entry.customTechniques = record.customTechniques;
    entry.duration = record.duration;
    entry.hints = record.hints;
    entry.mistakes = record.mistakes;
    entry.checkErrors = record.checkErrors;
    entry.hasStartedAt = record.hasStartedAt;
    entry.startedAt = record.startedAt;
    entry.hasEndedAt = record.hasEndedAt;
    entry.endedAt = record.endedAt;
    entry.moves = record.moves;
    entry.filled = record.filled;
    entry.correct = record.correct;
    entry.puzzle = record.puzzle;
    entry.solution = record.solution;
    entry.board = record.board;
    entry.hasTechniques = !record.techniques.empty();
    entry.techniques = record.techniques;
    return entry;
}

JsonValue Stats::toJson() const {
    JsonValue value = json::makeObject();
    json::set(&value, "version", json::makeInt(kVersion));
    json::set(&value, "streak", json::makeInt(streak_));
    json::set(&value, "best_streak", json::makeInt(bestStreak_));
    json::set(&value, "next_id", json::makeInt(nextId_));
    JsonValue games = json::makeArray();
    for (const StatsEntry& entry : games_) {
        JsonValue item = json::makeObject();
        json::set(&item, "status", json::makeString(entry.status));
        if (entry.hasId) {
            json::set(&item, "id", json::makeInt(entry.id));
        }
        if (entry.hasSeed) {
            json::set(&item, "seed", json::makeInt(static_cast<long long>(entry.seed)));
        }
        json::set(&item, "difficulty", json::makeString(entry.difficulty));
        if (!entry.customTier.empty()) {
            json::set(&item, "custom_tier", json::makeString(entry.customTier));
        }
        if (!entry.customTechniques.empty()) {
            JsonValue techniques = json::makeArray();
            for (const std::string& technique : entry.customTechniques) {
                techniques.arrayValue.push_back(json::makeString(technique));
            }
            json::set(&item, "custom_techniques", techniques);
        }
        json::set(&item, "duration", json::makeDouble(entry.duration));
        JsonValue hints = json::makeArray();
        for (const std::string& hint : entry.hints) {
            hints.arrayValue.push_back(json::makeString(hint));
        }
        json::set(&item, "hints", hints);
        json::set(&item, "mistakes", json::makeInt(entry.mistakes));
        json::set(&item, "check_errors", json::makeInt(entry.checkErrors));
        if (entry.hasStartedAt) {
            json::set(&item, "started_at", json::makeDouble(entry.startedAt));
        }
        if (entry.hasEndedAt) {
            json::set(&item, "ended_at", json::makeDouble(entry.endedAt));
        }
        json::set(&item, "moves", json::makeInt(entry.moves));
        json::set(&item, "filled", json::makeInt(entry.filled));
        json::set(&item, "correct", json::makeInt(entry.correct));
        json::set(&item, "puzzle", json::makeString(entry.puzzle));
        json::set(&item, "solution", json::makeString(entry.solution));
        json::set(&item, "board", json::makeString(entry.board));
        if (entry.hasTechniques) {
            JsonValue techniques = json::makeArray();
            for (const std::string& technique : entry.techniques) {
                techniques.arrayValue.push_back(json::makeString(technique));
            }
            json::set(&item, "techniques", techniques);
        }
        games.arrayValue.push_back(item);
    }
    json::set(&value, "games", games);
    return value;
}

bool Stats::fromJson(const JsonValue& data, Stats* out, std::string* error) {
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };

    long long version = 0;
    if (!json::readInt(data, "version", &version) || version != kVersion) {
        return fail("unsupported stats version: " + std::to_string(version));
    }
    long long streak = 0;
    if (!json::readInt(data, "streak", &streak) || streak < 0) {
        return fail("invalid streak");
    }
    long long bestStreak = 0;
    if (!json::readInt(data, "best_streak", &bestStreak) || bestStreak < 0 || bestStreak < streak) {
        return fail("invalid best_streak");
    }
    long long nextId = 0;
    if (!json::readInt(data, "next_id", &nextId) || nextId < 1) {
        return fail("invalid next_id");
    }
    const JsonValue* games = json::find(data, "games");
    if (games == nullptr || games->type != JsonValue::Type::Array) {
        return fail("games must be a table");
    }

    Stats stats;
    stats.streak_ = streak;
    stats.bestStreak_ = bestStreak;
    stats.nextId_ = nextId;

    long long maxId = 0;
    for (const JsonValue& item : games->arrayValue) {
        StatsEntry entry;
        const JsonValue* status = json::find(item, "status");
        if (status == nullptr || status->type != JsonValue::Type::String) {
            return fail("record status must be one of in_progress, finished, give_up, abandoned");
        }
        entry.status = status->stringValue;
        const JsonValue* id = json::find(item, "id");
        if (id != nullptr) {
            long long value = 0;
            if (!json::asInt(*id, &value) || value < 0) {
                return fail("record id must be a non-negative integer");
            }
            entry.hasId = true;
            entry.id = value;
        }
        const JsonValue* seed = json::find(item, "seed");
        if (seed != nullptr) {
            long long value = 0;
            if (!json::asInt(*seed, &value) || value < 0) {
                return fail("record seed must be a non-negative integer");
            }
            entry.hasSeed = true;
            entry.seed = static_cast<uint64_t>(value);
        }
        const JsonValue* difficulty = json::find(item, "difficulty");
        if (difficulty == nullptr || difficulty->type != JsonValue::Type::String ||
            !isDifficultyName(difficulty->stringValue)) {
            return fail("record difficulty must be one of beginner, easy, medium, hard, master, expert, custom");
        }
        entry.difficulty = difficulty->stringValue;
        const JsonValue* customTier = json::find(item, "custom_tier");
        if (customTier != nullptr && customTier->type == JsonValue::Type::String) {
            entry.customTier = customTier->stringValue;
        }
        const JsonValue* customTechniques = json::find(item, "custom_techniques");
        if (customTechniques != nullptr && customTechniques->type == JsonValue::Type::Array) {
            for (const JsonValue& technique : customTechniques->arrayValue) {
                if (technique.type != JsonValue::Type::String || technique.stringValue.empty()) {
                    return fail("record hints must list valid technique id strings");
                }
                entry.customTechniques.push_back(technique.stringValue);
            }
        }
        const JsonValue* duration = json::find(item, "duration");
        if (duration == nullptr || !json::asDouble(*duration, &entry.duration) || !isFinite(entry.duration) ||
            entry.duration < 0) {
            return fail("record duration must be a non-negative number");
        }
        const JsonValue* hints = json::find(item, "hints");
        if (hints == nullptr || hints->type != JsonValue::Type::Array) {
            return fail("record hints must be a list of technique ids");
        }
        for (const JsonValue& hint : hints->arrayValue) {
            if (hint.type != JsonValue::Type::String || hint.stringValue.empty()) {
                return fail("record hints must list valid technique id strings");
            }
            entry.hints.push_back(hint.stringValue);
        }
        const JsonValue* mistakes = json::find(item, "mistakes");
        if (mistakes != nullptr) {
            long long value = 0;
            if (!json::asInt(*mistakes, &value) || value < 0) {
                return fail("record mistakes must be a non-negative integer");
            }
            entry.mistakes = static_cast<int>(value);
        }
        const JsonValue* checkErrors = json::find(item, "check_errors");
        if (checkErrors != nullptr) {
            long long value = 0;
            if (!json::asInt(*checkErrors, &value) || value < 0) {
                return fail("record check_errors must be a non-negative integer");
            }
            entry.checkErrors = static_cast<int>(value);
        }
        const JsonValue* startedAt = json::find(item, "started_at");
        if (startedAt != nullptr) {
            if (!json::asDouble(*startedAt, &entry.startedAt) || !isFinite(entry.startedAt)) {
                return fail("record started_at must be a number");
            }
            entry.hasStartedAt = true;
        }
        const JsonValue* endedAt = json::find(item, "ended_at");
        if (endedAt != nullptr) {
            if (!json::asDouble(*endedAt, &entry.endedAt) || !isFinite(entry.endedAt)) {
                return fail("record ended_at must be a number");
            }
            entry.hasEndedAt = true;
        }
        const JsonValue* moves = json::find(item, "moves");
        if (moves != nullptr) {
            long long value = 0;
            if (!json::asInt(*moves, &value) || value < 0) {
                return fail("record moves must be a non-negative integer");
            }
            entry.moves = static_cast<int>(value);
        }
        const JsonValue* filled = json::find(item, "filled");
        if (filled != nullptr) {
            long long value = 0;
            if (!json::asInt(*filled, &value) || value < 0) {
                return fail("record filled must be a non-negative integer");
            }
            entry.filled = static_cast<int>(value);
        }
        const JsonValue* correct = json::find(item, "correct");
        if (correct != nullptr) {
            long long value = 0;
            if (!json::asInt(*correct, &value) || value < 0) {
                return fail("record correct must be a non-negative integer");
            }
            entry.correct = static_cast<int>(value);
        }
        const JsonValue* techniques = json::find(item, "techniques");
        if (techniques != nullptr) {
            if (techniques->type != JsonValue::Type::Array) {
                return fail("record techniques must be a list of technique ids");
            }
            for (const JsonValue& technique : techniques->arrayValue) {
                if (technique.type != JsonValue::Type::String || technique.stringValue.empty()) {
                    return fail("record techniques must list valid technique id strings");
                }
                entry.techniques.push_back(technique.stringValue);
            }
            entry.hasTechniques = true;
        }
        const JsonValue* puzzle = json::find(item, "puzzle");
        if (puzzle != nullptr) {
            if (puzzle->type != JsonValue::Type::String || puzzle->stringValue.size() != 81) {
                return fail("record puzzle must be an 81-character board string");
            }
            entry.puzzle = puzzle->stringValue;
        }
        const JsonValue* solution = json::find(item, "solution");
        if (solution != nullptr) {
            if (solution->type != JsonValue::Type::String || solution->stringValue.size() != 81) {
                return fail("record solution must be an 81-character board string");
            }
            entry.solution = solution->stringValue;
        }
        const JsonValue* board = json::find(item, "board");
        if (board != nullptr) {
            if (board->type != JsonValue::Type::String || board->stringValue.size() != 81) {
                return fail("record board must be an 81-character board string");
            }
            entry.board = board->stringValue;
        }

        if (entry.hasId && entry.id > maxId) {
            maxId = entry.id;
        }
        stats.appendCapped(entry);
    }

    // The log keying assumes a single live game and unique ids.
    long long inProgressCount = 0;
    for (size_t index = 0; index < stats.games_.size(); ++index) {
        for (size_t other = index + 1; other < stats.games_.size(); ++other) {
            if (stats.games_[index].hasId && stats.games_[other].hasId &&
                stats.games_[index].id == stats.games_[other].id) {
                return fail("duplicate game id");
            }
        }
        if (stats.games_[index].status == "in_progress") {
            ++inProgressCount;
        }
    }
    if (inProgressCount > 1) {
        return fail("multiple in-progress games");
    }
    stats.advanceNextId(maxId);

    *out = stats;
    return true;
}

}  // namespace ksp

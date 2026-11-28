// The game log and the statistics.
//
// A port of sudokuplus.koplugin/sudokuplus/stats.lua.
//
// The statistics file keeps the last 200 games: the live game, the finished
// games and the streaks. The format is the plugin's version 2, so the file
// can be shared with the KOReader plugin.

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/game_state.h"
#include "game/json.h"

namespace ksp {

// One game of the log.
struct StatsEntry {
    std::string status;  // "in_progress", "finished", "give_up" or "abandoned"
    bool hasId = false;
    long long id = 0;
    bool hasSeed = false;
    uint64_t seed = 0;
    std::string difficulty;
    std::string customTier;
    std::vector<std::string> customTechniques;
    double duration = 0;
    std::vector<std::string> hints;
    int mistakes = 0;
    int checkErrors = 0;
    bool hasStartedAt = false;
    double startedAt = 0;
    bool hasEndedAt = false;
    double endedAt = 0;
    int moves = 0;
    int filled = 0;
    int correct = 0;
    std::string puzzle;
    std::string solution;
    std::string board;
    bool hasTechniques = false;
    std::vector<std::string> techniques;
};

// The counters of the statistics.
struct StatsSummary {
    long long gamesStarted = 0;
    long long gamesPlayed = 0;
    long long finishedCount = 0;
    long long givenUpCount = 0;
    long long abandonedCount = 0;
    long long inProgressCount = 0;
    double completionRate = 0;
    double winRate = 0;
    double totalPlaytime = 0;
    long long completed = 0;
    bool hasAvgDuration = false;
    double avgDuration = 0;
    bool hasBestDuration = false;
    double bestDuration = 0;
    bool hasAvgMistakes = false;
    double avgMistakes = 0;
    long long totalMistakes = 0;
    long long totalCheckErrors = 0;
    bool hasAvgMoves = false;
    double avgMoves = 0;
    long long streak = 0;
    long long bestStreak = 0;
    std::map<std::string, long long> perDifficultyCount;
    std::map<std::string, long long> perDifficultyGivenUp;
    std::map<std::string, bool> perDifficultyHasAvgDuration;
    std::map<std::string, double> perDifficultyAvgDuration;
    std::map<std::string, bool> perDifficultyHasBestDuration;
    std::map<std::string, double> perDifficultyBestDuration;
    std::map<std::string, bool> perDifficultyHasAvgMistakes;
    std::map<std::string, double> perDifficultyAvgMistakes;
    std::map<std::string, long long> hintsPerTechnique;
    bool hasMostMissed = false;
    std::string mostMissedTechnique;
    long long mostMissedCount = 0;
};

class Stats {
public:
    static constexpr int kVersion = 2;
    static constexpr size_t kMaxGames = 200;

    Stats();

    // Hands out the next unique game log id.
    long long reserveId();

    // Finds the id of a continued game: a new id when the old one belongs to
    // another game.
    bool reconcileId(const StatsEntry& record, long long* id, bool* reassigned, std::string* error);

    // Creates or updates the live entry of a game.
    bool track(const StatsEntry& record, std::string* error);

    // Finalizes a game as finished or given up.
    bool add(const StatsEntry& record, std::string* error);

    // Marks a started game abandoned.
    bool abandon(long long id, double endedAt, const StatsEntry* record, std::string* error);

    // Retires every live entry.
    void abandonInProgress(double endedAt);

    // Removes the live entry of a game.
    bool dropInProgress(long long id, const StatsEntry* record, std::string* error);

    // The games of the log, newest first.
    std::vector<StatsEntry> list() const;

    StatsSummary summary() const;

    long long streak() const { return streak_; }
    long long bestStreak() const { return bestStreak_; }

    JsonValue toJson() const;
    static bool fromJson(const JsonValue& data, Stats* out, std::string* error);

    // Builds a log entry from a game record.
    static StatsEntry entryFromRecord(const GameRecord& record);

private:
    StatsEntry* findEntry(long long id);
    const StatsEntry* findEntry(long long id) const;
    void advanceNextId(long long id);
    void appendCapped(const StatsEntry& entry);
    static bool sameGame(const StatsEntry& first, const StatsEntry& second);
    static bool sameRecord(const StatsEntry& first, const StatsEntry& second);
    static bool validateRecord(const StatsEntry& record, StatsEntry* out, std::string* error);

    long long streak_ = 0;
    long long bestStreak_ = 0;
    long long nextId_ = 1;
    std::vector<StatsEntry> games_;
};

}  // namespace ksp

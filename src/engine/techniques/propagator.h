// Propagator: applies the human solving techniques to a board.
//
// A port of sudokuplus.koplugin/sudokuplus/core/techniques/propagator.lua.
//
// The propagator owns the board, the constraint masks and the candidate grid
// while it works; the caller keeps the ownership. Every technique that finds
// something records its deductions in the solve path, so the path explains
// how a board was solved.
//
// The techniques run in a fixed order, strictly by ascending difficulty tier,
// so that a hint or a full solve prefers the simpler techniques.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/candidates.h"
#include "engine/masks.h"
#include "engine/solve_path.h"
#include "engine/techniques/units.h"

namespace ksp {

// The counters of the propagation work. The generator collects them.
struct PropagationMetrics {
    long long calls = 0;
    long long expansions = 0;
    long long caps = 0;
    long long maxLiveQueue = 0;
};

// The budgets of the propagation work.
struct PropagatorOptions {
    int aicMaxDepth = -1;
    int aicMaxExpansions = -1;
    PropagationMetrics* metrics = nullptr;
};

class Propagator {
public:
    using Options = PropagatorOptions;

    Propagator(Board* board, Masks* masks, CandidateGrid* candidates, CandidateTrail* trail, uint32_t techniques,
               Options options = Options());

    bool isEmpty(int row, int col) const { return board_->isEmpty(row, col); }
    uint16_t cand(int row, int col) const { return candidates_->get(row, col); }
    uint32_t techniques() const { return techniques_; }

    Board* board() const { return board_; }
    Masks* masks() const { return masks_; }
    CandidateGrid* candidates() const { return candidates_; }

    // The empty cells that the placement of a digit affects.
    int countAffectedCells(int row, int col) const;
    // The peer candidates that the placement of a digit removes.
    int countCandidatesEliminated(int row, int col, int value) const;

    // Places a digit and updates the candidates. Returns false when the
    // placement is not allowed.
    bool placeAndUpdate(int row, int col, int value, uint32_t techniqueFlags, SolvePath* path, PatternPtr pattern);

    // Removes one candidate from a cell.
    bool eliminateCandidate(int row, int col, uint16_t candidateBit, uint32_t techniqueFlags, SolvePath* path,
                            PatternPtr pattern);

    // Removes several candidates from a cell.
    bool eliminateMultipleCandidates(int row, int col, uint16_t eliminationMask, uint32_t techniqueFlags,
                                     SolvePath* path, PatternPtr pattern);

    // Undoes everything the propagator did since the checkpoint.
    void rollback(SolvePath* path, size_t initialPathLength);

    // Runs the enabled techniques until nothing changes any more (or until
    // one change happened, when `stopAfterChange` is set). Returns false when
    // the propagation ran into a dead end and was rolled back.
    bool propagateConstraints(SolvePath* path, size_t initialPathLength, bool stopAfterChange = false);

    // The status of the last pass ("search_capped" when a technique hit its
    // budget).
    const std::string& searchStatus() const { return searchStatus_; }

    int aicMaxDepth() const { return options_.aicMaxDepth; }
    int aicMaxExpansions() const { return options_.aicMaxExpansions; }

    PropagationMetrics& metrics() { return *metrics_; }
    const PropagationMetrics& metrics() const { return *metrics_; }

private:
    bool hasDeadEnd() const;
    bool unitHasDeadEnd(const units::Cell* cells, size_t count, uint16_t used) const;

    Board* board_ = nullptr;
    Masks* masks_ = nullptr;
    CandidateGrid* candidates_ = nullptr;
    CandidateTrail* trail_ = nullptr;
    uint32_t techniques_ = 0;
    Options options_;
    std::string searchStatus_;
    PropagationMetrics ownMetrics_;
    PropagationMetrics* metrics_ = nullptr;

    // The trail marker of every step the propagator pushed, so a rollback can
    // restore the candidates.
    std::vector<std::pair<size_t, size_t>> stepMarkers_;
};

}  // namespace ksp

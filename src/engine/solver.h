// Solver: finds the solutions of a board.
//
// A port of sudokuplus.koplugin/sudokuplus/core/solver.lua.
//
// The solver keeps a board, the constraint masks and the candidate grid in
// sync and searches with a "minimum remaining values" heuristic. The search
// order is randomised through the injected PRNG, so a seed reproduces a game
// exactly.
//
// Technique based propagation is optional: with `techniques` set to 0 the
// solver is a plain backtracking search.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/candidates.h"
#include "engine/masks.h"
#include "engine/prng.h"
#include "engine/solve_path.h"
#include "engine/techniques/propagator.h"

namespace ksp {

struct Solution {
    Board board;
    SolvePath path;
};

class Solver {
public:
    struct Options {
        // The technique mask used for the propagation phase (0 = plain search).
        uint32_t techniques = 0;
        // The random source of the search order.
        Prng rng;
        // The node budget of one search (-1 = unlimited).
        long long searchBudget = -1;
        int aicMaxDepth = -1;
        int aicMaxExpansions = -1;
        // The metrics of the propagation (the generator collects them).
        PropagationMetrics* metrics = nullptr;
    };

    // Checks that the board has no duplicate in a unit and builds its masks.
    static bool validate(const Board& board, Masks* outMasks, std::string* error);

    // Checks that a candidate grid only holds legal candidates.
    static bool validateCandidateCache(const Board& board, const Masks& masks, const CandidateGrid& candidates,
                                       std::string* error);

    // Builds a solver for a board. Returns false and fills `error` when the
    // board is invalid.
    static bool create(const Board& board, const Options& options, Solver* out, std::string* error);

    // Builds a solver that trusts a candidate grid (the pencil marks of the
    // player). The grid must be a subset of the legal candidates. A candidate
    // state cannot run an exact search.
    static bool createCandidateState(const Board& board, const CandidateGrid& candidates, const Options& options,
                                      Solver* out, std::string* error);

    // True when the solver works on a candidate grid.
    bool isCandidateState() const { return candidateState_; }

    // Finds up to `bound` solutions (0 = all of them).
    std::vector<Solution> solveUntil(int bound);

    // Counts the solutions, stopping at `limit` (0 = count them all).
    int countSolutions(int limit);

    // Finds a single solution.
    bool solveAny(Solution* out);

    // True when the board is complete and valid.
    bool isSolved() const;

    // Runs the enabled techniques on the solver's own state and records the
    // deductions in the path. The status carries a diagnostic of the pass
    // ("search_capped" when a technique hit its budget).
    bool propagate(SolvePath* path, std::string* status = nullptr);

    // Runs the enabled techniques on a copy of the state and stops after the
    // first change.
    bool propagateNext(SolvePath* path, std::string* status = nullptr);

    long long searchNodes() const { return searchNodes_; }
    bool searchCapped() const { return searchCapped_; }

    const Board& board() const { return board_; }
    const CandidateGrid& candidates() const { return candidates_; }
    const Masks& masks() const { return masks_; }

private:
    struct SearchState {
        Board board;
        Masks masks;
        CandidateGrid candidates;
        CandidateTrail trail;
        Prng rng;
        std::vector<int> emptyCells;
        long long nodes = 0;
        bool capped = false;
    };

    // The candidate grid of a board: only the empty cells carry candidates.
    static CandidateGrid boardCandidates(const Board& board, const Masks& masks);

    void placeNumber(SearchState* state, int row, int col, int value);
    void removeNumber(SearchState* state, int row, int col, int value);
    bool findNextEmptyCell(const SearchState& state, int* row, int* col) const;
    bool searchNodeEntered(SearchState* state);
    void searchUntilRecursive(SearchState* state, std::vector<Solution>* solutions, SolvePath* path, int bound);
    int countSolutionsRecursive(SearchState* state, int count, int limit);

    Board board_;
    Masks masks_;
    CandidateGrid candidates_;
    CandidateTrail trail_;
    bool candidateState_ = false;
    Options options_;
    long long searchNodes_ = 0;
    bool searchCapped_ = false;
};

}  // namespace ksp

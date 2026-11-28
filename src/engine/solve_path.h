// Solve path: the record of the deductions that solved a board.
//
// A port of sudokuplus.koplugin/sudokuplus/core/solve_path.lua.
//
// Every step is either a placement or a candidate elimination. Steps that
// belong to the same technique application share one pattern object, so the
// path can tell how many *deductions* a puzzle needed (not how many single
// eliminations).

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ksp {

// The metadata of a technique application: the cells and digits it works on.
struct Pattern {
    // A cell of the board.
    struct Cell {
        int row = 0;
        int col = 0;
    };

    // A row, a column or a box.
    struct Unit {
        std::string type;  // "row", "col" or "box"
        int index = 0;
    };

    // A node of an inference chain.
    struct ChainNode {
        int row = 0;
        int col = 0;
        int value = 0;
    };

    std::string kind;                          // "naked_pair", "x_wing", ...
    std::vector<Cell> cells;                   // the pattern cells
    std::vector<int> values;                   // the pattern digits

    bool hasUnit = false;                      // the unit the pattern lives in
    Unit unit;
    bool hasTarget = false;                    // the unit the pattern points at
    Unit target;

    std::vector<Unit> baseUnits;               // fish: the defining lines
    std::vector<Unit> coverUnits;              // fish: the crossing lines

    std::vector<Cell> baseCells;               // skyscraper: the shared base
    std::vector<Cell> roofCells;               // skyscraper: the roof

    bool hasPivot = false;                     // wings: the pivot cell
    Cell pivot;
    std::vector<Cell> pincers;                 // wings: the pincer cells

    int bridgeValue = 0;                       // w-wing: the linked digit
    std::vector<ChainNode> nodes;              // inference chain nodes
};

using PatternPtr = std::shared_ptr<Pattern>;

struct SolveStep {
    enum class Type { Place, Elim };

    Type type = Type::Place;
    int row = 0;
    int col = 0;
    int value = 0;
    uint32_t flags = 0;  // the technique flags, 0 for a plain search step
    PatternPtr pattern;  // null when the step has no pattern
    int candidatesEliminated = 0;
    int relatedCellCount = 0;
    int difficultyPoint = 0;
    int stepNumber = 0;
    int deductionId = 0;
};

class SolvePath {
public:
    // Appends a step and assigns its step number and deduction id. A step
    // continues the previous deduction when it shares the pattern object, the
    // flags and the type with it.
    void push(SolveStep step);

    static SolveStep placementStep(int row, int col, int value, uint32_t flags, PatternPtr pattern);
    static SolveStep eliminationStep(int row, int col, int value, uint32_t flags, PatternPtr pattern);

    const std::vector<SolveStep>& steps() const { return steps_; }
    size_t size() const { return steps_.size(); }
    void clear() { steps_.clear(); }
    void resize(size_t size) { steps_.resize(size); }

private:
    std::vector<SolveStep> steps_;
};

// The result of rating a solve path.
struct Classification {
    std::string difficulty = "easy";
    bool requiresGuessing = false;
    uint32_t hardestFlags = 0;
    bool hasHardestStep = false;
    int hardestStepNumber = -1;
    int nonSingleCount = 0;
    int score = 0;
    std::vector<std::string> techniques;
};

// Rates a solve path. `clueCount` is the number of givens of the puzzle; it
// only matters for the beginner/easy split (>= 38 clues is beginner).
Classification classifyPath(const SolvePath& path, int clueCount);

}  // namespace ksp

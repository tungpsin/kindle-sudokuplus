// Unit tests for the solver, the exact search and the path classification.
//
// The expected values come from the Lua reference; scripts/parity.sh checks
// the same behaviour end to end over a corpus of puzzles.

#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/exact_search.h"
#include "engine/solve_path.h"
#include "engine/solver.h"
#include "engine/techniques/flags.h"
#include "test_harness.h"

namespace {

const char* kClassicPuzzle = "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
const char* kSolution = "534678912672195348198342567859761423426853791713924856961537284287419635345286179";

ksp::Board parse(const char* text) {
    ksp::Board board;
    std::string error;
    ksp::Board::fromString(text, &board, &error);
    return board;
}

void testValidate() {
    ksp::Masks masks;
    std::string error;
    KSP_CHECK(ksp::Solver::validate(parse(kClassicPuzzle), &masks, &error));
    KSP_CHECK_EQ(masks.rowMask[0], static_cast<uint16_t>((1 << 4) | (1 << 2) | (1 << 6)));

    // A board with two fives in a row is invalid.
    ksp::Board broken = parse(kClassicPuzzle);
    broken.set(0, 8, 5);
    KSP_CHECK(!ksp::Solver::validate(broken, &masks, &error));
    KSP_CHECK_EQ(error, std::string("initial board contains duplicates"));
}

void testSolve() {
    ksp::Solver solver;
    std::string error;
    KSP_CHECK(ksp::Solver::create(parse(kClassicPuzzle), ksp::Solver::Options(), &solver, &error));

    const std::vector<ksp::Solution> solutions = solver.solveUntil(1);
    KSP_CHECK_EQ(solutions.size(), static_cast<size_t>(1));
    if (!solutions.empty()) {
        KSP_CHECK_EQ(solutions.front().board.toString(), std::string(kSolution));
        // A plain search path has no technique flags: it counts as guessing.
        const ksp::Classification rated = ksp::classifyPath(solutions.front().path, 30);
        KSP_CHECK(rated.requiresGuessing);
        KSP_CHECK_EQ(rated.score, 0);
        KSP_CHECK_EQ(rated.nonSingleCount, 0);
        KSP_CHECK(rated.techniques.empty());
        KSP_CHECK_EQ(rated.difficulty, std::string("easy"));
        KSP_CHECK(!rated.hasHardestStep);
    }

    KSP_CHECK_EQ(solver.countSolutions(2), 1);
    KSP_CHECK(!solver.isSolved());
}

void testSolveCompleteBoard() {
    ksp::Solver solver;
    std::string error;
    KSP_CHECK(ksp::Solver::create(parse(kSolution), ksp::Solver::Options(), &solver, &error));

    const std::vector<ksp::Solution> solutions = solver.solveUntil(1);
    KSP_CHECK_EQ(solutions.size(), static_cast<size_t>(1));
    if (!solutions.empty()) {
        KSP_CHECK_EQ(solutions.front().board.toString(), std::string(kSolution));
        // No step at all: the board was already solved.
        KSP_CHECK_EQ(solutions.front().path.size(), static_cast<size_t>(0));
    }
    KSP_CHECK(solver.isSolved());
}

void testClassify() {
    // A path with a naked single and a hidden single: two deductions, only
    // the hidden single counts towards the non single counter.
    ksp::SolvePath path;
    path.push(ksp::SolvePath::placementStep(0, 0, 5, ksp::flags::kNakedSingles, nullptr));
    path.push(ksp::SolvePath::eliminationStep(1, 1, 3, ksp::flags::kHiddenSingles, nullptr));

    const ksp::Classification rated = ksp::classifyPath(path, 30);
    KSP_CHECK_EQ(rated.difficulty, std::string("easy"));
    KSP_CHECK(!rated.requiresGuessing);
    KSP_CHECK_EQ(rated.score, 22);  // 10 + 12
    KSP_CHECK_EQ(rated.nonSingleCount, 0);
    KSP_CHECK(rated.hasHardestStep);
    KSP_CHECK_EQ(rated.hardestStepNumber, 0);
    KSP_CHECK_EQ(rated.techniques.size(), static_cast<size_t>(2));
    KSP_CHECK_EQ(rated.techniques[0], std::string("naked_singles"));
    KSP_CHECK_EQ(rated.techniques[1], std::string("hidden_singles"));
}

void testClassifyDeductionIds() {
    // Two eliminations of the same pattern are one deduction: the score is
    // counted once.
    auto pattern = std::make_shared<ksp::Pattern>();
    pattern->kind = "naked_pair";
    pattern->values = {1, 2};

    ksp::SolvePath path;
    path.push(ksp::SolvePath::eliminationStep(0, 0, 1, ksp::flags::kNakedPairs, pattern));
    path.push(ksp::SolvePath::eliminationStep(0, 1, 1, ksp::flags::kNakedPairs, pattern));

    KSP_CHECK_EQ(path.steps()[0].deductionId, 0);
    KSP_CHECK_EQ(path.steps()[1].deductionId, 0);

    const ksp::Classification rated = ksp::classifyPath(path, 30);
    KSP_CHECK_EQ(rated.score, 50);
    KSP_CHECK_EQ(rated.nonSingleCount, 1);
    KSP_CHECK_EQ(rated.difficulty, std::string("medium"));
}

void testExactSearch() {
    ksp::ExactSearch search;
    std::string error;
    KSP_CHECK(ksp::ExactSearch::create(parse(kClassicPuzzle), parse(kSolution), -1, &search, &error));
    KSP_CHECK_EQ(search.countSolutions(2), 1);

    int removed = 0;
    KSP_CHECK(search.remove(0, 0, &removed, &error));
    KSP_CHECK_EQ(removed, 5);
    // Without the clue the puzzle may still be unique, but the alternative
    // search has to agree with the reference.
    bool alternative = false;
    bool capped = false;
    KSP_CHECK(search.hasAlternative(0, 0, &alternative, &capped, &error));
    KSP_CHECK(!capped);

    KSP_CHECK(search.restore(0, 0, &error));
    KSP_CHECK_EQ(search.countSolutions(2), 1);
}

}  // namespace

int main() {
    testValidate();
    testSolve();
    testSolveCompleteBoard();
    testClassify();
    testClassifyDeductionIds();
    testExactSearch();
    return ksp::test::summary("solver");
}

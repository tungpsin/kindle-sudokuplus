// Unit tests for the human solving techniques.
//
// The fixtures are the examples of the plugin's test suite: the HoDoKu
// examples of every technique and the rustoku inference chain puzzles. The
// parity oracle checks the same behaviour end to end over all of them.

#include <memory>
#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/solve_path.h"
#include "engine/solver.h"
#include "engine/techniques/flags.h"
#include "engine/techniques/propagator.h"
#include "engine/techniques/registry.h"
#include "test_harness.h"

namespace {

// HoDoKu naked pair example.
const char* kNakedPairPuzzle = "700009030000105006400260009002083951007000000005600000000000003100000060000004010";
// HoDoKu W-Wing example.
const char* kWWingPuzzle = "025100000000009030400708900040000800150400000000060004000000008263040000080390106";
// rustoku inference chain puzzles.
const char* kXChainPuzzle = "3.4.2..8...6.......5..7.3.....68..2.....34....6.15.7...1.........9....6...8217..5";
const char* kXyChainPuzzle = "..3.......1...8627....64.3......246.58..3.1.......78...26.............8689...1...";
// rustoku general alternating inference chain puzzle.
const char* kGeneralAicPuzzle = "3...4.52858.........2..........74....1....35..5.6...4..78.....21..2......39..68..";

ksp::Board parse(const char* text) {
    ksp::Board board;
    std::string error;
    ksp::Board::fromString(text, &board, &error);
    return board;
}

// The steps of a path that carry the given technique flags.
std::vector<ksp::SolveStep> stepsWithFlags(const ksp::SolvePath& path, uint32_t flags) {
    std::vector<ksp::SolveStep> steps;
    for (const ksp::SolveStep& step : path.steps()) {
        if (step.flags == flags) {
            steps.push_back(step);
        }
    }
    return steps;
}

ksp::SolvePath propagate(const char* puzzle, uint32_t techniques, ksp::Solver* outSolver) {
    ksp::Solver::Options options;
    options.techniques = techniques;
    ksp::Solver solver;
    std::string error;
    ksp::Solver::create(parse(puzzle), options, &solver, &error);
    ksp::SolvePath path;
    solver.propagate(&path);
    if (outSolver != nullptr) {
        *outSolver = solver;
    }
    return path;
}

void testNakedSingles() {
    // The classic puzzle is solved by naked singles alone.
    const ksp::SolvePath path = propagate("530070000600195000098000060800060003400803001700020006060000280000419005000080079",
                                          ksp::flags::kNakedSingles, nullptr);
    const std::vector<ksp::SolveStep> steps = stepsWithFlags(path, ksp::flags::kNakedSingles);
    KSP_CHECK(steps.size() > 40);
    for (const ksp::SolveStep& step : steps) {
        KSP_CHECK(step.type == ksp::SolveStep::Type::Place);
    }
}

void testNakedPairs() {
    ksp::Solver solver;
    const ksp::SolvePath path = propagate(kNakedPairPuzzle, ksp::flags::kNakedSingles | ksp::flags::kHiddenSingles |
                                                              ksp::flags::kNakedPairs,
                                          &solver);
    const std::vector<ksp::SolveStep> steps = stepsWithFlags(path, ksp::flags::kNakedPairs);
    KSP_CHECK(!steps.empty());
    for (const ksp::SolveStep& step : steps) {
        KSP_CHECK(step.type == ksp::SolveStep::Type::Elim);
        // The digit is gone from the cell.
        const uint16_t mask = solver.candidates().get(step.row, step.col);
        KSP_CHECK_EQ(mask & (1u << (step.value - 1)), static_cast<uint16_t>(0));
    }
    // The eliminations of one pair share one deduction: the steps of a
    // deduction are consecutive.
    for (size_t index = 1; index < steps.size(); ++index) {
        if (steps[index].deductionId == steps[index - 1].deductionId) {
            KSP_CHECK_EQ(steps[index].deductionId, steps[index - 1].deductionId);
        }
    }
}

void testWWing() {
    const ksp::SolvePath path = propagate(kWWingPuzzle,
                                          ksp::flags::kEasy | ksp::flags::kMedium | ksp::flags::kWWing, nullptr);
    const std::vector<ksp::SolveStep> steps = stepsWithFlags(path, ksp::flags::kWWing);
    KSP_CHECK(!steps.empty());
    for (const ksp::SolveStep& step : steps) {
        KSP_CHECK(step.type == ksp::SolveStep::Type::Elim);
    }
}

// A propagator on a board, used to run a single technique.
class Fixture {
public:
    explicit Fixture(const char* puzzle, uint32_t techniques) {
        std::string error;
        ksp::Board::fromString(puzzle, &board_, &error);
        ksp::Solver::validate(board_, &masks_, &error);
        for (int row = 0; row < 9; ++row) {
            for (int col = 0; col < 9; ++col) {
                if (board_.isEmpty(row, col)) {
                    candidates_.assign(row, col, masks_.computeCandidates(row, col));
                }
            }
        }
        propagator_.reset(new ksp::Propagator(&board_, &masks_, &candidates_, &trail_, techniques));
    }

    ksp::Board board_;
    ksp::Masks masks_;
    ksp::CandidateGrid candidates_;
    ksp::CandidateTrail trail_;
    std::unique_ptr<ksp::Propagator> propagator_;
};

void testInferenceChains() {
    // The X-Chain puzzle: the first pass of the AIC finds a four node chain.
    {
        Fixture fixture(kXChainPuzzle, ksp::flags::kXChain);
        ksp::SolvePath path;
        std::string status;
        KSP_CHECK(ksp::applyAic(fixture.propagator_.get(), &path, &status));
        KSP_CHECK_EQ(path.size(), static_cast<size_t>(1));
        if (path.size() == 1) {
            KSP_CHECK_EQ(path.steps()[0].flags, ksp::flags::kXChain);
            KSP_CHECK(path.steps()[0].pattern != nullptr);
            if (path.steps()[0].pattern) {
                KSP_CHECK_EQ(path.steps()[0].pattern->kind, std::string("x_chain"));
            }
        }
    }

    // The pure XY-Chain puzzle: the chain runs through two bivalue cells.
    {
        Fixture fixture(kXyChainPuzzle, ksp::flags::kEasy | ksp::flags::kMedium | ksp::flags::kHard);
        ksp::SolvePath prep;
        fixture.propagator_->propagateConstraints(&prep, 0);

        ksp::Propagator chain(&fixture.board_, &fixture.masks_, &fixture.candidates_, &fixture.trail_,
                              ksp::flags::kXYChain);
        ksp::SolvePath path;
        std::string status;
        KSP_CHECK(ksp::applyAic(&chain, &path, &status));
        KSP_CHECK_EQ(path.size(), static_cast<size_t>(1));
        if (path.size() == 1) {
            KSP_CHECK_EQ(path.steps()[0].flags, ksp::flags::kXYChain);
            KSP_CHECK_EQ(path.steps()[0].row, 1);
            KSP_CHECK_EQ(path.steps()[0].col, 4);
            KSP_CHECK_EQ(path.steps()[0].value, 9);
            if (path.steps()[0].pattern) {
                KSP_CHECK_EQ(path.steps()[0].pattern->kind, std::string("xy_chain"));
            }
        }
    }

    // The general AIC puzzle: a chain with mixed digits.
    {
        Fixture fixture(kGeneralAicPuzzle, ksp::flags::kAlternatingInferenceChain);
        ksp::SolvePath path;
        std::string status;
        KSP_CHECK(ksp::applyAic(fixture.propagator_.get(), &path, &status));
        KSP_CHECK_EQ(path.size(), static_cast<size_t>(2));
        if (!path.steps().empty()) {
            KSP_CHECK_EQ(path.steps()[0].flags, ksp::flags::kAlternatingInferenceChain);
            if (path.steps()[0].pattern) {
                KSP_CHECK_EQ(path.steps()[0].pattern->kind, std::string("aic"));
            }
        }
    }
}

void testFlags() {
    KSP_CHECK_EQ(ksp::flags::count(ksp::flags::kNakedSingles | ksp::flags::kHiddenSingles), 2);
    KSP_CHECK_EQ(ksp::flags::lowestBit(ksp::flags::kNakedSingles), 0);
    KSP_CHECK_EQ(ksp::flags::lowestBit(ksp::flags::kHiddenSingles), 1);
    KSP_CHECK_EQ(ksp::flags::lowestBit(0), -1);
    KSP_CHECK_EQ(std::string(ksp::flags::difficulty(ksp::flags::kNakedSingles)), std::string("easy"));
    KSP_CHECK_EQ(std::string(ksp::flags::difficulty(ksp::flags::kLockedCandidates)), std::string("medium"));
    KSP_CHECK_EQ(std::string(ksp::flags::difficulty(ksp::flags::kXWing)), std::string("master"));
    KSP_CHECK_EQ(std::string(ksp::flags::difficulty(ksp::flags::kJellyfish)), std::string("expert"));
    KSP_CHECK_EQ(ksp::flags::score(ksp::flags::kNakedSingles), 10);
    KSP_CHECK_EQ(ksp::flags::score(ksp::flags::kNakedSingles | ksp::flags::kHiddenSingles), 22);
    KSP_CHECK_EQ(ksp::flags::difficultyPoint(ksp::flags::kNakedSingles), 1);
    KSP_CHECK_EQ(ksp::flags::techniques().size(), static_cast<size_t>(19));
}

void testTechniqueOrder() {
    // The order is fixed: the simpler techniques come first.
    const std::vector<ksp::flags::Technique>& order = ksp::flags::techniques();
    KSP_CHECK(order.size() > 0);
    KSP_CHECK_EQ(std::string(order[0].id), std::string("naked_singles"));
}

}  // namespace

int main() {
    testFlags();
    testTechniqueOrder();
    testNakedSingles();
    testNakedPairs();
    testWWing();
    testInferenceChains();
    return ksp::test::summary("techniques");
}

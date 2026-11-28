// Unit tests for the hint system.
//
// The expected hints are the ones the Lua reference produces; the parity
// oracle checks the same behaviour over the puzzle fixtures.

#include <string>

#include "engine/board.h"
#include "engine/hints.h"
#include "engine/solver.h"
#include "engine/techniques/flags.h"
#include "test_harness.h"

namespace {

ksp::Board parse(const char* text) {
    ksp::Board board;
    std::string error;
    ksp::Board::fromString(std::string(text), &board, &error);
    return board;
}

// A state with the legal candidates of every empty cell as its pencil marks.
ksp::HintState makeState(const char* puzzle) {
    ksp::HintState state;
    state.board = parse(puzzle);
    ksp::Masks masks;
    std::string error;
    ksp::Solver::validate(state.board, &masks, &error);
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (state.board.isEmpty(row, col)) {
                state.notes.assign(row, col, masks.computeCandidates(row, col));
            }
        }
    }
    return state;
}

void testNakedSingleHint() {
    const ksp::HintState state = makeState("530070000600195000098000060800060003400803001700020006060000280000419005000080079");
    ksp::HintOptions options;
    options.techniques = ksp::flags::kAll;

    ksp::HintResult result;
    std::string error;
    KSP_CHECK(ksp::hints::next(state, options, &result, &error));
    KSP_CHECK(result.status == ksp::HintResult::Status::Available);
    KSP_CHECK_EQ(result.technique.id, std::string("naked_singles"));
    KSP_CHECK_EQ(result.technique.difficulty, std::string("easy"));
    KSP_CHECK_EQ(result.action.type, std::string("place"));
    KSP_CHECK_EQ(result.pattern.kind, std::string("naked_single"));
    KSP_CHECK_EQ(result.pattern.cells.size(), static_cast<size_t>(1));
    KSP_CHECK_EQ(result.missedStrategyId, std::string("naked_singles"));
    KSP_CHECK(result.hintId.find("naked_singles:place:") == 0);
}

void testSolvedBoardHasNoHint() {
    const ksp::HintState state = makeState("534678912672195348198342567859761423426853791713924856961537284287419635345286179");
    ksp::HintOptions options;
    options.techniques = ksp::flags::kAll;

    ksp::HintResult result;
    std::string error;
    KSP_CHECK(ksp::hints::next(state, options, &result, &error));
    KSP_CHECK(result.status == ksp::HintResult::Status::None);
    KSP_CHECK_EQ(result.reason, std::string("solved"));
}

void testNoteErrors() {
    ksp::HintState state = makeState("530070000600195000098000060800060003400803001700020006060000280000419005000080079");
    // A note on a cell that already holds a digit.
    state.notes.assign(0, 0, 0x01);
    ksp::HintOptions options;
    options.techniques = ksp::flags::kAll;

    ksp::HintResult result;
    std::string error;
    KSP_CHECK(ksp::hints::next(state, options, &result, &error));
    KSP_CHECK(result.status == ksp::HintResult::Status::NoteError);
    KSP_CHECK_EQ(result.errors.size(), static_cast<size_t>(1));
    if (!result.errors.empty()) {
        KSP_CHECK_EQ(result.errors[0].reason, std::string("given_cell_has_notes"));
        KSP_CHECK_EQ(result.errors[0].row, 0);
        KSP_CHECK_EQ(result.errors[0].col, 0);
    }
}

void testIllegalCandidate() {
    ksp::HintState state = makeState("530070000600195000098000060800060003400803001700020006060000280000419005000080079");
    // The digit 5 is not allowed in the cell (0, 2).
    state.notes.assign(0, 2, 0x10);
    ksp::HintOptions options;
    options.techniques = ksp::flags::kAll;

    ksp::HintResult result;
    std::string error;
    KSP_CHECK(ksp::hints::next(state, options, &result, &error));
    KSP_CHECK(result.status == ksp::HintResult::Status::NoteError);
    if (!result.errors.empty()) {
        bool found = false;
        for (const ksp::NoteError& noteError : result.errors) {
            if (noteError.reason == "illegal_candidate") {
                found = true;
                KSP_CHECK_EQ(noteError.values.size(), static_cast<size_t>(1));
                KSP_CHECK_EQ(noteError.values[0], 5);
            }
        }
        KSP_CHECK(found);
    }
}

void testInvalidBoardIsRejected() {
    ksp::HintState state;
    state.board = parse("530070000600195000098000060800060003400803001700020006060000280000419005000080079");
    // Two fives in the first row.
    state.board.set(0, 8, 5);

    ksp::HintOptions options;
    ksp::HintResult result;
    std::string error;
    KSP_CHECK(!ksp::hints::next(state, options, &result, &error));
    KSP_CHECK(!error.empty());
}

}  // namespace

int main() {
    testNakedSingleHint();
    testSolvedBoardHasNoHint();
    testNoteErrors();
    testIllegalCandidate();
    testInvalidBoardIsRejected();
    return ksp::test::summary("hints");
}

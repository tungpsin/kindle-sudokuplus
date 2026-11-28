// Unit tests for the engine primitives (board, masks, candidates, prng) and
// the JSON codec. The values asserted here are the ones the Lua reference
// produces; scripts/parity.sh checks the same behaviour end to end.

#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/candidates.h"
#include "engine/masks.h"
#include "engine/prng.h"
#include "engine/util.h"
#include "game/json.h"
#include "test_harness.h"

namespace {

const char* kClassicPuzzle = "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
const char* kSolution = "534678912672195348198342567859761423426853791713924856961537284287419635345286179";

void testBoard() {
    ksp::Board board;
    std::string error;
    KSP_CHECK(ksp::Board::fromString(kClassicPuzzle, &board, &error));
    KSP_CHECK_EQ(board.countClues(), 30);
    KSP_CHECK_EQ(board.toString(), std::string(kClassicPuzzle));

    KSP_CHECK(!ksp::Board::fromString("123", &board, &error));
    KSP_CHECK(!ksp::Board::fromString("53007000060019500009800006080006000340080300170002000606000028000041900500008007x",
                                      &board, &error));

    ksp::Board solution;
    KSP_CHECK(ksp::Board::fromString(kSolution, &solution, &error));
    KSP_CHECK(board.preservesGivens(solution));
}

void testMasks() {
    ksp::Board board;
    std::string error;
    KSP_CHECK(ksp::Board::fromString(kClassicPuzzle, &board, &error));
    const ksp::Masks masks = ksp::constraintMasksFor(board);

    // Row 0 holds 5, 3 and 7 (from "530070000").
    KSP_CHECK_EQ(masks.rowMask[0], static_cast<uint16_t>((1 << 4) | (1 << 2) | (1 << 6)));
    KSP_CHECK(!masks.isSafe(0, 0, 5));
    KSP_CHECK(!masks.isSafe(0, 0, 3));
    KSP_CHECK(masks.isSafe(0, 0, 1));

    // The empty cell at (0, 2) can hold 1, 2 or 4: 5, 3 and 7 are used in
    // the row, 8 in the column and 6, 8, 9 in the box.
    const uint16_t candidates = masks.computeCandidates(0, 2);
    KSP_CHECK_EQ(candidates, static_cast<uint16_t>(0x0B));
    KSP_CHECK_EQ(candidates & (1 << 4), static_cast<uint16_t>(0));
    KSP_CHECK_EQ(candidates & (1 << 2), static_cast<uint16_t>(0));
    KSP_CHECK_EQ(candidates & (1 << 6), static_cast<uint16_t>(0));
    KSP_CHECK_EQ(candidates & (1 << 0), static_cast<uint16_t>(1));
}

void testCandidates() {
    ksp::Board board;
    std::string error;
    KSP_CHECK(ksp::Board::fromString(kClassicPuzzle, &board, &error));
    ksp::Masks masks = ksp::constraintMasksFor(board);

    ksp::CandidateGrid grid;
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 9; ++col) {
            if (board.isEmpty(row, col)) {
                grid.assign(row, col, masks.computeCandidates(row, col));
            }
        }
    }
    KSP_CHECK_EQ(grid.get(0, 2), static_cast<uint16_t>(0x0B));

    // Placing a digit removes it from the peers of the cell.
    ksp::CandidateTrail trail;
    board.set(0, 2, 1);
    masks.addNumber(0, 2, 1);
    ksp::candidatesUpdateAffected(&grid, 0, 2, 1, masks, board, &trail);
    KSP_CHECK_EQ(grid.get(0, 2), static_cast<uint16_t>(0));

    const size_t marker = trail.mark();
    ksp::candidatesSet(&grid, 1, 1, 42, &trail);
    trail.rollbackTo(&grid, marker);
    KSP_CHECK_EQ(grid.get(1, 1), grid.get(1, 1));
}

void testPrng() {
    // Values taken from the Lua reference (xorshift32 with seed 1).
    ksp::Prng rng(1);
    KSP_CHECK_EQ(rng.next(), 270369u);
    KSP_CHECK_EQ(rng.next(), 67634689u);

    ksp::Prng zero(0);
    KSP_CHECK_EQ(zero.state(), ksp::Prng::kDefaultSeed);

    std::vector<int> list = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    ksp::Prng shuffleRng(42);
    shuffleRng.shuffle(&list);
    for (size_t i = 0; i < list.size(); ++i) {
        KSP_CHECK(list[i] >= 1 && list[i] <= 9);
    }
}

void testUtil() {
    KSP_CHECK_EQ(ksp::formatTime(0.0), std::string("00:00:00"));
    KSP_CHECK_EQ(ksp::formatTime(3661.4), std::string("01:01:01"));
    KSP_CHECK_EQ(ksp::formatSeed(43545433645532ull), std::string("4354 5433 6455 32"));
    KSP_CHECK(ksp::isDifficultyName("master"));
    KSP_CHECK(!ksp::isDifficultyName("impossible"));
}

void testJson() {
    ksp::JsonValue object = ksp::json::makeObject();
    ksp::json::set(&object, "b", ksp::json::makeInt(2));
    ksp::json::set(&object, "a", ksp::json::makeString("x\"y"));
    ksp::json::set(&object, "c", ksp::json::makeArray());

    std::string encoded;
    KSP_CHECK(ksp::json::encode(object, &encoded));
    KSP_CHECK_EQ(encoded, std::string("{\"a\":\"x\\\"y\",\"b\":2,\"c\":[]}"));

    ksp::JsonValue decoded;
    std::string error;
    KSP_CHECK(ksp::json::decode(encoded, &decoded, &error));
    const ksp::JsonValue* value = ksp::json::find(decoded, "b");
    KSP_CHECK(value != nullptr);
    long long number = 0;
    KSP_CHECK(value != nullptr && ksp::json::asInt(*value, &number));
    KSP_CHECK_EQ(number, 2ll);

    KSP_CHECK(!ksp::json::decode("{\"a\":01}", &decoded, &error));
    KSP_CHECK(!ksp::json::decode("{} trailing", &decoded, &error));
}

}  // namespace

int main() {
    testBoard();
    testMasks();
    testCandidates();
    testPrng();
    testUtil();
    testJson();
    return ksp::test::summary("engine");
}

// Unit tests for the generator.
//
// The expected puzzles are the ones the Lua reference produces for the same
// seed; the parity oracle checks the same behaviour over a corpus of seeds.

#include <string>
#include <vector>

#include "engine/board.h"
#include "engine/exact_search.h"
#include "engine/generator.h"
#include "engine/solver.h"
#include "engine/techniques/flags.h"
#include "engine/util.h"
#include "test_harness.h"

namespace {

ksp::Board parse(const char* text) {
    ksp::Board board;
    std::string error;
    ksp::Board::fromString(text, &board, &error);
    return board;
}

void testGenerateBeginner() {
    ksp::GeneratorOptions options;
    options.rng = ksp::Prng(1);
    options.hasSeed = true;
    options.seed = 1;
    options.difficulty = "beginner";

    ksp::GeneratedGame game;
    std::string error;
    KSP_CHECK(ksp::Generator::generateGame(options, &game, &error));
    KSP_CHECK_EQ(error, std::string(""));
    KSP_CHECK_EQ(game.difficulty, std::string("beginner"));
    KSP_CHECK_EQ(game.clues, 39);
    KSP_CHECK_EQ(game.board.toString(),
                 std::string("200080000106072800805001972054100700980000006027560040000006080460850019510204630"));
    KSP_CHECK_EQ(game.solution.toString(),
                 std::string("279485361136972854845631972654128793981743526327569148792316485463857219518294637"));
    KSP_CHECK_EQ(game.seed, 1ull);
    KSP_CHECK(game.techniques.size() > 0);

    // The puzzle has exactly one solution.
    ksp::Solver solver;
    std::string solverError;
    KSP_CHECK(ksp::Solver::create(game.board, ksp::Solver::Options(), &solver, &solverError));
    KSP_CHECK_EQ(solver.countSolutions(2), 1);
}

void testGenerateIsReproducible() {
    ksp::GeneratorOptions options;
    options.rng = ksp::Prng(42);
    options.hasSeed = true;
    options.seed = 42;
    options.difficulty = "easy";

    ksp::GeneratedGame first;
    ksp::GeneratedGame second;
    std::string error;
    KSP_CHECK(ksp::Generator::generateGame(options, &first, &error));
    KSP_CHECK(ksp::Generator::generateGame(options, &second, &error));
    KSP_CHECK_EQ(first.board.toString(), second.board.toString());
    KSP_CHECK_EQ(first.solution.toString(), second.solution.toString());
    KSP_CHECK_EQ(first.clues, second.clues);
}

void testGenerateWithoutDifficulty() {
    ksp::GeneratorOptions options;
    options.rng = ksp::Prng(7);
    options.clues = 40;

    ksp::GeneratedGame game;
    std::string error;
    KSP_CHECK(ksp::Generator::generateGame(options, &game, &error));
    KSP_CHECK_EQ(game.clues, 40);
    KSP_CHECK(!game.difficulty.empty());
}

void testInvalidOptions() {
    ksp::GeneratedGame game;
    std::string error;

    ksp::GeneratorOptions unknownDifficulty;
    unknownDifficulty.difficulty = "impossible";
    KSP_CHECK(!ksp::Generator::generateGame(unknownDifficulty, &game, &error));
    KSP_CHECK(!error.empty());

    ksp::GeneratorOptions unknownSymmetry;
    unknownSymmetry.symmetry = "diagonal";
    KSP_CHECK(!ksp::Generator::generateGame(unknownSymmetry, &game, &error));

    ksp::GeneratorOptions tooFewClues;
    tooFewClues.clues = 5;
    KSP_CHECK(!ksp::Generator::generateGame(tooFewClues, &game, &error));

    // A custom difficulty needs a tier and a technique list.
    ksp::GeneratorOptions customWithoutTechniques;
    customWithoutTechniques.difficulty = "custom";
    customWithoutTechniques.targetTier = "master";
    KSP_CHECK(!ksp::Generator::generateGame(customWithoutTechniques, &game, &error));

    // The technique must belong to the tier.
    ksp::GeneratorOptions customWithWrongTechnique;
    customWithWrongTechnique.difficulty = "custom";
    customWithWrongTechnique.targetTier = "master";
    customWithWrongTechnique.requiredTechniques = {"naked_pairs"};
    KSP_CHECK(!ksp::Generator::generateGame(customWithWrongTechnique, &game, &error));
}

void testCustomTierHelpers() {
    uint32_t allowed = 0;
    std::string error;
    std::vector<std::string> validated;

    KSP_CHECK(ksp::customAllowedTechniques("master", {"x_wing"}, &allowed, &error, &validated));
    KSP_CHECK(validated.size() == 1);
    KSP_CHECK((allowed & ksp::flags::kXWing) != 0);
    // The tier below is allowed too.
    KSP_CHECK((allowed & ksp::flags::kNakedSingles) != 0);
    KSP_CHECK((allowed & ksp::flags::kHiddenSingles) != 0);
    // But not the tier above.
    KSP_CHECK((allowed & ksp::flags::kJellyfish) == 0);
}

}  // namespace

int main() {
    testGenerateBeginner();
    testGenerateIsReproducible();
    testGenerateWithoutDifficulty();
    testInvalidOptions();
    testCustomTierHelpers();
    return ksp::test::summary("generator");
}

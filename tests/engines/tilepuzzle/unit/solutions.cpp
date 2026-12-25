// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recorded solutions and the search for them; and the starter game, each of
// whose levels has to be one that can be beaten.

#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/game/check.h"
#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/game/solver.h"
#include "tests/engines/tilepuzzle/pictures.h"

using namespace reluva;
using namespace reluva::tilepuzzle;
using test::levelOf;
using Outcome = SolverResult::Outcome;

namespace {

void testRecording() {
    Recording recording;
    CHECK(recording.text().empty());
    for (Direction d : {Direction::kUp, Direction::kUp, Direction::kNone, Direction::kLeft})
        recording.add(d);
    CHECK(recording.text() == "U2W1L1");
    Recording read;
    CHECK(!Recording::parse("U2W1L1", read) && read.text() == "U2W1L1");
    for (const char *bad : {"X3", "U", "3U", "U0", "U-3", "U 3", "U99999999999999999999", "U200000L200000"})
        CHECK(Recording::parse(bad, read));
}

void testProof() {
    Level level = levelOf({"######", "#@*.X#", "######"});
    CHECK(!prove(level).solved);
    level.solution = "R30";
    const Proof proof = prove(level);
    CHECK(proof.solved && proof.ticks == 30);
    level.solution = "R21"; // the last step is under way when it ends
    CHECK(prove(level).solved);
    level.solution = "R20";
    CHECK(!prove(level).solved);
    level.solution = "nonsense";
    CHECK(!prove(level).solved);
}

void testSolver() {
    const auto beaten = [](Level level) {
        const SolverResult result = solve(level, 50000);
        level.solution = result.solution;
        return result.outcome == Outcome::kSolved && prove(level).solved;
    };
    CHECK(beaten(levelOf({"######", "#@*.X#", "######"})));
    CHECK(beaten(levelOf({"########", "#@.O.~X#", "#..#.~##", "########"})));
    CHECK(beaten(levelOf({"#######", "#@B#rX#", "#.....#", "#.###b#", "#...#R#", "#######"})));
    CHECK(beaten(levelOf({"########", "#@t##tX#", "########"})));
    CHECK(beaten(levelOf({"########", "#@F~~~X#", "########"})));
    CHECK(beaten(levelOf({"########", "#..@K+X#", "########"})));
    CHECK(beaten(levelOf({"#######", "#@)-.X#", "#######"})));
    // Only waiting gets past the beetle.
    CHECK(beaten(levelOf({"########", "#@,....#", "####.###", "#E....X#", "########"})));

    CHECK(solve(levelOf({"#####", "#@~X#", "#####"}), 50000).outcome == Outcome::kUnsolvable);
    CHECK(solve(levelOf({"######", "#@O.X#", "######"}), 50000).outcome == Outcome::kUnsolvable);
    CHECK(solve(levelOf({"######", "#@(.X#", "######"}), 50000).outcome == Outcome::kUnsolvable);
    CHECK(solve(levelOf({"#########", "#@.....X#", "#.......#", "#########"}), 3).outcome == Outcome::kGaveUp);
}

void testStarterGame() {
    Pack pack;
    const Error err = Pack::load(RELUVA_SOURCE_DIR "/src/engines/tilepuzzle/starter", pack);
    if (err)
        return test::fail(err.message);
    CHECK(pack.levels.size() >= 7);
    for (const Pack::Entry &e : pack.levels) {
        if (!prove(e.level).solved)
            test::fail(e.file + ": its solution doesn't beat it");
        for (const Problem &p : checkLevel(e.level))
            test::fail(e.file + ": " + p.text);
    }
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.solutions",
                                        {
                                            {"recording", [](const auto &) { testRecording(); }},
                                            {"proof", [](const auto &) { testProof(); }},
                                            {"solver", [](const auto &) { testSolver(); }},
                                            {"starter game", [](const auto &) { testStarterGame(); }},
                                        });

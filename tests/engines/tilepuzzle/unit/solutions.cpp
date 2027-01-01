// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recorded solutions and the search for them; and the starter game, each of
// whose levels has to be one that can be beaten.

#include "engines/tilepuzzle/audio/music.h"
#include "engines/tilepuzzle/editor/game_list.h"
#include "engines/tilepuzzle/editor/level_edit.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/game/breakage.h"
#include "engines/tilepuzzle/game/check.h"
#include "engines/tilepuzzle/game/medals.h"
#include "engines/tilepuzzle/game/playthrough.h"
#include "engines/tilepuzzle/game/solution.h"
#include "engines/tilepuzzle/game/solver.h"
#include "engines/tilepuzzle/render/story_page.h"
#include "tests/engines/tilepuzzle/pictures.h"
#include "tests/support/test.h"

#include <set>
#include <string>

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
    for (const char *bad : {"X3", "U", "3U", "U0", "U-3", "U 3", "U99999999999999999999", "U2000000L200000"})
        CHECK(Recording::parse(bad, read));
}

void testReading() {
    Recording recording;
    CHECK(!Recording::parse("U2W1L3", recording) && recording.ticks() == 6);
    std::string all;
    Recording::Place at;
    for (int i = 0; i < 8; ++i)
        all += "URDLW"[size_t(recording.next(at))];
    CHECK(all == "UUWLLLWW");
    at = recording.placeOf(3);
    CHECK(at.run == 2 && at.ticks == 0 && recording.placeOf(6).run == 3);
    for (const auto &[ticks, left] : {std::pair(9, "U2W1L3"), std::pair(6, "U2W1L3"), std::pair(4, "U2W1L1"),
                                      std::pair(3, "U2W1"), std::pair(1, "U1"), std::pair(0, "")}) {
        Recording some = recording;
        some.cut(ticks);
        CHECK(some.text() == left);
    }
}

void testRewind() {
    const Level level = levelOf({"############", "#@*.O.~.s=.#", "#..-...|...#", "#.......S.U#", "############"});
    Playthrough game(level);
    CHECK(!game.rewind());
    // Where each move set off, and then back through all of them.
    std::vector<std::pair<int, uint64_t>> stops;
    for (const Direction d : {Direction::kRight, Direction::kRight, Direction::kRight, Direction::kLeft,
                              Direction::kDown, Direction::kUp, Direction::kNone}) {
        stops.emplace_back(game.world().ticks(), game.world().hash());
        for (int i = 0; i < kWalkTicks; ++i)
            game.tick(d);
    }
    CHECK(game.world().status() == Status::kPlaying && game.world().moves() == 6);
    stops.pop_back(); // waiting is no move
    for (; !stops.empty(); stops.pop_back()) {
        CHECK(game.rewind() && game.world().ticks() == stops.back().first);
        CHECK(game.world().hash() == stops.back().second && game.world().moves() == int(stops.size()) - 1);
        CHECK(game.recording().ticks() == stops.back().first);
    }
    CHECK(!game.rewind());
    // With no move made, it goes back to the start.
    game.tick(Direction::kNone);
    CHECK(game.rewind() && game.world().ticks() == 0 && game.recording().text().empty());

    // Out of a lost game, too.
    Playthrough lost(levelOf({"#####", "#@.~#", "#####"}));
    for (int i = 0; i < 30; ++i)
        lost.tick(Direction::kRight);
    CHECK(lost.world().death() == Death::kDrowned && lost.recording().ticks() == lost.world().ticks());
    CHECK(lost.rewind() && lost.world().status() == Status::kPlaying && lost.world().player().x == 2);

    // Over a game long enough to thin out what's kept of it.
    Playthrough longGame(levelOf({"######", "#@...#", "######"}));
    for (int i = 0; i < 1500; ++i)
        for (int t = 0; t < 2 * kWalkTicks; ++t)
            longGame.tick(t < kWalkTicks ? (i % 2 == 0 ? Direction::kRight : Direction::kLeft) : Direction::kNone);
    for (int i = 1499; i >= 0; --i)
        if (!longGame.rewind() || longGame.world().ticks() != i * 2 * kWalkTicks ||
            longGame.world().player().x != 1 + i % 2)
            return test::fail("the long game went back wrong at move " + std::to_string(i));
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

void testMedals() {
    Level level = levelOf({"########", "#@....X#", "########"});
    CHECK(medalMoves(level) == MedalMoves{} && medalFor({}, 3) == Medal::kNone && medalFor({}, 0) == Medal::kNone);
    level.solution = "R20W5R30";
    CHECK(prove(level).moves == 5);
    CHECK(medalMoves(level) == MedalMoves({5, 6, 8}));
    level.medals = {10, 20, 30};
    CHECK(medalMoves(level) == level.medals);
    CHECK(medalFor(level.medals, 10) == Medal::kGold && medalFor(level.medals, 11) == Medal::kSilver);
    CHECK(medalFor(level.medals, 30) == Medal::kBronze && medalFor(level.medals, 31) == Medal::kNone);
    CHECK(medalFor(level.medals, -1) == Medal::kNone);

    // Being carried is no move, nor is pushing against a wall.
    level = levelOf({"########", "#@==>>X#", "########"});
    level.solution = "U20R60";
    CHECK(prove(level).solved && prove(level).moves == 1);
}

void testReplay() {
    Level level = levelOf({"########", "#@t##tX#", "########"});
    const std::string run = "W3R10W2R12";
    const std::vector<Mover> path = playerPath(level, run);
    CHECK(proveRun(level, run).solved && int(path.size()) == proveRun(level, run).ticks + 1);
    CHECK(path[0].x == 1 && path[3].x == 1 && path[4].x == 2 && path[4].left == 9 && path[13].x == 5 &&
          path.back().x == 6);
    Replay replay(level, run);
    for (const Mover &m : path) {
        CHECK(replay.world().player().x == m.x && replay.world().player().left == m.left);
        replay.tick();
    }
    CHECK(replay.world().status() == Status::kWon);
    CHECK(playerPath(level, "").size() == 1 && playerPath(level, "nonsense").size() == 1);
}

void testReel() {
    Level level = levelOf({"########", "#@....X#", "########"});
    const std::string run = "R20W5R30";
    Reel reel(level, run);
    CHECK(reel.world().ticks() == 0 && reel.length() == proveRun(level, run).ticks);
    CHECK(reel.moves() == std::vector<int>({0, 10, 25, 35, 45}));
    // Every place is the same, whichever way it's come to.
    std::vector<uint64_t> hashes;
    for (int i = 0; i <= reel.length(); ++i) {
        reel.go(i);
        hashes.push_back(reel.world().hash());
    }
    CHECK(reel.world().status() == Status::kWon);
    for (int i = reel.length(); i >= 0; i -= 7) {
        reel.go(i);
        CHECK(reel.world().ticks() == i && reel.world().hash() == hashes[size_t(i)]);
    }
    reel.go(1000);
    CHECK(reel.world().ticks() == reel.length());
    reel.go(-1);
    CHECK(reel.world().ticks() == 0);

    // One that doesn't win ends where the player stands; one that dies, there.
    CHECK(Reel(level, "R15").length() == 20);
    CHECK(Reel(level, "W40").length() == 40);
    CHECK(Reel(level, "").length() == 0 && Reel(level, "nonsense").length() == 0);
    level.setGround(3, 1, Ground::kWater);
    CHECK(Reel(level, run).length() == 20);
}

// Played up to a place and on from there, it's one game: it can be won, and gone back in to its start.
void testPlayedTo() {
    const Level level = levelOf({"########", "#@....X#", "#......#", "########"});
    Recording run;
    CHECK(!Recording::parse("R20W5R30", run));
    for (const int ticks : {0, 7, 20, 23, 26}) {
        Playthrough game = playedTo(level, run, ticks);
        CHECK(game.world().ticks() == ticks);
        for (int i = 0; i < 10; ++i)
            game.tick(Direction::kDown);
        for (int i = 0; i < 60; ++i)
            game.tick(Direction::kRight);
        for (int i = 0; i < 20; ++i)
            game.tick(Direction::kUp);
        CHECK(game.world().status() == Status::kWon && proveRun(level, game.recording().text()).solved);
        while (game.rewind()) {}
        CHECK(game.world().ticks() == 0 && game.recording().text().empty());
    }
    // It goes no further than the end.
    CHECK(playedTo(level, run, 1000).world().status() == Status::kWon);
}

void testBreakage() {
    using Kind = Breakage::Kind;
    Level worked = levelOf({"########", "#@.*..X#", "#......#", "########"});
    worked.solution = "R50";
    const auto broken = [&worked](const Level &level, bool known = true) {
        return findBreakage(level, worked.solution, known ? &worked : nullptr);
    };
    CHECK(prove(worked).solved && broken(worked).kind == Kind::kNone && breakageText(broken(worked)).empty());

    Level level = worked;
    level.setGround(5, 1, Ground::kWall);
    Breakage b = broken(level);
    CHECK(b.kind == Kind::kBlocked && b.move == 4 && b.ticks == 30 && b.cell == Cell({5, 1}));
    CHECK(breakageText(b) == "At move 4 the player can't go on.");
    // Without the level as it was, all that shows is where it ends.
    b = broken(level, false);
    CHECK(b.kind == Kind::kUnfinished && b.move == 3 && b.ticks == 30 && b.cell == Cell({4, 1}));
    CHECK(breakageText(b) == "After its last move, the player isn't at the exit.");

    level = worked;
    level.setThing(3, 2, defaultThing(ThingKind::kGem));
    b = broken(level);
    CHECK(b.kind == Kind::kExitShut && b.move == 5 && b.cell == Cell({6, 1}) && b.gems == 1);
    CHECK(breakageText(b) == "At move 5 the exit is shut: 1 gem is still to be found.");
    level.setThing(3, 2, {});
    level.setGround(3, 2, Ground::kGoal);
    CHECK(breakageText(broken(level)) == "At move 5 the exit is shut: 1 goal square has no boulder.");

    level = worked;
    level.setGround(4, 1, Ground::kWater);
    b = broken(level);
    CHECK(b.kind == Kind::kDied && b.move == 3 && b.cell == Cell({4, 1}));
    CHECK(breakageText(b) == "At move 3 the player drowns.");

    level = worked;
    level.setGround(4, 1, Ground::kRollerDown);
    b = broken(level);
    CHECK(b.kind == Kind::kElsewhere && b.move == 3 && b.cell == Cell({4, 2}));

    // The whole level moved over by a cell still goes the same way.
    LevelEdit moved(worked);
    moved.resize(9, 5);
    moved.shift(Direction::kDown);
    moved.shift(Direction::kRight);
    CHECK(prove(moved.level()).solved);
    moved.paint(5, 2, {false, Ground::kWall, {}, 0});
    b = broken(moved.level());
    CHECK(b.kind == Kind::kBlocked && b.cell == Cell({5, 2}));

    worked.solution = "nonsense";
    CHECK(broken(worked).kind == Kind::kNone);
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
    // It pulls levers in their turns, breaks a pipe whose water is in the way, and puts a mirror into a beam.
    Level levers = levelOf({"#eee###", "#@..|X#", "#######"});
    levers.setLeverTurn(1, 0, 2);
    levers.setLeverTurn(2, 0, 3);
    CHECK(beaten(levers));
    CHECK(beaten(levelOf({"#######", "#..2.X#", "#@....#", "#######"})));
    CHECK(beaten(levelOf({"#########", "#]......#", "#..\\...##", "#@....|X#", "###c#####"})));
    // A boulder in a corner can't be got to its goal square.
    CHECK(solve(levelOf({"######", "#O@.X#", "#..0.#", "######"}), 50000).outcome == Outcome::kUnsolvable);
    CHECK(solve(levelOf({"#######", "#@....#", "#.O.O.#", "#.0..0#", "#...X.#", "#######"}), 50000).outcome ==
          Outcome::kSolved);
    CHECK(solve(levelOf({"######", "#@(.X#", "######"}), 50000).outcome == Outcome::kUnsolvable);
    // A step at a time, it's the same search.
    const Level small = levelOf({"########", "#@.O.~X#", "#..#.~##", "########"});
    Solver solver(small);
    CHECK(solver.result().outcome == Outcome::kUnfinished && solver.memory() > 0);
    size_t looked = 0;
    while (solver.step()) {
        CHECK(solver.result().outcome == Outcome::kUnfinished && solver.result().states >= looked);
        looked = solver.result().states;
    }
    CHECK(solver.result().outcome == Outcome::kSolved && !solver.step());
    CHECK(solver.result().solution == solve(small, 50000).solution);

    CHECK(solve(levelOf({"#########", "#@.....X#", "#.......#", "#########"}), 3).outcome == Outcome::kUnfinished);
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

// Its chapters can all be opened, and what's beside its levels is there and can be shown and played.
void testStarterStories() {
    Pack pack;
    if (const Error err = Pack::load(RELUVA_SOURCE_DIR "/src/engines/tilepuzzle/starter", pack))
        return test::fail(err.message);
    for (const GameProblem &problem : checkGame(pack))
        test::fail(problem.text);
    CHECK(pack.chapters.size() >= 3 && pack.ending.ready());
    std::set<std::string> tunes{pack.titleTune()};
    for (size_t i = 0; i < pack.levels.size(); ++i)
        tunes.insert(pack.levelTune(i));
    for (const Tale *tale : pack.tales()) {
        CHECK(tale->ready());
        if (!tale->story.music.empty())
            tunes.insert(tale->story.music);
        for (const StoryPage &page : tale->story.pages) {
            Surface picture;
            if (!page.picture.empty())
                if (const Error err = loadPicture(pathOf(pack.folder, page.picture), picture))
                    test::fail(page.picture + ": " + err.message);
            // Each page fits on one screen.
            CHECK(!page.empty() && storyRows(page).size() <= storyRoom(!page.picture.empty()));
        }
    }
    CHECK(tunes.size() >= 4 && !tunes.contains(""));
    for (const std::string &file : tunes) {
        Tune tune;
        if (const Error err = loadTune(pathOf(pack.folder, file), tune))
            test::fail(file + ": " + err.message);
    }
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.solutions",
                                        {
                                            {"recording", [](const auto &) { testRecording(); }},
                                            {"reading", [](const auto &) { testReading(); }},
                                            {"rewind", [](const auto &) { testRewind(); }},
                                            {"proof", [](const auto &) { testProof(); }},
                                            {"medals", [](const auto &) { testMedals(); }},
                                            {"replay", [](const auto &) { testReplay(); }},
                                            {"reel", [](const auto &) { testReel(); }},
                                            {"played up to a place", [](const auto &) { testPlayedTo(); }},
                                            {"breakage", [](const auto &) { testBreakage(); }},
                                            {"solver", [](const auto &) { testSolver(); }},
                                            {"starter game", [](const auto &) { testStarterGame(); }},
                                            {"starter stories", [](const auto &) { testStarterStories(); }},
                                        });

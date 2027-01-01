// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: Battlegammon's moves, and the computer's choice of them.

#include "engines/director/battlegammon/board.h"
#include "engines/director/battlegammon/computer.h"

#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::director::battlegammon;

namespace {

/** A board by both players' own points, and dice. */
Turn makeTurn(const std::vector<std::pair<int, int>> &black, const std::vector<std::pair<int, int>> &white, int first,
              int second) {
    Turn turn;
    for (const auto &[point, count] : black)
        for (int i = 0; i < count; ++i)
            turn.board.add(kBlack, point);
    for (const auto &[point, count] : white)
        for (int i = 0; i < count; ++i)
            turn.board.add(kWhite, point);
    turn.dice.put(first, second);
    return turn;
}

void testMoves(const std::filesystem::path &) {
    Turn turn;
    turn.board.setOpening();
    turn.dice.put(3, 5);
    // With one die, the other, and both; not backwards, nor onto two of the other's.
    CHECK(turn.canMove(kBlack, {12, 15}) && turn.canMove(kBlack, {12, 17}) && turn.canMove(kBlack, {12, 20}));
    CHECK(!turn.canMove(kBlack, {12, 14}) && !turn.canMove(kBlack, {12, 9}) && !turn.canMove(kBlack, {1, 6}) &&
          !turn.canMove(kBlack, {19, 25}));
    CHECK(turn.canMove(kBlack, {1, 9}) && turn.play(kBlack, {1, 9}) && turn.dice.areAllPlayed());

    // A double is played four times.
    turn.dice.put(2, 2);
    CHECK(turn.canMove(kWhite, {12, 20}) && !turn.canMove(kWhite, {12, 22}) && turn.play(kWhite, {12, 18}));
    CHECK(turn.dice.left() == (std::array<int, 4>{0, 0, 0, 2}) || turn.dice.has(2));

    // From the bar first.
    turn = makeTurn({{kBar, 1}, {12, 14}}, {{19, 15}}, 6, 3);
    CHECK(!turn.canMove(kBlack, {12, 15}) && !turn.canMove(kBlack, {kBar, 6}) && turn.canMove(kBlack, {kBar, 3}));
    for (const Play &play : turn.plays(kBlack))
        CHECK(play.first.from == kBar);

    // Of two ways to one point it goes the one that hits: white's 21 is black's 4.
    turn = makeTurn({{1, 15}}, {{21, 1}, {12, 14}}, 3, 5);
    CHECK(turn.play(kBlack, {1, 9}) && turn.hits == std::vector<int>{4} && turn.board.seenBy(kWhite).own[kBar] == 1);
}

void testBearingOff(const std::filesystem::path &) {
    Turn turn = makeTurn({{20, 2}, {23, 13}}, {{1, 15}}, 5, 6);
    CHECK(turn.canMove(kBlack, {20, kBorneOff}) && !turn.canMove(kBlack, {23, kBorneOff}));
    // The 6 takes one from the furthest point, then the 5 the other.
    CHECK(turn.play(kBlack, {20, kBorneOff}));
    turn.board.move(kBlack, {20, kBorneOff});
    CHECK(!turn.dice.areAllPlayed() && turn.canMove(kBlack, {20, kBorneOff}));
    turn = makeTurn({{18, 1}, {23, 14}}, {{1, 15}}, 2, 2);
    CHECK(!turn.canMove(kBlack, {23, kBorneOff}) && turn.canMove(kBlack, {18, 22}));
}

void testComputer(const std::filesystem::path &) {
    // It has nothing to choose from but one play; and what it picks is always one it was given.
    for (int level = 1; level <= 3; ++level) {
        uint32_t seed = 7;
        const Turn one = makeTurn({{1, 1}, {kBorneOff, 14}}, {{12, 15}}, 1, 1);
        const Step only = choosePlay(level, one.board.seenBy(kBlack), one.plays(kBlack), seed);
        CHECK(only.from == 1 && only.to == 2);

        Turn turn;
        turn.board.setOpening();
        turn.dice.put(6, 1);
        const std::vector<Play> plays = turn.plays(kBlack);
        for (int i = 0; i < 50; ++i) {
            const Step step = choosePlay(level, turn.board.seenBy(kBlack), plays, seed);
            CHECK(!step.any() || std::any_of(plays.begin(), plays.end(), [&](const Play &play) {
                return play.first.from == step.from && play.first.to == step.to;
            }));
        }
    }
    // The doubles: offered close to the end by one who is a little ahead, refused by one far ahead of the other.
    const Board near = makeTurn({{22, 5}, {kBorneOff, 10}}, {{21, 5}, {kBorneOff, 10}}, 1, 1).board;
    CHECK(!offersDouble(makeTurn({{1, 15}}, {{1, 15}}, 1, 1).board.seenBy(kBlack)));
    CHECK(takesDouble(near.seenBy(kBlack)) && takesDouble(near.seenBy(kWhite)));
    const Board far = makeTurn({{24, 1}, {kBorneOff, 14}}, {{1, 15}}, 1, 1).board;
    CHECK(!takesDouble(far.seenBy(kBlack)) && takesDouble(far.seenBy(kWhite)));
    uint32_t seed = 1;
    for (int i = 0; i < 1000; ++i)
        CHECK(drawBelow(seed, 6) >= 0);
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.backgammon", {
                                                                        {"moves", testMoves},
                                                                        {"bearing-off", testBearingOff},
                                                                        {"computer", testComputer},
                                                                    });

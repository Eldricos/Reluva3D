// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's rules, on a small board made up here: the random
// numbers, the deal, the way across the board, suggestions and turns
// (docs/engines/cluemd/systems/playing.md).

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/match.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;

namespace {

using Choice = Match::Choice;

// The Cloak Room opens on square 0 of a line, 0 to 5; the first room is off 2.
Board line() {
    Board board;
    board.places[Board::kCloakRoom].ways = {0};
    for (uint8_t i = 0; i < 6; ++i)
        board.places[i].ways = {uint8_t(i ? i - 1 : Board::kCloakRoom), uint8_t(i + 1)};
    board.places[2].ways.push_back(Board::kFirstRoom);
    board.places[Board::kFirstRoom].ways = {2, 5};
    return board;
}

Players people(const std::vector<size_t> &playing) {
    Players players;
    for (const size_t i : playing)
        players[i].kind = PlayerKind::kHuman;
    return players;
}

void testChance() {
    // The original's, by its own functions (0152:1dbb and 05fb:000f).
    Chance original(Chance::Kind::kOriginal, 7);
    CHECK(original.below(256) == 142 && original.below(256) == 153);
    original.skip();
    CHECK(original.below(12) == 59 % 12);

    // Reluva's: any number, the same for the same seed, and nothing to skip.
    Chance a(Chance::Kind::kReluva, 1);
    Chance b(Chance::Kind::kReluva, 1);
    std::array<int, 6> thrown = {};
    for (int i = 0; i < 600; ++i) {
        const Dice dice = a.dice();
        b.skip();
        const Dice same = b.dice();
        CHECK(dice.first == same.first && dice.second == same.second);
        ++thrown.at(size_t(dice.first - 1));
        ++thrown.at(size_t(dice.second - 1));
    }
    CHECK(std::ranges::all_of(thrown, [](int times) { return times > 140 && times < 260; }));
}

void testDeal() {
    const Board board = line();
    // As the original deals it (0392:029c): the solution, the cards in the
    // order they come, who begins, and what they throw.
    Chance original(Chance::Kind::kOriginal, 7);
    Match match(board, people({0, 1, 2}), original);
    match.begin(original);
    const Theory solution = {11, 16, 23};
    CHECK(match.solution() == solution && match.current == 0);
    CHECK(match.seats[0].cards == std::vector<uint8_t>({21, 26, 6, 25, 9, 13, 10, 17, 14}));
    CHECK(match.seats[1].cards == std::vector<uint8_t>({1, 5, 2, 3, 15, 19, 29, 8, 18}));
    CHECK(match.seats[2].cards == std::vector<uint8_t>({20, 7, 27, 12, 30, 24, 22, 4, 28}));
    const Dice dice = original.dice();
    CHECK(dice.first == 5 && dice.second == 3);

    // Whoever plays, every card is in one place, and in its owner's notes.
    for (uint32_t seed = 0; seed < 20; ++seed) {
        Chance chance(Chance::Kind::kReluva, seed);
        const std::vector<size_t> playing = seed % 2 ? std::vector<size_t>{1, 4, 5, 9} : std::vector<size_t>{9};
        Match dealt(board, people(playing), chance);
        dealt.begin(chance);
        std::array<int, kCards> times = {1};
        for (const uint8_t card : {dealt.solution().room, dealt.solution().suspect, dealt.solution().weapon})
            ++times.at(card);
        for (size_t who = 0; who < dealt.seats.size(); ++who) {
            const Seat &seat = dealt.seats[who];
            const bool plays = std::ranges::find(playing, who) != playing.end();
            CHECK(seat.out == !plays && seat.cards.empty() == !plays && seat.place == Board::kCloakRoom);
            CHECK(std::ranges::count(seat.notes, kOwnMark) == int(seat.cards.size()));
            for (const uint8_t card : seat.cards) {
                ++times.at(card);
                CHECK(seat.notes[size_t(card - 1)] == kOwnMark);
            }
        }
        CHECK(std::ranges::count(times, 1) == kCards);
        CHECK(!dealt.seat().out);
    }
}

void testWalk() {
    Walk walk;
    walk.begin(9, {2, 5});
    walk.add(10);
    walk.add(11);
    walk.add(12);
    CHECK(walk.dice().first == 0 && walk.dice().second == 4 && walk.steps() == 7);
    CHECK(walk.pending() && walk.passes(9) && walk.passes(12) && !walk.passes(13));
    CHECK(walk.step() == 10 && walk.steps() == 6 && walk.walked() == 1);
    // Back on the second die until it's full, wherever they came from (04b9:0bbb).
    walk.takeBack();
    walk.takeBack();
    CHECK(walk.dice().first == 0 && walk.dice().second == 6 && !walk.pending());
    walk.add(11);
    walk.end();
    CHECK(walk.places() == std::vector<uint8_t>{10} && !walk.steps() && !walk.dice().total() && !walk.pending());
}

void testWay() {
    const Board board = line();
    Chance chance(Chance::Kind::kReluva, 1);
    Match match(board, people({0, 1, 2}), chance);
    match.current = 0;
    Walk &walk = match.walk;
    walk.begin(Board::kCloakRoom, {1, 3});
    CHECK(match.canStop() && match.alone() == false && !match.stuck());
    CHECK(match.choice(1) == Choice::kNotThere && match.choice(Board::kCloakRoom) == Choice::kNotThere);
    CHECK(match.choice(0) == Choice::kStep);
    // Someone can be passed, but not stopped on, nor stepped to last.
    match.seats[1].place = 0;
    walk.add(0);
    CHECK(!match.canStop() && match.choice(0) == Choice::kBack);
    walk.add(1);
    CHECK(match.canStop() && match.choice(0) == Choice::kNotThere);
    match.seats[2].place = 3;
    walk.add(2);
    CHECK(walk.dice().total() == 1 && match.choice(3) == Choice::kNotThere);
    CHECK(match.choice(Board::kFirstRoom) == Choice::kStep);
    walk.add(Board::kFirstRoom);
    CHECK(match.choice(5) == Choice::kNothing && match.choice(4) == Choice::kNotThere);

    // Behind someone with one step left; and then with nowhere to go at all.
    const auto standAt = [&](uint8_t place, Dice dice) {
        match.seat().place = place;
        walk.begin(place, dice);
    };
    standAt(4, {0, 1});
    CHECK(match.inTheWay() == 2 && !match.stuck() && !match.canStop());
    match.seats[1].place = 5;
    CHECK(match.stuck());
    standAt(4, {0, 2});
    CHECK(match.inTheWay() == -1 && !match.stuck());
    // There's room for everyone in a room.
    match.seats[1].place = Board::kFirstRoom;
    standAt(2, {0, 1});
    CHECK(match.alone());
    CHECK(match.inTheWay() == 2 && match.choice(Board::kFirstRoom) == Choice::kStep);
}

void testSuggesting() {
    const Board board = line();
    Chance original(Chance::Kind::kOriginal, 7);
    Match match(board, people({0, 1, 2}), original); // testDeal's
    match.begin(original);
    const Theory theory = {5, 19, 24};
    const std::vector<Answer> answers = match.answers(theory);
    CHECK(answers.size() == 2);
    CHECK(answers.size() == 2 && answers[0].who == 1 && answers[0].cards == std::vector<uint8_t>({5, 19}) &&
          answers[1].who == 2 && answers[1].cards == std::vector<uint8_t>{24});
    // Nobody is asked for their own, and those out are asked still.
    CHECK(match.answers(Theory(6, 13, 25)).empty());
    match.seats[1].out = true;
    CHECK(match.answers(theory).size() == 2);

    // The suspect comes to the room, whether anyone plays them or not.
    match.call(theory);
    CHECK(match.seats[6].place == Board::kFirstRoom + 4 && match.seats[6].called);
    match.seats[6].called = false;
    match.call(theory);
    CHECK(!match.seats[6].called); // already there

    match.next();
    CHECK(match.current == 2);
    match.seats[0].out = true;
    match.next();
    CHECK(match.current == 2 && !match.over()); // the last one left plays on
    match.seats[2].out = true;
    CHECK(match.over());
}

} // namespace

static const test::Suite kSuite("cluemd.unit.match",
                                {
                                    {"chance", [](const std::filesystem::path &) { testChance(); }},
                                    {"deal", [](const std::filesystem::path &) { testDeal(); }},
                                    {"walk", [](const std::filesystem::path &) { testWalk(); }},
                                    {"way", [](const std::filesystem::path &) { testWay(); }},
                                    {"suggesting", [](const std::filesystem::path &) { testSuggesting(); }},
                                });

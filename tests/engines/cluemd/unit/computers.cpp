// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's computer players: what they work out, where they
// go, and what they suggest (docs/engines/cluemd/systems/computers.md).
// Whole games are compared with the original's by
// tools/cluemd-re/emu/computers.py.

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/computers.h"
#include "engines/cluemd/game/deductions.h"
#include "engines/cluemd/game/match.h"
#include "tests/engines/cluemd/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;

namespace {

using Known = Deductions::Known;
using News = Deductions::News;

constexpr int kSolution = Deductions::kSolution;

// Three computers' game on install.h's board. Their cards, and the solution:
// 21 26 6 25 9 13 10 17 14, 1 5 2 3 15 19 29 8 18, 20 7 27 12 30 24 22 4 28,
// and 11 16 23.
struct Table {
    explicit Table(Levels levels = Levels::kOne, PlayerKind kind = PlayerKind::kComputer1)
        : board(made()), match(board, three(kind), chance), computers(board, match, chance, levels) {
        match.current = 0;
        computers.begin();
    }
    static Board made() {
        Board board;
        for (size_t i = 0; i < board.places.size(); ++i)
            board.places[i] = {uint16_t(i), test::cluemdWays(i)};
        return board;
    }
    static Players three(PlayerKind kind) {
        Players players;
        for (const size_t i : {0, 1, 2})
            players[i].kind = kind;
        return players;
    }
    // Has whose turn it is see a card of another's.
    void see(int whose, const std::vector<uint8_t> &cards) {
        for (const uint8_t card : cards)
            computers.see({whose, card});
    }
    // Has them suggest, and everyone learn from it.
    void suggest(const Theory &theory) {
        computers.learn(theory, match.answers(theory));
        computers.think();
    }
    const Deductions &known(int who) const { return computers.knowledge()[size_t(who)]; }

    Chance chance{Chance::Kind::kOriginal, 7};
    Board board;
    Match match;
    Computers computers;
};

void testDeductions() {
    const Table table;
    std::vector<News> heard;
    const auto hear = [&](News news) { heard.push_back(news); };

    Deductions known;
    known.begin(table.match, 0);
    CHECK(known.of(0, 21) == Known::kHas && known.of(1, 21) == Known::kHasNot &&
          known.of(kSolution, 21) == Known::kHasNot);
    CHECK(known.of(3, 1) == Known::kHasNot && known.of(1, 1) == Known::kNothing); // who isn't there has nothing
    CHECK(known.couldHave(1) == 4 && known.couldHave(21) == 0);

    // All nine of theirs are known, so they haven't the others.
    CHECK(known.workOut(table.match, hear) && heard == std::vector<News>{News::kAllCardsKnown});
    CHECK(known.of(0, 1) == Known::kHasNot && known.couldHave(1) == 3);
    CHECK(!known.workOut(table.match, hear));

    // What nobody has is the solution's; and then its other suspects aren't.
    heard.clear();
    CHECK(known.hasNot(1, 16) && known.hasNot(2, 16) && !known.hasNot(2, 16));
    CHECK(known.workOut(table.match, hear) && std::ranges::count(heard, News::kSolutionCardFound) == 1);
    CHECK(known.solution(16) && known.solutionFrom(kFirstSuspectCard, kSuspects) == 16);
    CHECK(known.of(kSolution, 15) == Known::kHasNot && !known.solutionFrom(kFirstRoomCard, kRooms));

    // Someone who can't have more than nine has all nine.
    for (const uint8_t card : {11, 23, 20, 7, 27, 12, 30, 24, 22, 4, 28})
        known.hasNot(1, card);
    known.workOut(table.match, hear);
    CHECK(std::ranges::all_of(table.match.seats[1].cards,
                              [&](uint8_t card) { return known.of(1, card) == Known::kHas; }));
}

void testLearning() {
    // Nobody had any but who asked: it's the solution, to them; and to the
    // others, that it's nobody else's.
    Table none;
    none.suggest({11, 16, 23});
    CHECK(none.computers.accusation() == none.match.solution());
    CHECK(!none.known(1).solution(16) && none.known(1).of(2, 16) == Known::kHasNot);
    CHECK(none.known(1).couldHave(16) == 2);

    // Unless they hold one of them themselves.
    Table bluff;
    bluff.suggest({11, 13, 23});
    CHECK(!bluff.computers.accusation() && !bluff.known(0).solution(11));

    // One answer: who asked saw the card. Who knows that the one who had it
    // hasn't the other two, knows it as well.
    Table one;
    one.suggest({11, 15, 23});
    CHECK(one.known(0).of(1, 15) == Known::kHas && one.known(2).of(1, 15) == Known::kNothing);
    one.match.current = 1;
    one.suggest({11, 20, 23}); // 2 has one of them
    CHECK(one.known(0).of(2, 20) == Known::kNothing);
    one.suggest({11, 21, 23}); // 2 has none, so it was the other
    CHECK(one.known(0).of(2, 11) == Known::kHasNot && one.known(0).of(2, 20) == Known::kNothing);
    one.suggest({11, 20, 23}); // which they see only now: what was answered before is forgotten
    CHECK(one.known(0).of(2, 20) == Known::kHas);

    // Three answers: one card each.
    Players four = Table::three(PlayerKind::kComputer1);
    four[3].kind = PlayerKind::kHuman;
    Table all;
    Match match(all.board, four, all.chance);
    match.current = 3;
    Computers computers(all.board, match, all.chance, Levels::kOne);
    computers.begin();
    const Theory theory = {uint8_t(match.seats[0].cards[0]), uint8_t(match.seats[1].cards[0]),
                           uint8_t(match.seats[2].cards[0])};
    computers.learn(
        theory,
        {{0, {theory.room}, theory.room}, {1, {theory.suspect}, theory.suspect}, {2, {theory.weapon}, theory.weapon}});
    CHECK(computers.knowledge()[0].of(1, theory.weapon) == Known::kNothing);
    CHECK(computers.knowledge()[0].of(3, theory.weapon) == Known::kHasNot);
    CHECK(computers.knowledge()[0].of(kSolution, theory.suspect) == Known::kHasNot);
}

void testGoing() {
    Table table;
    const Board &board = table.board;
    // Squares by how far they are, whatever's between; the room by its doors,
    // off 122 and 126.
    constexpr int kRoom = Board::kFirstRoom;
    constexpr int kDoor = 122;
    CHECK(distance(board, 5, 5) == 0 && distance(board, 1, 84) == 5 && distance(board, 84, 1) == 5);
    CHECK(distance(board, kRoom, kDoor) == 1 && distance(board, kDoor, kRoom) == 1);
    CHECK(distance(board, kRoom, 128) == 3 && distance(board, 82, kRoom) == 2);
    // And by the secret passage from one room to another, by the doors there.
    Board passage = board;
    passage.places[kRoom].ways = {kDoor, kRoom + 1};
    passage.places[kRoom + 1].ways = {kRoom, 0};
    passage.places[kRoom + 2].ways = {40};
    CHECK(distance(passage, kRoom, kRoom + 1) == 1 && distance(passage, kRoom, 0) == 2);
    CHECK(distance(passage, kRoom, kRoom + 2) == 4);

    // Where they know least; once they know the room, where they know most.
    Seat &seat = table.match.seats[0];
    seat.place = kDoor;
    table.match.walk.begin(seat.place, {1, 0});
    CHECK(table.computers.destination() == kRoom);
    CHECK(table.computers.step(kRoom) == kRoom);
    table.see(1, {1, 2, 3, 5, 8});
    table.see(2, {4, 7, 12});
    CHECK(table.known(0).solutionFrom(kFirstRoomCard, kRooms) == 11); // no other is left
    table.match.walk.begin(seat.place, {});
    CHECK(table.computers.destination() == kRoom + 10);
}

void testSuggesting() {
    Table table;
    Seat &seat = table.match.seats[0];
    CHECK(!table.computers.suggestion()); // not in the Cloak Room
    seat.place = 0;
    CHECK(!table.computers.suggestion());

    // The room they're in; and never a suspect or a weapon they know of
    // while there's one they don't.
    seat.place = Board::kFirstRoom + 3;
    table.see(1, {15, 18, 29});
    for (int i = 0; i < 50; ++i) {
        const Theory theory = table.computers.suggestion().value_or(Theory{});
        CHECK(theory.room == 4);
        for (const uint8_t card : {theory.suspect, theory.weapon})
            CHECK(table.known(0).couldHave(card) > 0);
    }

    // Once they know the room, only there.
    table.see(1, {1, 2, 3, 5, 8});
    table.see(2, {4, 7, 12});
    CHECK(!table.computers.suggestion());
    seat.place = Board::kFirstRoom + 10;
    CHECK(table.computers.suggestion().value_or(Theory{}).room == 11);

    // The highest level, which knows the suspect too, names one that's
    // theirs or the solution's, or that nobody is known to have.
    for (const Levels levels : {Levels::kOne, Levels::kThree}) {
        Table best(levels, PlayerKind::kComputer3);
        best.match.seats[0].place = Board::kFirstRoom + 3;
        best.see(1, {15, 18, 19});
        best.see(2, {20, 22});
        CHECK(best.known(0).solution(16));
        int own = 0;
        for (int i = 0; i < 100; ++i) {
            const uint8_t suspect = best.computers.suggestion().value_or(Theory{}).suspect;
            own += std::ranges::count(best.match.seats[0].cards, suspect) != 0;
        }
        CHECK(levels == Levels::kOne ? own < 5 : own > 50);
    }
}

void testSnooping() {
    // At one who they know the least of, first; and what they see they know.
    Table table;
    table.see(1, {1});
    const Computers::Secret secret = table.computers.snoop();
    CHECK(secret.whose == 2 && std::ranges::count(table.match.seats[2].cards, secret.card) == 1);
    table.computers.see(secret);
    CHECK(table.known(0).of(2, secret.card) == Known::kHas);
}

void testComments() {
    Table table;
    CHECK(!table.computers.takeComment()); // nothing yet, whatever they know of their own
    table.suggest({11, 16, 23});
    int said = 0;
    for (int who = 0; who < kSuspects; ++who)
        said += table.computers.takeComment(who).has_value();
    CHECK(said == 1);
    table.suggest({11, 16, 23});
    const auto comment = table.computers.takeComment();
    CHECK(comment && comment->remark >= 0 && comment->remark < 8 && !table.computers.takeComment());

    table.computers.comment = false;
    table.suggest({11, 16, 23});
    CHECK(!table.computers.takeComment());
}

} // namespace

static const test::Suite kSuite("cluemd.unit.computers",
                                {
                                    {"deductions", [](const std::filesystem::path &) { testDeductions(); }},
                                    {"learning", [](const std::filesystem::path &) { testLearning(); }},
                                    {"going", [](const std::filesystem::path &) { testGoing(); }},
                                    {"suggesting", [](const std::filesystem::path &) { testSuggesting(); }},
                                    {"snooping", [](const std::filesystem::path &) { testSnooping(); }},
                                    {"comments", [](const std::filesystem::path &) { testComments(); }},
                                });

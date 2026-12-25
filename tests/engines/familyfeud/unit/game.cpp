// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A game's families, scores and winnings, Fast Money, and the champions
// (docs/engines/familyfeud/systems/fast-money.md and champions.md).

#include "engines/familyfeud/game/game.h"
#include "tests/engines/familyfeud/chance.h"
#include "tests/engines/familyfeud/files.h"
#include "tests/support/test.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

TypedLine typed(const std::string &text) {
    TypedLine line(kFastMoneyLength);
    for (const char c : text)
        line.type(c);
    line.finish();
    return line;
}

/** Five questions, whose answers are worth 25 and 20. */
Error source(bool /*fastMoney*/, int /*number*/, QuestionFile &out) {
    for (QuestionSet &set : out.sets)
        for (Question &question : set)
            question.answers = {{"FIRST", 25}, {"OTHER", 20}};
    return Error::success();
}

/** A game with its chance and records. */
struct Table {
    test::Chance chance;
    Records records;
    Program program;
    Game game{source, loaded(program), chance.random, records};

    static const Program &loaded(Program &program) {
        CHECK(!program.load(test::MadeUpProgram().file));
        return program;
    }
    void start(int players) {
        chance.next({{0, kRoundFiles}});
        chance.next({{0, 3}});
        CHECK(!game.start());
        game.setPlayers(players);
    }
    /** The four rounds, each cleared by one of the families: 45 points, twice that and then three times. */
    void playRounds(const std::vector<int> &winners) {
        for (const int family : winners) {
            Round &round = game.round();
            round.ring(family);
            round.answer(0);
            round.choose(true);
            round.answer(1);
            game.endRound();
            CHECK(game.nextRound() == (game.roundNumber() < kRounds));
        }
        chance.next({{0, kFastMoneyFiles}});
    }
};

void testFastMoney(const std::filesystem::path & /*tmp*/) {
    QuestionFile file;
    CHECK(!source(true, 1, file));
    const Matcher matcher({}, {});
    test::Chance chance;
    // The same one drawn twice: the next in the family goes first.
    chance.next({{4, 5}, {4, 5}});
    FastMoney game(file.sets[0], matcher, chance.random);
    CHECK(game.member(0) == 0 && game.member(1) == 4 && game.stage() == FastMoney::Stage::kAnswer);

    TypedLine late = typed("FIRST");
    late.drop();
    CHECK(game.answer(typed("FIRTS")) && game.answer(late) && game.answer(typed("DUNNO")));
    CHECK(game.answer(typed("OTHER")) && game.answer(typed("FIRST")));
    CHECK(game.stage() == FastMoney::Stage::kReveal && game.question() == 0 && game.points() == 0);
    const FastMoney::Shown respelt = game.reveal();
    CHECK(respelt.text == "FIRST" && respelt.points == 25);
    const FastMoney::Shown empty = game.reveal();
    CHECK(empty.text.empty() && empty.points == 0);
    for (int i = 0; i < 3; ++i)
        game.reveal();
    CHECK(game.points() == 70 && game.player() == 1 && game.stage() == FastMoney::Stage::kAnswer);

    // Neither the same answer however it's spelt, nor the same wrong one; but nothing, twice.
    CHECK(!game.answer(typed("A FIRST ONE")) && game.question() == 0 && game.answer(typed("OTHER")));
    CHECK(game.answer(late) && !game.answer(typed("DUNNO")) && game.answer(typed("FIRST")));
    CHECK(game.answer(typed("FIRST")) && game.answer(typed("OTHER")));
    for (int i = 0; i < 5; ++i)
        game.reveal();
    CHECK(game.stage() == FastMoney::Stage::kOver && game.points() == 160 && !game.won());
}

void testAgainstComputer(const std::filesystem::path & /*tmp*/) {
    Table table;
    table.records.champions = {{"ABLES", 900}, {"BAKERS", 500}};
    table.start(1);
    // The computer's name isn't the player's: the next one is.
    table.chance.next({{4, 5}});
    CHECK(!table.game.setName(0, "") && table.game.setName(0, "FIVES"));
    CHECK(table.game.family(1).name == "ONES" && table.game.family(1).computer && !table.game.family(0).computer);

    table.playRounds({0, 1, 1, 0});
    CHECK(table.game.family(0).score == 45 + 135 && table.game.family(1).score == 45 + 90);
    table.chance.next({{1, 5}, {2, 5}});
    CHECK(!table.game.drawFastMoney() && table.game.leader() == 0);
    table.game.startFastMoney();
    FastMoney &fastMoney = table.game.fastMoney();
    for (const char *text : {"FIRST", "OTHER"}) {
        for (int i = 0; i < 5; ++i)
            CHECK(fastMoney.answer(typed(text)));
        for (int i = 0; i < 5; ++i)
            fastMoney.reveal();
    }
    // The points count as dollars, with the prize on top.
    CHECK(fastMoney.points() == 225 && fastMoney.won() && table.game.winnings() == 180 + 225 + 10000);
    CHECK(table.game.finish() == size_t(0) && table.chance.spent());
    CHECK(table.records.champions.size() == 3 && table.records.champions[0].name == "FIVES");
    CHECK(table.records.asked.rounds[1][0] == 1 && table.records.asked.fastMoney[1][0] == 1);
}

void testComputerWins(const std::filesystem::path & /*tmp*/) {
    Table table;
    table.records.champions = {{"ABLES", 900}, {"BAKERS", 500}};
    table.start(1);
    table.chance.next({{1, 5}});
    CHECK(table.game.setChampion(0, 0) && table.game.family(0).wonBefore == 900);
    table.playRounds({1, 1, 1, 0});
    CHECK(!table.game.drawFastMoney());
    table.game.startFastMoney();
    CHECK(table.game.leader() == 1 && table.game.excuse() < 3);
    // A returning champion that loses is a champion no more.
    CHECK(!table.game.finish() && table.records.champions.size() == 1);
    CHECK(table.records.champions[0].name == "BAKERS" && table.chance.spent());
}

void testTwoFamilies(const std::filesystem::path & /*tmp*/) {
    Table table;
    table.records.champions = {{"ABLES", 900}, {"BAKERS", 500}, {"CHARLIES", 100}};
    table.start(2);
    CHECK(table.game.setChampion(0, 1) && !table.game.setChampion(1, 1) && !table.game.setName(1, "BAKERS"));
    CHECK(table.game.setChampion(1, 0));
    // 45 and 90 against 135: with as many points, it's the first family.
    table.playRounds({0, 0, 0, 1});
    CHECK(table.game.family(0).score == 180);
    table.chance.next({{0, 5}, {1, 5}});
    CHECK(!table.game.drawFastMoney() && table.game.leader() == 0);
    table.game.startFastMoney();
    CHECK(table.game.wonToday() == 180 && table.game.winnings() == 500 + 180);
    CHECK(table.game.finish() == size_t(0) && table.records.champions.size() == 2);
    CHECK(table.records.champions[0].name == "BAKERS" && table.records.champions[0].winnings == 680);

    // A new game forgets the last one's families.
    table.start(2);
    CHECK(table.game.family(0).name.empty() && table.game.family(0).score == 0 && table.game.roundNumber() == 0);
    CHECK(table.game.leader() == 0 && table.chance.spent());
}

void testChampions(const std::filesystem::path & /*tmp*/) {
    std::vector<Champion> list;
    for (int i = 0; i < 10; ++i)
        list.push_back({"F" + std::to_string(i), 1000 - i * 100});
    // The tenth's place, even with less; and after one that has as much.
    std::vector<Champion> full = list;
    CHECK(recordWinner(full, {"NEW", 50}, std::nullopt, std::nullopt) == 9 && full.size() == 10);
    CHECK(full[9].name == "NEW" && full[8].name == "F8");
    full = list;
    CHECK(recordWinner(full, {"NEW", 900}, std::nullopt, std::nullopt) == 2 && full[1].name == "F1");
    // A loser's place is closed up first, so that there's room.
    full = list;
    CHECK(recordWinner(full, {"NEW", 50}, std::nullopt, 0) == 9 && full.size() == 10 && full[8].name == "F9");
    full = list;
    CHECK(recordWinner(full, {"F5", 5000}, 5, 2) == 0 && full.size() == 9 && full[2].name == "F1");
    CHECK(full[5].name == "F6");
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.game", {{"Fast Money", testFastMoney},
                                                         {"against the computer", testAgainstComputer},
                                                         {"the computer wins", testComputerWins},
                                                         {"two families", testTwoFamilies},
                                                         {"champions", testChampions}});

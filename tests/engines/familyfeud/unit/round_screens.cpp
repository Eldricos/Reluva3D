// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The rounds as they're played: what's asked in turn, what's heard, and who
// gets the points (docs/engines/familyfeud/systems/screens.md and rounds.md).

#include "engines/familyfeud/ui/round_screens.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/engines/familyfeud/player_host.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

/** Every question alike: a top answer of 45 points, and others of 25 and 10. */
Error source(bool /*fastMoney*/, int /*number*/, QuestionFile &out) {
    for (QuestionSet &set : out.sets)
        for (Question &question : set) {
            question.text = "A LONG QUESTION THAT GOES ON FOR MORE THAN A LINE";
            question.answers = {{"FIRST", 45}, {"OTHER", 25}, {"THIRD", 10}};
        }
    return Error::success();
}

/** A game with its players, ready for the first round. */
struct Table {
    Table(const std::filesystem::path &tmp, int players, uint16_t clock = 0) {
        test::makeFamilyFeud(tmp / "game");
        CHECK(!data.open(tmp / "game"));
        host.clock = clock;
        host.press(Asked::kAnything, std::string(20, ' '));
        stage.emplace(host, data, ShowOptions{});
        game.emplace(source, data.program(), random, records);
        CHECK(!game->start());
        game->setPlayers(players);
        CHECK(game->setName(0, "ADA") && (players == 1 || game->setName(1, "BOB")));
    }

    void play() { RoundScreens(*stage, *game, random).play(); }
    /** The tunes so far, without those of a line that's typed. */
    std::vector<TuneId> tunes() const {
        std::vector<TuneId> heard = host.tunes;
        std::erase_if(heard, [](TuneId id) { return id == TuneId::kAsk || id == TuneId::kSecond; });
        return heard;
    }

    test::PlayerHost host;
    GameData data;
    Random random{[this] { return host.clock; }};
    Records records;
    std::optional<Stage> stage;
    std::optional<Game> game;
};

using Tunes = std::vector<TuneId>;

void testCleared(const std::filesystem::path &tmp) {
    Table table(tmp, 2);
    table.host.press(Asked::kRing, "xA");
    table.host.type("first");
    table.host.press(Asked::kChoice, "31");
    table.host.type("OTHER");
    table.host.type("THIRD");
    table.play();
    CHECK(table.tunes() ==
          Tunes({TuneId::kFaceOff, TuneId::kTopAnswer, TuneId::kKey, TuneId::kAnswer, TuneId::kLastAnswer}));
    CHECK(table.game->family(0).score == 80 && table.game->family(1).score == 0);
    CHECK(table.game->round().stage() == Round::Stage::kOver && !table.host.left());
}

// The second to answer has the board; it passes, the others strike out, and it steals.
void testStolen(const std::filesystem::path &tmp) {
    Table table(tmp, 2);
    table.host.press(Asked::kRing, "l");
    table.host.type("NONSENSE");
    table.host.type("THIRD");
    table.host.press(Asked::kChoice, "2");
    table.host.type("OTHER");
    table.host.type("OTHER"); // used: another is asked for, on the same clock
    table.host.type("QQQ");
    table.host.letTimePass();
    table.host.type("QQQ");
    table.host.type("FIRST");
    table.play();
    CHECK(table.tunes() == Tunes({TuneId::kFaceOff, TuneId::kWrong, TuneId::kAnswer, TuneId::kKey, TuneId::kAnswer,
                                  TuneId::kWrong, TuneId::kWrong, TuneId::kWrong, TuneId::kLastTopAnswer}));
    CHECK(table.game->family(0).score == 80 && table.game->family(1).score == 0);
}

// Neither of the two knows it: the families guess in turn. The rest is shown at the end.
void testEither(const std::filesystem::path &tmp) {
    Table table(tmp, 2);
    table.host.press(Asked::kRing, "A");
    for (const char *line : {"QQQ", "QQQ", "QQQ", "OTHER"})
        table.host.type(line);
    table.host.press(Asked::kChoice, "2");
    for (int i = 0; i < 4; ++i)
        table.host.type("QQQ");
    table.play();
    CHECK(std::ranges::count(table.host.tunes, TuneId::kWrong) == 7);
    CHECK(std::ranges::count(table.host.tunes, TuneId::kReveal) == 2);
    CHECK(table.game->family(0).score + table.game->family(1).score == 25);
}

// Against the computer, whatever its clock says: the round ends, and its points are somebody's.
void testComputer(const std::filesystem::path &tmp) {
    int won = 0;
    int lost = 0;
    for (int clock = 0; clock < 40; ++clock) {
        Table table(tmp, 1, uint16_t(clock * 611));
        CHECK(table.game->family(1).computer);
        table.host.waitToRing(clock % 8);
        table.host.press(Asked::kRing, clock % 5 == 0 ? "x" : " ");
        table.host.press(Asked::kChoice, std::string(3, clock % 2 == 0 ? '1' : '2'));
        for (int i = 0; i < 12; ++i)
            table.host.type(i % 4 == 0 ? "THIRD" : i % 4 == 1 ? "FIRST" : "QQQ");
        table.play();
        CHECK(!table.host.left() && table.game->round().stage() == Round::Stage::kOver);
        const int32_t mine = table.game->family(0).score;
        const int32_t its = table.game->family(1).score;
        CHECK(std::min(mine, its) == 0 && mine + its >= 10 && mine + its <= 80);
        mine > 0 ? ++won : ++lost;
    }
    CHECK(won > 0 && lost > 0);
}

// Later rounds pay two and three times the points, and say so.
void testDoubled(const std::filesystem::path &tmp) {
    Table table(tmp, 2);
    for (int round = 0; round < kRounds; ++round) {
        table.host.press(Asked::kRing, "A");
        table.host.type("FIRST");
        table.host.press(Asked::kChoice, "1");
        table.host.type("OTHER");
        table.host.type("THIRD");
        table.play();
        CHECK(table.game->nextRound() == (round < kRounds - 1));
    }
    CHECK(table.game->family(0).score == 80 * (1 + 1 + 2 + 3));
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.round_screens", {{"the board cleared", testCleared},
                                                                  {"the pot stolen", testStolen},
                                                                  {"families in turn", testEither},
                                                                  {"against the computer", testComputer},
                                                                  {"double and triple", testDoubled}});

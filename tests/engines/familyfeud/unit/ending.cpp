// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What follows the fourth round: Fast Money as it's played, the computer's
// excuse, what's won, the champions and their file, and another game
// (docs/engines/familyfeud/systems/screens.md, fast-money.md and champions.md).

#include "engines/familyfeud/ui/ending.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/engines/familyfeud/player_host.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

/** Every question alike: a top answer of 45 points, and others of 25 and 5. */
Error source(bool /*fastMoney*/, int /*number*/, QuestionFile &out) {
    for (QuestionSet &set : out.sets)
        for (Question &question : set) {
            question.text = "THING";
            question.answers = {{"FIRST", 45}, {"OTHER", 25}, {"THIRD", 5}};
        }
    return Error::success();
}

/** A game whose four rounds are over, and the player at it. */
struct Table {
    Table(const std::filesystem::path &tmp, int players, int winner, std::optional<size_t> champion = {},
          QuestionSource questions = source)
        : files(tmp / "game", tmp / "saves") {
        test::makeFamilyFeud(tmp / "game");
        CHECK(!data.open(tmp / "game"));
        records.champions = {{"SMITH", 30000}, {"RAY", 500}};
        stage.emplace(host, data, ShowOptions{});
        game.emplace(std::move(questions), data.program(), random, records);
        CHECK(!game->start());
        game->setPlayers(players);
        CHECK(champion ? game->setChampion(0, *champion) : game->setName(0, "ADA"));
        CHECK(players == 1 || game->setName(1, "BOB"));
        do {
            Round &round = game->round();
            round.ring(winner);
            round.answer(0);
            round.choose(true);
            round.answer(1);
            round.answer(2);
            game->endRound();
        } while (game->nextRound());
        host.press(Asked::kAnything, " ");
    }
    /** Plays the ending; gives whether another game's wanted. */
    bool play() {
        Ending ending(*stage, *game, records, files);
        CHECK(!ending.play());
        return ending.another();
    }
    /** The five answers of a member who gives the same to each question. */
    void giveFive(const std::string &answer) {
        for (int i = 0; i < 5; ++i)
            host.type(answer);
    }
    int heard(TuneId tune) const { return int(std::ranges::count(host.tunes, tune)); }

    test::PlayerHost host;
    GameData data;
    RecordFiles files;
    Random random{[this] { return host.clock; }};
    Records records;
    std::optional<Stage> stage;
    std::optional<Game> game;
};

constexpr int kRoundPoints = 75 * (1 + 1 + 2 + 3);

void testBigPrize(const std::filesystem::path &tmp) {
    Table table(tmp, 2, 1);
    table.giveFive("FIRST");
    // The second can't say the same: it's asked for again.
    for (int i = 0; i < 5; ++i) {
        table.host.type("FIRST");
        table.host.type("OTHER");
    }
    table.host.press(Asked::kAnything, " ");
    table.host.press(Asked::kChoice, "xy");
    CHECK(table.play());
    CHECK(table.game->fastMoney().points() == 350);
    // Each answer once, and the first member's again beside the second's.
    CHECK(table.heard(TuneId::kReveal) == 15 && table.heard(TuneId::kTheme) == 2 && !table.heard(TuneId::kKey));
    const std::vector<Champion> kept = table.files.load().champions;
    CHECK(kept.size() == 3 && kept[1].name == "BOB" && kept[1].winnings == kRoundPoints + 350 + 10000);
    CHECK(std::ranges::count_if(table.files.load().asked.fastMoney, [](const auto &file) { return file[0] == 1; }) ==
          1);
}

void testSmallPrize(const std::filesystem::path &tmp) {
    // A returning champion's winnings are added up, but what's shown is today's.
    Table table(tmp, 1, 0, 1);
    table.giveFive("NOTHING");
    table.host.letTimePass();
    for (int i = 0; i < 4; ++i)
        table.host.type("THIRD");
    table.host.press(Asked::kAnything, " ");
    table.host.press(Asked::kChoice, "N");
    CHECK(!table.play());
    CHECK(table.game->fastMoney().points() == 20 && table.game->wonToday() == kRoundPoints + 20);
    const std::vector<Champion> kept = table.files.load().champions;
    CHECK(kept.size() == 2 && kept[1].name == "RAY" && kept[1].winnings == 500 + kRoundPoints + 20);
}

void testExcuse(const std::filesystem::path &tmp) {
    // Every excuse comes up, by the clock as the last question was drawn.
    std::vector<int> made(3);
    for (uint16_t clock = 0; clock < 12; ++clock) {
        Table table(tmp, 1, 1);
        table.host.clock = clock;
        table.host.press(Asked::kAnything, " ");
        table.host.press(Asked::kChoice, "n");
        CHECK(!table.play() && table.host.tunes == std::vector<TuneId>(2, TuneId::kTheme));
        ++made[size_t(table.game->excuse())];
        CHECK(table.records.champions.size() == 2);
    }
    CHECK(std::ranges::all_of(made, [](int times) { return times > 0; }));
    CHECK(!std::filesystem::exists(tmp / "saves" / "champs.lst"));

    // A champion that has lost to the computer's family is one no more, even the last.
    Table lost(tmp, 1, 1, 0);
    lost.records.champions.pop_back();
    lost.host.press(Asked::kAnything, " ");
    lost.host.press(Asked::kChoice, "n");
    CHECK(!lost.play() && lost.records.champions.empty());
    CHECK(std::filesystem::exists(tmp / "saves" / "champs.lst") && lost.files.load().champions.empty());
}

void testMusic(const std::filesystem::path &tmp) {
    // Where a tune goes with the screen, the sound's key stops it and starts it again.
    Table table(tmp, 1, 1);
    table.host.press(Asked::kAnything, " ");
    table.host.press(Asked::kChoice, {kSoundKey, kSoundKey, 'n'});
    CHECK(!table.play() && table.host.silenced == 1 && table.host.tunes == std::vector<TuneId>(3, TuneId::kTheme));

    Table total(tmp, 2, 0);
    total.giveFive("FIRST");
    total.giveFive("OTHER");
    total.host.press(Asked::kAnything, {kSoundKey, ' '});
    total.host.press(Asked::kChoice, "n");
    CHECK(!total.play() && total.host.silenced == 1 && total.heard(TuneId::kTheme) == 1);
}

void testLeaving(const std::filesystem::path &tmp) {
    // Before the winnings have been seen, nothing's won.
    Table table(tmp, 2, 0);
    table.giveFive("FIRST");
    table.giveFive("OTHER");
    CHECK(!table.play() && table.host.left() && !std::filesystem::exists(tmp / "saves" / "champs.lst"));

    const auto none = [](bool fastMoney, int number, QuestionFile &out) {
        return fastMoney ? Error::fail("missing") : source(fastMoney, number, out);
    };
    Table empty(tmp, 2, 0, {}, none);
    CHECK(Ending(*empty.stage, *empty.game, empty.records, empty.files).play());
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.ending", {{"the big prize", testBigPrize},
                                                           {"without it", testSmallPrize},
                                                           {"the computer's excuse", testExcuse},
                                                           {"music", testMusic},
                                                           {"leaving", testLeaving}});

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game from its credits on: the title, the families' names and their
// champions, one game after another, the sound's key, and leaving
// (docs/engines/familyfeud/systems/screens.md).

#include "engines/familyfeud/ui/family_names.h"
#include "engines/familyfeud/ui/show.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/engines/familyfeud/player_host.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

Error noQuestions(bool /*fastMoney*/, int /*number*/, QuestionFile & /*out*/) {
    return Error::success();
}

struct Names {
    explicit Names(const std::filesystem::path &tmp) {
        test::makeFamilyFeud(tmp / "game");
        CHECK(!data.open(tmp / "game"));
        stage.emplace(host, data, ShowOptions{});
        records.champions = {{"SMITH", 30000}, {"RAY", 20000}, {"BELL", 500}};
        game.emplace(noQuestions, data.program(), random, records);
    }
    int ask() { return askFamilies(*stage, *game, records.champions); }

    test::PlayerHost host;
    GameData data;
    Random random{[] { return uint16_t(7); }};
    Records records;
    std::optional<Stage> stage;
    std::optional<Game> game;
};

void testNames(const std::filesystem::path &tmp) {
    Names names(tmp);
    names.host.press(Asked::kChoice, "x2nN");
    names.host.type(""); // no name
    names.host.type("\bADM\bA");
    names.host.type("ADA"); // the other's
    names.host.type("bob");
    CHECK(names.ask() == 2);
    CHECK(names.game->family(0).name == "ADA" && names.game->family(1).name == "BOB");
    CHECK(!names.game->family(1).computer && !names.host.left());
}

void testChampions(const std::filesystem::path &tmp) {
    Names names(tmp);
    names.host.press(Asked::kChoice, "2yY");
    names.host.press(Asked::kChampion, {kUpKey, kDownKey, kDownKey, kDownKey, kUpKey, ' ', kReturnKey, // the second
                                        kDownKey, kReturnKey, kEscapeKey}); // it's taken, so none
    names.host.type("NEW");
    CHECK(names.ask() == 2);
    CHECK(names.game->family(0).name == "RAY" && names.game->family(0).champion == size_t(1));
    CHECK(names.game->family(0).wonBefore == 20000);
    CHECK(names.game->family(1).name == "NEW" && !names.game->family(1).champion);

    Names alone(tmp);
    alone.records.champions.clear();
    alone.host.press(Asked::kChoice, "1");
    alone.host.type("NEW");
    CHECK(alone.ask() == 1 && alone.game->family(1).computer && !alone.game->family(1).name.empty());
}

/** A whole game's keys, for two families: the first clears every board, and wins the big prize. */
void playGame(test::PlayerHost &host, const std::string &families, bool another) {
    host.press(Asked::kChoice, families);
    host.type("ADA");
    host.type("BOB");
    for (int round = 0; round < kRounds; ++round) {
        host.press(Asked::kAnything, " ");
        host.press(Asked::kRing, "A");
        host.type("FIRST");
        host.press(Asked::kChoice, "1");
        host.type("SECOND");
        host.type("THIRD");
    }
    host.press(Asked::kAnything, "  ");
    for (const char *answer : {"FIRST", "SECOND"})
        for (int i = 0; i < kQuestionsPerSet; ++i)
            host.type(answer);
    host.press(Asked::kChoice, another ? "Y" : "N");
}

/** What's run, with the player at it. */
struct Run {
    explicit Run(const std::filesystem::path &tmp) : files(tmp / "game", tmp / "saves") {
        std::filesystem::remove_all(tmp);
        test::makeFamilyFeud(tmp / "game");
        CHECK(!data.open(tmp / "game"));
    }
    Error run(const ShowOptions &options = {}) { return Show(host, data, options, records, files).run(); }
    /** How many sets of the rounds' questions, or of Fast Money's, have been asked. */
    int asked(bool fastMoney) const {
        const QuestionFlags flags = files.load().asked;
        int sets = 0;
        for (const auto &file : fastMoney ? flags.fastMoney : flags.rounds)
            sets += file[0] + file[1];
        return sets;
    }

    test::PlayerHost host;
    GameData data;
    Records records;
    RecordFiles files;
};

void testShow(const std::filesystem::path &tmp) {
    int steps = 0;
    {
        // The second game asks each family whether it's a champion, as there are some by then.
        Run two(tmp / "two");
        playGame(two.host, "2", true);
        playGame(two.host, "2nn", false);
        CHECK(!two.run() && !two.host.left() && !two.host.clockRuns);
        CHECK(two.host.tunes.front() == TuneId::kTitle && std::ranges::count(two.host.tunes, TuneId::kTitle) == 1);
        CHECK(std::ranges::count(two.host.tunes, TuneId::kFaceOff) == 2 * kRounds);
        CHECK(two.asked(false) == 2 && two.asked(true) == 2 && two.files.load().champions.size() == 2);
        steps = two.host.shown;
    }
    // Leaving at any time ends it there and then; the first half of them is the first game.
    for (int i = 0; i < 24; ++i) {
        Run early(tmp / "early");
        playGame(early.host, "2", true);
        early.host.leaveAfter(steps / 2 * i / 24);
        CHECK(!early.run() && early.host.shown == steps / 2 * i / 24);
    }

    Run none(tmp / "none");
    for (int i = 1; i <= kRoundFiles; ++i)
        std::filesystem::remove(tmp / "none" / "game" / questionFileName(false, i));
    CHECK(none.run());
    Run noFastMoney(tmp / "no fast money");
    for (int i = 1; i <= kFastMoneyFiles; ++i)
        std::filesystem::remove(tmp / "no fast money" / "game" / questionFileName(true, i));
    playGame(noFastMoney.host, "2", false);
    CHECK(noFastMoney.run() && noFastMoney.asked(false) == 1);
}

void testSound(const std::filesystem::path &tmp) {
    Run quiet(tmp / "quiet");
    playGame(quiet.host, "2", false);
    CHECK(!quiet.run({.sound = false}));
    CHECK(quiet.host.tunes.empty());

    Run later(tmp / "later");
    later.host.press(Asked::kChoice, {kSoundKey});
    playGame(later.host, "2", false);
    CHECK(!later.run({.sound = false}));
    CHECK(later.host.tunes.front() == TuneId::kKey);
    CHECK(later.host.waited == quiet.host.waited);
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.show", {{"names", testNames},
                                                         {"champions", testChampions},
                                                         {"one game after another", testShow},
                                                         {"sound", testSound}});

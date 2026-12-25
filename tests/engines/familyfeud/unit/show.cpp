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

/** A whole game's keys, for two families: the first clears every board. */
void playGame(test::PlayerHost &host) {
    host.press(Asked::kChoice, "2");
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
    host.press(Asked::kAnything, " ");
}

/** What's run, with the player at it. */
struct Run {
    explicit Run(const std::filesystem::path &tmp) {
        test::makeFamilyFeud(tmp / "game");
        CHECK(!data.open(tmp / "game"));
    }
    Error run(const ShowOptions &options = {}) {
        Records records;
        return Show(host, data, options, records, [this] { ++asked; }).run();
    }
    test::PlayerHost host;
    GameData data;
    int asked = 0;
};

void testShow(const std::filesystem::path &tmp) {
    Run two(tmp);
    playGame(two.host);
    playGame(two.host);
    CHECK(!two.run());
    // The title once, and a third game's questions drawn before the player leaves.
    CHECK(two.host.tunes.front() == TuneId::kTitle && std::ranges::count(two.host.tunes, TuneId::kTitle) == 1);
    CHECK(two.asked == 3 && std::ranges::count(two.host.tunes, TuneId::kFaceOff) == 2 * kRounds);

    // Leaving at any time ends it there and then.
    const int steps = two.host.shown;
    for (int i = 0; i < 24; ++i) {
        Run early(tmp);
        playGame(early.host);
        early.host.leaveAfter(steps / 2 * i / 24);
        CHECK(!early.run() && early.host.shown == steps / 2 * i / 24);
    }

    for (int i = 1; i <= kRoundFiles; ++i)
        std::filesystem::remove(tmp / "game" / questionFileName(false, i));
    Run none(tmp);
    for (int i = 1; i <= kRoundFiles; ++i)
        std::filesystem::remove(tmp / "game" / questionFileName(false, i));
    CHECK(none.run());
}

void testSound(const std::filesystem::path &tmp) {
    Run quiet(tmp);
    playGame(quiet.host);
    CHECK(!quiet.run({.sound = false}));
    CHECK(quiet.host.tunes.empty());

    Run later(tmp);
    later.host.press(Asked::kChoice, {kSoundKey});
    playGame(later.host);
    CHECK(!later.run({.sound = false}));
    CHECK(later.host.tunes.front() == TuneId::kKey);
    CHECK(later.host.waited > quiet.host.waited - 200);
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.show", {{"names", testNames},
                                                         {"champions", testChampions},
                                                         {"one game after another", testShow},
                                                         {"sound", testSound}});

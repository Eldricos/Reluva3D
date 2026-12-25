// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's Chronoskimmer: opening it, and working on cases with
// it by a player who knows where the thief is, till each end that a case
// can have.

#include "engines/carmen/game/chronoskimmer.h"

#include "tests/engines/carmen/at_work.h"
#include "tests/support/test.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

constexpr uint16_t kWonTune = 12060;
constexpr uint16_t kLostTune = 12040;
constexpr uint16_t kAlarm = 10900;

using enum AtWork::Small;

using Fixture = AtWork;

void testWon(const std::filesystem::path &tmp) {
    // The leader needs no words about a prison.
    for (const bool leader : {false, true}) {
        Fixture f(tmp, leader ? 5 : 2, leader ? 49 : 9);
        const auto thief = [&] { return f.theCase->thief(); };
        f.begin().enter(thief).then([&] { CHECK(f.theCase->warrant() == thief()); }).follow().find();
        f.then([&] { CHECK(f.sounds->playing().empty() && f.dashboard->names().at(kTreasureName) == "a crown"); });
        // What the robot says, then the Chief; the treasure's name begins a sentence by then.
        f.goOn(3).then([&] { CHECK(f.dashboard->names().at(kTreasureName) == "A crown"); });
        f.goOn(leader ? 5 : 3).noMore();
        CHECK(f.work() == Next::kHome && (f.theCase->thief() == 0) == leader);
        CHECK(!f.comesBack());
        CHECK(f.heard.contains(kWonTune) && !f.heard.contains(kLostTune) && f.sounds->playing().empty());
    }
}

void testFalseArrest(const std::filesystem::path &tmp) {
    // Nobody has been named; then somebody else.
    for (const bool warranted : {false, true}) {
        Fixture f(tmp, 0, 3);
        f.begin();
        if (warranted)
            f.enter([&] { return (f.theCase->thief() + 1) % kSuspects; }).then([&] { CHECK(f.theCase->warrant()); });
        // The robot, the Chief twice, and the thief who gets away; then there's another case.
        f.follow().find().goOn(2).goOn(2).goOn(1).small(kYes);
        CHECK(f.work() == Next::kCase && f.cases() == 3 && f.comesBack());
        CHECK(f.heard.contains(kLostTune) && !f.heard.contains(kWonTune));
    }
}

void testOutOfTime(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    f.begin().wasteTime().goOn(2).noMore();
    CHECK(f.work() == Next::kHome && f.cases() == 0 && !f.theCase->hours() && f.comesBack());
    CHECK(!f.heard.contains(kLostTune) && !f.heard.contains(kWonTune));
}

void testMenus(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    int hours = 0;
    uint64_t still = 0; // the picture, for when it's the same again
    // The view and the panel: a button that's been pressed looks different here, as nobody drew the others.
    const auto look = [&] {
        std::vector<uint8_t> shown;
        for (const Rect &area : {Rect{0, 0, 156, 200}, Rect{190, 30, 306, 139}})
            for (int y = area.top; y < area.bottom; ++y)
                for (int x = area.left; x < area.right; ++x)
                    shown.push_back(uint8_t(f.shown(x, y)));
        return shown;
    };
    std::vector<uint8_t> place;
    std::vector<uint8_t> chart;
    f.begin().then([&] {
        hours = f.theCase->hours();
        still = f.now;
        f.player.move(f.now, 319, 199);
    });
    f.then([&] { place = look(); });
    // The chart slides over the view and back again with whichever way there is out of the menu.
    f.large(kTravel).away().then([&] {
        chart = look();
        CHECK(chart != place && f.heard.contains(10303));
    });
    f.small(kBack).away().then([&] { CHECK(look() == place); });
    f.large(kTravel).key(key::kEscape).away().then([&] { CHECK(look() == place); });
    f.large(kTravel).large(kSearch).small(kBack).away().then([&] { CHECK(look() == place); });
    // Each menu leads to the others, by its last page too; the buttons without words do nothing.
    f.large(kData).small(kSecond).small(kYes).small(kFirst).large(kTravel).small(kYes).away();
    f.then([&] { CHECK(look() == chart); });
    f.large(kData).small(kYes).small(kFirst).large(kSearch).small(4).large(kAbort).small(4).small(kBack).away();
    f.then([&] { CHECK(look() == place && f.heard.contains(kAlarm)); });
    // The dossiers of two suspects on the fourth page, and back to its menu.
    f.large(kData).small(kSecond).small(kYes).small(kYes).small(kYes).small(kThird).small(kBack).small(4).small(kBack);
    f.small(kBack).small(kBack).away().then([&] { CHECK(look() == place); });
    // Where a case can't be saved it goes on, as it does if the agent stays after all.
    f.then([&] { std::filesystem::create_directories(tmp / "saves" / "SAVEGAME.DAT.new"); });
    f.large(kAbort).small(kFirst).small(kBack).small(kThird).small(kBack).small(kBack).away();
    f.then([&] { CHECK(look() == place && f.theCase->hours() == hours && f.now - still < 600000); });
    f.large(kAbort).small(kThird).small(kYes);
    CHECK(!f.work() && f.steps.empty());
}

void testKeys(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    // The pointer's on the button once an arrow key has been pressed, or from the start of the next one's turn.
    f.key(key::kTab).key(key::kReturn).key(key::kDown).key(key::kUp);
    for (int i = 0; i < 4; ++i)
        f.key(key::kReturn);
    // From Search to Data, then its first entry, and all of it to nothing entered.
    f.key(key::kRight).key(key::kReturn).key(key::kReturn);
    f.key(key::kReturn).then([&] { CHECK(f.theCase->evidence(0) == 1); });
    f.key(key::kDown).key(key::kReturn).then([&] { CHECK(f.theCase->evidence(1) == 1); });
    f.key(key::kUp).key(key::kUp).key(key::kReturn); // to Compute, which gives a list, or a warrant
    f.key(key::kReturn).then([&] { CHECK(f.theCase->evidence(0) == 1 && f.theCase->hours() > 0); });
    CHECK(!f.work() && f.steps.empty());
}

void testScanner(const std::filesystem::path &tmp) {
    bool pictured = false;
    bool described = false;
    for (int seed = 1; !pictured || !described; ++seed) {
        CHECK(seed < 20);
        Fixture f(tmp, 0, 0, seed);
        int hours = 0;
        f.begin().large(kSearch).then([&] { hours = f.theCase->hours(); }).small(1 + kScanner);
        f.then([&] {
            CHECK(f.theCase->hours() == hours - 1 && f.heard.contains(10350) && f.heard.contains(10280));
            f.first([&] {
                // What it finds is an object with two hints, the second dearer than the first, or a text alone.
                if (f.theCase->search(kScanner).pictured) {
                    pictured = true;
                    f.small(kYes).then([&] { CHECK(f.theCase->hours() == hours - 3); });
                    f.small(kYes).then([&] { CHECK(f.theCase->hours() == hours - 7); });
                    f.small(kYes).then([&] { CHECK(f.theCase->hours() == hours - 7); });
                } else {
                    described = true;
                }
            });
        });
        f.large(kSearch).then([&] { CHECK(!f.theCase->firstSearch()); });
        CHECK(!f.work() && f.steps.empty());
    }
}

void testPeople(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    // A henchman once, where the trail goes on, and the gang's accomplices where it ends.
    const auto toThief = [&] { return f.theCase->hideout(); };
    f.begin().large(kSearch).small(1 + kInformant).then([&] {
        CHECK(!f.heard.contains(uint16_t(12000 + f.theCase->cry())));
        f.first([&] {
            if (!f.theCase->search(kInformant).more.empty())
                f.goOn(1);
        });
    });
    f.goOn(1).travel(toThief).then([&] { CHECK(f.theCase->henchman() && f.theCase->early()); });
    f.large(kSearch).small(1 + kInformant).then([&] {
        CHECK(!f.theCase->henchman() && f.heard.contains(uint16_t(12000 + f.theCase->cry())));
    });
    f.large(kSearch).small(kBack).follow().then([&] { f.heard.clear(); });
    f.large(kSearch).small(1 + kWitness).then([&] {
        const Clue &clue = f.theCase->search(kWitness);
        CHECK(clue.accomplice >= 0 && f.heard.contains(uint16_t(11000 + clue.voice)) == (clue.accomplice != 1));
    });
    CHECK(!f.work() && f.steps.empty());
}

void testComputer(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    int hours = 0;
    f.begin().then([&] { hours = f.theCase->hours(); });
    // It has nothing to go by, and says so for nothing.
    f.large(kData).small(kFirst).small(kBack).then([&] { CHECK(f.theCase->hours() == hours); });
    f.small(kFirst).small(1).small(kBack).then([&] { CHECK(f.theCase->hours() == hours - 1); });
    f.goOn(1).small(kBack).enter([] { return 6; });
    f.then([&] { CHECK(f.theCase->warrant() == 6 && f.theCase->hours() == hours - 2 && f.heard.contains(10025)); });
    // The menu it goes back to leads there again. Another's warrant takes the place of the first.
    f.small(kBack).enter([] { return 6; }).small(kBack).enter([] { return 9; });
    f.then([&] { CHECK(f.theCase->warrant() == 9 && f.theCase->hours() == hours - 4); });
    // What nobody is leaves it.
    f.small(kFirst).small(1 + 3).small(kBack).then(
        [&] { CHECK(f.theCase->matches().empty() && f.theCase->warrant() == 9 && f.theCase->hours() == hours - 5); });
    CHECK(!f.work() && f.steps.empty());
}

void testNowhere(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    f.begin().large(kAbort).small(kSecond).away().then([&] {
        int stars = 0;
        for (int y = kView.top; y < kView.bottom; ++y)
            for (int x = kView.left; x < kView.right; ++x)
                stars += f.shown(x, y) != 0;
        CHECK(stars > 80 && stars <= 100);
    });
    f.goOn(1);
    CHECK(f.work() == Next::kCase && f.cases() == 0 && f.comesBack());
}

void testOpening(const std::filesystem::path &tmp) {
    Fixture f(tmp);
    Chronoskimmer machine(*f.screen, *f.sounds, *f.windows, f.chance, f.places, f.agency, 1066, true);
    const uint64_t from = f.player.getMillis();
    int shownYear = 0;
    std::set<uint16_t> opening;
    f.player.at(from + 500, [&] { shownYear = f.shown(192 + 17, 6); });
    f.player.at(from + 9000, [&] { opening = f.heard; });
    int first = 0;
    f.then([&] {
        first = int(f.now - from - AtWork::kThinking);
        // The lid takes 2.5 s to go up, the screen 2.5 s to come over the works, and three checks 3 s each.
        CHECK(first > 18000 && first < 22000);
        CHECK(f.shown(160, 25) == 5 * 16 + 4 && f.shown(152, 23) != 5 * 16 + 4);
    });
    const auto useAndQuit = [&] {
        f.begin().large(kAbort).small(kThird).small(kYes);
        try {
            machine.use();
        } catch (const Ending &ending) {
            return !ending.why && f.steps.empty();
        }
        return false;
    };
    CHECK(useAndQuit() && (opening == std::set<uint16_t>{10260, 10300, 10302}));
    // By its clock it's 1990; the digit 9 is the set's 31st picture, a block of its first colour.
    CHECK(shownYear == 8 * 16 + 1);

    // It has checked itself for this run of the game.
    const uint64_t again = f.player.getMillis();
    int second = 0;
    f.then([&] { second = int(f.now - again - AtWork::kThinking); });
    CHECK(useAndQuit() && second < first - 9000);
}

} // namespace

static const test::Suite kSuite("carmen.unit.chronoskimmer", {{"opening", testOpening},
                                                              {"menus", testMenus},
                                                              {"keys", testKeys},
                                                              {"scanner", testScanner},
                                                              {"people", testPeople},
                                                              {"computer", testComputer},
                                                              {"nowhere", testNowhere},
                                                              {"won", testWon},
                                                              {"false arrest", testFalseArrest},
                                                              {"out of time", testOutOfTime}});

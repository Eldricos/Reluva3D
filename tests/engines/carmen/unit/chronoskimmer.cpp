// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's Chronoskimmer: opening it, and working on cases with
// it by a player who knows where the thief is, till each end that a case
// can have.

#include "engines/carmen/game/chronoskimmer.h"

#include "engines/carmen/game/investigation.h"
#include "engines/carmen/tools/player.h"
#include "graphics/draw.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

constexpr int kToday = 2001;
constexpr uint16_t kWonTune = 12060;
constexpr uint16_t kLostTune = 12040;
constexpr uint16_t kAlarm = 10900;

// Of a menu's small buttons, the ones it starts with.
enum { kBack, kFirst, kSecond, kThird, kYes = 5 };

struct Fixture {
    GameData data;
    Player player;
    Agency agency{{}};
    std::map<std::string, std::string> settings;
    std::optional<Screen> screen;
    std::optional<Sounds> sounds;
    std::optional<Windows> windows;
    Chance chance;
    Places places;
    Varieties varieties;
    std::optional<Dashboard> dashboard;
    std::optional<Case> theCase;
    std::set<uint16_t> heard;

    using Step = std::function<void()>;
    std::deque<Step> steps; // what the player still does, each when the game waits for it
    uint64_t now = 0;

    explicit Fixture(const std::filesystem::path &tmp, int rank = 0, int cases = 0, int seed = 5)
        : chance(uint32_t(seed)) {
        CHECK(!data.open({test::makeCarmen(tmp / "game", true)}, tmp / "game"));
        const Agent agent{"Ada", uint8_t(rank), uint8_t(cases), 0};
        CHECK(!agency.hire(agent));
        agency.signIn(agent);
        screen.emplace(player, data, settings);
        CHECK(!screen->open());
        sounds.emplace(player, data, settings);
        windows.emplace(*screen, *sounds);
        CHECK(!places.open(data.file(DataFile::kPlaces), chance));
        dashboard.emplace(*screen, *sounds, chance, *windows);
        theCase.emplace(data, places, chance, varieties);
        CHECK(!theCase->open());
        next();
        listen();
    }

    // Goes on with the steps, and leaves if the game still waits after them.
    void next() {
        player.whenStill([this](uint64_t when) {
            now = when;
            if (steps.empty())
                return player.leave(now);
            const Step step = std::move(steps.front());
            steps.pop_front();
            step();
            next();
        });
    }
    void listen() {
        for (const uint16_t id : sounds->playing())
            heard.insert(id);
        player.at(player.getMillis() + 40, [this] { listen(); });
    }

    Fixture &then(Step step) {
        steps.push_back(std::move(step));
        return *this;
    }
    // Has a step do some more before those after it.
    void first(const std::function<void()> &more) {
        std::deque<Step> later;
        std::swap(later, steps);
        more();
        std::ranges::move(later, std::back_inserter(steps));
    }

    Fixture &small(int button) {
        return then([this, button] { player.click(now, 175, button ? 40 + 16 * (button - 1) : 131); });
    }
    Fixture &large(int button) {
        return then([this, button] { player.click(now, 176 + 38 * button, 179); });
    }
    Fixture &key(uint32_t key) {
        return then([this, key] { player.press(now, key); });
    }
    // The mouse out of the way of what's looked at.
    Fixture &away() {
        return then([this] { player.move(now, 319, 199); });
    }
    Fixture &goOn(int times) {
        for (int i = 0; i < times; ++i)
            small(kBack);
        return *this;
    }

    // The Chief's alert and the hours, then the trip there.
    Fixture &begin() { return goOn(4); }
    Fixture &travel(const std::function<int()> &where) {
        return large(kTravel).then([this, where] {
            first([&] { small(1 + int(std::ranges::find(theCase->ways(), where()) - theCase->ways().begin())); });
        });
    }
    // Follows the thief to the end of the trail.
    Fixture &follow() {
        return then([this] {
            if (!theCase->cornered())
                first([&] { travel([this] { return theCase->hideout(); }).follow(); });
            else
                CHECK(theCase->hours() > 0);
        });
    }
    // Finds them there, which takes a first search.
    Fixture &find() {
        return large(kSearch).small(1 + kWitness).goOn(1).then([this] {
            first([&] { large(kSearch).small(1 + (theCase->finds(kInformant) ? kInformant : kScanner)); });
        });
    }
    // Enters what's true of a suspect.
    Fixture &enter(const std::function<int()> &whom) {
        return large(kData).small(kFirst).then([this, whom] {
            first([&] {
                for (int trait = 0; trait < kTraits; ++trait) {
                    const int most = trait ? 4 : 2;
                    const int presses =
                        theCase->suspect(whom()).traits[size_t(trait)] - theCase->evidence(trait) + most + 1;
                    for (int i = 0; i < presses % (most + 1); ++i)
                        small(1 + trait);
                }
                goOn(1);
            });
        });
    }
    Fixture &wasteTime() {
        return then([this] {
            if (theCase->hours())
                first([&] { travel([this] { return theCase->ways().front(); }).wasteTime(); });
        });
    }

    // Doesn't want another case.
    Fixture &noMore() { return goOn(3); }

    // Does a case with the steps, which have to be as many as it takes; gives nothing if the game was left.
    std::optional<Next> work() {
        try {
            const Next after = Investigation(*dashboard, *theCase, agency, kToday).run();
            CHECK(steps.empty());
            return after;
        } catch (const Ending &ending) {
            CHECK(!ending.why);
            return {};
        }
    }
    int cases() const { return agency.agents().at(0).cases; }
    int shown(int x, int y) const { return *draw::at(player.screen(), x, y); }
    // Whether the thief's among those of the next cases, which are all of the others for a beginner.
    bool comesBack() {
        const int thief = theCase->thief();
        bool back = false;
        for (int i = 0; i < kSuspects - 2; ++i) {
            CHECK(!theCase->begin(0, 0));
            back = back || theCase->thief() == thief;
        }
        return back;
    }
};

void testWon(const std::filesystem::path &tmp) {
    struct Career {
        int rank;
        int cases;
        bool leader; // whether it's theirs to catch, who needs no words about a prison
    };
    for (const auto &[rank, cases, leader] :
         std::vector<Career>{{0, 0, false}, {2, 9, false}, {6, 9, false}, {5, 49, true}}) {
        Fixture f(tmp, rank, cases, 5 + rank);
        const auto thief = [&] { return f.theCase->thief(); };
        f.begin().enter(thief).then([&] { CHECK(f.theCase->warrant() == thief()); }).follow().find();
        f.then([&] { CHECK(f.sounds->playing().empty() && f.dashboard->names().at(kTreasureName) == "a crown"); });
        // What the robot says, then the Chief; the treasure's name begins a sentence by then.
        f.goOn(3).then([&] { CHECK(f.dashboard->names().at(kTreasureName) == "A crown"); });
        f.goOn(leader ? 2 : 3).noMore();
        CHECK(f.work() == Next::kHome && f.cases() == cases + 1 && (f.theCase->thief() == 0) == leader);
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
    // A case can't be saved, and one can stay after all.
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
    Chronoskimmer machine(*f.screen, *f.sounds, *f.windows, f.chance, f.places, f.agency, 1066);
    const uint64_t from = f.player.getMillis();
    int shownYear = 0;
    std::set<uint16_t> opening;
    f.player.at(from + 500, [&] { shownYear = f.shown(192 + 17, 6); });
    f.player.at(from + 9000, [&] { opening = f.heard; });
    int first = 0;
    f.then([&] {
        first = int(f.now - from - Player::kStill);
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
    f.then([&] { second = int(f.now - again - Player::kStill); });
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

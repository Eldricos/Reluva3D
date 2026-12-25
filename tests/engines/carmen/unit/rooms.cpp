// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The rooms of Acme's building in Carmen Sandiego: signing in at a desk and
// in Personnel, the window with all the agents, the Lab, the Lounge and the
// Hall of Fame; and the Chronoskimmer as it's opened.

#include "engines/carmen/game/rooms.h"

#include "common/stream.h"
#include "engines/carmen/game/chronoskimmer.h"
#include "engines/carmen/tools/player.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::carmen;

namespace {

constexpr int kSign = 0;
constexpr int kDoor = 1;

using Ids = std::vector<uint16_t>;

// The building, with some agents, and a player who does one thing after another.
struct Fixture {
    static constexpr uint64_t kLongest = 300000; // so that one still waiting for an answer fails

    GameData data;
    Player player;
    std::filesystem::path saves;
    std::optional<Agency> agency;
    std::optional<Screen> screen;
    std::optional<Sounds> sounds;
    std::optional<Windows> windows;
    Chance chance{1};
    std::optional<Rooms> rooms;
    std::set<uint16_t> heard;
    uint64_t next = 0; // when the player does the next thing

    Fixture(const std::filesystem::path &tmp, const std::vector<Agent> &agents,
            const std::vector<std::string> &fame = {})
        : saves(tmp / "saves") {
        std::filesystem::create_directories(saves);
        writeFile(saves / kRosterFile, writeRoster(agents));
        writeFile(saves / kFameFile, writeFame(fame));
        agency.emplace(saves);
        CHECK(!agency->open() && !data.open({test::makeCarmen(tmp / "game", true)}, tmp / "game"));
        const std::map<std::string, std::string> settings;
        screen.emplace(player, data, settings);
        CHECK(!screen->open());
        sounds.emplace(player, data, settings);
        windows.emplace(*screen, *sounds);
        rooms.emplace(*screen, *sounds, *windows, chance, *agency);
        player.leave(kLongest);
    }

    // The next things the player does, from when the room is shown on.
    Fixture &then(uint64_t millis = 200) {
        next = std::max(next, player.getMillis()) + millis;
        return *this;
    }
    Fixture &press(uint32_t key) {
        then().player.press(next, key);
        return *this;
    }
    Fixture &click(int x, int y) {
        then().player.click(next, x, y);
        return *this;
    }
    Fixture &type(const std::string &words) {
        then().player.type(next, words);
        next += Player::kTyped * words.size();
        return *this;
    }
    Fixture &look(std::function<void()> what) {
        then().player.at(next, std::move(what));
        return *this;
    }
    // What's playing at some time in the next so many milliseconds.
    std::set<uint16_t> &listen(uint64_t millis) {
        heard.clear();
        for (uint64_t at = std::max(next, player.getMillis()); millis; millis -= std::min<uint64_t>(millis, 20))
            player.at(at += 20, [this] {
                for (const uint16_t id : sounds->playing())
                    heard.insert(id);
            });
        return heard;
    }
    // Past what's said, each till a key.
    Fixture &hear(int times) {
        for (int i = 0; i < times; ++i)
            press('x');
        return *this;
    }

    bool enter(int floor, int way) {
        const bool signedIn = rooms->enter(floor, way);
        CHECK(player.getMillis() >= next && player.getMillis() < kLongest);
        return signedIn;
    }
    int shown(int x, int y) const { return *draw::at(player.screen(), x, y); }
    std::string names() const {
        std::string all;
        for (const Agent &agent : agency->agents())
            all += agent.name + " ";
        return all;
    }
};

std::vector<Agent> many(int count) {
    std::vector<Agent> agents;
    for (int i = 0; i < count; ++i)
        agents.push_back({std::string("A") + char('a' + i), 0, 0, 0});
    return agents;
}

void testDesk(const std::filesystem::path &tmp) {
    Fixture f(tmp, {{"Ada", 0, 0, 0}, {"Bo", 1, 3, 0}, {"Cy", 0, 0, 0}});
    // Nobody signs in on the fourth floor.
    f.then(600).hear(1);
    CHECK(!f.enter(4, kSign) && !f.agency->current());
    // Greeted in three bubbles, then the second name on the list, and one more for the Chronoskimmer.
    f.then(600).hear(3).click(155, 60);
    f.look([&] { CHECK(f.shown(160, 145) != 0 && f.shown(300, 100) == 0); }); // the list is gone
    f.hear(1);
    CHECK(f.enter(2, kSign) && f.agency->current() && f.agency->current()->name == "Cy");
    // Back to the lift instead; a click on a line without a name does nothing.
    f.agency->signOut();
    f.then(600).hear(3).click(155, 100).press(key::kEscape);
    CHECK(!f.enter(2, kSign) && !f.agency->current());
    // By the keys, which go to the other column too, to its same line.
    f.then(600).hear(3).press(key::kDown).press(key::kDown).press(key::kRight).press(key::kLeft).press(key::kReturn);
    f.hear(1);
    CHECK(f.enter(2, kSign) && f.agency->current()->name == "Cy");
}

void testHiring(const std::filesystem::path &tmp) {
    Fixture f(tmp, {{"Bo", 0, 0, 0}, {"Cy", 4, 30, 0}}, {"Wendy"});
    // Two bubbles, the form, two more, then the desk's one.
    f.then(600).hear(2).type("  ada lee ").press(key::kReturn).hear(2).then(600).hear(2);
    CHECK(f.enter(2, kDoor) && f.agency->current()->name == "Ada lee" && f.names() == "Ada lee Bo Cy ");
    CHECK(f.agency->current()->rank == 0 && f.agency->current()->cases == 0);
    Agency later(f.saves);
    CHECK(!later.open() && later.find("ada lee"));

    // Given up, by Esc or with no name.
    f.agency->signOut();
    f.then(600).hear(2).type("Di").press(key::kEscape);
    CHECK(!f.enter(2, kDoor));
    f.then(600).hear(2).type("  ").press(key::kReturn);
    CHECK(!f.enter(2, kDoor) && f.agency->agents().size() == 3);
    // Names it doesn't take, till one that's on file already.
    f.then(600).hear(2);
    for (const char *name : {"nick nack", "BUD GETTER", "hugo mann", "wendy", "CY"})
        f.type(name).press(key::kReturn);
    f.hear(1);
    CHECK(!f.enter(2, kDoor) && f.agency->agents().size() == 3 && !f.agency->current());
}

void testShortcut(const std::filesystem::path &tmp) {
    Fixture f(tmp, {{"Bo", 0, 0, 0}});
    const auto hired = [&](const std::string &name) {
        f.then(600).hear(2).type(name).press(key::kReturn).hear(2).then(600).hear(2);
        CHECK(f.enter(2, kDoor));
        const Agent agent = *f.agency->current();
        f.agency->signOut();
        return std::pair(int(agent.rank), int(agent.cases));
    };
    CHECK(hired("dev1") == std::pair(1, 5) && hired("DEV6x") == std::pair(6, 79) && hired("dev7") == std::pair(6, 69));
    CHECK(hired("dev") == std::pair(0, 0) && hired("dev8") == std::pair(0, 0) && hired("de1") == std::pair(0, 0));
}

void testNoOpenings(const std::filesystem::path &tmp) {
    Fixture f(tmp, many(kMostAgents));
    // There's one only if somebody goes.
    f.then(600).hear(2).press(key::kEscape);
    CHECK(!f.enter(2, kDoor) && f.agency->full());
    f.then(600).hear(2).press(key::kDelete).then(3000).press(key::kEscape);
    f.type("Zoe").press(key::kReturn).hear(2).then(600).hear(2);
    CHECK(f.enter(2, kDoor) && f.agency->full() && f.agency->find("zoe") && !f.agency->find("Aa"));
}

void testWindow(const std::filesystem::path &tmp) {
    Fixture f(tmp, many(10));
    const auto row = [&](int which) { return f.shown(300, 60 + which * 11) == 15; };
    // From the last row to the first and back, and by a click; the pages, and where there's none.
    f.then(600).look([&] { CHECK(row(0) && !row(1)); });
    f.press(key::kUp).look([&] { CHECK(row(7) && !row(0)); }).press(key::kDown).look([&] { CHECK(row(0)); });
    f.click(100, 85).look([&] { CHECK(row(2) && !row(0)); });
    f.press(key::kPageUp).listen(600);
    f.then(500).look([&] { CHECK(row(2) && f.heard.contains(kBeep)); });
    f.click(130, 153).then(500).look([&] { CHECK(row(0) && f.shown(24, 57 + 11 * 2 + 1) == 0); });
    // On a page of two, the last goes: the row before it is next, then the last of the other page.
    f.press(key::kUp).press(key::kDelete).then(3000).look([&] { CHECK(row(0)); });
    f.press(key::kDelete).then(3000).look([&] { CHECK(row(7)); });
    // With the pointer on a button by the keys: from Done, round to the first.
    f.press(key::kRight).look([&] { CHECK(f.screen->pointer() == Point(70, 153)); });
    f.press(key::kLeft).press(key::kReturn);
    CHECK(!f.enter(0, kSign) && f.names() == "Aa Ab Ac Ad Ae Af Ag Ah ");

    // The one who's signed in can't go.
    f.agency->signIn(f.agency->agents()[0]);
    f.then(600).press(key::kDelete).then(500).press(key::kEscape);
    CHECK(!f.enter(0, kSign) && f.agency->agents().size() == 8);
}

void testLastOne(const std::filesystem::path &tmp) {
    Fixture f(tmp, many(1));
    // With nobody left there's nothing to do but go.
    f.then(600).press(key::kDelete).then(3000).look([&] { CHECK(f.shown(73, 181) == 12); }).press('x');
    CHECK(!f.enter(0, kSign) && f.agency->agents().empty());
    f.then(600).look([&] { CHECK(f.shown(73, 181) == 12); }).press('x');
    CHECK(!f.enter(0, kSign));
}

void testScenes(const std::filesystem::path &tmp) {
    Fixture f(tmp, {});
    const uint64_t from = f.player.getMillis();
    f.listen(1500);
    // The sound, four frames of nine ticks, then a saying for three seconds.
    f.player.at(from + 1500, [&] {
        const auto &pixels = f.player.screen().pixels;
        CHECK(std::ranges::count(pixels, uint8_t(15)) > 0 && f.heard == std::set<uint16_t>{10150});
    });
    CHECK(!f.enter(3, kDoor) && f.player.getMillis() - from > 3400 && f.player.getMillis() - from < 4400);
    CHECK(!f.enter(4, kDoor));
}

void testFame(const std::filesystem::path &tmp) {
    {
        Fixture f(tmp / "none", {});
        f.then(600).look([&] { CHECK(f.sounds->playing().empty() && f.shown(74, 182) == 14 - 2); }).press('x');
        CHECK(!f.enter(5, kDoor));
    }
    Fixture f(tmp / "some", {}, {"A", "A", "A"});
    f.then(600).look([&] {
        CHECK(f.sounds->playing() == Ids{12020});
        // Two to a line.
        CHECK(f.shown(68, 49) == 15 && f.shown(69, 50) == 15 && f.shown(176, 49) == 15);
        CHECK(f.shown(68, 60) == 15 && f.shown(176, 60) == 0);
    });
    f.press('x');
    CHECK(!f.enter(5, kDoor) && f.sounds->playing().empty());
}

void testChronoskimmer(const std::filesystem::path &tmp) {
    Fixture f(tmp, {});
    Chronoskimmer machine(*f.screen, *f.sounds, f.chance);
    const uint64_t from = f.player.getMillis();
    int shownYear = 0;
    f.player.at(from + 500, [&] { shownYear = f.shown(192 + 17, 6); });
    f.listen(12000);
    machine.open(1066);
    CHECK((f.heard == std::set<uint16_t>{10260, 10300, 10302}));
    // By its clock it's 1990; the digit 9 is the set's 31st picture, a block of its first colour.
    CHECK(shownYear == 8 * 16 + 1);
    // The lid takes 2.5 s to go up, the screen 2.5 s to come over the works.
    CHECK(f.player.getMillis() - from > 8000 && f.player.getMillis() - from < 11000 && f.sounds->playing().empty());
    CHECK(f.screen->canvas().at(160, 25) == 5 * 16 + 4 && f.screen->canvas().at(152, 23) != 5 * 16 + 4);
}

} // namespace

static const test::Suite kSuite("carmen.unit.rooms", {{"desk", testDesk},
                                                      {"hiring", testHiring},
                                                      {"shortcut", testShortcut},
                                                      {"no openings", testNoOpenings},
                                                      {"window", testWindow},
                                                      {"last one", testLastOne},
                                                      {"scenes", testScenes},
                                                      {"fame", testFame},
                                                      {"chronoskimmer", testChronoskimmer}});

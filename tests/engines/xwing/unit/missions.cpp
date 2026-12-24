// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: a mission and a skirmish, made here.
//
//   reluva-tests xwing.unit.missions

#include "engines/xwing/formats/mission.h"

#include "tests/engines/xwing/bytes.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::xwing;
using namespace reluva::xwing::testing;

namespace {

constexpr size_t kGroup = 6 + 0x23ea; // where the first group is

// A mission of one group and one message, a goal, a team, a briefing and
// texts of every kind.
Bytes makeMission(bool longBriefing) {
    Bytes f;
    f.u16({18, 1, 1}).zeros(0x23ea);
    f.put(0x14, Bytes().text("Viraxo"));
    f.put(0x64 + 0x84, Bytes().text("Second place"));
    f.data[0x23b3] = longBriefing ? 0x62 : 0;
    f.zeros(0xe3e);
    // A name that fills its field.
    f.put(kGroup, Bytes().text("ABCDEFGHIJKLMNOPQRST"));
    f.put(kGroup + 0x28, Bytes().text("Spice"));
    f.put(kGroup + 0x6b, Bytes().u8({5, 3}));
    f.put(kGroup + 0x70, Bytes().u8({2, 1}));
    const size_t order = kGroup + 0xca + 5 * 0x94; // the second region's second
    f.data[order] = 9;
    f.put(order + 0x14 + 8, Bytes().u16({100, 0xffff, 3, 1}));
    f.put(kGroup + 0xd8a, Bytes().u16({0xff60, 160, 0, 1}));
    f.data[kGroup + 0xdaa] = 1;
    f.u16({4}).field("Hurry up!", 0xa0);
    f.u16({2}).zeros(size_t(2) * 0x7a).zeros(9 * 2);
    f.u16({1}).field("Family", 0x1e5).zeros(9 * 2);
    for (int briefing = 0; briefing < 2; ++briefing) {
        f.zeros(longBriefing ? 0x320a : 0xc8a).zeros(size_t(192) * 24 + 10);
        f.u16({3}).text("Hub").zeros(127 * 2);
        f.u16({0, 5}).text("Go on").zeros(126 * 2);
    }
    f.zeros(0x8000);
    f.zeros(4).field("Destroy the hub", 64).zeros(19);
    f.zeros(840).zeros(3072);
    f.field("Won", 0x1000).field("Hint", 0x1000).field("Told", 0x1000);
    return f;
}

void testMission() {
    for (bool longBriefing : {false, true}) {
        const Bytes file = makeMission(longBriefing);
        Mission m;
        CHECK(!parseMission(file.data, m));
        CHECK(m.version == 18 && m.sides[0] == "Viraxo" && m.regions[1] == "Second place");
        CHECK(m.groups.size() == 1);
        if (m.groups.size() != 1)
            return;
        const Mission::Group &g = m.groups[0];
        CHECK(g.name == "ABCDEFGHIJKLMNOPQRST" && g.cargo == "Spice" && g.craft == 5 && g.count == 3);
        CHECK(g.side == 2 && g.team == 1);
        CHECK(g.orders[1][1].command == 9 && g.orders[1][0].command == 0);
        const Mission::Point &p = g.orders[1][1].path[1];
        CHECK(p.used && p.x == 100 && p.y == -1 && p.z == 3 && !g.orders[1][1].path[0].used);
        CHECK(g.starts[0].used && g.starts[0].x == -160 && g.startRegions[0] == 1 && !g.starts[1].used);
        CHECK(g.goals == std::vector<std::string>{"Destroy the hub"});
        CHECK(m.messages.size() == 1 && m.messages[0].number == 4 && m.messages[0].text == "Hurry up!");
        CHECK(m.teams[0] == "Family" && m.teams[1].empty());
        CHECK(m.briefings[1].labels == std::vector<std::string>{"Hub"});
        CHECK(m.briefings[1].texts == (std::vector<std::string>{"", "Go on"}));
        CHECK(m.debriefing == "Won" && m.hints == "Hint" && m.description == "Told");
    }
    Bytes file = makeMission(false);
    Mission m;
    CHECK(parseMission(cut(file, file.size() - 1), m) && m.groups.empty());
    CHECK(parseMission(cut(file, 3), m) && parseMission({}, m));
    file.zeros(1);
    CHECK(parseMission(file.data, m));
    file.data[0] = 12;
    CHECK(parseMission(file.data, m));
}

void testSkirmish() {
    Bytes file;
    file.field("Two against two", 0x48);
    for (uint32_t i = 0; i < 16; ++i)
        file.u16({i, i == 3 ? 12U : 0U}).zeros(16);
    file.zeros(0x1448 - file.size());
    file.put(0x1304 + 3 * 20, Bytes().text("Red"));
    Skirmish s;
    CHECK(!parseSkirmish(file.data, s) && s.name == "Two against two");
    CHECK(s.slots[3].craft == 12 && s.slots[3].name == "Red" && s.slots[2].craft == 0);
    CHECK(parseSkirmish(cut(file, 100), s) && s.name.empty());
    file.data[0x48] = 7;
    CHECK(parseSkirmish(file.data, s));
}

} // namespace

static const test::Suite kTests("xwing.unit.missions",
                                {
                                    {"mission", [](const std::filesystem::path &) { testMission(); }},
                                    {"skirmish", [](const std::filesystem::path &) { testSkirmish(); }},
                                });

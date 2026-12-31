// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: a mission and a skirmish, made here, and a
// mission's numbers in words.
//
//   reluva-tests xwing.unit.missions

#include "engines/xwing/formats/mission.h"
#include "engines/xwing/formats/mission_words.h"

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
    f.put(order + 1, Bytes().u8({10, 2, 3, 4, 0, 5, 0, 2, 0, 1}));
    f.put(order + 0xc, Bytes().u8({1, 0, 8, 7, 0}));
    f.put(order + 0x14 + 8, Bytes().u16({100, 0xffff, 3, 1}));
    f.put(kGroup + 0xd8a, Bytes().u16({0xff60, 160, 0, 1}));
    f.data[kGroup + 0xdaa] = 1;
    f.data[0x23ac] = 7;
    f.data[0x23ae] = 10;
    f.put(kGroup + 0x6e, Bytes().u8({3, 1}));
    f.data[kGroup + 0x72] = 5;
    f.put(kGroup + 0x7a, Bytes().u8({2, 0, 0, 1}));
    f.data[kGroup + 0x87] = 3;
    // It comes once all of it is destroyed or once a quarter's in the
    // third region, after 1 minute 5; it never leaves.
    f.put(kGroup + 0x88, Bytes().u8({2, 1, 0, 0, 0, 0, 47, 1, 0, 3, 2, 0, 0, 0, 1}));
    f.put(kGroup + 0xaa, Bytes().u8({1, 5}));
    f.data[kGroup + 0xac] = 10;
    f.data[kGroup + 0xdc7] = 2;
    // A goal that counts for the second team and costs points; one that's never.
    f.put(kGroup + 0xb0a, Bytes().u8({1, 2, 4, 0xfe, 0, 1}));
    f.put(kGroup + 0xb0a + 80, Bytes().u8({2, 10, 0, 8, 1}));
    f.u16({4}).field("Hurry up!", 0xa0);
    const size_t message = f.size() - 0xa0;
    f.put(message + 0x5a, Bytes().u8({56, 27, 9}));
    f.put(message + 0x6a, Bytes().u8({10}));
    f.put(message + 0x8a, Bytes().u8({21, 1, 5}));
    const size_t goals = f.size() + 2;
    f.u16({4}).zeros(size_t(4) * 0x7a).zeros(9 * 2);
    f.put(goals + 0x7a, Bytes().u8({2, 5, 2}));
    f.data[goals + 0x7a + 49] = 1;
    f.data[goals + 0x7a + 51] = 4;
    f.data[goals + size_t(3) * 0x7a] = 2; // more than the game has kinds for
    f.u16({1}).field("Family", 0x1e5).zeros(9 * 2);
    for (int briefing = 0; briefing < 2; ++briefing) {
        const size_t events = f.size();
        f.zeros(longBriefing ? 0x320a : 0xc8a).zeros(size_t(192) * 24 + 10);
        f.put(events, Bytes().u16({500, 0, 0, 9, 0, 0, 6, 0xffff, 40, 12, 5, 1, 9999, 34}));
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
        const Mission::Order &order = g.orders[1][1];
        CHECK(order.throttle == 10 && order.variables == (std::array<int, 3>{2, 3, 4}));
        CHECK(order.targets[0].first.kind == 1 && order.targets[0].second.number == 7 && !order.targets[0].either);
        CHECK(order.targets[1].first.kind == 5 && order.targets[1].first.number == 2 && order.targets[1].either);
        CHECK(m.type == 7 && m.timeLimit == 10);
        CHECK(g.warhead == 3 && g.beam == 1 && g.countermeasure == 2 && g.skill == 5 && g.waves == 2);
        CHECK(g.player == 1 && g.difficulty == 3);
        CHECK(g.arrival[0].second == (Mission::Trigger{47, 1, 0, 3, 2}) && g.arrival[0].either);
        CHECK(g.arrivalDelay == 65 && !g.eitherArrival && g.departure.first.condition == 10);
        CHECK(g.goals.size() == 1 && g.goals[0].kind == Mission::GoalKind::MustNot && g.goals[0].condition == 2);
        CHECK(g.goals[0].amount == 4 && g.goals[0].points == -500 && g.goals[0].teams == 2);
        CHECK(m.teamGoals[0].size() == 1 && m.teamGoals[0][0].kind == Mission::GoalKind::MustNot);
        CHECK(m.teamGoals[0][0].either && m.teamGoals[0][0].points == 1000);
        CHECK(m.messages[0].delay == 25 && m.messages[0].either && m.messages[0].colour == 5);
        CHECK(g.goalTexts == std::vector<std::string>{"Destroy the hub"});
        CHECK(m.messages.size() == 1 && m.messages[0].number == 4 && m.messages[0].text == "Hurry up!");
        CHECK(m.teams[0] == "Family" && m.teams[1].empty());
        CHECK(m.briefings[1].labels == std::vector<std::string>{"Hub"});
        CHECK(m.briefings[1].texts == (std::vector<std::string>{"", "Go on"}));
        const auto &events = m.briefings[1].events;
        CHECK(events.size() == 3 && events[0].what == 6 && events[0].values == (std::vector<int>{-1, 40}));
        CHECK(events[1].time == 12 && events[1].values == std::vector<int>{1} && events[2].what == 34);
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

// An event cut off, one the game hasn't, and a block said to be longer than its room.
void testDamagedEvents() {
    const Bytes file = makeMission(false);
    size_t events = 0;
    for (size_t i = kGroup; i + 4 < file.size() && !events; ++i)
        if (file.data[i] == 0xf4 && file.data[i + 1] == 1 && file.data[i + 6] == 9)
            events = i;
    CHECK(events != 0);
    Mission m;
    for (const auto &[at, value] : {std::pair<size_t, uint8_t>{6, 3}, {12, 40}, {7, 0x20}}) {
        Bytes damaged = file;
        damaged.data[events + at] = value;
        CHECK(parseMission(damaged.data, m) && m.groups.empty());
    }
}

void testDelays() {
    CHECK(delaySeconds(0) == 0 && delaySeconds(19) == 19 && delaySeconds(20) == 20 && delaySeconds(195) == 895);
    CHECK(delaySeconds(196) == 900 && delaySeconds(255) == 1490);
}

void testWords() {
    Mission m;
    m.groups.resize(2);
    m.groups[0].name = "Norge";
    m.sides[0] = "Viraxo";
    m.teams[1] = "Family";
    const CraftNames craft = {{5, "Pursuer"}};
    using Trigger = Mission::Trigger;
    using Triggers = Mission::Triggers;
    const Trigger always;
    const Trigger never{10, 0, 0, 0, 0};
    const Trigger lost{2, 1, 0, 0, 0};
    CHECK(describe(m, lost, craft) == "all of Norge destroyed");
    CHECK(describe(m, Trigger{1, 2, 4, 4, 0}, craft) == "one of Pursuer arrived");
    CHECK(describe(m, Trigger{47, 5, 2, 2, 1}, craft) == "half of Viraxo in region 2");
    CHECK(describe(m, Trigger{49, 1, 1, 7, 0}, craft) == "group 1 near, 7");
    CHECK(describe(m, Trigger{56, 27, 9, 0, 0}, craft) == "message 9 said");
    CHECK(describe(m, Trigger{12, 12, 1, 0, 0}, craft) == "all of team Family finished their mission");
    CHECK(describe(m, Trigger{99, 40, 1, 60, 0}, craft) == "amount 60 kind 40, 1 condition 99");

    CHECK(describe(m, Triggers{lost, always, false}, craft) == "all of Norge destroyed");
    CHECK(describe(m, Triggers{lost, always, true}, craft).empty());
    CHECK(describe(m, Triggers{lost, never, true}, craft) == "all of Norge destroyed");
    CHECK(describe(m, Triggers{lost, never, false}, craft) == "never");
    CHECK(describe(m, {{{lost, always, false}, {never, never, false}}}, true, craft) == "all of Norge destroyed");

    Mission::Group::Goal goal;
    goal.kind = Mission::GoalKind::Bonus;
    goal.condition = 26;
    goal.amount = 4;
    goal.points = 5000;
    CHECK(describe(goal) == "a bonus if: one of it not attacked, 5000 points");

    Mission::Order order;
    order.command = 7;
    order.targets[0] = {{1, 0}, {5, 9}, true};
    order.targets[1].second = {11, 0};
    CHECK(describe(m, order, craft) == "attack Norge or side 9, everyone");
    order = {};
    order.command = 30;
    CHECK(describe(m, order, craft) == "command 30");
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
                                    {"damaged events", [](const std::filesystem::path &) { testDamagedEvents(); }},
                                    {"delays", [](const std::filesystem::path &) { testDelays(); }},
                                    {"words", [](const std::filesystem::path &) { testWords(); }},
                                    {"skirmish", [](const std::filesystem::path &) { testSkirmish(); }},
                                });

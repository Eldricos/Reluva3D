// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: the scripts' host, and what missions' scripts set up.

#include "engines/zero/battle/mission.h"
#include "engines/zero/script/host.h"
#include "engines/zero/swbf/mission_script.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::zero;

namespace {

void testValues(const std::filesystem::path &) {
    ScriptHost host;
    std::vector<ScriptValue> given;
    host.add("Take", [&given](const ScriptArgs &args) -> ScriptResults {
        for (int i = 0; i < args.count(); ++i)
            given.push_back(args.value(i));
        return {};
    });
    CHECK(!host.runText("Take(2.5, 'two', nil, {10, 20; name = 'x', deep = {1}})"));
    CHECK(given.size() == 4);
    if (given.size() != 4)
        return;
    CHECK(given[0].kind == ScriptValue::Kind::kNumber && given[0].number == 2.5f);
    CHECK(given[1].text == "two");
    CHECK(given[2].kind == ScriptValue::Kind::kNothing);
    CHECK(given[3].items.size() == 2 && given[3].items[1].number == 20);
    CHECK(given[3].fields["name"].text == "x");
    CHECK(given[3].fields["deep"].items.size() == 1);
}

void testResults(const std::filesystem::path &) {
    ScriptHost host;
    host.add("Three", [](const ScriptArgs &) -> ScriptResults { return {1, true, false}; });
    CHECK(!host.runText("a, b, c = Three() d = c == nil"));
    CHECK(host.global("a").number == 1);
    CHECK(host.global("b").number == 1);
    CHECK(host.global("c").kind == ScriptValue::Kind::kNothing);
    CHECK(host.global("d").kind != ScriptValue::Kind::kNothing);
    // A wide text goes through a script as it is, its zeroes too.
    const std::u16string wide = u"R\u00e9n";
    host.setGlobal("w", ScriptValue(wide));
    CHECK(!host.runText("v = w"));
    CHECK(host.global("v").wideText() == wide);
}

void testCalls(const std::filesystem::path &) {
    ScriptHost host;
    CHECK(!host.runText("function add(a, b) sum = a + b end "
                        "screen = {n = 3} function screen.Enter(this, by) this.n = this.n + by end"));
    CHECK(host.call("add", {2, 3}));
    CHECK(host.global("sum").number == 5);
    CHECK(host.callIn("screen", "Enter", {4}));
    CHECK(host.global("screen").fields["n"].number == 7);
    CHECK(!host.call("nothing"));
    CHECK(!host.callIn("screen", "Exit"));
    CHECK(host.problems().empty());
}

void testErrors(const std::filesystem::path &) {
    ScriptHost host;
    CHECK(!host.runText("function bad() local x = nil x.y = 1 end"));
    CHECK(!host.call("bad"));
    CHECK(!host.call("bad"));
    CHECK(host.problems().size() == 1);
    CHECK(bool(host.runText("this isn't a script")));
    // It goes on after one.
    CHECK(!host.runText("fine = 1"));
    CHECK(host.global("fine").number == 1);
}

void testMerge(const std::filesystem::path &) {
    ScriptHost host;
    CHECK(!host.runText("t = {a = 1, b = 2, f = function() called = 1 end}"));
    ScriptValue table = ScriptValue::table();
    table.fields["b"] = 5;
    host.mergeGlobal("t", table);
    host.mergeGlobal("new", table);
    CHECK(host.global("t").fields["a"].number == 1);
    CHECK(host.global("t").fields["b"].number == 5);
    CHECK(host.global("new").fields["b"].number == 5);
    // Its functions are still its own after a table of it has been kept and put back.
    host.mergeGlobal("t", host.global("t"));
    CHECK(!host.runText("t.f()"));
    CHECK(host.global("called").number == 1);
}

// What a mission's script does, in a few lines of the same functions.
void testMission(const std::filesystem::path &) {
    ScriptHost host;
    MissionSetup setup;
    swbf::addSetupFunctions(host, setup);
    CHECK(sideOf("alliance") == Side::kAlliance && sideOf("Gungans") == Side::kLocals);
    CHECK(sideOf("") == Side::kNone);
    CHECK(!host.runText("SetTeamName(1, 'CIS') SetTeamName(2, 'Republic') SetTeamName(3, 'locals') "
                        "AddUnitClass(1, 'droid', 8) AddUnitClass(1, 'sniper', 2) SetUnitCount(1, 25) "
                        "SetReinforcementCount(1, 200) SetTeamAsFriend(3, 2) SetTeamAsNeutral(1, 3) "
                        "AddBleedThreshold(1, 11, 2.25) SetSpawnDelay(10, 0.25) AddDeathRegion('pit') "
                        "SetEnemyTeamDifficultyHard(3) SetAmbientMusic(1, 0.5, 'mid', 1, 1) "
                        "SetLowReinforcementsVoiceOver(1, 2, 'low', 0.1, 1) SetMemoryPoolSize('Ant', 3) "
                        "SetTeamName(99, 'nobody') AddCameraShot(1, 2, 3, 4, 5, 6, 7)"));
    const TeamSetup &first = setup.teams[1];
    CHECK(first.side == Side::kCis && setup.teams[2].side == Side::kRepublic && setup.teams[3].side == Side::kLocals);
    CHECK(first.classes.size() == 2 && first.classes[0].name == "droid" && first.classes[0].most == 8);
    CHECK(first.units == 25 && first.reinforcements == 200);
    CHECK(first.relations[1] == Relation::kFriend && first.relations[2] == Relation::kEnemy);
    CHECK(first.relations[3] == Relation::kNeutral && setup.teams[3].relations[2] == Relation::kFriend);
    CHECK(first.bleeds.size() == 1 && first.bleeds[0].value == 11 && first.bleeds[0].rate == 2.25f);
    CHECK(setup.spawnPeriod == 10 && setup.spawnStep == 0.25f);
    CHECK(setup.deathRegions == std::vector<std::string>{"pit"});
    CHECK(setup.enemySkill[2] == 3 && setup.playerSkill[2] == 0);
    CHECK(first.music.size() == 1 && first.music[0].isFraction && first.music[0].stage == 1);
    CHECK(first.lowVoices[2].sound == "low" && first.lowVoices[2].reinforcements == 0.1f);
    CHECK(setup.cameras.size() == 1 && setup.cameras[0].turn[0] == 1 && setup.cameras[0].place[2] == 7);
    CHECK(host.problems().empty());
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.script", {
                                                                {"values", testValues},
                                                                {"results", testResults},
                                                                {"calls", testCalls},
                                                                {"errors", testErrors},
                                                                {"merge", testMerge},
                                                                {"mission", testMission},
                                                            });

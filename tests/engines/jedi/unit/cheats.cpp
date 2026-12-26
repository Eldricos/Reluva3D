// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's cheats as they're typed, and what they do in a mission;
// and what some levels have of their own.

#include "engines/jedi/game/cheat_codes.h"
#include "tests/engines/jedi/missions.h"

#include <string_view>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

using Hands = PlayerControls;

std::optional<Cheat> type(CheatCodes &codes, std::string_view keys) {
    std::optional<Cheat> last;
    for (const char c : keys)
        last = codes.hear(uint32_t(c));
    return last;
}

void testTyping(const std::filesystem::path &) {
    CheatCodes codes;
    CHECK(type(codes, "lacds") == Cheat::kMap && type(codes, "lamaxout") == Cheat::kAll);
    CHECK(type(codes, "lasecbase") == Cheat::kFirstMission && type(codes, "laskip") == Cheat::kFinish);
    CHECK(int(*type(codes, "laarc")) == int(Cheat::kFinish) - 1);
    // The keys do nothing else while a word can come of them.
    CHECK(!type(codes, "la") && codes.isListening());
    CHECK(!type(codes, "pog") && codes.isListening());
    CHECK(!type(codes, "x") && !codes.isListening());
    CHECK(!type(codes, "o") && !type(codes, "l l") && !type(codes, "a!") && !codes.isListening());
}

/** The two rooms with only a step between them. */
MadeUpLevel stepOf(int height) {
    MadeUpLevel made;
    made.farFloor = -height;
    made.farCeiling = -30;
    made.hasLamp = false;
    return made;
}

void testMoving(const std::filesystem::path &tmp) {
    // Crouched, as there's little room over the step.
    const MadeUpLevel made = stepOf(6);
    Played walker(tmp, made);
    walker.hands.crouch = true;
    walker.hold(&Hands::forward, 300);
    CHECK(walker.z() < 16);
    Played climber(tmp, made);
    climber.mission->cheat(Cheat::kClimb);
    climber.hands.crouch = true;
    climber.hold(&Hands::forward, 300);
    CHECK(climber.z() > 16 && climber.y() < -5.9);

    Played insect(tmp, {});
    const Fixed before = insect.body().radius;
    insect.mission->cheat(Cheat::kInsect);
    insect.hold(&Hands::crouch, 200);
    CHECK(insect.body().radius < before && insect.body().height < 2 * kOne);

    // It goes to a place on the map, if there is one and on that layer.
    CHECK(climber.mission->putOnFloor({8 * kOne, 4 * kOne}, 0));
    climber.run(1);
    CHECK(climber.body().sector == 0 && climber.body().place.z == 4 * kOne);
    CHECK(!climber.mission->putOnFloor({8 * kOne, 4 * kOne}, 3));
    CHECK(!climber.mission->putOnFloor({80 * kOne, 4 * kOne}, std::nullopt));
}

void testGifts(const std::filesystem::path &tmp) {
    Played played(tmp, {});
    Mission &mission = *played.mission;
    const Belongings &carried = mission.state().carried;
    mission.cheat(Cheat::kInventory);
    CHECK(carried.has(Thing::kRedKey) && !carried.has(Thing::kCannon));
    mission.cheat(Cheat::kSupplies); // for what the player has
    CHECK(carried.count(Supply::kEnergy) == Belongings::kMost[size_t(Supply::kEnergy)] &&
          carried.count(Supply::kPlasma) == 0);
    mission.cheat(Cheat::kWeapons);
    CHECK(carried.has(Thing::kCannon) && carried.count(Supply::kPlasma) == Belongings::kMost[size_t(Supply::kPlasma)]);
    CHECK(mission.player().shields() == Belongings::kMost[size_t(Supply::kShields)]);
    mission.cheat(Cheat::kCharge);
    CHECK(mission.weapon().isCharged());
    mission.cheat(Cheat::kNoHarm);
    CHECK(mission.state().protection == MissionState::Protection::kCheat);
    mission.cheat(Cheat::kNoHarm);
    CHECK(mission.state().protection == MissionState::Protection::kNone);
    for (const Cheats::Map shown : {Cheats::Map::kAll, Cheats::Map::kAllLines, Cheats::Map::kSeen}) {
        mission.cheat(Cheat::kMap);
        CHECK(mission.state().cheats.map == shown);
    }
    mission.cheat(Cheat::kPlace);
    CHECK(mission.state().cheats.showsPlace);
}

void testStill(const std::filesystem::path &tmp) {
    // Nobody does anything till it's typed again.
    MadeUpLevel made = stepOf(0);
    made.objects = "CLASS: FRAME DATA: 0 X: 8.00 Y: 0.00 Z: 12.00 PCH: 0.00 YAW: 180.00 ROL: 0.00 DIFF: 1\nSEQ\n"
                   "LOGIC: STORM1\nRADIUS: 2.0\nHEIGHT: 7.0\nSEQEND\n";
    made.count = 1;
    Played played(tmp, made);
    played.mission->cheat(Cheat::kStill);
    played.run(1500);
    CHECK(played.mission->player().shields() == 100 && played.mission->state().cheats.isStill);
    played.mission->cheat(Cheat::kStill);
    played.run(1500);
    CHECK(played.mission->player().shields() < 100);
}

void testAmbience(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.machines = "ITEM: LEVEL\nSEQ\nAMB_SOUND: WIND.VOC 3\nSEQEND\n";
    Played played(tmp, made);
    played.run(1500); // some 40 s
    const auto times = std::ranges::count(played.told.sounds, "wind.voc");
    CHECK(times > 5 && times < 20);
}

/** Loads the made-up level under a name that means something to the game. */
std::unique_ptr<Mission> missionCalled(const std::string &name, const std::filesystem::path &tmp,
                                       const MadeUpLevel &made, Told &told, const Belongings &carried) {
    std::vector<Packed> files = makeLevel(made);
    for (Packed &file : files)
        if (file.name.starts_with("ONE.") && !file.name.ends_with(".PAL"))
            file.name.replace(0, 3, name);
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB", makeGob(files));
    GameFiles found;
    Scene scene;
    LevelScript script;
    CHECK(!found.open(tmp));
    CHECK(!loadMission(found, name, 1, scene, script));
    return std::make_unique<Mission>(std::move(scene), script, told, carried);
}

void testTakenGear(const std::filesystem::path &tmp) {
    // Jabba's Ship takes all the player has, and has it lie in a pile.
    MadeUpLevel made = stepOf(0);
    made.objects = "CLASS: FRAME DATA: 0 X: 8.00 Y: 0.00 Z: 12.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\nSEQ\n"
                   "LOGIC: ITEM PILE\nSEQEND\n";
    made.count = 1;
    Belongings carried = Belongings::first();
    giveWeapons(carried);
    carried.weapon = carried.highestWeapon = Weapon::kCannon;
    Told told;
    const auto mission = missionCalled("JABSHIP", tmp, made, told, carried);
    CHECK(!mission->state().carried.has(Thing::kCannon) && !mission->state().carried.has(Thing::kPistol));
    PlayerControls hands;
    for (int i = 0; i < 100; ++i)
        mission->run(hands, Played::kTicks);
    CHECK(mission->weapon().kind() == Weapon::kFist);
    hands.forward = true;
    for (int i = 0; i < 40; ++i)
        mission->run(hands, Played::kTicks);
    hands.forward = false;
    for (int i = 0; i < 80; ++i)
        mission->run(hands, Played::kTicks);
    CHECK(mission->state().carried.has(Thing::kCannon) && mission->weapon().kind() == Weapon::kCannon);
}

void testGlow(const std::filesystem::path &tmp) {
    // The Gromas Mines are never quite dark.
    Told told;
    const PlayerControls hands;
    const auto mine = missionCalled("GROMAS", tmp / "mine", {}, told, Belongings::first());
    const auto other = missionCalled("OTHER", tmp / "other", {}, told, Belongings::first());
    mine->run(hands, Played::kTicks);
    other->run(hands, Played::kTicks);
    CHECK(mine->camera().light > other->camera().light);
}

} // namespace

static const test::Suite kSuite("jedi.unit.cheats", {{"typing", testTyping},
                                                     {"moving", testMoving},
                                                     {"gifts", testGifts},
                                                     {"still", testStill},
                                                     {"ambience", testAmbience},
                                                     {"taken gear", testTakenGear},
                                                     {"glow", testGlow}});

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's fights: its random numbers, the weapons, what they hit,
// what's picked up, and enemies that shoot back.

#include "engines/jedi/world/dice.h"
#include "tests/engines/jedi/missions.h"

#include <cstdio>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

using Hands = PlayerControls;

/** An object of the level: a lamp that acts as something, as big as a person if nothing else is said. */
std::string objectOf(const std::string &logic, int x, int z, int yaw = 0, int height = 7) {
    return "CLASS: FRAME DATA: 0 X: " + std::to_string(x) + ".00 Y: 0.00 Z: " + std::to_string(z) +
           ".00 PCH: 0.00 YAW: " + std::to_string(yaw) + ".00 ROL: 0.00 DIFF: 1\nSEQ\nLOGIC: " + logic +
           "\nRADIUS: 2.0\nHEIGHT: " + std::to_string(height) + ".0\nSEQEND\n";
}

/** Two rooms on a level, with these in them. */
MadeUpLevel levelWith(std::initializer_list<std::string> objects) {
    MadeUpLevel made;
    made.hasLamp = false;
    made.farFloor = 0;
    made.farCeiling = -10;
    made.farFlags = 0;
    for (const std::string &object : objects) {
        made.objects += object;
        ++made.count;
    }
    return made;
}

int countOf(const Played &played, const std::string &logic) {
    return int(std::ranges::count_if(played.mission->scene().objects, [&logic](const SceneObject &object) {
        return object.logic == logic && object.sector >= 0;
    }));
}
int itemsOf(const Played &played, int kind) {
    return int(std::ranges::count_if(played.mission->scene().objects, [kind](const SceneObject &object) {
        return object.itemKind == kind && object.sector >= 0;
    }));
}
int leftOf(const Played &played, Supply supply) {
    return played.mission->state().carried.count(supply);
}

void testDice(const std::filesystem::path &) {
    Dice dice(1);
    CHECK(dice.roll() == 0xa3000000 && dice.roll() == 0x51800000);
    // A number that's already low enough is taken as it is; else a part of its low half.
    Dice low(8);
    CHECK(low.upTo(5) == 4 && low.last() == 4);
    Dice scaled(0x10000);
    CHECK(scaled.upTo(100) == 50 && scaled.last() == 0x8000);
    Dice many;
    for (int i = 0; i < 1000; ++i) {
        const int rolled = many.about(9);
        CHECK(rolled >= -9 && rolled <= 9);
    }
}

void testPistol(const std::filesystem::path &tmp) {
    Played played(tmp, levelWith({}));
    played.run(40);
    CHECK(played.mission->weapon().kind() == Weapon::kPistol && leftOf(played, Supply::kEnergy) == 100);
    played.hold(&Hands::fire, 60);
    const int left = leftOf(played, Supply::kEnergy);
    CHECK(left < 100 && left > 90 && played.told.heard("pistol-1.voc"));
    CHECK(played.told.heard("ex-tiny1.voc")); // on the far wall
    played.run(60);
    CHECK(leftOf(played, Supply::kEnergy) == left);
}

void testRunningOut(const std::filesystem::path &tmp) {
    // The pistol gives way to nothing better, and clicks.
    Belongings carried = Belongings::first();
    carried.set(Supply::kEnergy, 2);
    Scene scene;
    LevelScript script;
    CHECK(!loadOne(tmp, makeLevel(levelWith({})), scene, script));
    Told told;
    Mission mission(std::move(scene), script, told, carried);
    PlayerControls hands;
    hands.fire = true;
    for (int i = 0; i < 200; ++i)
        mission.run(hands, Played::kTicks);
    CHECK(mission.state().carried.count(Supply::kEnergy) == 0 && told.heard("pistout1.voc"));
    // What isn't carried can't be taken in hand; the fists always can.
    hands.fire = false;
    mission.wield(Weapon::kCannon);
    for (int i = 0; i < 60; ++i)
        mission.run(hands, Played::kTicks);
    CHECK(mission.weapon().kind() == Weapon::kPistol);
    mission.wield(Weapon::kFist);
    for (int i = 0; i < 60; ++i)
        mission.run(hands, Played::kTicks);
    CHECK(mission.weapon().kind() == Weapon::kFist);
}

void testWeapons(const std::filesystem::path &tmp) {
    struct Case {
        int weapon;
        const char *sound;
        Supply supply;
        int cost;
        const char *secondSound = nullptr;
        Supply secondSupply{};
        int secondCost = 0;
    };
    constexpr Case kCases[] = {
        {Weapon::kPistol, "pistol-1.voc", Supply::kEnergy, 1},
        {Weapon::kRifle, "rifle-1.voc", Supply::kEnergy, 2},
        {Weapon::kDetonator, "ex-small.voc", Supply::kDetonators, 1, "ex-small.voc", Supply::kDetonators, 1},
        {Weapon::kRepeater, "repeat-1.voc", Supply::kPower, 1, "repeat-1.voc", Supply::kPower, 3},
        {Weapon::kFusionCutter, "fusion1.voc", Supply::kPower, 1, "fusion1.voc", Supply::kPower, 8},
        {Weapon::kMortar, "mortar4.voc", Supply::kShells, 1},
        {Weapon::kMine, "claymor1.voc", Supply::kMines, 1, "claymor1.voc", Supply::kMines, 1},
        {Weapon::kConcussionRifle, "concuss6.voc", Supply::kPower, 4},
        {Weapon::kCannon, "plasma4.voc", Supply::kPlasma, 1, "missile1.voc", Supply::kMissiles, 1},
    };
    const auto check = [&tmp](int weapon, bool PlayerControls::*trigger, const char *sound, Supply supply, int cost) {
        Belongings carried = Belongings::first();
        carried.things.fill(true);
        carried.supplies = Belongings::kMost;
        carried.weapon = weapon;
        Scene scene;
        LevelScript script;
        CHECK(!loadOne(tmp, makeLevel(levelWith({})), scene, script));
        Told told;
        Mission mission(std::move(scene), script, told, carried);
        PlayerControls hands;
        for (int i = 0; i < 40; ++i)
            mission.run(hands, Played::kTicks);
        hands.*trigger = true;
        for (int i = 0; i < 60; ++i)
            mission.run(hands, Played::kTicks);
        hands.*trigger = false;
        for (int i = 0; i < 200; ++i)
            mission.run(hands, Played::kTicks);
        const int used = Belongings::kMost[size_t(supply)] - mission.state().carried.count(supply);
        const bool isRight = used > 0 && used % cost == 0 && told.heard(sound);
        if (!isRight)
            std::printf("weapon %d: %d used\n", weapon, used);
        CHECK(isRight);
    };
    for (const Case &c : kCases) {
        check(c.weapon, &PlayerControls::fire, c.sound, c.supply, c.cost);
        if (c.secondSound)
            check(c.weapon, &PlayerControls::fireSecond, c.secondSound, c.secondSupply, c.secondCost);
    }

    // Fists break what's before them.
    Played boxer(tmp, levelWith({objectOf("SCENERY", 8, 7)}));
    boxer.mission->wield(Weapon::kFist);
    boxer.run(60);
    boxer.hold(&Hands::fire, 60);
    CHECK(boxer.told.heard("swing.voc") && countOf(boxer, "SCENERY") == 0);
}

void testEnemies(const std::filesystem::path &tmp) {
    struct Case {
        const char *logic;
        const char *attack;
        bool isHand = false; // which no shield stops
        int height = 7;
    };
    constexpr Case kCases[] = {
        {"I_OFFICER", "pistol-1.voc"},   {"I_OFFICERR", "pistol-1.voc"}, {"TROOP", "rifle-1.voc"},
        {"COMMANDO", "rifle-1.voc"},     {"G_GUARD", "axe-1.voc", true}, {"REE_YEES", nullptr, true},
        {"REE_YEES2", nullptr, true},    {"BOSSK", "concuss5.voc"},      {"INT_DROID", "intstun.voc", true, 3},
        {"PROBE_DROID", "probfir1.voc"},
    };
    for (const Case &c : kCases) {
        Played played(tmp, levelWith({objectOf(c.logic, 8, 28, 180, c.height)}));
        const Mission &mission = *played.mission;
        const auto left = [&] { return c.isHand ? mission.player().health() : mission.player().shields(); };
        for (int i = 0; i < 600 && left() == 100; ++i)
            played.run(10);
        const bool isRight = left() < 100 && (!c.isHand || mission.player().shields() == 100) &&
                             (!c.attack || played.told.heard(c.attack));
        if (!isRight)
            std::printf("%s: %d left\n", c.logic, left());
        CHECK(isRight);
    }

    // A remote comes near, as high as the player's eyes or so.
    Played remote(tmp, levelWith({objectOf("REMOTE", 8, 28, 180, 1)}));
    remote.run(1000);
    const Vector3 &at = remote.mission->scene().objects.back().place;
    CHECK(remote.told.heard("remote-2.voc") && at.y < -4 * kOne && at.z < 16 * kOne);
}

void testEnemy(const std::filesystem::path &tmp) {
    Played played(tmp, levelWith({objectOf("STORM1", 8, 26)}));
    // It looks the other way till it hears a shot; then it shoots back.
    played.run(400);
    CHECK(played.told.sounds.empty() && played.mission->player().shields() == 100);
    played.hold(&Hands::fire, 40);
    CHECK(played.told.heard("ransto01.voc") && played.told.heard("rifle-1.voc") && played.told.heard("st-hrt-1.voc"));
    played.hold(&Hands::fire, 40);
    CHECK(played.mission->player().shields() < 100);
    // It falls, and leaves its rifle.
    CHECK(played.told.heard("st-die-1.voc") && countOf(played, "STORM1") == 0 && itemsOf(played, Item::kRifle) == 1);
    // One that's left alone wins.
    Played victim(tmp, levelWith({objectOf("STORM1", 8, 10, 180)}));
    victim.run(6000);
    CHECK(victim.mission->state().dead && victim.told.heard("kyledie1.voc"));
}

void testBlasts(const std::filesystem::path &tmp) {
    // A barrel hit goes up, and hurts who's near.
    Played barrel(tmp, levelWith({objectOf("BARREL", 8, 12)}));
    barrel.hold(&Hands::fire, 60);
    CHECK(countOf(barrel, "BARREL") == 0 && barrel.mission->player().shields() < 100);

    Played played(
        tmp, levelWith({objectOf("ITEM DETONATORS", 8, 4), objectOf("ITEM MINES", 8, 6), objectOf("SCENERY", 4, 28)}));
    played.hold(&Hands::forward, 20);
    CHECK(leftOf(played, Supply::kDetonators) == 5 && leftOf(played, Supply::kMines) == 5);
    played.mission->wield(Weapon::kDetonator);
    played.run(60);
    played.hold(&Hands::fire, 30);
    played.run(300);
    CHECK(leftOf(played, Supply::kDetonators) == 4 && played.told.heard("ex-small.voc"));
    CHECK(countOf(played, "SCENERY") == 0);
    // Mines laid at one's own feet.
    played.mission->wield(Weapon::kMine);
    played.run(60);
    played.hold(&Hands::fire, 30);
    played.run(300);
    CHECK(leftOf(played, Supply::kMines) < 5 && played.told.heard("claymor1.voc"));
    CHECK(played.told.heard("ex-lrg1.voc") && played.mission->state().dead);
}

void testLandMine(const std::filesystem::path &tmp) {
    const auto minesOf = [](const Played &played) {
        return std::ranges::count_if(played.mission->scene().objects, [](const SceneObject &object) {
            return (object.type & SceneObject::kMine) == SceneObject::kMine && object.sector >= 0;
        });
    };
    // It beeps as the player comes near, and goes off, all of it gone.
    Played near(tmp, levelWith({objectOf("LAND_MINE", 8, 10)}));
    CHECK(minesOf(near) == 1);
    near.run(400);
    CHECK(near.told.heard("beep-10.voc") && near.told.heard("ex-lrg1.voc") && minesOf(near) == 0);
    // So it does when something else goes off by it, from farther than it would wait for the player.
    Played far(tmp, levelWith({objectOf("LAND_MINE", 8, 30), objectOf("BARREL", 8, 26)}));
    far.run(400);
    CHECK(!far.told.heard("beep-10.voc") && minesOf(far) == 1);
    far.hold(&Hands::fire, 60);
    far.run(400);
    CHECK(countOf(far, "BARREL") == 0 && minesOf(far) == 0);
}

void testFinds(const std::filesystem::path &tmp) {
    MadeUpLevel made =
        levelWith({objectOf("ITEM RIFLE", 8, 4), objectOf("ITEM MEDKIT", 8, 6), objectOf("ITEM INVINCIBLE", 8, 8),
                   objectOf("ITEM LIFE", 8, 10), objectOf("ITEM SUPERCHARGE", 8, 12), objectOf("ITEM GOGGLES", 8, 14)});
    made.farFlags = Level::kSectorSecret;
    Played played(tmp, made);
    const Mission &mission = *played.mission;
    CHECK(mission.state().secrets == 1 && mission.state().secretsPercent() == 0);
    played.hold(&Hands::forward, 60);
    const MissionState &state = mission.state();
    CHECK(state.secretsFound == 1 && state.secretsPercent() == 100);
    CHECK(state.carried.has(Thing::kRifle) && state.carried.has(Thing::kGoggles) && state.carried.lives == 4);
    CHECK(state.protection == MissionState::Protection::kItem && mission.weapon().isCharged());
    // Nobody hurt needs a medkit.
    CHECK(countOf(played, "ITEM MEDKIT") + int(std::ranges::count_if(mission.scene().objects,
                                                                     [](const auto &object) {
                                                                         return object.item == "MEDKIT" &&
                                                                                object.sector >= 0;
                                                                     })) ==
          1);
    played.run(60);
    CHECK(mission.weapon().kind() == Weapon::kRifle);
    // Neither lasts.
    played.run(3000);
    CHECK(state.protection == MissionState::Protection::kNone && !mission.weapon().isCharged());

    // Till it ends nothing harms who can't be harmed.
    Played safe(tmp, levelWith({objectOf("ITEM INVINCIBLE", 8, 4), objectOf("STORM1", 8, 14, 180)}));
    safe.hold(&Hands::forward, 6);
    safe.run(300);
    CHECK(safe.told.heard("rifle-1.voc") && safe.told.heard("boltref1.voc") && !safe.told.heard("shield1.voc"));
    CHECK(safe.mission->player().health() == 100);
}

void testGear(const std::filesystem::path &tmp) {
    Played played(tmp, levelWith({}));
    const MissionState &state = played.mission->state();
    played.mission->gear().switchGoggles(); // which they haven't
    CHECK(!state.worn.goggles);
    played.mission->gear().switchHeadlight();
    CHECK(state.worn.headlight);
    played.run(400);
    const int left = leftOf(played, Supply::kBattery);
    CHECK(left < Belongings::kFullBattery && left > 0);
    // It goes out with the battery.
    for (int i = 0; i < 100 && state.worn.headlight; ++i)
        played.run(400);
    CHECK(!state.worn.headlight && leftOf(played, Supply::kBattery) == 0);
}

void testObjectLists(const std::filesystem::path &tmp) {
    // A room's list keeps the places of those who leave for those who come:
    // who's first in it is who a shot hits.
    Scene scene;
    LevelScript script;
    CHECK(!loadOne(tmp, makeLevel(levelWith({objectOf("ANIM", 2, 2), objectOf("ANIM", 4, 2), objectOf("ANIM", 6, 2)})),
                   scene, script));
    const std::vector<int> &list = scene.sectors[0].objects;
    CHECK(list.size() == 4);
    if (list.size() != 4)
        return;
    const std::vector<int> before = list;
    scene.moveObject(before[1], 1);
    scene.moveObject(before[2], -1);
    CHECK(list == std::vector<int>({before[0], before[3]}));
    scene.moveObject(before[2], 0);
    scene.moveObject(before[1], 0);
    CHECK(list == std::vector<int>({before[0], before[2], before[1], before[3]}));
}

} // namespace

static const test::Suite kSuite("jedi.unit.fighting", {{"dice", testDice},
                                                       {"pistol", testPistol},
                                                       {"running out", testRunningOut},
                                                       {"weapons", testWeapons},
                                                       {"enemy", testEnemy},
                                                       {"enemies", testEnemies},
                                                       {"blasts", testBlasts},
                                                       {"land mine", testLandMine},
                                                       {"finds", testFinds},
                                                       {"gear", testGear},
                                                       {"object lists", testObjectLists}});

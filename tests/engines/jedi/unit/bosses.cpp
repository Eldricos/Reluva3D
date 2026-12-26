// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's enemies with tasks of their own: the bosses, the Dark
// Troopers, turrets, welding arms and mouse droids; what makes enemies; and
// what drifts.

#include "tests/engines/jedi/missions.h"

#include <cstdio>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

using Hands = PlayerControls;

std::string objectOf(const std::string &logic, int x, int y, int z, const std::string &more = {},
                     const char *kind = "FRAME") {
    return std::string("CLASS: ") + kind + " DATA: 0 X: " + std::to_string(x) + ".00 Y: " + std::to_string(y) +
           ".00 Z: " + std::to_string(z) + ".00 PCH: 0.00 YAW: 180.00 ROL: 0.00 DIFF: 1\nSEQ\nLOGIC: " + logic +
           "\nRADIUS: 2.0\nHEIGHT: 7.0\n" + more + "SEQEND\n";
}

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

const char *const kHunters[] = {"KELL", "BOBA_FETT", "D_TROOP1", "D_TROOP2", "D_TROOP3"};

void testHunters(const std::filesystem::path &tmp) {
    // Each comes for the player, whom no shield helps against them.
    for (const char *logic : kHunters) {
        Played played(tmp, levelWith({objectOf(logic, 8, 0, 26)}));
        const Mission &mission = *played.mission;
        for (int i = 0; i < 600 && mission.player().health() == 100; ++i)
            played.run(10);
        const bool hurts = mission.player().health() < 100 || mission.state().dead;
        if (!hurts)
            std::printf("%s: %d left\n", logic, mission.player().health());
        CHECK(hurts);
    }
}

/** Shoots what's ahead with the cannon, whatever comes of it. */
void shootDown(Played &played, const std::string &logic) {
    played.mission->cheat(Cheat::kNoHarm);
    played.mission->cheat(Cheat::kAll);
    played.mission->wield(Weapon::kCannon);
    played.run(80);
    for (int i = 0; i < 400 && countOf(played, logic) > 0; ++i) {
        // It's looked for: one that goes about isn't ahead for long.
        const auto &objects = played.mission->scene().objects;
        const auto it = std::ranges::find_if(
            objects, [&logic](const SceneObject &object) { return object.logic == logic && object.sector >= 0; });
        const SceneObject &body = played.body();
        played.mission->putPlayer(body.place, angleOf(it->place.x - body.place.x, it->place.z - body.place.z));
        played.hold(&Hands::fireSecond, 20);
        played.mission->cheat(Cheat::kSupplies);
    }
}

void testDeaths(const std::filesystem::path &tmp) {
    // With a boss' death the level's own machine moves.
    for (const char *logic : kHunters) {
        MadeUpLevel made = levelWith({objectOf(logic, 8, 0, 26, "BOSS: TRUE\n")});
        made.farName = std::string_view(logic) == "D_TROOP3" ? "mohc" : "boss";
        made.machines = std::string("ITEM: SECTOR NAME: ") + made.farName +
                        "\nSEQ\nCLASS: ELEVATOR MOVE_CEILING\nEVENT_MASK: 0\nSPEED: 0\nSTOP: 10 HOLD\nSTOP: 12 HOLD\n"
                        "SEQEND\n";
        Played played(tmp, made);
        shootDown(played, logic);
        played.run(400);
        const bool isRight = countOf(played, logic) == 0 && played.room(1).ceilingHeight == -12 * kOne;
        if (!isRight)
            std::printf("%s: %d there, the machine at %d\n", logic, countOf(played, logic),
                        played.room(1).ceilingHeight >> 16);
        CHECK(isRight);
    }
}

void testEmplacements(const std::filesystem::path &tmp) {
    for (const char *logic : {"TURRET", "WELDER"}) {
        const bool isGun = std::string_view(logic) == "TURRET";
        Played played(tmp, levelWith({objectOf(logic, 8, isGun ? -6 : 0, isGun ? 14 : 8, {}, "3D")}));
        const Mission &mission = *played.mission;
        const Vector3 place = mission.scene().objects.back().place;
        const auto left = [&] { return mission.player().health() + mission.player().shields(); };
        for (int i = 0; i < 300 && left() == 200; ++i)
            played.run(10);
        const bool hurts = left() < 200;
        CHECK(hurts && mission.scene().objects[1].place.x == place.x);
        shootDown(played, logic);
        if (!hurts || countOf(played, logic) != 0)
            std::printf("%s: %d left, %d there\n", logic, left(), countOf(played, logic));
        CHECK(countOf(played, logic) == 0);
    }
}

void testMousebot(const std::filesystem::path &tmp) {
    Played played(tmp, levelWith({objectOf("MOUSEBOT", 8, 0, 8)}));
    shootDown(played, "MOUSEBOT");
    played.run(200);
    CHECK(countOf(played, "MOUSEBOT") == 0 && itemsOf(played, Item::kBattery) == 1);
}

void testGenerator(const std::filesystem::path &tmp) {
    // It makes no more than it's to have at a time, nor any where the player could see it.
    const std::string more = "DELAY: 0\nINTERVAL: 1\nMAX_ALIVE: 2\nMIN_DIST: 1\nMAX_DIST: 200\nNUM_TERMINATE: 3\n";
    Played watched(tmp, levelWith({objectOf("GENERATOR STORM1", 8, 0, 26, more)}));
    watched.run(1000);
    CHECK(countOf(watched, "STORM1") == 0);
    MadeUpLevel made = levelWith({objectOf("GENERATOR STORM1", 8, -40, 26, more)});
    made.farFloor = -40;
    made.farCeiling = -60;
    Played played(tmp, made);
    played.run(2000);
    if (countOf(played, "STORM1") != 2)
        std::printf("%d made\n", countOf(played, "STORM1"));
    CHECK(countOf(played, "STORM1") == 2);
}

void testDrifters(const std::filesystem::path &tmp) {
    // It falls to the floor, which carries it off, and turns as it goes.
    MadeUpLevel made = levelWith({objectOf("UPDATE", 8, -6, 20, "FLAGS: 18\nD_YAW: 90\n")});
    made.machines = "ITEM: SECTOR NAME: far\nSEQ\nCLASS: ELEVATOR SCROLL_FLOOR\nANGLE: 0\nSPEED: 8\nSEQEND\n";
    Played played(tmp, made);
    const SceneObject before = played.mission->scene().objects.back();
    played.run(60);
    const SceneObject &after = played.mission->scene().objects.back();
    if (after.place.y != 0 || after.place.z == before.place.z || after.yaw == before.yaw)
        std::printf("at %d, %d turned from %d to %d\n", after.place.y, after.place.z, before.yaw, after.yaw);
    CHECK(after.place.y == 0 && after.place.z != before.place.z && after.yaw != before.yaw);

    // One that can be taken is, and drifts no more.
    Played taker(tmp, levelWith({objectOf("ITEM ENERGY", 8, 0, 8, "LOGIC: UPDATE\nFLAGS: 18\nD_YAW: 90\n")}));
    CHECK(taker.mission->scene().objects.back().sector == 0);
    taker.hold(&Hands::forward, 60);
    taker.run(20);
    CHECK(taker.told.heard("key.voc") || taker.told.heard("bonus.voc"));
}

void testCrushing(const std::filesystem::path &tmp) {
    // A ceiling that comes down takes what can be found, but what the mission is about stops it (0x5cf44).
    MadeUpLevel made = levelWith({objectOf("ITEM ENERGY", 2, 0, 30), objectOf("ITEM PLANS", 14, 0, 30)});
    made.machines = "ITEM: SECTOR NAME: far\nSEQ\nCLASS: ELEVATOR MOVE_CEILING\nEVENT_MASK: 4\nSPEED: 5\n"
                    "STOP: 10 HOLD\nSTOP: 0 HOLD\nSEQEND\n";
    Played played(tmp, made);
    const auto count = [&played](const char *item) {
        return std::ranges::count_if(played.mission->scene().objects, [item](const SceneObject &object) {
            return object.item == item && object.sector >= 0;
        });
    };
    CHECK(count("ENERGY") == 1 && count("PLANS") == 1);
    played.put(8, 14);
    played.hold(&Hands::forward, 12);
    CHECK(played.z() > 16);
    played.put(8, 4);
    played.run(200);
    CHECK(played.room(1).ceilingHeight == -10 * kOne && count("ENERGY") == 0 && count("PLANS") == 1);
}

} // namespace

static const test::Suite kSuite("jedi.unit.bosses", {{"hunters", testHunters},
                                                     {"deaths", testDeaths},
                                                     {"emplacements", testEmplacements},
                                                     {"mousebot", testMousebot},
                                                     {"generator", testGenerator},
                                                     {"drifters", testDrifters},
                                                     {"crushing", testCrushing}});

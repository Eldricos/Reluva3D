// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's machines (.inf): doors, lifts, walls, conveyors, lights,
// chutes, what sets them going, and what they tell one another.

#include "tests/engines/jedi/missions.h"
#include "tests/support/damage.h"

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

using Hands = PlayerControls;

/** A room's machine, by its settings. */
std::string machineOf(const std::string &room, const std::string &settings) {
    return "ITEM: SECTOR NAME: " + room + "\nSEQ\n" + settings + "SEQEND\n";
}
std::string triggerOf(const std::string &room, int wall, const std::string &settings) {
    return "ITEM: LINE NAME: " + room + " NUM: " + std::to_string(wall) + "\nSEQ\n" + settings + "SEQEND\n";
}

double floorOf(const Played &played, int room) {
    return double(played.room(room).floorHeight) / kOne;
}
double ceilingOf(const Played &played, int room) {
    return double(played.room(room).ceilingHeight) / kOne;
}

void testDoor(const std::filesystem::path &tmp) {
    // One that the level's flags alone make: shut at first.
    MadeUpLevel made;
    made.hasLamp = false;
    made.farFloor = 0;
    made.farFlags = Level::kSectorDoor;
    Played played(tmp, made);
    CHECK(ceilingOf(played, 1) == 0);
    played.hold(&Hands::forward, 200);
    CHECK(played.body().sector == 0 && played.told.sounds.empty());
    played.use();
    CHECK(played.told.heard("door.voc"));
    played.run(30);
    CHECK(ceilingOf(played, 1) == -8);
    // It waits, and shuts again.
    played.run(100);
    CHECK(ceilingOf(played, 1) == -8);
    played.run(100);
    CHECK(ceilingOf(played, 1) == 0);
    // But for who stands in it.
    played.use();
    played.run(20);
    played.hold(&Hands::forward, 200);
    CHECK(played.body().sector == 1);
    played.run(200);
    CHECK(ceilingOf(played, 1) < -5.8);
}

void testLockedDoor(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.hasLamp = false;
    made.farFloor = 0;
    made.farFlags = 0;
    made.machines = machineOf("far", "CLASS: ELEVATOR DOOR\nKEY: RED\n");
    made.objects = "CLASS: FRAME DATA: 0 X: 2.00 Y: 0.00 Z: 2.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\nSEQ\n"
                   "LOGIC: ITEM RED\nSEQEND\n";
    made.count = 1;
    Played played(tmp, made);
    played.put(8, 14);
    played.use();
    played.run(60);
    CHECK(ceilingOf(played, 1) == 0 && played.told.heard("locked-1.voc"));
    CHECK(played.told.messages == std::vector<int>({6}));
    played.put(3, 2);
    played.hold(&Hands::stepLeft, 10);
    CHECK(played.mission->state().carried.has(Thing::kRedKey));
    played.put(8, 14);
    played.use();
    played.run(60);
    CHECK(ceilingOf(played, 1) == -8);
}

void testLift(const std::filesystem::path &tmp) {
    // It goes when it's entered, carrying who's on it.
    MadeUpLevel made;
    made.farFlags = 0;
    made.farFloor = 0;
    made.farCeiling = -40;
    made.machines = machineOf("far", "CLASS: ELEVATOR MOVE_FLOOR\nEVENT_MASK: 4\nSPEED: 10\nSOUND: 1 up.voc\n"
                                     "SOUND: 2 going.voc\nSOUND: 3 there.voc\nSTOP: 0 HOLD\nSTOP: 20 2\n");
    Played played(tmp, made);
    played.run(100);
    CHECK(floorOf(played, 1) == 0);
    played.hold(&Hands::forward, 25);
    CHECK(played.body().sector == 1 && played.told.heard("up.voc") && played.told.heard("going.voc on and on"));
    played.run(30);
    CHECK(floorOf(played, 1) < -5 && floorOf(played, 1) > -15 && played.y() == floorOf(played, 1));
    played.run(60);
    CHECK(floorOf(played, 1) == -20 && played.y() == -20 && played.told.heard("there.voc"));
    CHECK(played.told.stopped.size() == 1);
    // Two seconds later it goes back, and holds.
    played.run(250);
    CHECK(floorOf(played, 1) == 0 && played.y() == 0);
    played.run(200);
    CHECK(floorOf(played, 1) == 0);
}

void testSwitch(const std::filesystem::path &tmp) {
    // A wall that's used sends the lift on, and its last stop ends the mission.
    MadeUpLevel made;
    made.machines =
        machineOf("far", "CLASS: ELEVATOR MOVE_CEILING\nSPEED: 0\nEVENT_MASK: 0\nSTOP: 8 HOLD\nSTOP: 9 HOLD\n"
                         "STOP: 10 COMPLETE\n") +
        triggerOf("near", 0,
                  "CLASS: TRIGGER STANDARD\nEVENT_MASK: 16\nMESSAGE: NEXT_STOP\nCLIENT: far\nTEXT: 77\n"
                  "SOUND: click.voc\n");
    Played played(tmp, made);
    played.put(2, 8, 3 * kQuarterTurn);
    played.use();
    played.run(2);
    CHECK(ceilingOf(played, 1) == -9 && played.told.heard("click.voc"));
    CHECK(played.told.messages == std::vector<int>({77}) && !played.mission->state().complete);
    played.use();
    played.run(2);
    CHECK(ceilingOf(played, 1) == -10 && played.mission->state().complete);
    CHECK(played.told.messages == std::vector<int>({77, 77, 461}));
    played.run(150);
    CHECK(played.told.messages == std::vector<int>({77, 77, 461, 462}));
    // The wall opposite does nothing.
    played.told = {};
    played.put(14, 8, kQuarterTurn);
    played.use();
    CHECK(played.told.sounds.empty());
}

void testSwitchPicture(const std::filesystem::path &tmp) {
    // Two switches on one wall both do what they're for, but its picture is the first's.
    MadeUpLevel made;
    made.hasSign = made.isSwitch = true;
    made.farFloor = made.farFlags = 0;
    made.farCeiling = -10; // so that the sign isn't up on a wall over the opening
    made.machines =
        machineOf("far", "CLASS: ELEVATOR MOVE_CEILING\nSPEED: 0\nEVENT_MASK: 0\nSTOP: 10 HOLD\nSTOP: 11 HOLD\n") +
        machineOf("near", "CLASS: ELEVATOR CHANGE_LIGHT\nSPEED: 0\nEVENT_MASK: 0\nSTOP: 31 HOLD\nSTOP: 10 HOLD\n") +
        triggerOf("near", 1,
                  "CLASS: TRIGGER SWITCH1\nMESSAGE: NEXT_STOP\nCLIENT: far\nCLASS: TRIGGER SWITCH1\n"
                  "MESSAGE: NEXT_STOP\nCLIENT: near\n");
    Played played(tmp, made);
    played.put(8, 14);
    CHECK(played.room(0).walls[1].signFrame == 0);
    played.use();
    played.run(2);
    CHECK(played.room(0).walls[1].signFrame == 1);
    CHECK(ceilingOf(played, 1) == -11 && played.room(0).light == 10 * kOne);
}

void testMessages(const std::filesystem::path &tmp) {
    // The far room's machine tells the near one's, which is off till then.
    MadeUpLevel made;
    made.machines =
        machineOf("near", "CLASS: ELEVATOR CHANGE_LIGHT\nMASTER: OFF\nSPEED: 0\nSTOP: 31 HOLD\nSTOP: 10 HOLD\n"
                          "STOP: 5 HOLD\n") +
        machineOf("far", "CLASS: ELEVATOR MOVE_CEILING\nEVENT_MASK: 4\nSPEED: 0\nSTOP: 8 0\nSTOP: 9 0\nSTOP: 10 0\n"
                         "STOP: 11 0\nSTOP: 12 TERMINATE\nMESSAGE: 1 near NEXT_STOP\nMESSAGE: 2 near MASTER_ON\n"
                         "MESSAGE: 3 near GOTO_STOP 2\nMESSAGE: 3 near(1) SET_BITS 1 2\nMESSAGE: 4 near MASTER_OFF\n");
    Played played(tmp, made);
    CHECK(played.room(0).light == 31 * kOne);
    played.hold(&Hands::forward, 25);
    played.run(20);
    CHECK(ceilingOf(played, 1) == -12 && played.room(0).light == 5 * kOne);
    CHECK((played.room(0).walls[1].flags[0] & 2) != 0);
    // What a stop that ends it would tell isn't told, and it's gone after it.
    played.put(8, 2);
    played.hold(&Hands::forward, 25);
    played.run(20);
    CHECK(ceilingOf(played, 1) == -12);
}

void testWalls(const std::filesystem::path &tmp) {
    constexpr int kMoves = 0x20;
    MadeUpLevel made;
    made.farWallFlags = kMoves;
    made.farFloor = 0;
    made.farFlags = 0;
    made.machines = machineOf("far", "CLASS: ELEVATOR MOVE_WALL\nEVENT_MASK: 4\nANGLE: 90\nSPEED: 4\nSTOP: 0 HOLD\n"
                                     "STOP: 2 TERMINATE\n");
    Played slid(tmp, made);
    const auto before = slid.room(1).vertices;
    slid.hold(&Hands::forward, 25);
    slid.run(300);
    for (size_t i = 0; i < before.size(); ++i)
        CHECK(std::abs(slid.room(1).vertices[i].x - before[i].x - 2 * kOne) < 0x100 &&
              std::abs(slid.room(1).vertices[i].z - before[i].z) < 0x100);

    made.machines = machineOf("far", "CLASS: ELEVATOR ROTATE_WALL\nEVENT_MASK: 4\nCENTER: 8 24\nSPEED: 90\n"
                                     "STOP: 0 HOLD\nSTOP: 90 TERMINATE\n");
    Played turned(tmp, made);
    turned.hold(&Hands::forward, 25);
    turned.run(300);
    const auto &after = turned.room(1).vertices;
    // Each corner is where the next one was.
    for (size_t i = 0; i < before.size(); ++i) {
        const auto isNear = [&](const Level::Vertex &v) {
            return std::abs(v.x - after[i].x) < 0x100 && std::abs(v.z - after[i].z) < 0x100;
        };
        CHECK(isNear(before[(i + 1) % 4]) || isNear(before[(i + 3) % 4]));
    }
}

void testConveyor(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.machines = machineOf("near", "CLASS: ELEVATOR SCROLL_FLOOR\nANGLE: 90\nSPEED: 4\n");
    Played played(tmp, made);
    played.run(40);
    CHECK(played.x() > 9 && std::abs(played.z() - 2) < 0.1);
}

void testChute(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.farFloor = 20;
    made.machines = machineOf("far", "CLASS: TELEPORTER CHUTE\nTARGET: near\n");
    Played played(tmp, made);
    played.hold(&Hands::forward, 25);
    CHECK(played.body().sector == 1);
    // Down there, it comes out in the other room, wherever that puts it.
    played.run(100);
    CHECK(played.body().sector == 0);
}

void testDamagedFiles(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    made.farWallFlags = 0x20;
    made.machines =
        machineOf("far", "CLASS: ELEVATOR MOVE_FLOOR\nEVENT_MASK: 52\nENTITY_MASK: *\nSPEED: 10\nKEY: RED\nSTART: 1\n"
                         "STOP: 0 HOLD\nSTOP: @2 1\nSTOP: near 0.5\nMESSAGE: 1 near(1) DONE\nMESSAGE: 0 near LIGHTS\n"
                         "PAGE: 1 a.voc\nTEXTURE: 1 C near\nADJOIN: 0 near 1 far 3\nSLAVE: near\nADDON: 0\n"
                         "CLASS: ELEVATOR ROTATE_WALL\nCENTER: 8 24\nSTOP: 0 1\nSTOP: 200 1\n") +
        machineOf("near", "CLASS: ELEVATOR SCROLL_FLOOR\nSTOP: 0 0\nSTOP: 1 0\nCLASS: TRIGGER\nCLIENT: far\n") +
        triggerOf("near", 1, "CLASS: TRIGGER SWITCH1\nCLIENT: far\nEVENT_MASK: *\nMESSAGE: GOTO_STOP 1\n") +
        "ITEM: LEVEL\nSEQ\nAMB_SOUND: wind.voc 2 100\nSEQEND\n";
    std::vector<Packed> level = makeLevel(made);
    const auto script = std::ranges::find(level, "ONE.INF", &Packed::name);
    const Bytes whole = script->data;
    int played = 0;
    eachDamaged(whole, 150, [&](const Bytes &data) {
        script->data = data;
        Scene scene;
        LevelScript machines;
        if (loadOne(tmp, level, scene, machines))
            return;
        Told told;
        Mission mission(std::move(scene), machines, told);
        Hands hands;
        hands.forward = true;
        for (int frame = 0; frame < 120; ++frame) {
            hands.use = frame % 20 == 0;
            mission.run(hands, 6);
        }
        ++played;
    });
    CHECK(played > 50);
}

void testFlight(const std::filesystem::path &tmp) {
    // It waits in the farther room, which the nearer one's machine wakes once it's used.
    MadeUpLevel made;
    made.hasLamp = false;
    made.farFloor = 0;
    made.farFlags = 0;
    made.objects = "CLASS: 3D DATA: 0 X: 8.00 Y: 0.00 Z: 24.00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\nSEQ\n"
                   "LOGIC: KEY\nVUE: FLY.VUE \"ship\"\nFRAME_RATE: 14\nPAUSE: TRUE\nSEQEND\n";
    made.count = 1;
    made.machines =
        machineOf("near", "CLASS: ELEVATOR CHANGE_LIGHT\nSPEED: 0\nEVENT_MASK: 0\nSTOP: 31 HOLD\nSTOP: 30 HOLD\n"
                          "MESSAGE: 1 far WAKEUP\n") +
        triggerOf("near", 0, "CLASS: TRIGGER STANDARD\nEVENT_MASK: 16\nMESSAGE: NEXT_STOP\nCLIENT: near\n");
    const std::string turned = " 0 -1 0 1 0 0 0 0 1 ";
    const std::string path = "VERSION 1\nframe 0\ntransform \"other\" 1 0 0 0 1 0 0 0 1 1 1 1\n"
                             "transform \"ship\" 1 0 0 0 1 0 0 0 1 8 20 2\nframe 1\ntransform \"ship\"" +
                             turned + "8 14 3\nframe 2\ntransform \"ship\"" + turned + "8 40 4\n";
    Played played(tmp, made, {{"FLY.VUE", Bytes(path.begin(), path.end())}});
    CHECK(played.mission->scene().paths.size() == 1);
    if (played.mission->scene().paths.empty())
        return;
    const SceneObject &ship = played.mission->scene().objects[size_t(played.mission->scene().paths[0].object)];
    const auto isAt = [&ship](int z, int y, int sector) {
        return ship.place.x == 8 * kOne && ship.place.z == z * kOne && ship.place.y == -y * kOne &&
               ship.sector == sector;
    };
    played.run(40);
    CHECK(isAt(24, 0, 1));
    played.put(2, 8, 3 * kQuarterTurn);
    played.use();
    played.run(1);
    // The file's heights are the other way up. Ten ticks go to a step.
    CHECK(isAt(20, 2, 1));
    CHECK(std::abs(ship.turn.x.x - kOne) <= 4 && std::abs(ship.turn.y.y - kOne) <= 4);
    played.run(2);
    CHECK(isAt(14, 3, 0));
    CHECK(std::abs(ship.turn.x.x) <= 4 && std::abs(ship.turn.x.z) >= kOne - 4);
    // Past the last wall it's nowhere; and it waits at the start again.
    played.run(2);
    CHECK(isAt(40, 4, -1));
    played.run(40);
    CHECK(isAt(40, 4, -1));
}

} // namespace

static const test::Suite kSuite("jedi.unit.machinery", {{"door", testDoor},
                                                        {"locked door", testLockedDoor},
                                                        {"lift", testLift},
                                                        {"switch", testSwitch},
                                                        {"switch picture", testSwitchPicture},
                                                        {"messages", testMessages},
                                                        {"walls", testWalls},
                                                        {"conveyor", testConveyor},
                                                        {"chute", testChute},
                                                        {"flight", testFlight},
                                                        {"damaged files", testDamagedFiles}});

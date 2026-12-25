// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's player in a level: walking, steps, crouching, jumping,
// falling, floors that slip, slow and hurt, and what they pick up.

#include "tests/engines/jedi/missions.h"

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

using Hands = PlayerControls;

void testWalking(const std::filesystem::path &tmp) {
    Played walker(tmp, {});
    CHECK(walker.body().sector == 0 && walker.x() == 8 && walker.z() == 2);
    walker.hold(&Hands::forward, 10);
    const double walked = walker.z() - 2;
    walker.run(100);
    const double stopped = walker.z();
    walker.run(10);
    CHECK(walked > 2 && stopped > 2 + walked && walker.z() == stopped && walker.x() == 8);
    Played runner(tmp, {});
    runner.hands.run = true;
    runner.hold(&Hands::forward, 10);
    Played sneaker(tmp, {});
    sneaker.hands.slow = true;
    sneaker.hold(&Hands::forward, 10);
    CHECK(runner.z() - 2 > 1.5 * walked && sneaker.z() - 2 < walked / 1.5);

    // Over a step into the other room, up to its lamp, and beside that to its far wall.
    runner.hold(&Hands::forward, 200);
    CHECK(runner.body().sector == 1 && runner.y() == -2 && runner.z() > 21 && runner.z() < 22);
    runner.put(4, 20);
    runner.hold(&Hands::forward, 200);
    CHECK(runner.z() > 30 && runner.z() < 30.5);

    // Along a wall that's in the way.
    runner.put(2, 4, kQuarterTurn / 4);
    runner.hands.run = false;
    runner.hold(&Hands::stepLeft, 200);
    CHECK(runner.x() > 1.7 && runner.x() < 2 && runner.z() > 10);

    // Each tick turns by the same, however long the frames are.
    runner.put(8, 2);
    runner.hold(&Hands::turnRight, 10);
    CHECK(runner.body().yaw == 40 * 0x22);
    runner.hold(&Hands::turnLeft, 20);
    CHECK((runner.body().yaw & (kFullTurn - 1)) == kFullTurn - 40 * 0x22);

    // The mouse's part: a turn is as it is, and a push is on top of the keys'.
    Played mouse(tmp, {});
    mouse.hands.mouseTurn = 100;
    mouse.run(3);
    CHECK(mouse.body().yaw == 300);
    mouse.put(8, 2);
    mouse.hands = {};
    mouse.hands.mouseForward = kOne / 32;
    mouse.run(10);
    CHECK(std::abs(mouse.z() - 2 - walked) < 0.01);
    mouse.put(8, 8);
    mouse.hands = {};
    mouse.hands.mouseStep = -kOne;
    mouse.run(10);
    CHECK(mouse.x() < 6 && mouse.z() >= 8);
}

void testLooking(const std::filesystem::path &tmp) {
    Played played(tmp, {});
    CHECK(played.mission->player().camera().pitch == 0);
    played.hold(&Hands::lookUp, 200);
    CHECK(played.mission->player().camera().pitch == 0x7ff);
    played.hold(&Hands::lookDown, 400);
    CHECK(played.mission->player().camera().pitch == -0x7ff);
    played.hold(&Hands::lookAhead, 1);
    CHECK(played.mission->player().camera().pitch == 0);
}

void testHeights(const std::filesystem::path &tmp) {
    // A step of 3.5 can be taken, and one of 4 only by jumping.
    MadeUpLevel made;
    made.farFloor = -3;
    made.farCeiling = -20;
    Played step(tmp, made);
    step.hold(&Hands::forward, 100);
    CHECK(step.y() == -3 && step.body().sector == 1);
    made.farFloor = 4;
    Played wall(tmp, made);
    wall.put(4, 24, kFullTurn / 2);
    wall.hold(&Hands::forward, 200);
    CHECK(wall.y() == 4 && wall.z() > 17.5 && wall.z() < 18 && wall.told.sounds.empty());
    wall.hands.forward = true;
    wall.hold(&Hands::jump, 100);
    CHECK(wall.y() == 0 && wall.body().sector == 0 && wall.told.heard("jump-1.voc"));

    // Under a ceiling that's too low one can only creep, and doesn't get up there.
    made = {};
    made.farFloor = 0;
    made.farCeiling = -4;
    made.farFlags = 0;
    Played low(tmp, made);
    low.hold(&Hands::forward, 200);
    CHECK(low.body().sector == 0);
    low.hands.forward = true;
    low.hold(&Hands::crouch, 200);
    CHECK(low.body().sector == 1 && low.body().height == 2 * kOne);
    low.hands = {};
    low.run(100);
    CHECK(low.body().height > 2 * kOne && low.body().height < 4 * kOne);
    low.put(8, 8);
    low.run(100);
    CHECK(low.body().height > 5 * kOne);
}

void testFalling(const std::filesystem::path &tmp) {
    struct Fall {
        int depth;
        int health;
        bool screams;
    };
    for (const Fall &fall : {Fall{10, 100, false}, {40, 91, false}, {70, 17, true}, {90, 0, true}}) {
        MadeUpLevel made;
        made.farFloor = fall.depth;
        Played played(tmp, made);
        played.hold(&Hands::forward, 60);
        played.run(500);
        const Player &player = played.mission->player();
        CHECK(played.y() == fall.depth && player.health() == fall.health && player.shields() == 100);
        // The cry ends on the ground.
        CHECK(played.told.heard("fall.voc") == fall.screams && played.told.stopped.empty() != fall.screams);
        CHECK(played.told.heard("land-1.voc") && played.mission->state().dead == (fall.health == 0));
        if (fall.health != 0)
            continue;
        // The dead look up and can do nothing, till they start again.
        CHECK(player.camera().pitch > 0);
        const double z = played.z();
        played.hold(&Hands::forward, 20);
        CHECK(played.z() == z && played.mission->player().startAgain());
        played.run(1);
        CHECK(!played.mission->state().dead && played.z() == 2 && played.y() == 0 && player.health() == 100);
    }
}

void testFloors(const std::filesystem::path &tmp) {
    constexpr int kIce = 0x10;
    constexpr int kSnow = 0x20;
    constexpr int kAcid = 0x800;
    constexpr int kStrongAcid = 0x1000;
    struct Walked {
        double held = 0;
        double after = 0;
        int health = 0;
        Told told;
    };
    const auto walkOn = [&tmp](int flags) {
        MadeUpLevel made;
        made.nearFlags = flags;
        Played played(tmp, made);
        played.run(145); // four seconds
        Walked walked;
        walked.health = played.mission->player().health();
        played.hold(&Hands::forward, 10);
        walked.held = played.z() - 2;
        played.run(20);
        walked.after = played.z() - 2 - walked.held;
        walked.told = played.told;
        return walked;
    };
    const Walked floor = walkOn(0);
    const Walked ice = walkOn(kIce);
    const Walked snow = walkOn(kSnow);
    CHECK(floor.health == 100 && floor.told.sounds.empty());
    CHECK(ice.held < floor.held / 4 && snow.held < floor.held && snow.after < floor.after);
    const Walked acid = walkOn(kAcid);
    const Walked strong = walkOn(kStrongAcid);
    const Walked gas = walkOn(kAcid | kStrongAcid);
    CHECK(acid.health == 79 && strong.health == 59 && acid.told.heard("health1.voc"));
    CHECK(gas.health == 79 && gas.told.heard("choke.voc") && !gas.told.heard("health1.voc"));

    MadeUpLevel made;
    made.farFloor = 0;
    made.farSecond = 3;
    Played water(tmp, made);
    water.hold(&Hands::forward, 60);
    CHECK(water.y() == 3 && water.told.heard("swim-in.voc"));
    made.farFloor = 3;
    made.farSecond = -3;
    Played walkway(tmp, made);
    walkway.hold(&Hands::forward, 60);
    CHECK(walkway.y() == 0 && walkway.body().sector == 1);

    made = {};
    made.farWallFlags = 0x2000;
    Played fence(tmp, made);
    fence.put(4, 20);
    fence.hold(&Hands::forward, 100);
    CHECK(fence.mission->player().health() < 90 && fence.told.heard("health1.voc"));
}

void testShields(const std::filesystem::path &tmp) {
    Played played(tmp, {});
    Player &player = played.mission->player();
    // Till they're below 50 the shields take all of it.
    player.hit(20 * kOne, true);
    CHECK(player.shields() == 80 && player.health() == 100 && played.told.sounds.empty());
    const int before = player.shields();
    player.hurt(10 * kOne, false);
    CHECK(player.shields() == before && player.health() == 90);
    player.hit(80 * kOne, true);
    CHECK(player.shields() == 0 && player.health() == 73 && played.told.heard("health1.voc"));
    for (int i = 0; i < 20; ++i)
        player.hit(20 * kOne, true);
    CHECK(player.shields() == 0 && player.health() <= 0 && played.mission->state().dead);
    CHECK(played.told.heard("kyledie1.voc"));
}

void testItems(const std::filesystem::path &tmp) {
    MadeUpLevel made;
    for (const std::string item : {"RED", "PLANS", "CLEATS", "SHIELD"}) {
        made.objects += "CLASS: FRAME DATA: 0 X: 8.00 Y: 0.00 Z: " + std::to_string(4 + 2 * made.count) +
                        ".00 PCH: 0.00 YAW: 0.00 ROL: 0.00 DIFF: 1\nSEQ\nLOGIC: ITEM " + item + "\nSEQEND\n";
        ++made.count;
    }
    Played played(tmp, made);
    played.hold(&Hands::forward, 60);
    using List = std::vector<std::string>;
    CHECK(played.told.sounds == List({"bonus.voc", "complete.voc", "bonus.voc"}));
    CHECK(played.told.messages == std::vector<int>({300, 400, 304}));
    const MissionState &state = played.mission->state();
    CHECK(state.keys.red && !state.keys.blue && !state.keys.yellow && state.itemGoals[0] && !state.itemGoals[1]);
    // What Reluva has no use for yet stays.
    int left = 0;
    for (const SceneObject &object : played.mission->scene().objects)
        left += object.item == "SHIELD" && object.sector == 0;
    CHECK(left == 1);
}

} // namespace

static const test::Suite kSuite("jedi.unit.moving", {{"walking", testWalking},
                                                     {"looking", testLooking},
                                                     {"heights", testHeights},
                                                     {"falling", testFalling},
                                                     {"floors", testFloors},
                                                     {"shields", testShields},
                                                     {"items", testItems}});

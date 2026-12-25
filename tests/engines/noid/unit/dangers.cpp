// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's dangers, on made-up data: Noids, rockets, trap doors,
// doors and keys, phones, the clock and the pizzas.

#include "common/random.h"
#include "engines/noid/game/game.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::noid;

namespace {

using Play = test::NoidPlay;

int noidsHere(const Game &game) {
    return int(std::ranges::count_if(game.noids(), [](const Noid &n) { return n.here; }));
}

void testComingIn(const std::filesystem::path &) {
    Play play;
    Floor &floor = play.data.tables.floors[1];
    floor.waves = {{2, true, NoidKind::kWalking, 1, 8}, {3, false, NoidKind::kLauncher, 1, 4}};
    floor.mostNoids = 3;
    play.start(1);
    // One comes in a frame, though both kinds draw a number for it.
    uint32_t random = play.game.random();
    play.step();
    random::borlandRand(random);
    random::borlandRand(random);
    CHECK(play.game.random() == random);
    const Noid &first = play.game.noids()[0];
    CHECK(noidsHere(play.game) == 1 && first.storey == 2 && first.x == -42 && first.is(kWalking) && first.facing == 1);
    play.step();
    play.step();
    play.step();
    CHECK(noidsHere(play.game) == 3 && first.x == -18);

    // From the left they don't come onto the player's storey while they're
    // near it; the next kind has to wait for another frame too.
    floor.waves = {{1, true, NoidKind::kWalking, 1, 8}, {1, false, NoidKind::kRocket, 1, 12}};
    play.start(1);
    play.p.x = 126;
    play.step();
    CHECK(noidsHere(play.game) == 0);
    play.p.x = 127;
    play.step();
    CHECK(noidsHere(play.game) == 1);
    std::swap(floor.waves[0], floor.waves[1]);
    play.start(1);
    play.p.x = 168;
    play.step();
    CHECK(noidsHere(play.game) == 0);
    play.p.x = 167;
    play.step();
    CHECK(noidsHere(play.game) == 1 && first.kind == NoidKind::kRocket && first.vx == -12 && first.y == 145 + 8);
    // Leaving the floor leaves them behind.
    play.p.x = -46;
    play.p.vx = -8;
    CHECK(play.step() && noidsHere(play.game) == 0);
}

void testWalkingAbout(const std::filesystem::path &) {
    Play play(1);
    // By the stairs, from storey to storey, and off at the top.
    Noid &n = play.put(NoidKind::kWalking, 2, -40, -8);
    play.p.x = 280;
    play.step();
    play.step();
    CHECK(n.storey == 3 && n.x == -20 && n.vx == 8 && n.facing == 1);
    CHECK(play.until([&] { return !n.here; }) == 46);

    // Within 55 pixels of the player one leaps, and turns round if it goes
    // past; but not on the first two floors.
    for (const int turns : {3, 0}) {
        play.start(1);
        play.put(NoidKind::kWalking, 1, 90, 8).turns = turns;
        play.step();
        CHECK(n.is(kWalking) && n.x == 98);
        play.step();
        CHECK(n.is(kJumping));
        // In a leap the player is safe.
        play.step({Command::kJump});
        play.p.x = 120;
        CHECK(play.until([&] { return !n.is(kJumping); }) == 12);
        CHECK(n.facing == (turns ? -1 : 1) && n.vx == n.facing * 8 && n.turns == std::max(turns - 1, 0));
    }

    // A rocket flies out where it came to.
    play.start(1);
    play.put(NoidKind::kRocket, 3, 330, 12);
    play.step();
    CHECK(!n.here);
}

void testPouncing(const std::filesystem::path &) {
    Play play(1);
    Noid &n = play.put(NoidKind::kWalking, 1, 142, 8);
    play.step();
    CHECK(n.is(kWalking) || n.is(kJumping));
    play.step();
    // It throws the player over its shoulder, and slides the other way.
    CHECK(n.is(kPouncing) && n.vx == -4 && play.p.is(kKnockedDown) && play.p.vx == 4 && play.p.facing == 1);
    play.step({Command::kLeft, Command::kJump});
    CHECK(play.p.is(kKnockedDown) && play.host.count("effect 0") == 1);
    CHECK(play.until([&] { return play.host.count("lost") == 1; }) > 10);
    // The same floor again, by the door, without the Noid.
    CHECK(play.game.floor() == 1 && play.game.status().lives == 4 && play.p.x == 30 && play.p.is(kStanding));
    CHECK(noidsHere(play.game) == 0 && play.host.count("arrive") == 2 && !play.over);

    // They're safe at the doors.
    play.put(NoidKind::kWalking, 1, 298, 8);
    play.p.x = 306;
    play.step();
    play.step();
    CHECK(!play.p.is(kKnockedDown));
}

void testRockets(const std::filesystem::path &) {
    Play play(1);
    const Noid &n = play.game.noids()[0];
    const Noid &rocket = play.game.noids()[1];
    // One frame in 18, by chance.
    for (int i = 0; i < 200 && !rocket.here; ++i) {
        play.put(NoidKind::kLauncher, 1, 20, 4);
        play.step();
    }
    CHECK(n.is(kFiring) && n.vx == 0 && rocket.kind == NoidKind::kRocket && rocket.vx == 12 && rocket.is(kFlying));
    CHECK(play.until([&] { return play.p.is(kBlownUp); }) > 5);
    CHECK(!rocket.here && play.p.vx == 0 && play.p.y == 145);
    CHECK(n.is(kArmedWalking) || n.is(kFiring));
    CHECK(play.until([&] { return play.host.count("lost") == 1; }) > 0);
    CHECK(play.host.count("effect 1") == 1 && play.host.count("effect 2") == 1 && play.game.status().lives == 4);

    // It fires at nobody within 90 pixels, or on another storey.
    play.start(1);
    for (int i = 0; i < 200; ++i) {
        play.put(NoidKind::kLauncher, 1, 60, 4);
        play.step();
        play.put(NoidKind::kLauncher, 2, 20, 4);
        play.step();
    }
    CHECK(noidsHere(play.game) == 1);
}

void testNearMisses(const std::filesystem::path &) {
    // A rocket has to meet the player in four places at least, each a row
    // high and four pixels wide.
    for (const auto &[rows, card] : {std::pair(3, Card::kEga), {4, Card::kEga}, {3, Card::kCga}, {4, Card::kCga}}) {
        Play play(kStreet, card);
        for (const int row : {int(kFlying), kFlying + 1})
            for (const int sprite : play.data.tables.noids[size_t(row)]) {
                std::vector<uint8_t> &clear = play.data.noids[size_t(sprite)].clear;
                std::ranges::fill(clear, uint8_t(1));
                for (int y = 0; y < rows; ++y)
                    std::fill_n(clear.begin() + y * test::kNoidRocketW + 8, 4, uint8_t(0));
            }
        play.start(1);
        play.put(NoidKind::kRocket, 1, 100, 12).y += 15;
        const bool hit = play.until([&] { return play.p.is(kBlownUp); }) > 0;
        CHECK(hit == (rows == 4));
        CHECK(noidsHere(play.game) == 0);
    }
    // One goes over a player who rolls.
    Play play(1);
    play.put(NoidKind::kRocket, 1, 220, -12).y += 2;
    play.step({Command::kRoll});
    CHECK(play.until([&] { return play.p.is(kBlownUp) || noidsHere(play.game) == 0; }) > 0 && !play.p.is(kBlownUp));
}

void testTrapDoors(const std::filesystem::path &) {
    Play play;
    play.data.tables.floors[1].trapDoors = {{2, 100}};
    play.start(1);
    // Not the one overhead, and not in a jump.
    play.p.x = 110;
    play.step();
    CHECK(play.p.is(kStanding));
    play.p.storey = 2;
    play.p.y = 86;
    play.step({Command::kJump});
    play.p.x = 110;
    play.step();
    CHECK(play.p.is(kJumping) && play.p.storey == 2);

    play.start(1);
    play.p.storey = 2;
    play.p.y = 86;
    play.p.x = 110;
    play.step();
    CHECK(play.p.is(kFalling) && play.p.storey == 1 && play.p.y == 86 && play.p.vx == 0);
    CHECK(play.game.screen().at(104, 86 + kHoleY) == test::kNoidHole);
    play.step({Command::kLeft});
    CHECK(play.p.is(kFalling) && play.p.vx == 0);
    CHECK(play.until([&] { return !play.p.is(kFalling); }) > 6);
    CHECK(play.p.y == 145 && play.p.is(kStanding) && play.host.count("effect 4") == 1);
    CHECK(play.game.screen().at(104, 86 + kHoleY) == 2 && play.game.status().lives == 5);
}

void testKeysAndDoors(const std::filesystem::path &) {
    Play play;
    Floor &floor = play.data.tables.floors[1];
    floor.keys = {{160, 150}, {240, 150}};
    floor.doors.shutRight[0] = true;
    play.start(1);
    CHECK(play.game.screen().at(162, 152) == test::kNoidKey);
    CHECK(play.game.screen().at(kDoorRightX, 130) == test::kNoidShutDoor);
    play.step();
    CHECK(play.game.status().keys == 1 && play.game.here().keys.size() == 1);

    // The door opens once it's unlocked, and stays so, as the key stays taken.
    play.p.x = kDoorRightX - 25;
    play.step({Command::kUse});
    CHECK(play.p.is(kUnlocking) && play.game.status().keys == 1);
    CHECK(play.until([&] { return play.game.status().keys == 0; }) == 17);
    CHECK(!play.game.here().doors.shutRight[0]);
    CHECK(play.game.screen().at(kDoorRightX, 130) == test::kNoidOpenDoor);
    play.p.storey = -5;
    play.step();
    CHECK(!play.game.here().doors.shutRight[0] && play.game.here().keys.size() == 1);
    CHECK(play.game.screen().at(162, 152) == 2 && play.game.screen().at(242, 152) == test::kNoidKey);
    // Another game starts with all of it as it was.
    play.start(1);
    CHECK(play.game.here().doors.shutRight[0] && play.game.here().keys.size() == 2);
    // Without a key, there's nothing to do there.
    play.p.x = 280;
    play.step({Command::kUse});
    CHECK(play.p.is(kTurningAway));

    // No key fits the one with a lock of its own.
    play.data.tables.floors[size_t(kLockedDoorFloor)].doors.shutLeft[size_t(kLockedDoorStorey - 1)] = true;
    play.start(kLockedDoorFloor);
    play.game.status().keys = 1;
    play.p.storey = kLockedDoorStorey;
    play.p.x = 12;
    play.step({Command::kLeft, Command::kRight, Command::kLeft});
    play.step({Command::kUse});
    CHECK(play.p.is(kStanding) && play.game.status().keys == 1);
}

void testDoorsForNoids(const std::filesystem::path &) {
    Play play;
    play.data.tables.floors[1].doors.shutLeft[2] = true;
    play.start(1);
    const auto color = [&] { return play.game.screen().at(kDoorLeftX, 10); };
    CHECK(color() == test::kNoidShutDoor);
    // It opens as one goes through, and shuts after it.
    play.put(NoidKind::kWalking, 3, -24, 8);
    play.step();
    CHECK(color() == test::kNoidOpenDoor && play.game.here().doors.shutLeft[2]);
    CHECK(play.until([&] { return color() == test::kNoidShutDoor; }) == 4);
}

void testPhones(const std::filesystem::path &) {
    Play play;
    play.data.tables.floors[1].phones = {{1, 150, PhoneKind::kKey}, {1, 250, PhoneKind::kBonus}};
    play.data.tables.floors[6].phones = {{1, 150, PhoneKind::kClue}};
    play.data.tables.floors[2].phones = {{1, 150, PhoneKind::kBombThrice}, {2, 250, PhoneKind::kBomb}};
    play.start(1);
    // Out of reach, there's only the wall.
    play.p.x = 160;
    play.step({Command::kUse});
    CHECK(play.p.is(kTurningAway) && play.host.count("box") == 0);
    play.start(1);
    play.p.x = 159;
    play.step({Command::kUse});
    CHECK(play.host.count("box") == 1 && play.game.status().keys == 1 && play.p.is(kStanding));
    play.p.x = 250;
    play.step({Command::kUse});
    CHECK(play.host.count("box") == 2 && play.game.status().lives == 7 && play.game.status().avoiders == 7);
    CHECK(play.until([&] { return play.game.status().score == 1100; }) > 0);
    // Who has given something is the Noid's next time.
    play.step({Command::kUse});
    CHECK(play.host.count("box") == 2 && play.host.count("bomb 1") == 1 && play.host.count("lost") == 1);
    CHECK(play.game.status().lives == 6);

    play.start(2);
    play.step({Command::kUse});
    CHECK(play.host.count("bomb 3") == 1 && play.game.status().lives == 4);

    // A clue is one figure of the code the game drew as it started, and can
    // be had again.
    uint32_t random = play.game.random();
    const int code = random::borlandRand(random) % 1000;
    play.start(6);
    for (int i = 0; i < 2; ++i) {
        play.host.lastBox = {};
        play.step({Command::kUse});
        CHECK(play.host.lastBox.at(66, 60) == code / 100 + 1 && play.host.lastBox.at(26, 60) == 1 + 1);
    }
}

void testRinging(const std::filesystem::path &) {
    Play play;
    play.data.tables.floors[1].phones = {{2, 200, PhoneKind::kKey}};
    play.start(1);
    const auto color = [&] {
        play.step();
        return play.game.screen().at(202, 86);
    };
    // Only for a player on its storey. Then it shakes for two frames, and is
    // still for five.
    for (int i = 0; i < 20; ++i)
        CHECK(color() == 2);
    play.p.storey = 2;
    play.p.y = 86;
    int shaking = 0;
    for (int i = 0; i < 80; ++i)
        shaking += color() == test::kNoidRinging ? 1 : 0;
    CHECK(shaking > 10 && shaking < 60);
}

void testAvoiders(const std::filesystem::path &) {
    Play play(1);
    play.put(NoidKind::kWalking, 1, 20, 8);
    play.step({Command::kAvoider, Command::kJump});
    CHECK(noidsHere(play.game) == 0 && play.game.status().avoiders == 4 && play.host.count("avoider") == 1);
    // Keys pressed meanwhile are lost.
    CHECK(play.p.is(kStanding));
    play.game.status().avoiders = 0;
    play.put(NoidKind::kWalking, 1, 20, 8);
    play.step({Command::kAvoider});
    CHECK(noidsHere(play.game) == 1 && play.game.status().avoiders == 0 && play.host.count("avoider") == 1);
}

void testClock(const std::filesystem::path &) {
    Play play(1);
    const Status &status = play.game.status();
    // Four frames are a second.
    for (int i = 0; i < 3; ++i)
        play.step();
    CHECK(status.minutes == 30 && status.seconds == 0);
    play.step();
    CHECK(status.minutes == 29 && status.seconds == 59);
    for (int i = 0; i < 4 * 59; ++i)
        play.step();
    CHECK(status.minutes == 29 && status.seconds == 0);
    // However many pizzas are left when it runs out, that's all.
    play.game.status().minutes = 0;
    play.game.status().seconds = 1;
    CHECK(play.until([&] { return play.over; }) == 8);
    CHECK(play.host.count("lost") == 1 && play.host.count("game over") == 1);
}

void testGameOver(const std::filesystem::path &) {
    Play play(3);
    for (int left = 4; left > 0; --left) {
        play.p.storey = -5;
        CHECK(play.step() && !play.over && play.game.status().lives == left);
    }
    CHECK(play.host.count("game over") == 0);
    play.p.storey = -5;
    CHECK(!play.step() && play.over && play.host.count("game over") == 1);
    play.start(kStreet);
    CHECK(play.game.status().lives == 5 && !play.step() && !play.over);
}

} // namespace

static const test::Suite kSuite("noid.unit.dangers", {{"coming in", testComingIn},
                                                      {"walking about", testWalkingAbout},
                                                      {"pouncing", testPouncing},
                                                      {"rockets", testRockets},
                                                      {"near misses", testNearMisses},
                                                      {"trap doors", testTrapDoors},
                                                      {"keys and doors", testKeysAndDoors},
                                                      {"doors for Noids", testDoorsForNoids},
                                                      {"phones", testPhones},
                                                      {"ringing", testRinging},
                                                      {"Avoiders", testAvoiders},
                                                      {"clock", testClock},
                                                      {"Game Over", testGameOver}});

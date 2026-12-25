// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The last three floors of Avoid the Noid and its roof, on made-up data: the
// computer, the last door, the roof's keys, the plane and its water balloons.

#include "engines/noid/game/game.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::noid;

namespace {

using Play = test::NoidPlay;

// Beside the computer, whose lock is on the door to the left.
struct AtComputer : Play {
    AtComputer() {
        Floor &floor = data.tables.floors[size_t(kLockedDoorFloor)];
        floor.phones = {{kLockedDoorStorey, 150, PhoneKind::kComputer}, {kLockedDoorStorey, 252, PhoneKind::kBomb}};
        floor.doors.shutLeft[size_t(kLockedDoorStorey - 1)] = true;
        start(kLockedDoorFloor);
        p.storey = kLockedDoorStorey;
        p.y = data.tables.storeyY[size_t(kLockedDoorStorey - 1)];
    }
    // Past the eight pixels that the game keeps as they are on the clean screen.
    uint8_t door() const { return game.screen().at(8, data.tables.doorY[size_t(kLockedDoorStorey - 1)]); }
    const Phone &phone() const { return game.here().phones[1]; }
};

void testRightCode(const std::filesystem::path &) {
    AtComputer play;
    // Its light flashes.
    play.step();
    const uint8_t light = play.door();
    play.step();
    CHECK(light >= test::kNoidLock && play.door() == (light ^ 1));
    // Given up, it's as it was.
    play.step({Command::kUse});
    CHECK(play.host.count("computer") == 1 && play.p.is(kStanding) && play.phone().kind == PhoneKind::kBomb);

    play.host.typed = play.game.code();
    play.step({Command::kUse});
    CHECK(play.p.is(kStanding) && play.phone().kind == PhoneKind::kKey);
    CHECK(play.until([&] { return play.door() == test::kNoidShutDoor; }) == 28);
    CHECK(play.until([&] { return play.game.status().score == 150 + 2500; }) > 0);
    // There's nothing left to type; the door wants a key.
    play.step({Command::kUse});
    CHECK(play.host.count("computer") == 2 && play.p.is(kTurningAway));
    CHECK(play.until([&] { return play.p.is(kStanding); }) > 0);
    play.p.x = 252;
    play.step({Command::kUse});
    CHECK(play.game.status().keys == 1 && play.phone().kind == PhoneKind::kBomb);
    play.p.x = 12;
    play.step({Command::kLeft, Command::kRight, Command::kLeft});
    play.step({Command::kUse});
    CHECK(play.p.is(kUnlocking));
    CHECK(play.until([&] { return play.door() == test::kNoidOpenDoor; }) > 0);

    // The next game has another code, and the lock is back.
    const int code = play.game.code();
    play.start(kLockedDoorFloor);
    play.step();
    CHECK(play.door() >= test::kNoidLock && play.game.code() != code);
}

void testWrongCode(const std::filesystem::path &) {
    AtComputer play;
    play.host.typed = (play.game.code() + 1) % 1000;
    play.step({Command::kUse});
    CHECK(play.p.is(kBlownUp) && play.phone().kind == PhoneKind::kBomb);
    CHECK(play.until([&] { return play.host.count("lost") == 1; }) > 0);
    CHECK(play.game.status().lives == 4 && play.door() >= test::kNoidLock);
}

void testLastDoor(const std::filesystem::path &) {
    Play play;
    play.data.tables.floors[1].phones = {{1, 150, PhoneKind::kLastDoor}};
    play.start(1);
    play.step({Command::kUse});
    CHECK(play.p.is(kTurningAway) && play.host.count("box") == 0);
    // Each key opens a lock, wherever it's from. Only the first says how many are left.
    play.start(1);
    play.game.status().keys = 1;
    play.step({Command::kUse});
    CHECK(play.game.status().keys == 0 && play.host.count("box") == 1);
    play.step({Command::kUse});
    CHECK(play.p.is(kTurningAway) && play.host.count("box") == 1);
    CHECK(play.until([&] { return play.p.is(kStanding); }) > 0);
    play.game.status().keys = 2;
    play.step({Command::kUse});
    CHECK(play.game.status().keys == 1 && play.host.count("box") == 1 && play.host.count("deliver") == 0);

    // That's the game. Each second left is counted, and worth 10 points.
    play.put(NoidKind::kWalking, 1, 20, 8);
    play.step({Command::kUse});
    CHECK(play.over && play.game.won() && play.host.count("deliver") == 1 && play.host.count("won") == 1);
    CHECK(play.host.count("lost") == 0 && play.host.count("game over") == 0 && !play.game.noids()[0].here);
    const Status &status = play.game.status();
    CHECK(status.minutes == 0 && status.seconds == 0 && play.host.seconds > 1700 && play.host.seconds < 1800);
    // What's shown doesn't catch up.
    CHECK(status.score <= play.host.seconds * 10 && status.score > play.host.seconds * 10 - 100);
    // Another game has all of its locks.
    play.start(1);
    play.game.status().keys = 2;
    play.step({Command::kUse});
    play.step({Command::kUse});
    CHECK(!play.over && !play.game.won() && play.host.count("deliver") == 1);
}

void testRoofKeys(const std::filesystem::path &) {
    Play play;
    play.data.tables.floors[size_t(kRoof)].keys = {{24, 110}};
    play.start(kRoof);
    const auto key = [&] { return std::pair(play.game.keys()[0].x, play.game.keys()[0].y); };
    const auto drawn = [&] { return play.game.screen().at(key().first / 4 * 4, key().second) == test::kNoidKey; };
    CHECK(key() == std::pair(24, 110) && drawn());
    // It moves about, but not to where the player is.
    for (int i = 0; i < 30; ++i) {
        const auto before = key();
        CHECK(play.until([&] { return key() != before; }) == 10);
        const auto [x, y] = key();
        CHECK(drawn() && x % 8 == 0 && x <= 240 && (x < play.p.x - 50 || x > play.p.x + 72) && y >= 120 && y < 170);
    }
    for (int taken = 1; taken <= 3; ++taken) {
        play.p.x = key().first - 4;
        play.p.y = key().second - 5;
        play.step();
        CHECK(play.game.status().keys == taken);
        if (taken == 3)
            break;
        // The next isn't to be seen for a while.
        CHECK(key() == std::pair(25, 110) && !drawn());
        CHECK(play.until([&] { return key().first != 25; }) == 51 && drawn());
    }
    CHECK(play.game.keys().empty() && play.game.here().keys.empty());
}

void testPlane(const std::filesystem::path &) {
    Play play;
    Floor &roof = play.data.tables.floors[size_t(kRoof)];
    roof.waves = {{3, true, NoidKind::kPlane, 1, 8}};
    roof.mostNoids = 1;
    play.start(kRoof);
    play.p.x = 272;
    const Noid &plane = play.game.noids()[0];
    // From the right and the left by turns, higher than the others stand.
    play.step();
    CHECK(plane.here && plane.is(kSwooping) && plane.facing == -1 && plane.x == 332 && plane.y == 27 - 24);
    int balloons = 0;
    const auto crossed = [&] {
        const int facing = plane.facing;
        return play.until([&] {
            for (const Noid &n : play.game.noids())
                balloons += n.here && n.kind == NoidKind::kBalloon && n.y == plane.y + 7 + 5 ? 1 : 0;
            return plane.facing != facing;
        });
    };
    CHECK(crossed() == 55 && plane.facing == 1 && plane.x == -92);
    CHECK(crossed() == 56 && plane.facing == -1 && plane.x == 332);
    CHECK(balloons > 0 && balloons < 20 && play.game.status().lives == 5);
}

void testBalloons(const std::filesystem::path &) {
    Play play(kRoof);
    play.p.x = 250;
    const auto drop = [&](int x) -> Noid & {
        Noid &n = play.put(NoidKind::kBalloon, 3, x, 0);
        n.vy = 5;
        return n;
    };
    // Past the player it bursts on the roof.
    Noid &n = drop(100);
    CHECK(play.until([&] { return n.animation == kSplash; }) == 28 && n.y == 142 && n.x == 88);
    CHECK(play.until([&] { return !n.here; }) == 3 && play.host.count("effect 5") == 1);
    CHECK(play.p.is(kStanding));

    // On the player it does so at once, and that costs a pizza.
    drop(256);
    CHECK(play.until([&] { return play.p.is(kSoaked); }) > 15 && n.animation == kSplash);
    CHECK(play.until([&] { return play.host.count("lost") == 1; }) > 15);
    CHECK(play.game.status().lives == 4);

    // One that has burst has to be nearer than that.
    for (const auto &[x, soaked] : {std::pair(166, false), {168, true}}) {
        play.start(kRoof);
        play.p.x = 200;
        Noid &splash = drop(x);
        splash.animation = kSplash;
        splash.y = 142;
        splash.vy = 0;
        CHECK(play.until([&] { return !splash.here; }) > 0 && play.p.is(kSoaked) == soaked);
    }
}

// What flies past the left edge on storey 2 stops the player there as a shut
// door would, while it's in the way.
void testRoofEdge(const std::filesystem::path &) {
    const auto walk = [](Command way, int from, int storey, int x) {
        Play play(kRoof);
        play.p.x = from;
        play.put(NoidKind::kBalloon, storey, x, 0);
        play.step({way});
        return std::pair(play.p.x, play.p.vx);
    };
    CHECK(walk(Command::kLeft, 16, 2, -12) == std::pair(12, 0));
    CHECK(walk(Command::kLeft, 8, 2, 11) == std::pair(12, 0));
    CHECK(walk(Command::kLeft, 8, 2, -17) == std::pair(12, 0));
    // Not there yet, nothing in the way, the wrong storey, and the other way.
    CHECK(walk(Command::kLeft, 20, 2, -12) == std::pair(16, -4));
    CHECK(walk(Command::kLeft, 16, 2, -18) == std::pair(12, -4) &&
          walk(Command::kLeft, 16, 2, 12) == std::pair(12, -4));
    CHECK(walk(Command::kLeft, 16, 3, -12) == std::pair(12, -4));
    CHECK(walk(Command::kRight, 4, 2, -12) == std::pair(8, 4));
    CHECK(walk(Command::kRight, 278, 2, 290) == std::pair(282, 4));
}

} // namespace

static const test::Suite kSuite("noid.unit.ending", {{"right code", testRightCode},
                                                     {"wrong code", testWrongCode},
                                                     {"last door", testLastDoor},
                                                     {"roof keys", testRoofKeys},
                                                     {"plane", testPlane},
                                                     {"balloons", testBalloons},
                                                     {"roof edge", testRoofEdge}});

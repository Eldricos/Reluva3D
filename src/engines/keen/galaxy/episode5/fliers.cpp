// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 5's machines that only fly to and fro.

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/creatures.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/things.h"

#include <algorithm>
#include <array>

namespace reluva::keen::galaxy::episode5 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kShot;

// Slicestars. Object::own[3] has how many shots one still takes.

constexpr uint16_t kStarGoes = 0x23bc;
constexpr uint16_t kStarBounces = 0x23da;
constexpr uint16_t kStarBursts = 0x23f8;

void starTouch(World &world, Object &star, Object &other) {
    if (other.kind == kKeen) {
        kill(world);
    } else if (other.kind == kShot) {
        burst(world, other);
        if (--star.own[3] == 0)
            world.changeState(star, kStarBursts);
    }
}

void drawBouncingStar(World &world, Object &star) {
    const auto turn = [&](int16_t &facing, int16_t to) {
        facing = to;
        world.sound(sound::kSlicestarTurns);
    };
    if (star.ground)
        turn(star.facingY, -1);
    else if (star.ceiling)
        turn(star.facingY, 1);
    if (star.wallRight)
        turn(star.facingX, -1);
    else if (star.wallLeft)
        turn(star.facingX, 1);
    world.draw(star);
}

// Spindreds bounce between the floor and the ceiling, and at every third time fall the other way.

constexpr uint16_t kSpindredSpins = 0x2a7c;

void spindredSpin(World &world, Object &spindred) {
    constexpr int kFaster = 3;
    constexpr int kMost = 0x46;
    const int way = spindred.facingY == 1 ? 1 : -1;
    for (uint32_t tick = world.clock - uint32_t(world.ticks); tick != world.clock; ++tick) {
        if (tick & 1) {
            const int speed = spindred.speedY * way;
            // It stops for the rest of the step as it turns.
            if (speed < 0 && speed >= -kFaster) {
                world.goY += spindred.speedY;
                spindred.speedY = 0;
                return;
            }
            spindred.speedY = int16_t(std::min(speed + kFaster, kMost) * way);
        }
        world.goY += spindred.speedY;
    }
}

void drawSpindred(World &world, Object &spindred) {
    constexpr int kTimes = 3;
    constexpr int16_t kSpeed = 0x28;
    constexpr int16_t kTurnSpeed = 0x44;
    int16_t &bounces = spindred.own[0];
    // `way` is the one it has been falling.
    const auto bounce = [&](int way, int turnSound) {
        spindred.speedY = 0;
        if (spindred.facingY != way)
            return;
        if (++bounces == kTimes) {
            bounces = 0;
            spindred.speedY = int16_t(-way * kTurnSpeed);
            spindred.facingY = int16_t(-spindred.facingY);
            world.sound(turnSound);
        } else {
            world.sound(sound::kSpindredBounces);
            spindred.speedY = int16_t(-way * kSpeed);
        }
    };
    if (spindred.ceiling)
        bounce(-1, sound::kBounceDown);
    if (spindred.ground)
        bounce(1, sound::kBounceUp);
    world.draw(spindred);
}

// Spherefuls drift towards Keen, with four sparks round them.

constexpr uint16_t kSphereFloats = 0x303a;

void sphereFloat(World &world, Object &sphere) {
    constexpr int kMost = 8;
    sphere.changed = true;
    if (world.goX != 0 || world.goY != 0)
        return;
    for (uint32_t tick = world.clock - uint32_t(world.ticks); tick != world.clock; ++tick) {
        if ((tick & 15) == 0) {
            if (sphere.speedY < kMost)
                ++sphere.speedY;
            if (sphere.x < world.keen.x && sphere.speedX < kMost)
                ++sphere.speedX;
            if (sphere.x > world.keen.x && sphere.speedX > -kMost)
                --sphere.speedX;
        }
        world.goY += sphere.speedY;
        world.goX += sphere.speedX;
    }
}

void drawSphere(World &world, Object &sphere) {
    if (sphere.wallRight || sphere.wallLeft) {
        sphere.speedX = int16_t(-sphere.speedX);
        world.sound(sound::kSpherefulBounces);
    }
    if (sphere.ceiling) {
        sphere.speedY = int16_t(-sphere.speedY);
        world.sound(sound::kSpherefulBounces);
    }
    if (sphere.ground) {
        // Off the ground it goes higher while Keen is above it.
        constexpr int kLow = -4;
        constexpr int kHigh = -12;
        const int speed = -sphere.speedY + (world.keen.y < sphere.y ? -1 : 1);
        sphere.speedY = int16_t(std::clamp(speed, kHigh, kLow));
        world.sound(sound::kBounceUp);
    }
    world.draw(sphere);

    // How far across and down each spark is; half the way round it's behind the sphere.
    constexpr int kPlaces = 16;
    constexpr std::array<int, kPlaces> kOrbit = {384, 369, 328, 265, 192, 119, 58,  15,
                                                 0,   15,  58,  119, 192, 265, 328, 369};
    constexpr int kFirstPicture = 0x16a;
    constexpr int kWidth = 0x180;
    const int place = int(world.clock >> 3) % kPlaces;
    const int picture = kFirstPicture + place / 4;
    const auto put = [&](SpriteHandle &spark, int at, bool mirrored) {
        const int along = kOrbit[size_t(at)];
        world.draw(spark, sphere.x + (mirrored ? kWidth - along : along), sphere.y + along, picture,
                   at < kPlaces / 2 ? Layer::kBack : Layer::kFront);
    };
    const int opposite = (place + kPlaces / 2) % kPlaces;
    put(sphere.extras[0], place, false);
    put(sphere.extras[1], place, true);
    put(sphere.extras[2], opposite, false);
    put(sphere.extras[3], opposite, true);
}

} // namespace

void addSlicestar(World &world, int x, int y, int way) {
    Object &star = addAt(world, kind::kSlicestar, Layer::kFront, x * kTile, y * kTile);
    star.own[3] = 20;
    setWay(star, way);
    world.setState(star, kStarGoes);
}

void addBouncingSlicestar(World &world, int x, int y) {
    constexpr std::array<std::array<int16_t, 2>, 4> kWays = {{{-1, -1}, {1, 1}, {-1, 1}, {1, -1}}};
    Object &star = addAt(world, kind::kSlicestar, Layer::kFront, x * kTile, y * kTile);
    star.clipping = Clipping::kWhole;
    star.own[3] = 50;
    const auto [facingX, facingY] = kWays[size_t(world.random() / 0x40)];
    star.facingX = facingX;
    star.facingY = facingY;
    world.setState(star, kStarBounces);
}

void addSpindred(World &world, int x, int y) {
    Object &spindred = addAt(world, kind::kSpindred, Layer::kBack, x * kTile, y * kTile - 0x80);
    spindred.facingY = 1;
    world.setState(spindred, kSpindredSpins);
}

void addSphereful(World &world, int x, int y) {
    Object &sphere = addAt(world, kind::kSphereful, Layer::kMiddle, x * kTile, y * kTile - 0x100);
    sphere.clipping = Clipping::kWhole;
    world.setState(sphere, kSphereFloats);
}

std::span<const Function<Action>> flierActions() {
    static constexpr std::array<Function<Action>, 5> kActions = {{{0x118b7, drawBouncingStar},
                                                                  {0x128e6, spindredSpin},
                                                                  {0x129c6, drawSpindred},
                                                                  {0x13661, sphereFloat},
                                                                  {0x13704, drawSphere}}};
    return kActions;
}

std::span<const Function<Contact>> flierContacts() {
    static constexpr std::array<Function<Contact>, 1> kContacts = {{{0x1187a, starTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode5

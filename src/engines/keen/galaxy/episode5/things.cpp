// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode5/things.h"

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode5/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/sound_numbers.h"
#include "engines/keen/galaxy/things.h"

#include <array>

namespace reluva::keen::galaxy::episode5 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kScenery;

// Platforms.

constexpr uint16_t kPlatformGoes = 0x1b5e;
constexpr uint16_t kSmallPlatformGoes = 0x1b7c;
constexpr uint16_t kPlatformStays = 0x1c12;
constexpr uint16_t kOnTrack = 0x1c30;
constexpr uint16_t kSmallOnTrack = 0x1c4e;
constexpr uint16_t kFleeingWaits = 0x1da4;
constexpr uint16_t kFleeingGoes = 0x1dc2;

// The first of a track's ways in the info layer: up, right, down and left, then aslant.
constexpr int kFirstWay = 0x5b;
constexpr int kTrackSpeed = 0xc;
// How far a small platform is from its tile's corner.
constexpr int kInset = 0x40;

// Its function may be called more than once in a step, but it goes only once.
template<int Column>
void platformGo(World &world, Object &platform) {
    if (world.goX == 0 && world.goY == 0)
        movePlatform(world, platform, Column);
}

template<int Inset>
void trackPlatformGo(World &world, Object &platform) {
    followTrack(world, platform, kTrackSpeed, Inset);
}

void fleeingWait(World &world, Object &platform) {
    constexpr int kReach = 0x400;
    constexpr int kHigh = 0x600;
    const Object &keen = world.keen;
    if (keen.state != world.game.episode.keen.jump)
        return;
    const int ahead =
        int16_t(keen.facingX == 1 ? platform.box.left - keen.box.right : keen.box.left - platform.box.right);
    const int above = int16_t(keen.y - platform.y);
    if (ahead < 0 || ahead > kReach || above < -kHigh || above > kHigh)
        return;
    platform.facingX = keen.facingX;
    platform.state = kFleeingGoes;
}

void addPlatformIn(World &world, int x, int y, uint16_t state, int way) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x, y);
    platform.activity = Activity::kAlways;
    setWay(platform, way);
    world.setState(platform, state);
}

void addOnTrack(World &world, int x, int y, int way, int inset, uint16_t state) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x * kTile + inset, y * kTile + inset);
    platform.activity = Activity::kAlways;
    platform.facingY = 1;
    platform.clipping = Clipping::kNone;
    world.setState(platform, state);
    world.level.set(Plane::kInfo, x, y, kFirstWay + way);
    platform.own[0] = int16_t(way);
    platform.own[1] = kTile;
}

// Guns.

constexpr uint16_t kGunWaits = 0x1dfe;
constexpr uint16_t kGunShot = 0x1e3a;
constexpr uint16_t kGunShotHits = 0x1eb2;

void gunShoot(World &world, Object &gun) {
    constexpr int kSpeed = 0x40;
    Object &shot = addPassing(world, kind::kEnemyShot, Layer::kBack, gun.x, gun.y);
    // It faces neither way.
    Object way;
    setWay(way, gun.own[0]);
    shot.speedX = int16_t(way.facingX * kSpeed);
    shot.speedY = int16_t(way.facingY * kSpeed);
    world.setState(shot, kGunShot);
    world.sound(sound::kEnemyShoots);
}

void gunShotTouch(World &world, Object &shot, Object &other) {
    if (other.kind != kKeen)
        return;
    kill(world);
    world.changeState(shot, kGunShotHits);
}

void drawGunShot(World &world, Object &shot) {
    if (shot.ground || shot.wallLeft || shot.ceiling || shot.wallRight) {
        world.sound(sound::kEnemyShotHits);
        world.changeState(shot, kGunShotHits);
    }
    world.draw(shot);
}

// Fuses and doors.

constexpr uint16_t kFlashAbove = 0x1a6e;
constexpr uint16_t kFlashOverKeen = 0x1aaa;
constexpr uint16_t kFuseFlash = 0x1ae6;
constexpr uint16_t kAllBroken = 0x1b40;
constexpr uint16_t kMachineStands = 0x3186;
constexpr uint16_t kCardDoorOpens = 0x1610;
constexpr uint16_t kEntersWithCard = 0xcde;

void addEffect(World &world, int x, int y, uint16_t state) {
    Object &effect = addAt(world, kind::kEffect, Layer::kTop, x, y);
    effect.clipping = Clipping::kNone;
    world.setState(effect, state);
}

void flashFuse(World &world, int x, int y) {
    addEffect(world, (x - 1) * kTile, y * kTile, kFuseFlash);
    world.sound(sound::kFuseBreaks);
}

// Has the level end a moment later.
void endSoon(World &world) {
    Object &end = world.add();
    end.activity = Activity::kAlways;
    end.clipping = Clipping::kNone;
    world.setState(end, kAllBroken);
}

void endFused(World &world, Object & /*object*/) {
    world.leaving = world.level.number() == kLastLevel ? Leaving::kWon : Leaving::kFused;
}

// The door is behind what's painted here, and has three more pictures before it.
void openCardDoor(World &world, Object &door) {
    constexpr int kSize = 4;
    constexpr int kPictures = 3;
    std::array<uint16_t, size_t(kSize) * kSize> tiles;
    for (int i = 0; i < kSize * kSize; ++i)
        tiles[size_t(i)] = uint16_t(world.level.front(door.x + i % kSize, door.y + i / kSize) - kSize);
    world.level.change(Plane::kFront, {door.x, door.y, kSize, kSize}, tiles);
    if (++door.own[0] == kPictures)
        door.state = 0;
}

} // namespace

void followTrack(World &world, Object &object, int speed, int inset) {
    if (world.goX != 0 || world.goY != 0)
        return;
    constexpr std::array<std::array<int, 2>, 8> kWays = {
        {{0, -1}, {1, 0}, {0, 1}, {-1, 0}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}}};
    int16_t &way = object.own[0];
    int16_t &left = object.own[1]; // to the next tile
    const auto go = [&](int by) {
        world.goX += kWays[size_t(way)][0] * by;
        world.goY += kWays[size_t(way)][1] * by;
    };
    int by = world.ticks * speed;
    if (left <= by) {
        go(left);
        by -= left;
        left = kTile;
        const int next =
            world.level.info(uint16_t(object.x + world.goX + inset) >> 8, uint16_t(object.y + world.goY + inset) >> 8) -
            kFirstWay;
        // The original gives up where a track ends.
        if (next < 0 || size_t(next) >= kWays.size())
            return;
        way = int16_t(next);
    }
    left = int16_t(left - by);
    go(by);
}

void addPlatform(World &world, int x, int y, int way) {
    addPlatformIn(world, x * kTile, y * kTile, kPlatformGoes, way);
}

void addSmallPlatform(World &world, int x, int y, int way) {
    addPlatformIn(world, x * kTile + kInset, y * kTile + kInset, kSmallPlatformGoes, way);
}

void addTrackPlatform(World &world, int x, int y, int way) {
    addOnTrack(world, x, y, way, 0, kOnTrack);
}

void addSmallTrackPlatform(World &world, int x, int y, int way) {
    addOnTrack(world, x, y, way, kInset, kSmallOnTrack);
}

void addStillPlatform(World &world, int x, int y) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x * kTile, y * kTile);
    platform.own[0] = int16_t(platform.y);
    platform.facingY = 1;
    platform.clipping = Clipping::kNone;
    world.setState(platform, kPlatformStays);
}

void addFleeingPlatform(World &world, int x, int y) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x * kTile, y * kTile);
    platform.activity = Activity::kAlways;
    platform.own[0] = int16_t(platform.x);
    platform.facingY = 1;
    platform.clipping = Clipping::kNone;
    world.setState(platform, kFleeingWaits);
}

void addGun(World &world, int x, int y, int way) {
    Object &gun = addAt(world, kind::kGun, Layer::kBack, x * kTile, y * kTile);
    gun.box = {gun.x, gun.y, gun.x, gun.y, 0};
    gun.tiles = {uint16_t(x), uint16_t(y), uint16_t(x), uint16_t(y), 0};
    gun.own[0] = int16_t(way);
    world.setState(gun, kGunWaits);
}

void addFuse(World &world, int x, int y) {
    int &fuses = world.game.progress.fuses;
    if (world.level.number() != kLastLevel) {
        ++fuses;
        return;
    }
    fuses = 4;
    constexpr int kRound = 0x10; // it's as much bigger than its two tiles
    constexpr int kSize = 2 * kTile + 2 * kRound;
    Object &machine = addAt(world, kind::kMachine, Layer::kBack, x * kTile - kRound, y * kTile - kRound);
    machine.tiles = {uint16_t(x), uint16_t(y), uint16_t(x + 1), uint16_t(y + 1), 0};
    machine.box = {machine.x, machine.y, uint16_t(machine.x + kSize), uint16_t(machine.y + kSize), 0};
    world.setState(machine, kMachineStands);
}

void breakFuse(World &world, const Object &keen) {
    constexpr std::array<uint16_t, 2> kBroken = {1932, 1950};
    const int x = keen.tiles.middle;
    const int y = keen.tiles.bottom;
    flashFuse(world, x, y);
    if (--world.game.progress.fuses == 0)
        endSoon(world);
    world.level.change(Plane::kFront, {x, y, 1, 2}, kBroken);
}

void breakMachine(World &world, Object &machine) {
    const Box &tiles = machine.tiles;
    for (const int y : {tiles.top, tiles.bottom})
        for (const int x : {tiles.left, tiles.right})
            flashFuse(world, x, y);
    // What's left of it, from a corner of the map.
    world.level.copy(0, 0, {16, 11, 4, 2});
    world.level.copy(4, 0, {16, 13, 4, 2});
    endSoon(world);
    world.remove(machine);
}

bool openDoor(World &world, Object &keen, bool wide) {
    const int x = keen.tiles.middle;
    if (!wide) {
        goThroughDoor(world, keen);
        if (world.level.info(x, keen.tiles.top) == 0) {
            // A teleporter.
            addEffect(world, keen.tiles.left * kTile - 0x80, keen.tiles.bottom * kTile - 0x500, kFlashAbove);
            addEffect(world, keen.tiles.left * kTile, keen.tiles.top * kTile - 0x80, kFlashOverKeen);
            world.sound(sound::kTeleport);
        }
        return true;
    }
    const KeenStates &states = world.game.episode.keen;
    if (!world.game.progress.gear) {
        world.sound(galaxy::sound::kNoWay);
        keen.state = states.stand;
        return false;
    }
    world.game.progress.gear = false;
    world.sound(galaxy::sound::kOpenDoor);
    // Its place is in tiles.
    Object &door = addAt(world, kScenery, Layer::kBack, x - 2, keen.tiles.bottom - 4);
    door.activity = Activity::kAlways;
    door.clipping = Clipping::kNone;
    world.setState(door, kCardDoorOpens);
    keen.state = kEntersWithCard;
    keen.layer = Layer::kBack;
    return true;
}

std::span<const Function<Action>> thingActions() {
    static constexpr std::array<Function<Action>, 13> kActions = {{{0xfe4a, thing_actions::itemShow},
                                                                   {0x10096, platformGo<0>},
                                                                   {0x102bc, platformGo<1>},
                                                                   {0x1053b, thing_actions::sinkerWait},
                                                                   {0x1056e, thing_actions::sinkerSink},
                                                                   {0x105d9, thing_actions::sinkerRise},
                                                                   {0x10705, trackPlatformGo<0>},
                                                                   {0x10925, trackPlatformGo<kInset>},
                                                                   {0x10e44, fleeingWait},
                                                                   {0x10f1d, gunShoot},
                                                                   {0x10fcc, drawGunShot},
                                                                   {0xffc2, endFused},
                                                                   {0xe023, openCardDoor}}};
    return kActions;
}

std::span<const Function<Contact>> thingContacts() {
    static constexpr std::array<Function<Contact>, 1> kContacts = {{{0x10fa9, gunShotTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode5

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode4/things.h"

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/messages.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/things.h"

#include <algorithm>
#include <array>

namespace reluva::keen::galaxy::episode4 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kScenery;

constexpr uint16_t kPlatformGoes = 0x316a;
void drawPlatform(World &world, Object &platform) {
    constexpr int kSideFlame = 0x1e5;
    constexpr int kRightFlame = 0x1e7;
    constexpr int kLeftFlame = 0x1e9;
    world.draw(platform);
    const int other = int(world.clock >> 2) & 1;
    SpriteHandle &left = platform.extras[0];
    SpriteHandle &right = platform.extras[1];
    const auto put = [&](SpriteHandle &handle, int x, int y, int picture, Layer layer) {
        world.draw(handle, platform.x + x, platform.y + y, picture + other, layer);
    };
    if (platform.facingX == 1) {
        put(left, -0x10, 0x30, kSideFlame, Layer::kBack);
        world.sprites.erase(right);
    } else if (platform.facingX == -1) {
        world.sprites.erase(left);
        put(right, 0x300, 0x50, kSideFlame, Layer::kMiddle);
    } else if (platform.facingY == -1 || (platform.facingY == 1 && other)) {
        put(left, 0x20, 0x90, kLeftFlame, Layer::kBack);
        put(right, 0x2e0, 0x80, kRightFlame, Layer::kBack);
    } else if (platform.facingY == 1) {
        world.sprites.erase(left);
        world.sprites.erase(right);
    }
}

// Mines and darts.

constexpr uint16_t kMineGoes = 0x3890;
constexpr uint16_t kMineBursts = 0x38ae;
constexpr uint16_t kGunWaits = 0x3962;

void mineTouch(World &world, Object &mine, Object &other) {
    if (other.kind != kKeen)
        return;
    world.changeState(mine, kMineBursts);
    world.sound(sound::kMine);
    kill(world);
}

void gunShoot(World &world, Object &gun) {
    constexpr std::array<uint16_t, 4> kDarts = {0x39bc, 0x3980, 0x39f8, 0x3980};
    Object &dart = addPassing(world, kind::kMissile, Layer::kMiddle, gun.x, gun.y);
    const int way = gun.own[0];
    if (way >= 0 && size_t(way) < kDarts.size()) {
        setWay(dart, way);
        world.setState(dart, kDarts[size_t(way)]);
    }
    world.sound(sound::kDart);
}

// The mirage: four pictures of it are kept in a corner of the map.

constexpr uint16_t kMirageGone = 0x1dfc;
constexpr uint16_t kMirageFades = 0x1ece;
constexpr int kMirageWidth = 6;
constexpr int kMirageHeight = 4;

template<int From>
void mirageShow(World &world, Object &mirage) {
    constexpr int kRow = 60;
    world.level.copy(From, kRow, {mirage.x, mirage.y, kMirageWidth, kMirageHeight});
}

void mirageCome(World &world, Object &mirage) {
    // Not while Keen's inside: it starts over.
    const Box &keen = world.keen.tiles;
    if (keen.right >= mirage.x && keen.left <= mirage.x + kMirageWidth - 1 && keen.top >= mirage.y &&
        keen.bottom <= mirage.y + kMirageHeight) {
        mirage.state = kMirageFades;
        return;
    }
    mirageShow<8>(world, mirage);
}

// The wetsuit.

constexpr uint16_t kWetsuitLies = 0x3a34;

void wetsuitTouch(World &world, Object & /*wetsuit*/, Object &other) {
    if (other.kind != kKeen || other.ground == 0)
        return;
    world.game.progress.gear = true;
    world.sound(sound::kFound);
    findWetsuit(world.game);
    world.leaving = Leaving::kDone;
}

} // namespace

void addPlatform(World &world, int x, int y, int way) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x * kTile, y * kTile);
    platform.activity = Activity::kAlways;
    setWay(platform, way);
    world.setState(platform, kPlatformGoes);
}

void addMine(World &world, int x, int y, int way) {
    Object &mine = addAt(world, kind::kMine, Layer::kBack, x * kTile, y * kTile);
    mine.activity = Activity::kAlways;
    setWay(mine, way);
    world.setState(mine, kMineGoes);
}

void addDartGun(World &world, int x, int y, int way) {
    // Where the dart comes out of the wall, and what it looks like then.
    struct Muzzle {
        int x;
        int y;
        int16_t picture;
    };
    constexpr std::array<Muzzle, 4> kMuzzles = {
        {{0x90, -0x30, 0x17c}, {0x80, 0x50, 0x180}, {0x90, 0, 0x17e}, {-0x30, 0x70, 0x182}}};
    const Muzzle &muzzle = kMuzzles[size_t(way)];
    Object &gun = addAt(world, kScenery, Layer::kMiddle, x * kTile + muzzle.x, y * kTile + muzzle.y);
    gun.clipping = Clipping::kNone;
    gun.own[0] = int16_t(way);
    gun.picture = muzzle.picture;
    world.setState(gun, kGunWaits);
}

void addMirage(World &world, int x, int y) {
    Object &mirage = addAt(world, kScenery, Layer::kMiddle, x, y);
    mirage.activity = Activity::kAlways;
    mirage.state = kMirageGone;
}

void addWetsuit(World &world, int x, int y) {
    Object &wetsuit = addAt(world, kind::kWetsuit, Layer::kMiddle, x * kTile, y * kTile - 0x100);
    world.setState(wetsuit, kWetsuitLies);
}

std::span<const Function<Action>> thingActions() {
    static constexpr std::array<Function<Action>, 15> kActions = {{{0xfcce, thing_actions::itemShow},
                                                                   {0x11544, thing_actions::platformGo},
                                                                   {0x11756, drawPlatform},
                                                                   {0x1194f, thing_actions::sinkerWait},
                                                                   {0x11982, thing_actions::sinkerSink},
                                                                   {0x119fb, thing_actions::sinkerRise},
                                                                   {0x12906, gunShoot},
                                                                   {0xfaae, mirageCome},
                                                                   {0xfb0b, mirageShow<14>},
                                                                   {0xfb33, mirageShow<20>},
                                                                   {0xfb5b, mirageShow<26>},
                                                                   {0xfb83, mirageShow<20>},
                                                                   {0xfbab, mirageShow<14>},
                                                                   {0xfbd3, mirageShow<8>},
                                                                   {0xfbfb, mirageShow<2>}}};
    return kActions;
}

std::span<const Function<Contact>> thingContacts() {
    static constexpr std::array<Function<Contact>, 2> kContacts = {{{0x127a6, mineTouch}, {0x12a30, wetsuitTouch}}};
    return kContacts;
}

} // namespace reluva::keen::galaxy::episode4

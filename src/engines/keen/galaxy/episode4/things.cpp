// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode4/things.h"

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/messages.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"

#include <algorithm>
#include <array>

namespace reluva::keen::galaxy::episode4 {

namespace {

using galaxy::kind::kKeen;
using galaxy::kind::kScenery;

// The way something goes: up, right, down or left.
void setWay(Object &object, int way) {
    constexpr std::array<std::array<int16_t, 2>, 4> kWays = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
    if (way >= 0 && size_t(way) < kWays.size()) {
        object.facingX = kWays[size_t(way)][0];
        object.facingY = kWays[size_t(way)][1];
    }
}

// Items.

constexpr uint16_t kItemShows = 0x1eec;

void itemShow(World & /*world*/, Object &item) {
    if (++item.picture == item.own[2])
        item.picture = item.own[1];
}

// Platforms.

constexpr uint16_t kPlatformGoes = 0x316a;
constexpr uint16_t kSinkerWaits = 0x3188;
constexpr uint16_t kSinkerSinks = 0x31a6;
constexpr uint16_t kSinkerRises = 0x31c4;
// What the info layer has where a platform turns back, or stops while a switch is off.
constexpr int kBlock = 0x1f;

// One way of a platform's: across or down.
struct Along {
    int16_t &facing;
    int &go;
    int edge;   // the one ahead, in 16ths of a pixel
    int tile;   // and the tile it's in
    int behind; // tiles from there to one behind it
};

void platformGo(World &world, Object &platform) {
    constexpr int kSpeed = 0xc;
    world.goX = platform.facingX * kSpeed * world.ticks;
    world.goY = platform.facingY * kSpeed * world.ticks;
    const Box &box = platform.box;
    const Box &tiles = platform.tiles;
    if (platform.facingX != 0) {
        const bool right = platform.facingX == 1;
        const int edge = uint16_t((right ? box.right : box.left) + world.goX);
        const int tile = edge >> 8;
        if ((right ? tiles.right : tiles.left) == tile || world.level.info(tile, tiles.top) != kBlock)
            return;
        platform.facingX = right ? -1 : 1;
        world.goX += right ? -(edge & 0xff) : kTile - (edge & 0xff);
        return;
    }
    if (platform.facingY == 0)
        return;
    const bool down = platform.facingY == 1;
    const int edge = uint16_t((down ? box.bottom : box.top) + world.goY);
    const int tile = edge >> 8;
    if ((down ? tiles.bottom : tiles.top) == tile || world.level.info(tiles.left, tile) != kBlock)
        return;
    // Between two blocks it stays.
    if (world.level.info(tiles.left, down ? tile - 2 : tile + 2) == kBlock) {
        world.goY = 0;
        platform.changed = true;
        return;
    }
    platform.facingY = down ? -1 : 1;
    world.goY += down ? -(edge & 0xff) : kTile - (edge & 0xff);
}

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

void sinkerWait(World &world, Object &platform) {
    if (world.carrier != &platform)
        return;
    world.goY = world.ticks * 16;
    platform.speedY = 0;
    if (uint16_t(platform.y + world.goY - platform.own[0]) >= 0x80)
        platform.state = kSinkerSinks;
}

void sinkerSink(World &world, Object &platform) {
    constexpr int kMost = 0xf0;
    world.fall(platform);
    world.goY = std::min(world.goY, kMost);
    const int tile = uint16_t(platform.box.bottom + world.goY) >> 8;
    if (platform.tiles.bottom == tile || world.level.info(platform.tiles.left, tile) != kBlock)
        return;
    world.goY = 0xff - (platform.box.bottom & 0xff);
    if (world.carrier != &platform)
        platform.state = kSinkerRises;
}

void sinkerRise(World &world, Object &platform) {
    if (world.carrier == &platform) {
        platform.speedY = 0;
        platform.state = kSinkerSinks;
    } else if (platform.y <= uint16_t(platform.own[0])) {
        world.goY = uint16_t(platform.own[0]) - platform.y;
        platform.state = kSinkerWaits;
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
    world.game.progress.wetsuit = true;
    world.sound(sound::kFound);
    findWetsuit(world.game);
    world.leaving = Leaving::kDone;
}

} // namespace

void addItem(World &world, int x, int y, int number) {
    constexpr std::array<int16_t, 12> kPictures = {242, 244, 246, 248, 227, 229, 231, 233, 235, 237, 239, 251};
    Object &item = addAt(world, galaxy::kind::kItem, Layer::kFront, x * kTile, y * kTile);
    item.clipping = Clipping::kNone;
    item.facingY = -1;
    item.picture = kPictures[size_t(number)];
    item.own = {int16_t(number), item.picture, int16_t(item.picture + 2), 0};
    world.setState(item, kItemShows);
}

void addPlatform(World &world, int x, int y, int way) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x * kTile, y * kTile);
    platform.activity = Activity::kAlways;
    setWay(platform, way);
    world.setState(platform, kPlatformGoes);
}

void addSinkingPlatform(World &world, int x, int y) {
    Object &platform = addAt(world, kind::kPlatform, Layer::kBack, x * kTile, y * kTile);
    platform.activity = Activity::kAlways;
    platform.own[0] = int16_t(platform.y);
    platform.facingY = 1;
    platform.clipping = Clipping::kNone;
    world.setState(platform, kSinkerWaits);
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
    static constexpr std::array<Function<Action>, 15> kActions = {{{0xfcce, itemShow},
                                                                   {0x11544, platformGo},
                                                                   {0x11756, drawPlatform},
                                                                   {0x1194f, sinkerWait},
                                                                   {0x11982, sinkerSink},
                                                                   {0x119fb, sinkerRise},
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

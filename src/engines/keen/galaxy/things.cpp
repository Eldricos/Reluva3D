// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/things.h"

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/game.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace reluva::keen::galaxy {

namespace {

const PlatformStates &states(const World &world) {
    return world.game.episode.platforms;
}

} // namespace

void setWay(Object &object, int way) {
    constexpr std::array<std::array<int16_t, 2>, 4> kWays = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
    if (way >= 0 && size_t(way) < kWays.size()) {
        object.facingX = kWays[size_t(way)][0];
        object.facingY = kWays[size_t(way)][1];
    }
}

void addItem(World &world, int x, int y, int number) {
    const ItemStates &items = world.game.episode.items;
    Object &item = addAt(world, items.kind, Layer::kFront, x * kTile, y * kTile);
    item.clipping = Clipping::kNone;
    item.facingY = -1;
    item.picture = items.pictures[size_t(number)];
    item.own = {int16_t(number), item.picture, int16_t(item.picture + 2), 0};
    world.setState(item, items.lying);
}

void addSinkingPlatform(World &world, int x, int y) {
    Object &platform = addAt(world, states(world).kind, Layer::kBack, x * kTile, y * kTile);
    platform.activity = Activity::kAlways;
    platform.own[0] = int16_t(platform.y);
    platform.facingY = 1;
    platform.clipping = Clipping::kNone;
    world.setState(platform, states(world).waits);
}

void movePlatform(World &world, Object &platform, int column) {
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
    column += tiles.left;
    const bool down = platform.facingY == 1;
    const int edge = uint16_t((down ? box.bottom : box.top) + world.goY);
    const int tile = edge >> 8;
    if ((down ? tiles.bottom : tiles.top) == tile || world.level.info(column, tile) != kBlock)
        return;
    // Between two blocks it stays.
    if (world.level.info(column, down ? tile - 2 : tile + 2) == kBlock) {
        world.goY = 0;
        platform.changed = true;
        return;
    }
    platform.facingY = down ? -1 : 1;
    world.goY += down ? -(edge & 0xff) : kTile - (edge & 0xff);
}

namespace thing_actions {

void itemShow(World & /*world*/, Object &item) {
    if (++item.picture == item.own[2])
        item.picture = item.own[1];
}

void platformGo(World &world, Object &platform) {
    movePlatform(world, platform, 0);
}

void sinkerWait(World &world, Object &platform) {
    if (world.carrier != &platform)
        return;
    world.goY = world.ticks * 16;
    platform.speedY = 0;
    if (uint16_t(platform.y + world.goY - platform.own[0]) >= 0x80)
        platform.state = states(world).sinks;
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
        platform.state = states(world).rises;
}

void sinkerRise(World &world, Object &platform) {
    if (world.carrier == &platform) {
        platform.speedY = 0;
        platform.state = states(world).sinks;
    } else if (platform.y <= uint16_t(platform.own[0])) {
        world.goY = uint16_t(platform.own[0]) - platform.y;
        platform.state = states(world).waits;
    }
}

} // namespace thing_actions

} // namespace reluva::keen::galaxy

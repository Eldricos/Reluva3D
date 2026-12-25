// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode4/overworld.h"

#include "engines/keen/galaxy/creatures.h"
#include "engines/keen/galaxy/episode4/messages.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/map_walk.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace reluva::keen::galaxy::episode4 {

namespace {

constexpr uint16_t kSwims = 0x14ce;
constexpr uint16_t kFlies = 0x1492;
constexpr uint16_t kFlagStands = 0x15ee;
constexpr uint16_t kFlagWaits = 0x1666;

constexpr int kDown = 4;
constexpr std::array<int16_t, 8> kSwimming = {280, 288, 282, 290, 284, 292, 286, 294};

void swim(World &world, Object &keen) {
    auto &[direction, step, onward, unused] = keen.own;
    if (onward != 0) {
        onward = int16_t(std::max(onward - 6, 0));
    } else {
        keen.facingX = int16_t(world.controls.x);
        keen.facingY = int16_t(world.controls.y);
        if (world.controls.moving())
            direction = int16_t(wayOf(world.controls));
    }
    keen.picture = int16_t(kSwimming[size_t(direction)] + step);
    step = int16_t(step == 0 ? 1 : 0);
    world.sound(step == 0 ? sound::kSwimmerStroke : sound::kOtherStroke);
}

// With the foot, to where it leaves him.
void fly(World &world, Object &keen) {
    int16_t &left = keen.own[0];
    left = int16_t(left - world.ticks);
    world.goX = keen.speedX * world.ticks;
    world.goY = keen.speedY * world.ticks;
    if (left > 0)
        return;
    world.goX += keen.speedX * left;
    world.goY += keen.speedY * left;
    keen.layer = Layer::kMiddle;
    standOnMap(world, keen);
    keen.state = world.game.episode.map.stands;
    keen.clipping = Clipping::kNormal;
}

// Flags.

constexpr int kPathPlaces = 30;

// Where a flag is on its way from Keen to its post, by a half of the ticks gone by.
std::array<int, 2> flagPlace(const World &world, const Object &flag, int at) {
    constexpr int kAcross = 24; // it's over the post then
    const int fromX = uint16_t(world.game.progress.mapX - kTile);
    const int fromY = uint16_t(world.game.progress.mapY - kTile);
    const int x = fromX + (flag.own[0] - fromX) * std::min(at, kAcross) / kAcross;
    const int y = fromY + (flag.own[1] - fromY) * at / kPathPlaces;
    const int up = at < 10   ? at * 0x30
                   : at < 15 ? at * 16 + 0x140
                   : at < 20 ? (20 - at) * 16 + 0x1e0
                             : (kPathPlaces - 1 - at) * 0x30;
    return {x, y - up};
}

void flagWait(World &world, Object &flag) {
    if (world.dark)
        return;
    world.stopSound();
    world.sound(sound::kFlagFlies);
    flag.state = world.stateAt(flag.state).next;
}

void flagFly(World &world, Object &flag) {
    constexpr int kLast = (kPathPlaces - 1) * 2;
    int16_t &gone = flag.own[2];
    gone = int16_t(std::min(gone + world.ticks, kLast));
    const std::array<int, 2> place = flagPlace(world, flag, gone / 2);
    flag.x = uint16_t(place[0]);
    flag.y = uint16_t(place[1]);
    flag.changed = true;
    if (flag.own[0] == 0)
        world.sound(sound::kFlagFlies);
}

void flagLand(World &world, Object &flag) {
    flag.x = uint16_t(flag.own[0]);
    flag.y = uint16_t(flag.own[1] + 0x80);
    world.sound(sound::kFlagLands);
}

void addFlag(World &world, int x, int y) {
    Object &flag = addAt(world, kind::kFlag, Layer::kTop, x * kTile + 0x60, y * kTile - 0x1e0);
    flag.clipping = Clipping::kNone;
    flag.time = int16_t(world.random() / 0x10);
    world.setState(flag, kFlagStands);
}

void addFlyingFlag(World &world, int x, int y) {
    const Progress &progress = world.game.progress;
    Object &flag = addAt(world, kind::kFlag, Layer::kTop, progress.mapX - kTile, progress.mapY - kTile);
    flag.clipping = Clipping::kNone;
    flag.activity = Activity::kAlways;
    flag.own[0] = int16_t(x * kTile + 0x60);
    flag.own[1] = int16_t(y * kTile - 0x260);
    world.setState(flag, kFlagWaits);
}

} // namespace

void addOnMap(World &world, int x, int y) {
    Object &keen = world.keen;
    const Progress &progress = world.game.progress;
    keen.kind = galaxy::kind::kKeen;
    keen.activity = Activity::kAlways;
    if (world.before == Leaving::kFlown) {
        // From either side of the desert to the other.
        struct Flight {
            int16_t ticks;
            int x;
            int y;
        };
        const Flight flight = progress.mapX < 0x1400 ? Flight{0x118, 0x1e00, 0x3700} : Flight{0x8c, 0x1000, 0x2f00};
        keen.clipping = Clipping::kNone;
        keen.x = progress.mapX;
        keen.y = progress.mapY;
        keen.layer = Layer::kTop;
        keen.own[0] = flight.ticks;
        keen.speedX = int16_t((flight.x - keen.x) / flight.ticks + 1);
        keen.speedY = int16_t((flight.y - keen.y) / flight.ticks + 1);
        world.setState(keen, kFlies);
        return;
    }
    keen.x = progress.mapX ? progress.mapX : uint16_t(x * kTile);
    keen.y = progress.mapX ? progress.mapY : uint16_t(y * kTile);
    keen.layer = Layer::kMiddle;
    standOnMap(world, keen);
    world.setState(keen, world.game.episode.map.stands);
}

void startMap(World &world) {
    clearDoneLevels(world, [](World &there, int level, int x, int y) {
        if (there.game.lastDone == level)
            addFlyingFlag(there, x, y);
        else
            addFlag(there, x, y);
    });
}

void touchMap(World &world, Object &keen) {
    // Water's edges, by the way they lead in: down, left, up and right.
    constexpr int kFirstEdge = 11;
    constexpr std::array<int16_t, 4> kIn = {4, 6, 0, 2};
    constexpr int16_t kOnward = 0x12;
    if (keen.own[2] != 0)
        return;
    const int middle = uint16_t(keen.box.top + uint16_t(keen.box.bottom - keen.box.top) / 2) >> 8;
    const int edge = Level::behaviour(world.level.frontTile(keen.tiles.middle, middle)) - kFirstEdge;
    if (edge < 0 || size_t(edge) >= kIn.size())
        return;
    if (!world.game.progress.gear) {
        world.sound(galaxy::sound::kNoWay);
        refuseSwimming(world.game);
        world.goX = -keen.moveX;
        world.goY = -keen.moveY;
        keen.facingX = 0;
        keen.facingY = 0;
        world.move(keen);
        return;
    }
    const bool swims = keen.state == kSwims;
    const int to = (kIn[size_t(edge)] + (swims ? kDown : 0)) & 7;
    keen.own[0] = int16_t(to);
    keen.facingX = to == 2 ? 1 : to == 6 ? -1 : 0;
    keen.facingY = to == 0 ? -1 : to == 4 ? 1 : 0;
    keen.own[1] = 0;
    keen.own[2] = kOnward;
    world.changeState(keen, swims ? world.game.episode.map.walks : kSwims);
}

std::span<const Function<Action>> mapActions() {
    static constexpr std::array<Function<Action>, 7> kActions = {{{0xdf9f, map_actions::stand},
                                                                  {0xdfe0, map_actions::walk},
                                                                  {0xe116, swim},
                                                                  {0xe09b, fly},
                                                                  {0xe4b4, flagWait},
                                                                  {0xe4df, flagFly},
                                                                  {0xe541, flagLand}}};
    return kActions;
}

} // namespace reluva::keen::galaxy::episode4

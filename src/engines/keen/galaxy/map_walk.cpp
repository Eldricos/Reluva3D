// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/map_walk.h"

#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::keen::galaxy {

namespace {

constexpr std::array<int16_t, 4> kSteps = {2, 3, 1, 3};

const MapStates &states(const World &world) {
    return world.game.episode.map;
}

// Levels' numbers in the info layer.
constexpr int kEntrance = 0xc000;
constexpr int kEntrances = 18;

void enterLevel(World &world, const Object &keen) {
    Progress &progress = world.game.progress;
    for (int y = keen.tiles.top; y <= keen.tiles.bottom; ++y)
        for (int x = keen.tiles.left; x <= keen.tiles.right; ++x) {
            const int number = world.level.info(x, y) - kEntrance;
            if (number <= 0 || number > kEntrances)
                continue;
            progress.mapX = keen.x;
            progress.mapY = keen.y;
            progress.level = number;
            world.leaving = Leaving::kDone;
            world.sound(sound::kEnterLevel);
        }
}

} // namespace

int wayOf(const Controls &controls) {
    constexpr std::array<int, 9> kWays = {7, 0, 1, 6, kNoWay, 2, 5, 4, 3};
    return kWays[size_t((controls.y + 1) * 3 + controls.x + 1)];
}

void standOnMap(World &world, Object &keen) {
    constexpr int16_t kLeft = 6;
    keen.facingX = 0;
    keen.facingY = 0;
    keen.own = {kLeft, 3, 0, keen.own[3]};
    keen.picture = int16_t(states(world).pictures[kLeft] + 3);
}

void clearDoneLevels(World &world, void (*addFlag)(World &world, int level, int x, int y)) {
    constexpr int kGate = 0xd0;
    constexpr int kFlagPost = 0xf0;
    constexpr int kLevels = 17;
    Level &level = world.level;
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            const int info = level.info(x, y);
            const int number = info & 0xff;
            if (number < 1 || number > kLevels || !world.game.progress.done[size_t(number)])
                continue;
            level.set(Plane::kInfo, x, y, 0);
            if (info >> 8 == kGate)
                level.set(Plane::kFront, x, y, 0);
            else if (info >> 8 == kFlagPost)
                addFlag(world, number, x, y);
        }
}

namespace map_actions {

void walk(World &world, Object &keen) {
    // Its way, its step, and how far it still has to go the way it does.
    auto &[direction, step, onward, unused] = keen.own;
    if (onward != 0) {
        onward = int16_t(std::max(onward - 4, 0));
    } else {
        keen.facingX = int16_t(world.controls.x);
        keen.facingY = int16_t(world.controls.y);
        if (world.buttons.any())
            enterLevel(world, keen);
        const int to = wayOf(world.controls);
        if (to == kNoWay) {
            keen.state = states(world).stands;
            keen.picture = int16_t(states(world).pictures[size_t(direction)] + 3);
            return;
        }
        direction = int16_t(to);
    }
    step = int16_t((step + 1) % int(kSteps.size()));
    keen.picture = int16_t(states(world).pictures[size_t(direction)] + kSteps[size_t(step)]);
    if (step == 1)
        world.sound(sound::kStep);
    else if (step == 3)
        world.sound(sound::kOtherStep);
}

void stand(World &world, Object &keen) {
    if (wayOf(world.controls) != kNoWay) {
        keen.state = states(world).walks;
        keen.own[1] = 0;
        walk(world, keen);
    }
    if (world.buttons.any())
        enterLevel(world, keen);
}

} // namespace map_actions

} // namespace reluva::keen::galaxy

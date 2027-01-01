// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/world.h"
#include "tests/support/test.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::test {

/**
 * A level drawn in one layer: the ground's codes as in a level file, or a
 * thing on plain floor: '@' the player, '*' a gem, 'V' a treasure, 'P' a lantern, 'O' a boulder, 'R' 'B'
 * 'G' 'Y' keys, 'I' spiked boots, 'F' flippers, 'H' heavy boots, 'K' a keg,
 * 'Q' a mirror like / and '\' one like \ , 'S' a spider, 'C' a scorpion,
 * 'E' a beetle, 'N' a snake, 'Z' a statue, 'U' a mummy and 'M' a golem, all
 * facing right.
 */
inline tilepuzzle::Level levelOf(const std::vector<std::string> &rows) {
    using namespace tilepuzzle;
    constexpr std::string_view kCodes = R"(@*VRBGYIFHAPOKQ\SCENZUM)"; // in ThingKind's order, from the player
    Level level(int(rows[0].size()), int(rows.size()));
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            const char code = rows[size_t(y)][size_t(x)];
            const size_t thing = kCodes.find(code);
            Ground ground = Ground::kFloor;
            if (thing != std::string_view::npos)
                level.setThing(x, y, defaultThing(ThingKind(thing + 1)));
            else if (!groundFromCode(code, ground))
                fail(std::string("levelOf: no such code: ") + code);
            level.setGround(x, y, ground);
        }
    return level;
}

/** Holds a direction for so many ticks. */
inline void hold(tilepuzzle::World &world, tilepuzzle::Direction d, int ticks) {
    for (int i = 0; i < ticks; ++i)
        world.tick(d);
}
/** Walks so many cells. */
inline void walk(tilepuzzle::World &world, tilepuzzle::Direction d, int cells = 1) {
    hold(world, d, cells * tilepuzzle::kWalkTicks);
}

/** Whether the player is in that cell. */
inline bool playerAt(const tilepuzzle::World &world, int x, int y) {
    return world.player().x == x && world.player().y == y;
}

} // namespace reluva::test

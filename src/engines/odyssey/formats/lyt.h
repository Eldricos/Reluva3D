// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/**
 * A room layout (LYT), as docs/engines/odyssey/games/kotor/formats/lyt.md
 * describes: where an area's rooms, the minigames' tracks and obstacles,
 * and its door hooks are.
 */
struct Layout {
    /** A model placed: a room, a track or an obstacle. */
    struct Placed {
        std::string model; // as written, its capitals kept
        std::array<float, 3> position{};
    };
    /** Where a door goes: a room's door node, moved to where the room is (inferred). */
    struct DoorHook {
        std::string room;
        std::string name;
        std::array<float, 3> position{};
        std::array<float, 4> orientation{1, 0, 0, 0}; // w first
    };

    std::string scene; // its `filedependancy`
    std::vector<Placed> rooms;
    std::vector<Placed> tracks;
    std::vector<Placed> obstacles;
    std::vector<DoorHook> doorHooks;

    /**
     * Reads a layout. Each count is followed by its lines, as in every
     * layout of the game; words are split at spaces and tabs.
     * @return An error naming the line that doesn't read; the layout is then empty.
     */
    Error parse(std::string_view text);
};

} // namespace reluva::odyssey

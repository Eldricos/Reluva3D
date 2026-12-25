// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What a player of episodes 1 to 3 has got so far. See
// docs/engines/keen/formats/vorticons-saves.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen::vorticons {

/** All that a saved game keeps. */
struct Progress {
    static constexpr int kLevels = 16;
    static constexpr int kPointsToLife = 20000;

    std::array<bool, 4> parts = {}; ///< Of Keen's ship in episode 1, in the order of the tiles that are them.
    bool pogo = false;
    std::array<int16_t, 4> keys = {}; ///< Gone after a level.
    std::array<bool, kLevels> done = {};
    int16_t lives = 0;
    int16_t shots = 0;
    int32_t score = 0;
    // Where Keen and the view are on the map.
    int32_t mapX = 0;
    int32_t mapY = 0;
    int32_t mapViewX = 0;
    int32_t mapViewY = 0;

    std::array<bool, 8> cities = {}; ///< Those saved in episode 2, in the order of their levels.

    /** How many of them are. */
    int citiesSaved() const;

    /** How many bytes a saved game is. */
    static constexpr size_t kSize = 92;
    /** As the original's file has it. */
    std::vector<uint8_t> save() const;
    /** False if `file` isn't kSize long. */
    static bool load(std::span<const uint8_t> file, Progress &out);
};

} // namespace reluva::keen::vorticons

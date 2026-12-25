// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>

namespace reluva::keen::galaxy {

/** How hard the player has it, as the program counts. */
enum class Difficulty : uint8_t { kNone, kEasy, kNormal, kHard };

/** What a saved game keeps besides the level. */
struct Progress {
    /** Where Keen is on the map; 0 where it has him start. */
    ///@{
    uint16_t mapX = 0;
    uint16_t mapY = 0;
    ///@}
    std::array<bool, 25> done = {}; ///< The levels that are, by number.
    int32_t score = 0;
    int32_t nextLife = 20000; ///< The score that brings one.
    int shots = 5;
    int drops = 0; ///< Of a life's hundred.
    bool wetsuit = false;
    int rescued = 0;
    std::array<int, 4> keys = {}; ///< By colour, as the tiles have them.
    int level = 0;                ///< 0 for the map.
    int lives = 3;
    Difficulty difficulty = Difficulty::kNormal;
};

} // namespace reluva::keen::galaxy

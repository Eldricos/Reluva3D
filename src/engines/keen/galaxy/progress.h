// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>

namespace reluva::keen::galaxy {

/** How hard the player has it, as the program counts. */
enum class Difficulty : uint8_t { kNone, kEasy, kNormal, kHard };

/** What Progress::done has for a level whose machine is broken. */
constexpr int16_t kFusedLevel = 14;

/** What a saved game keeps besides the level. */
struct Progress {
    /** Where Keen is on the map; 0 where it has him start. */
    ///@{
    uint16_t mapX = 0;
    uint16_t mapY = 0;
    ///@}
    /** For each level by number, 1 once it's done, or `kFusedLevel`. */
    std::array<int16_t, 25> done = {};
    int32_t score = 0;
    int32_t nextLife = 20000; ///< The score that brings one.
    int shots = 5;
    int drops = 0;     ///< Of a life's hundred.
    bool gear = false; ///< The wetsuit, or in episode 5 the keycard.
    int rescued = 0;
    int fuses = 0;                ///< Those left in the level, in episode 5.
    std::array<int, 4> keys = {}; ///< By colour, as the tiles have them.
    int level = 0;                ///< 0 for the map.
    int lives = 3;
    Difficulty difficulty = Difficulty::kNormal;
};

} // namespace reluva::keen::galaxy

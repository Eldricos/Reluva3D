// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A player for the tools that play battles without a window: they come back
// whenever they can, walk ahead, and leave the lists after it.

#pragma once

#include "audio/mixer.h"
#include "engines/zero/swbf/battle_game.h"

#include <array>

namespace reluva::zero::tools {

/** How a battle went. */
struct Played {
    std::array<int, 5> stages{}; ///< How often it came to each BattleGame::Stage.
    float seconds = 0;
    bool done = false; ///< Whether it came to its end, and the lists were shown and left.
};

/** Makes one side's soldiers much better than the other's, from its next start on. */
void helpTeam(swbf::BattleGame &game, int team);
/** Mends those of a team and what they ride for so long, and wears down what the others do. */
void mendTeam(Battle &battle, int team, float seconds);
/** Wears down the others themselves, nearly to death. */
void wearOthers(Battle &battle, int team, float seconds);

/**
 * Plays a battle that has begun until it's to be left.
 * @param helped A team to mend, the others worn down, so that it wins soon; 0 for none.
 */
Played playToEnd(swbf::BattleGame &game, audio::Mixer &mixer, int helped = 0);

} // namespace reluva::zero::tools

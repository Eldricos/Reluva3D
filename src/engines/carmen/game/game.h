// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game_data.h"

#include <cstdint>
#include <map>
#include <string>

namespace reluva::carmen {

/**
 * Plays the game, from its title till the player leaves it.
 * @param sounds What it's heard on.
 * @param settings The player's for this game, with its controls.
 * @param seed What its chance starts from (game/chance.h).
 */
Error play(System &sys, const GameData &data, Sounds &sounds, const std::map<std::string, std::string> &settings,
           uint32_t seed);

} // namespace reluva::carmen

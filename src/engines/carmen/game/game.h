// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game_data.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace reluva::carmen {

/** What a game is played with, besides its own files. */
struct Session {
    std::map<std::string, std::string> settings; ///< The player's for this game, with its controls.
    std::filesystem::path saves;                 ///< The folder its agents are kept in; empty to keep nothing.
    uint32_t seed = 0;                           ///< What its chance starts from (game/chance.h).
    int year = 0;                                ///< Today's, which is where its Chronoskimmer starts.
};

/** Plays the game, from its title till the player leaves it. @param sounds What it's heard on. */
Error play(System &sys, const GameData &data, Sounds &sounds, const Session &session);

} // namespace reluva::carmen

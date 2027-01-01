// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/player/player.h"
#include "engines/engine.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::director::battlegammon {

/** The player's saved games that can be opened, for the launcher's Continue Game: each by its file's name. */
std::vector<SavedGameInfo> savedGames(const std::filesystem::path &folder);

/** Opens a saved game as the options' button does, in place of the logos and the menu. */
Beginning continueFrom(const std::string &file);

} // namespace reluva::director::battlegammon

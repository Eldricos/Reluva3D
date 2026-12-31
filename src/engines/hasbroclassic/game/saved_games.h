// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/engine.h"
#include "engines/hasbroclassic/formats/saves.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::hasbroclassic {

/**
 * The card games' saved games that can be gone on with, newest first: each
 * reads whole, is named as the program looks for it, and is a player's who
 * still signs in. Their IDs are their files' names. As the program sees
 * its folder, what's in `saveDir` comes before what an install brought
 * along in `gameDir`. Nothing is written.
 */
std::vector<SavedGameInfo> savedGames(const std::filesystem::path &gameDir, const std::filesystem::path &saveDir);

/**
 * Reads one of savedGames(), by its ID.
 * @param player Set to its player's number in the program's list.
 */
Error openSavedGame(const std::filesystem::path &gameDir, const std::filesystem::path &saveDir, const std::string &id,
                    SavedGame &save, int &player);

} // namespace reluva::hasbroclassic

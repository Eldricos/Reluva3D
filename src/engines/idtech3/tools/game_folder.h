// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A game folder given to reluva-tool's id Tech 3 commands (".../BaseEF"),
// mounted as the engine mounts it.

#pragma once

#include "engines/idtech3/games.h"

#include "common/archive.h"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::idtech3::tool {

/**
 * The game folder's install (the folder above it) and its own name, for
 * the mods list ("$modlist").
 */
std::pair<std::filesystem::path, std::string> idTech3Folders(const char *folder);

/**
 * Mounts the game folder, printing its warnings to stderr.
 * @param skip Paks left out (lower case), as the launcher leaves out the
 *        Expansion Pack's when it's turned off.
 * @return False, having printed why, if it can't be mounted.
 */
bool mountIdTech3(const char *folder, reluva::SearchSet &set, const std::vector<std::string> &skip = {});

// The game whose folder it is (by the install above it), as its release
// has it, for what differs between games and releases.
reluva::idtech3::GameInfo gameOfFolder(const char *folder);

} // namespace reluva::idtech3::tool

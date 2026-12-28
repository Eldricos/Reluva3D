// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <string_view>
#include <vector>

namespace reluva::age {

/**
 * What the shared Angel Game Engine code needs to know about one game.
 * Another AGE game (Midtown Madness) is added with a new entry here and
 * its own detection entries, not a new engine.
 */
struct GameInfo {
    const char *gameId; // stable id stored in the config, e.g. "mm2"
    const char *name;   // shown to the user
};

/** Every game the engine knows. */
const std::vector<GameInfo> &games();
/** The game with that id, or nullptr if `gameId` isn't one. */
const GameInfo *findGame(std::string_view gameId);

/** The detection table for every game, for MetaEngine::detect. */
const std::vector<GameVariant> &detectionTable();
/**
 * The same games by file names only, for releases not in detectionTable()
 * yet; consulted only when nothing there matches.
 */
const std::vector<GameVariant> &fallbackTable();
/**
 * The files a game's releases ship with, as Reluva knows them, for
 * telling them from a mod's in a captured install (MetaEngine::
 * officialFiles): Midtown Madness 2's four archives and its program. It
 * has no patches, and no CD key or other file of the player's.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);

/**
 * Every file each game needs in its folder, by release, for Verify Game
 * Files: detectionTable()'s releases with their sizes and hashes, and
 * requiredFilesFallback() by name for the rest.
 */
///@{
const std::vector<GameVariant> &requiredFiles();
const std::vector<GameVariant> &requiredFilesFallback();
///@}
/**
 * The files each game plays without, which a smaller install leaves on
 * its CD: checked by size and hash where they're there, and named as
 * missing content where they aren't.
 */
const std::vector<GameVariant> &cdOnlyFiles();

} // namespace reluva::age

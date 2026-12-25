// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"
#include "engines/sith/folders.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::sith {

/**
 * The files that decide how the game plays
 * (docs/engines/sith/games/mots/systems/achievements.md): its program, its
 * episodes and its archives. An archive in `save` is the one the game would
 * open.
 */
std::vector<PlayFiles> playFiles(const GameFolders &folders, const std::filesystem::path &save);

/** The releases whose files are known. */
const std::vector<PlayRelease> &playReleases();

/**
 * The folders holding data outside the archives, which the game could take
 * in place of its own ("cog", "Resource/3do"), and an `episode.jk` there.
 */
std::vector<std::string> looseData(const GameFolders &folders, const std::filesystem::path &save);

} // namespace reluva::sith

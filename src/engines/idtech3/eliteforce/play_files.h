// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::idtech3::eliteforce {

/**
 * The files that decide how single player plays: its game code and its
 * menus', and every pak.
 *
 * @param save The game's save folder, whose paks are mounted too; or empty
 * @param expansion Whether the Expansion Pack is used, where it's there
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &install, const std::filesystem::path &save,
                                 bool expansion);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

/** The folders and files of the game's data outside the paks, which the game would read in their place. */
std::vector<std::string> looseData(const std::filesystem::path &install, const std::filesystem::path &save);

} // namespace reluva::idtech3::eliteforce

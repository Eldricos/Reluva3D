// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <vector>

namespace reluva::legoisland {

/**
 * The files that decide how the game plays (docs/engines/legoisland/systems/achievements.md):
 * its programs, its worlds, and its scripts. A world or a script in `save` is the one the game would open.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::filesystem::path &save);

/** The releases whose files are known. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::legoisland

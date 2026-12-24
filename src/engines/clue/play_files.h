// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"
#include "engines/clue/game_data.h"

#include <filesystem>
#include <vector>

namespace reluva::clue {

/**
 * The file that decides how the game in `dir` plays, the copy the game reads: clue.lvl, the mansion with its
 * squares, doors and passages. Everything else of the game's is pictures, sounds and words; the rules are Reluva's.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &dir, Language language);

/** What it is in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::clue

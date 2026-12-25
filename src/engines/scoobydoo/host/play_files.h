// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <vector>

namespace reluva::scoobydoo {

/**
 * The files that decide how the game plays: its program and its scripts.
 * The rest are pictures, sounds and films.
 * @param save The save folder, whose files the program finds before the game's; may be empty.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &game, const std::filesystem::path &save);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::scoobydoo

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <vector>

namespace reluva::stgenerations {

/**
 * The files that decide how the game in `dir` plays, each the copy the game reads: its story and star map,
 * its away missions' levels and scripts, and its space combats. Pictures and sounds decide nothing.
 *
 * @param cd1, cd2 The CDs' folders, when they aren't in `dir`; or empty
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &dir, const std::filesystem::path &cd1,
                                 const std::filesystem::path &cd2);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::stgenerations

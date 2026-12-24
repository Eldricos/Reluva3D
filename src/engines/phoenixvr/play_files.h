// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <vector>

namespace reluva::phoenixvr {

/** The files that decide how the game in `dir` plays: its scripts, their warps' hot spots, and `game.exe`. */
std::vector<PlayFiles> playFiles(const std::filesystem::path &dir);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::phoenixvr

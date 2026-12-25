// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"

#include <filesystem>
#include <vector>

namespace reluva::age {

/**
 * The files that decide how Midtown Madness 2 plays: every archive in its
 * folder, as mountGame mounts them all, and the loose files it would read
 * before theirs.
 */
std::vector<PlayFiles> playFiles(const std::filesystem::path &install);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::age

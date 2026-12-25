// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/play_files.h"
#include "engines/unreal/formats/package_set.h"

#include <vector>

namespace reluva::unreal {

/**
 * The files that decide how The Fallen plays: its scripts and levels, of
 * the packages the game would load, its settings and the objectives' texts.
 */
std::vector<PlayFiles> playFiles(const PackageSet &packages);

/** What they are in each release Reluva knows. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::unreal

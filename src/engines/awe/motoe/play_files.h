// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/play_files.h"

#include <vector>

namespace reluva::awe::motoe {

/**
 * The files that decide how the game plays, in groups that are always the
 * same: its scenes, and its story text (the tables, the conversations and
 * the scripts). One added or missing counts too. The pictures, models,
 * sounds, movies and their subtitles aren't among them.
 */
std::vector<PlayFiles> playFiles(const Archive &files);

/** The releases whose files are known. */
const std::vector<PlayRelease> &playReleases();

} // namespace reluva::awe::motoe

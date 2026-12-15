// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::artech {

/** Wheel of Fortune 2003's id, as the detection table and the launcher's config have it. */
inline constexpr const char *kWof2003 = "wof2003";

/**
 * The engine's games in `dir`: the releases the detection table knows by
 * their files' hashes, else a game by its files' names as an unknown
 * release.
 */
std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Wheel of Fortune 2003 from its CD (`source` holding data1.hdr): the files
 * its setup installs, and the movies and data it leaves on the CD, all in
 * one folder the game runs from without the CD. None if `source` isn't
 * the game's CD.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

} // namespace reluva::artech

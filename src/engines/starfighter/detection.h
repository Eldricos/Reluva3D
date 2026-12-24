// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::starfighter {

/** The game's id, as detection and the launcher's config have it. */
inline constexpr const char *kGameId = "starfighter";

/**
 * The game installed in `dir` (the folder with Game in it): the release
 * detection knows by its files' hashes, else the game by its files' names,
 * as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * The game to import from `source`: its CD, a copy of the CD, an image of
 * it, or an install; or a folder holding one of these. One plan, or none.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Checks the install in `dir`: of the release known, every file by its MD5
 * and the speech by its count; of another, that what every release needs
 * is there and its packfiles are whole.
 */
Error verifyGame(const std::filesystem::path &dir);

} // namespace reluva::starfighter

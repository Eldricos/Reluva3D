// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <vector>

namespace reluva::simfarm {

/** SimFarm's id, as detection and the launcher's config have it. */
inline constexpr const char *kGameId = "simfarm";
/** Its program, in the install's own folder. */
inline constexpr const char *kProgram = "WSIMFARM.EXE";

/**
 * The game in `dir`: a release known by its files' hashes, else the game
 * by its files' names, as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::filesystem::path &dir);

/** Whether `dir` holds a release known by its files' hashes. */
bool isKnownRelease(const std::filesystem::path &dir);

/**
 * The game found in `source` to import: an install, its CD (or a copy of
 * the CD's files), or a folder with an image of the CD. One plan, or none.
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source);

/** Every file the program reads from `dir`, for Verify Game Files. */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

} // namespace reluva::simfarm

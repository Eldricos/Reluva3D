// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::lithtech {

/** Mini Golf Master 2's game id. */
constexpr const char *kMgm2Id = "mgm2";

/**
 * The folder with the game's programs and data: `dir` itself, or the
 * `Game` folder its installer makes there.
 */
std::filesystem::path gameFolder(const std::filesystem::path &dir);

/** The game in gameFolder(dir): its release, or the game alone when the release isn't a known one. */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * The game at `source`: an install, the CD, a copy of it, or its image
 * (the file, or a folder it's in). The game's files go to the import's
 * top, from the CD out of its installer.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * What Verify Game Files checks in `dir`, a gameFolder: of a known release,
 * every file's size and whole MD5; of another, that each is there and the
 * archive's folders are whole.
 */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

} // namespace reluva::lithtech

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::xwing {

/** X-Wing Alliance's id, and its name as the launcher shows it. */
constexpr const char *kXwa = "xwa";
constexpr const char *kXwaTitle = "Star Wars: X-Wing Alliance";
/** Its program, in the install and in its CD 1's `ALLIANCE` folder. */
constexpr const char *kXwaProgram = "XWINGALLIANCE.EXE";
/** How many CDs it's on. */
constexpr int kCdCount = 2;

/** The releases recognised in an install, by their files' signatures (`reluva --hash`). */
const std::vector<GameVariant> &detectionTable();

/** The game by its files' names alone, as "(unknown release)": allowed to run, never promised to. */
const std::vector<GameVariant> &fallbackTable();

/** The releases in the install `dir`: the detection table's, or else the fallback's. */
std::vector<DetectedGame> detectGames(const std::filesystem::path &dir);

/** The same on the game's CD 1, a copy of it or its image: for importing, never for running from. */
std::vector<DetectedGame> detectCd(const FileLookup &files);

/** Which of the game's CDs `files` are: 1 or 2, or 0 for neither. */
int cdNumber(const FileLookup &files);

/**
 * Each CD's files for an install, CD 1's first; empty where not found. The
 * first of:
 * - the target's `cd1path` or `cd2path` setting (relative to the install if
 *   not absolute); one that names something else leaves that CD out;
 * - a folder in the install (*Import Game...* makes `cd1` and `cd2`);
 * - a folder beside the install.
 */
std::array<std::filesystem::path, size_t(kCdCount)> findCds(const std::filesystem::path &install,
                                                            const std::map<std::string, std::string> &settings);

/** Why the game can't be played to its end without the CDs `cds` hasn't: for the player; empty with both. */
std::string missingDiscs(const std::array<std::filesystem::path, size_t(kCdCount)> &cds);

} // namespace reluva::xwing

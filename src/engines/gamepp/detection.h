// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** The game's id, as detection and the launcher's config have it. */
inline constexpr const char *kGameId = "forcecommander";

/**
 * The release of Force Commander installed in `dir`: one known by its
 * files' hashes, else the game by its files' names as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/** Whether `dir` holds a release known by its files' hashes. */
bool knownRelease(const std::filesystem::path &dir);

/** The files the game in `dir` needs: its program and its two archives, which must be whole. */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

} // namespace reluva::gamepp

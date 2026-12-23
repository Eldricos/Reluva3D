// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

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
 * What Verify Game Files checks in `dir`: the files detection knows the
 * release by, with the rest the game reads as it starts, each archive's
 * table and each puzzle file read, and every movie in Video/ an AVI.
 */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

/**
 * Why the game in `dir` can't be finished: the movies, which the CD's
 * setup leaves on the CD, when Video/ lacks any of the CD's 225. Empty
 * when they're all there.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Wheel of Fortune 2003 from its CD (`source` holding data1.hdr): the files
 * its setup installs, and the movies and data it leaves on the CD, all in
 * one folder the game runs from without the CD. Or from an install, its
 * files, the plan incomplete until the CD is added (addToImport). None if
 * `source` is neither.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds the CD in `source` to a plan: the files the plan hasn't yet, the
 * movies among them. False, with why in `message`, if it isn't the game's
 * CD or adds nothing.
 */
bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message);

} // namespace reluva::artech

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva::jedi {

/** Dark Forces' game id. */
constexpr const char *kDarkForces = "darkforces";

/**
 * The game found in `dir`: a release known by its files, else by their
 * names alone, described as "(unknown release)", as is a copy with levels of
 * someone else's in DARK.GOB. An install that leaves the levels on the CD is
 * "(without its CD)". Files a player has added beside the game's own change
 * nothing.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/** What of the game a folder, or an import, doesn't have. */
enum class Lack {
    kNothing,
    kCutScenes, // which the game does without
    kNeeded,    // the levels, or something else it can't do without
};
/** By which of the game's files there are: `has` is asked for each by its name, with "LFD/" before those there. */
Lack lackOf(const std::function<bool(const std::string &name)> &has);
/** What `dir` lacks, as a smaller install leaves it on the CD. */
Lack lackOf(const std::filesystem::path &dir);

/** Whether `dir` holds a release known by its files. */
bool isKnownRelease(const std::filesystem::path &dir);

/** The version of the DARK.EXE in `dir`; empty for one that isn't known. */
std::string programVersion(const std::filesystem::path &dir);

/**
 * Checks the files Dark Forces needs are in `dir`: in a known release each
 * whole, by its size and MD5; in any other, that each is there and begins
 * as its kind does, as its contents may differ without being damaged.
 */
Error verifyGame(const std::filesystem::path &dir);

} // namespace reluva::jedi

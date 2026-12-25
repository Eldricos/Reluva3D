// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::agi {

/** Mixed-Up Mother Goose's game id. */
constexpr const char *kMotherGooseId = "mumg";
/**
 * What Mixed-Up Mother Goose calls itself, for its saved games' names: its
 * first script's first message, which that script gives the interpreter.
 */
constexpr const char *kMotherGooseName = "MG";

/** A file of a release that has been checked, known by its size and MD5s. */
struct ReleaseFile {
    std::string name;
    int64_t size = 0;
    std::string startMD5; ///< Of its first kDetectionHashBytes bytes, as detection compares it.
    std::string md5;      ///< Of all of it.
};

/** The files of Mixed-Up Mother Goose's one listed release that the game needs. */
const std::vector<ReleaseFile> &motherGooseFiles();

/**
 * The game found in `dir`: the listed release, or, by the id the game's
 * first script gives itself, one that isn't listed, described as "(unknown
 * release)" with no language.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Checks the files a game in `dir` needs. Where most are `release`'s, the
 * rest have to be too, to the last byte; else each has to be there, and
 * every resource whole in its volume.
 * @return An error naming each file at fault, one a line.
 */
Error verifyGame(const std::vector<ReleaseFile> &release, const std::filesystem::path &dir);

} // namespace reluva::agi

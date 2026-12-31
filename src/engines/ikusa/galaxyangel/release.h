// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::ikusa::galaxyangel {

inline constexpr const char *kId = "galaxyangel";
/** Its name in the library, with the title it was sold under. */
inline constexpr const char *kTitle = "Galaxy Angel (ギャラクシーエンジェル)";
/** Where an install has its archives, voices and movies. */
inline constexpr const char *kDataFolder = "Dat/";

/**
 * The releases recognised. Any other isn't, unofficial translations among
 * them: they change these files.
 */
const std::vector<GameVariant> &variants();

/** The version of the release in `dir` ("1.00"), or empty if it isn't one of those. */
std::string versionIn(const std::filesystem::path &dir);

/** What the install in `dir` plays without, for the player: the voices, movies. Empty if nothing. */
std::string missingContent(const std::filesystem::path &dir);

/**
 * Every file of the game's, each to be read whole and matched with the MD5
 * the CDs' installer has for it; a movie, with either set's. Voices and
 * movies that aren't there are missingContent's to tell.
 */
std::vector<FileCheck> fileChecks(const std::filesystem::path &dir);

} // namespace reluva::ikusa::galaxyangel

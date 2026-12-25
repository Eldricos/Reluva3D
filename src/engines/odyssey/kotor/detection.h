// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/types.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::odyssey::kotor {

/** The game's id, as detection gives it and its details file is named. */
inline constexpr const char *kGameId = "kotor";
/** The game's name, as the library lists it. */
inline constexpr const char *kName = "Star Wars: Knights of the Old Republic";

/**
 * The releases recognised, by the program, the key and the string table
 * (docs/engines/odyssey/games/kotor/README.md): only the US 1.0 so far.
 */
const std::vector<GameVariant> &releases();

/**
 * The same files by their names alone, for the releases not in releases():
 * the 1.03 patch, the digital releases, other languages'.
 */
const std::vector<GameVariant> &otherReleases();

/** The game found in `dir`: a release of releases(), or else of otherReleases(). */
std::vector<DetectedGame> detect(const std::string &engineId, const std::filesystem::path &dir);

/** Whether `dir` holds a release of releases(), all three of its files matching. */
bool knownRelease(const std::filesystem::path &dir);

/**
 * Checks the files the game needs: the release's three; each BIF the key
 * lists, every resource the key names in it read; what start-up opens;
 * both RIMs of each module; and the archives in the folders the game reads
 * them from, each opened and every resource read back. For a release
 * Reluva knows, how many archives each of those folders has too. Loose
 * files (Override, films, sounds) aren't checked. Read-only; fails naming
 * each file missing or damaged.
 */
Error verifyGameFiles(const std::filesystem::path &dir);

} // namespace reluva::odyssey::kotor

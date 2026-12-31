// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** Rogue Squadron 3D's id, and its name as the launcher shows it. */
constexpr const char *kRogue = "rogue";
constexpr const char *kRogueTitle = "Star Wars: Rogue Squadron 3D";
/** Its program, in the install and in its CD's `ROGUE` folder, spelt as the installer does. */
constexpr const char *kRogueProgram = "Rogue Squadron.EXE";
/** Where the CD has the two bundles its installer leaves on it, and an import keeps them. */
constexpr const char *kCdData = "ROGUE/DATA";

/** The releases recognised in an install, by their files' signatures (`reluva --hash`). */
const std::vector<GameVariant> &detectionTable();

/** The game by its files' names alone, as "(unknown release)": allowed to run, never promised to. */
const std::vector<GameVariant> &fallbackTable();

/** The releases in the install `dir`: the detection table's, or else the fallback's. */
std::vector<DetectedGame> detectGames(const std::filesystem::path &dir);

/** The same on the game's CD, a copy of it or its image: for importing, never for running from. */
std::vector<DetectedGame> detectCd(const FileLookup &files);

/**
 * The folder of `files` with the CD's two bundles: kCdData, or `DATA` in a
 * copy of the CD's `ROGUE` folder; empty without both.
 */
std::string cdDataFolder(const FileLookup &files);

/**
 * The folder with the CD's two bundles for an install; empty if there's
 * none. The first of:
 * - in the target's `cdpath` setting (relative to the install if not
 *   absolute); when it names something else, no other is looked for;
 * - in the install itself (*Import Game...* puts them there);
 * - in a folder in the install, then one beside it, as in a copy of the CD.
 */
std::filesystem::path findCdData(const std::filesystem::path &install,
                                 const std::map<std::string, std::string> &settings);

} // namespace reluva::factor5

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/types.h"
#include "engines/dos/host.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::dos::fable {

/** The game's id. */
constexpr const char *kGameId = "fable";
/** Where an import puts the CD's files, in the game's folder: its drive D:. */
constexpr const char *kCdFolder = "CD";

/** Fable's releases in `dir`, an install with its program (docs/engines/dos/games/fable/README.md). */
std::vector<DetectedGame> detect(const std::filesystem::path &dir);

/** Why the game can't be played from `dir`: its CD's files not in it; empty when they are. */
std::string missingParts(const std::filesystem::path &dir);

/**
 * The game from `source`: its CD (a folder of its files, or the CD's image
 * in the folder), the install taken from it and the CD's files in `CD/`;
 * or an install, waiting for its CD.
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source);
/** The CD, added to an install's plan; false if `source` isn't it. */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/** Every file the game needs, checked: the install's by their signatures, the CD's by name and size. */
Error verifyGameFiles(const std::filesystem::path &dir);

/**
 * How the game runs from `game`, its folder: C: the install, D: its CD.
 * Writes, into `saves`, the game's settings with no sound card, keeping
 * the player's language and install type: the machine has none of the
 * cards its sound driver looks for.
 */
Error hostOptions(const std::filesystem::path &game, const std::filesystem::path &saves, HostOptions &options);

} // namespace reluva::dos::fable

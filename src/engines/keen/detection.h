// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The games recognised in a folder, imported from one, and their files
// checked.

#include "common/detection.h"
#include "common/types.h"
#include "common/verify.h"
#include "engines/keen/releases.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::keen {

/** The games in a folder: as on their CD, there may be several. */
std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir);
/** Whether a folder has the release of `game` that Reluva knows, by its program. */
bool isKnownRelease(const Game &game, const std::filesystem::path &dir);

/** A plan for each game in `source` or in the folders directly in it, of that game's files alone. */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/** A check that a file is the release's to its last byte. */
FileTest wholeFileTest(const ReleaseFile &file);

/**
 * Checks a game's files. In a release Reluva doesn't know, only that the
 * main ones are there and that its program is whole.
 */
Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir);

} // namespace reluva::keen

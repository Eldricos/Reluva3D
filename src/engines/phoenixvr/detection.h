// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/** The releases the engine recognises, by their files. */
const std::vector<GameVariant> &variants();

/**
 * The game found in `dir`, as the detection table knows it; or, for a
 * Phoenix VR folder not in the table (a `game.exe` beside a `Script.lst`),
 * the same game id described as "(unknown release)".
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Whether a file of the game's folder, by its path there ('/' between
 * folders, any case), is left behind by an import: the CD's leftovers that
 * its installer doesn't copy (the developers' saves and project files).
 */
bool skippedByImport(const std::string &relative);

/**
 * The import of the game from `source`: a folder holding the game (an
 * install, or the CD's game folder), a CD's root or a copy of it, or a
 * folder holding the CD's image. Empty if no game is found there.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Why the game in `dir` can't be played from there: an install that isn't
 * Full, as its `sh.ini` says, left the movies and sounds on the CD, which
 * the game reads them from as it runs. Empty when it can, as it can once
 * they're copied in.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Adds to `plan`, an install's import, the files of the CD at `source` (as
 * planImport finds it there) that the install lacks.
 * @return False, with why in `message`, if `source` isn't the CD or adds nothing.
 */
bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message);

} // namespace reluva::phoenixvr

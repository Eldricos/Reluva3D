// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::terraglyph {

/** Phantom of the Knight's id, as `kVariants` and the launcher's config have it. */
inline constexpr const char *kPhantomId = "phantom";

/**
 * Where an imported game keeps its CD's files, the folder the CD's drive
 * is played from: '/' at its end.
 */
inline constexpr const char *kCdFolder = "cd/";

/**
 * The game in `dir`, a folder it runs from (an install, or an import):
 * the releases `kVariants` knows by their files' hashes, else the game by
 * its files' names, as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Why the game in `dir` can't be played from there, for the person adding
 * it: the CD's files it reads as it plays (its marker and its pictures)
 * aren't in its `cd` folder. Empty when it can.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Every file the game in `dir` reads, for Verify Game Files: of the
 * release `kVariants` knows, each by its size, the program and
 * `object.ini` by their hashes too; of another release, those every
 * release has, each by being there.
 */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

/**
 * The game found in `source` to import: its CD (a copy of the CD's files,
 * or an image of it), the folder its installer copied it to, or a folder
 * holding these side by side. One plan, or none if no part of the game is
 * there.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` the parts of the game `source` holds that it lacks (the
 * CD to an install's plan, say).
 * @return False, with why in `message`, if `source` adds nothing.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

} // namespace reluva::terraglyph

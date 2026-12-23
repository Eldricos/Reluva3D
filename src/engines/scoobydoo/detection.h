// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** Jinx at the Sphinx's id, as `kVariants` and the launcher's config have it. */
inline constexpr const char *kJinxId = "jinx";

/**
 * Where an imported game keeps the files it reads from its CD, the folder
 * the CD's drive is played from: '/' at its end.
 */
inline constexpr const char *kCdFolder = "cd/";

/**
 * The game in `dir`, a folder it runs from (an install, or an import):
 * the releases `kVariants` knows by their files' hashes, else the game by
 * its files' names, as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * The game found in `source` to import: its CD (a copy of the CD's files,
 * or an image of it beside them), the folder its installer copied it to,
 * or a folder holding these side by side. One plan, or none if neither
 * part of the game is there.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` the parts of the game `source` holds that it lacks (the
 * CD to an install's plan, say).
 * @return False, with why in `message`, if `source` adds nothing.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * Why the game in `dir` can't be played from there, for the person adding
 * it: the CD's files it reads as it plays aren't in its `cd` folder.
 * Empty when it can.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Every file the game in `dir` reads, for Verify Game Files: of the
 * release `kVariants` knows, each by its size, and the resource files
 * also by their tables; of another release, each by being there.
 */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

} // namespace reluva::scoobydoo

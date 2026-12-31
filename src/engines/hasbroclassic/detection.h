// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::hasbroclassic {

/** Parker Brothers Classic Card Games' id, as the launcher's config has it. */
inline constexpr const char *kClassicCardId = "classiccard";

/**
 * Where an imported game keeps what it plays from its CD, the folder the
 * CD's drive is to be played from: '/' at its end.
 */
inline constexpr const char *kCdFolder = "cd/";

/**
 * The game in `dir`, a folder it runs from (an install, or an import): a
 * release known by its files' hashes, else the game by its files' names,
 * as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * The game found in `source` to import: its CD (a copy of its files, or an
 * image of it), the folder its installer put it in, or a folder holding
 * these side by side. One plan, or none if the game's own files, or the
 * cabinets they're in, aren't there.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` what `source` holds that it lacks: the CD's movies and
 * music to an install's plan, say.
 * @return False, with why in `message`, if `source` adds nothing.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * What of the CD's the game in `dir` plays without, its movies or its
 * music, and how to add it; empty when it has them all.
 */
std::string missingContent(const std::filesystem::path &dir);

/**
 * The files to check for Verify Game Files: of the release known, each it
 * installs by its size, and the CD's by theirs where they're there; of
 * another release, the few any would have.
 */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

/** The files of the known release's install that the game uses, with their sizes. */
const std::vector<FileSignature> &classicCardFiles();

} // namespace reluva::hasbroclassic

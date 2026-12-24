// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** The game's id, as detection and the launcher's config have it. */
inline constexpr const char *kGameId = "stacademy";

/** How many CDs the game is on. */
inline constexpr int kDiscCount = 5;

/** A folder on one of the CDs, and what the English 1.00 release has in it. */
struct DiscFolder {
    const char *path; ///< From the CD's root, '/' between folders.
    int files;
    uint64_t bytes;
};

/** The folders of films and voices on CD `disc` (1 to kDiscCount). No two CDs share one. */
const std::vector<DiscFolder> &discFolders(int disc);

/** Where an imported game keeps CD `disc`'s files, with the CD's own paths below it: "cd1/", '/' at its end. */
std::string discPrefix(int disc);

/**
 * The game in `dir`, a folder it runs from (an install, or an import):
 * the releases known by their files' hashes, else the game by its files'
 * names, as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/** Whether `dir` has the English 1.00 release's programs and data. */
bool isKnownRelease(const std::filesystem::path &dir);

/**
 * The game found in `source` to import: any of its CDs (a copy of the
 * files, or an image of it), the folder its installer copied it to, or a
 * folder holding these side by side. One plan, or none if no part of the
 * game is there.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` the parts of the game `source` holds that it lacks.
 * @return False, with why in `message`, if `source` adds nothing.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * Why the game in `dir` can't be played to its end from there, for the
 * person adding it: which CDs' files aren't in it. Empty when it can.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Checks every file the game in `dir` reads. Of the known release, the
 * programs and archives by size and start, and each CD's folders by how
 * many files and bytes they hold; of another, that each is there. Every
 * film has to start as one.
 */
Error verifyGameFiles(const std::filesystem::path &dir);

} // namespace reluva::stacademy

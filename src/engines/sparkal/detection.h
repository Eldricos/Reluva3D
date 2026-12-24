// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::sparkal {

/** Streets of SimCity's id, as `kVariants` and the launcher's config have it. */
inline constexpr const char *kStreetsId = "streets";

/**
 * The releases of Streets of SimCity in `dir`: those `kVariants` knows by
 * their files' hashes, else the game by its files' names as an unknown
 * release. A folder is the game only with the CD's data beside the
 * program, as an import leaves it.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/** Whether `dir` holds a release `kVariants` knows by its files' hashes. */
bool knownRelease(const std::filesystem::path &dir);

/**
 * One of the two places Streets of SimCity's files can come from: an
 * install (Streets.exe at its top, and the few data folders the installer
 * copies), or the CD (the program in its exe folder, every data folder
 * beside it). The game reads the rest of its data from the CD, so it runs
 * from the two together.
 */
struct GamePart {
    /** Which place it is. */
    enum Kind { kInstall, kCd } kind;
    /** The folder holding Streets.exe (an install), or the CD's top. */
    std::filesystem::path dir;
};

/**
 * The parts in `dir` and in the folders directly inside it (an install
 * and a copy of the CD side by side): one of each kind, the first found,
 * `dir` itself before its folders; the install first.
 */
std::vector<GamePart> findGameParts(const std::filesystem::path &dir);

/**
 * Adds a part's files to `plan`, laid out as one folder the game runs
 * from, as an install with the CD's data folders added: an install's
 * files where they are, the CD's program files at the top, its data
 * folders by the names the program gives them. A file the plan already
 * has, in any case, is left as it is.
 */
void addPartToImport(ImportPlan &plan, const GamePart &part);

/** Sets `plan`'s notes: what it holds, and what the game still lacks. */
void noteImport(ImportPlan &plan);

} // namespace reluva::sparkal

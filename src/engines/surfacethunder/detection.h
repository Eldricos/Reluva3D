// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::surfacethunder {

/** The game's id, as `kVariants` and the launcher's config have it. */
inline constexpr const char *kGameId = "surfacethunder";

/** Where an imported game keeps the CD's archives, as the game looks for them on the CD. */
inline constexpr const char *kResourceFolder = "Resource/";

/**
 * The releases in `dir`: those `kVariants` knows by their files' hashes,
 * else the game by its files' names as an unknown release.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * A part of the game a folder can hold. The game runs from the install's
 * files (from an install, or out of the CD's cabinet) and the CD's
 * RESOURCE archives together.
 */
struct GamePart {
    /** Which part it is. */
    enum Kind {
        kInstall,  ///< the files the game's setup installs, as it left them
        kCabinet,  ///< the same, in the CD's InstallShield cabinet (`dir` holds DATA1.HDR)
        kResource, ///< the CD's RESOURCE folder (`dir` is the CD's root)
    } kind;
    /** The folder it's in. */
    std::filesystem::path dir;
};

/**
 * The parts in `dir` and in the folders directly inside it (an install
 * and a copy of the CD side by side): one of each kind, the first found,
 * `dir` itself before its folders; in the order of `Kind`, an install
 * before the cabinet.
 */
std::vector<GamePart> findGameParts(const std::filesystem::path &dir);

/**
 * Adds a part's files to `plan`, laid out as one folder the game runs
 * from: the install's at its top, the CD's archives in `Resource/`. A
 * file the plan has already is left as it is.
 * @return False if the part's files can't be read (a damaged cabinet).
 */
bool addPartToImport(ImportPlan &plan, const GamePart &part);

/** Sets `plan`'s notes: what it holds, and what the game still lacks. */
void noteImport(ImportPlan &plan);

} // namespace reluva::surfacethunder

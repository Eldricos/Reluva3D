// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"
#include "engines/engine.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/** The game's id, as the detection tables and the launcher's config have it. */
inline constexpr const char *kGameId = "stlegacy";

/** The releases the engine recognises by their files' signatures: English 1.0, 1.1 and 1.2. */
const std::vector<GameVariant> &variants();

/**
 * The game found by `files`: the release `variants()` knows it by, or else,
 * where its program, network library and object database are there by name,
 * the game as an unknown release. Empty when it isn't the game.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const FileLookup &files);
/** The same, for the files in `dir`. */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/** The version of the release `variants()` finds by `files` ("1.0", "1.1" or "1.2"); empty for none. */
std::string knownVersion(const FileLookup &files);

/**
 * What the launcher's title says of the game found by `files`: its name,
 * with the version and "English" for a known release, the name alone else.
 */
GameTitleInfo gameTitle(const FileLookup &files);

/**
 * The files Verify Game Files checks in `dir`: those detection knows the
 * game by. A known release's are checked by size and hash, which they
 * match, as that's how it was found; any other's by name only, as a file
 * unlike every release's may be another edition's. So only a missing file
 * fails: a damaged one makes the folder an unknown release instead.
 */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

/**
 * The import of the game from `source`: an installed folder, copied whole
 * but for its DirectX folder; or the DVD (a drive or a folder of its
 * files, its image, or a folder holding that), its files taken out of its
 * setup's cabinets as the setup installs them, DirectX's left out. A DVD
 * whose setup can't be read gives a plan of no files that waits for the
 * installed folder (`incomplete`). Empty if neither.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` an official patch, `source` (STL_patch_v1.1.exe or
 * STLegacyv1.2.exe): its files over those of the release the plan imports,
 * which must be an English one before the patch; either patch may be
 * applied to 1.0. Or adds the installed game at `source` to the plan of a
 * DVD that couldn't be read, as planImport plans it from there.
 * @return False, with why in `message`, if `source` is neither, the plan's
 *         release can't take the patch, or the plan has the game's files
 *         already (or lacks them, for a patch).
 */
bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message);

/**
 * The MD5s a setup's MsiFileHash table gives the files it installs in the
 * game's folder, by their paths there, DirectX's left out: the DVD's (a
 * drive, a folder of its files or its image), making 1.0, or a patch's.
 * @param version the release the setup makes.
 */
Error setupHashes(const std::filesystem::path &setup, std::string &version,
                  std::vector<std::pair<std::string, std::array<uint8_t, 16>>> &out);

} // namespace reluva::stlegacy

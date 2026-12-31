// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace reluva::tgb {

/** One file of a release that's known whole. */
struct KnownFile {
    const char *path; ///< In the game's folder, '/' between folders.
    uint32_t size;
    uint32_t crc; ///< The CRC-32 of all of it.
};

/** The releases the engine recognises, by their files. */
const std::vector<GameVariant> &variants();

/**
 * The game found in `dir`, as the detection table knows it; or, where its
 * program or first script is another, the same game "(unknown release)".
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Whether a file of the installer or of an install, by its path there
 * ('/' between folders, any case), is the game's. The rest is Windows'
 * libraries, the uninstaller, a link, and the publisher's toolbar.
 */
bool takenByImport(const std::string &relative);

/**
 * The import of the game from `source`, a folder: an install, the CD (or a
 * copy of it), or one with the CD's image in it. Empty if it isn't there.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Gives the files `plan` takes out of an installer the size and checksum
 * they have in the release, so that damaged ones aren't imported.
 * @return How many of the release's files the plan lacks.
 */
size_t expectFiles(ImportPlan &plan, std::span<const KnownFile> release);

/** Checks that each file of a release is there, and is the same. */
std::vector<FileCheck> releaseFileChecks(std::span<const KnownFile> release);

/**
 * Checks every file of a known release; of an unknown one, only that those
 * it starts from are there. Every one missing or damaged is named.
 */
Error verifyGameFiles(const std::filesystem::path &dir);

} // namespace reluva::tgb

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Every file of each release, for Verify Game Files: by keys that name no
// file, so that no list of the game's files is in Reluva. See
// docs/engines/stlegacy/systems/game-files.md (Verify Game Files).

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

/** A release's files: each by its path's key and its contents' key, in its folder. */
struct ReleaseFiles {
    /** "1.0", "1.1", "1.2". */
    std::string version;
    /** Under the game's folder, '/' between their parts; "" for the folder itself. */
    std::vector<std::string> folders;
    struct File {
        uint32_t path = 0;     ///< pathKey of its path under the game's folder
        uint32_t contents = 0; ///< the first four bytes of its MD5, the first highest
        size_t folder = 0;     ///< by index in `folders`
    };
    std::vector<File> files;
};

/** A file's key: the first four bytes of the MD5 of its path ('/' between folders) in lower case. */
uint32_t pathKey(std::string_view path);

/**
 * Reads a table of releases (data/release-files.txt's layout): a release's
 * files whole, or as the files that differ from one before it. Fails on a
 * line it doesn't know.
 */
Error parseReleaseFiles(std::string_view text, std::vector<ReleaseFiles> &out);

/** The releases built into Reluva, from data/release-files.txt. */
const std::vector<ReleaseFiles> &releaseFiles();

/**
 * Verify Game Files on `dir` against `releases`: the one detection finds,
 * else the one most of whose files are there as it has them (a release
 * with a damaged program); if none is that close, only the files detection
 * knows the game by are looked for, by name. Every file is read whole.
 * A DirectX folder, the setup's, isn't looked at, nor files no release has.
 */
Error verifyGame(const std::filesystem::path &dir, const std::vector<ReleaseFiles> &releases);

/**
 * The table's text for releases given as folders, each a version and the
 * game's folder with that release: the first whole, the others as the
 * files that differ from the first's.
 */
Error releaseFilesText(const std::vector<std::pair<std::string, std::filesystem::path>> &releases, std::string &out);

} // namespace reluva::stlegacy

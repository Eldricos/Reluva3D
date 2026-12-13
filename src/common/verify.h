// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/detection.h"
#include "common/types.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva {

/**
 * Says what's wrong with a file a game needs, or nothing when it's whole.
 * Gets the file as found on disk.
 */
using FileTest = std::function<std::string(const std::filesystem::path &file)>;

/** One file a game needs to run, and how to tell it's whole. */
struct FileCheck {
    std::string name; ///< Relative to the install, '/' between folders, found in any case.
    FileTest test;    ///< None: being there is enough.
};

/**
 * Checks each file under `dir`. Fails with every file missing or damaged
 * named, one a line, so the player knows what to restore.
 */
Error verifyFiles(const std::filesystem::path &dir, const std::vector<FileCheck> &files);

/**
 * The files detection knows `gameId`'s releases by in `table`: each must be
 * there, and where the release names a size or a hash, match it. Of
 * several releases, the one `dir` comes closest to is checked.
 */
std::vector<FileCheck> releaseChecks(const std::vector<GameVariant> &table, const std::string &gameId,
                                     const std::filesystem::path &dir);

/**
 * A test that the file opens with `open` and that every file listed in
 * the archive reads back, which also checks a zip's CRCs.
 */
FileTest archiveTest(const std::function<Error(const std::filesystem::path &, std::unique_ptr<Archive> &)> &open);

/** archiveTest for an archive type with `Error open(const std::filesystem::path &)`. */
template<class ArchiveType>
FileTest archiveTest() {
    return archiveTest([](const std::filesystem::path &file, std::unique_ptr<Archive> &out) {
        auto archive = std::make_unique<ArchiveType>();
        Error err = archive->open(file);
        out = std::move(archive);
        return err;
    });
}

} // namespace reluva

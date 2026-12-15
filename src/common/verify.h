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
 * releaseChecks against `table` where one of `gameId`'s releases there
 * matches `dir` whole, else against `fallback`, which names files only: a
 * file that differs from every listed release may be an unlisted one's,
 * not damaged, so only being there is checked then.
 */
std::vector<FileCheck> releaseChecks(const std::vector<GameVariant> &table, const std::vector<GameVariant> &fallback,
                                     const std::string &gameId, const std::filesystem::path &dir);

/**
 * A check with `test` for each file found in `folder` (relative to `dir`,
 * found in any case; "" for `dir` itself) whose extension is one of
 * `extensions` (".gob", any case), subfolders included if `recursive`.
 */
std::vector<FileCheck> filesIn(const std::filesystem::path &dir, const std::string &folder,
                               const std::vector<std::string> &extensions, const FileTest &test,
                               bool recursive = false);

/**
 * A test that the file opens with `open` and that every file listed in
 * the archive reads back, which also checks a zip's CRCs.
 */
FileTest archiveTest(const std::function<Error(const std::filesystem::path &, std::unique_ptr<Archive> &)> &open);

/**
 * A test that the file opens as a `Format`, one with
 * `Error open(const std::filesystem::path &)`, which reads its header and
 * directory, but not what they point to.
 */
template<class Format>
FileTest opensTest() {
    return [](const std::filesystem::path &file) -> std::string {
        Format format;
        if (Error err = format.open(file))
            return err.message.empty() ? "can't be opened" : err.message;
        return {};
    };
}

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

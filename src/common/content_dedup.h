// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva {

/** How cloning one file went. */
enum class ContentCloneResult {
    kCloned,      ///< `to` shares `from`'s blocks
    kUnsupported, ///< the disk (or the system) can't share blocks; nothing made
    kFailed,      ///< something else went wrong; nothing made
};

/**
 * Make `to`, a new file, a copy-on-write clone of `from`: its own file
 * (one name, its own permissions) whose bytes share `from`'s blocks on
 * disk until either is written. Linux's FICLONE (Btrfs, XFS, bcachefs)
 * and macOS's clonefile (APFS); Windows is never asked. Neither follows
 * links. `to` must not exist, and is left out on anything but kCloned.
 */
ContentCloneResult cloneContentFile(const std::filesystem::path &from, const std::filesystem::path &to);

/** Clones one file into a new one, as cloneContentFile; replaced in tests. */
using ContentCloner = std::function<ContentCloneResult(const std::filesystem::path &, const std::filesystem::path &)>;

/** What sharing identical files did. */
struct ContentDedupReport {
    size_t files = 0;       ///< plain files looked at, at least the smallest size
    size_t shared = 0;      ///< now clones of another identical file
    uint64_t bytes = 0;     ///< the size of those, which their disk can keep once
    size_t unsupported = 0; ///< identical to another, left as they were: their disk can't share
    /** Files that couldn't be read or replaced, in plain words; each left as it was. */
    std::vector<std::string> problems;
};

/** Files smaller than this aren't worth a clone: a disk's blocks are about this big already. */
inline constexpr uint64_t kContentDedupMinBytes = 64 * 1024;

/**
 * Make files with the same bytes in Reluva's own `stores` (its unpacked
 * packages, kept add-ons and official layers, never a player's folders)
 * share their disk blocks: every file identical to an earlier one, by
 * size and then SHA-256, is replaced by a clone of it, which is checked
 * before it takes the file's place in one rename. Each file keeps its
 * name, bytes and permissions, and stays a file of its own with one
 * name, so content readers still take it (no links, no hard links).
 * Links, files with more than one name and staging folders are left
 * alone. A file that changed after it was read is left as it is.
 * Running it again is harmless.
 */
Error dedupContentStores(const std::vector<std::filesystem::path> &stores, ContentDedupReport &report,
                         uint64_t minBytes = kContentDedupMinBytes, const ContentCloner &clone = cloneContentFile);

} // namespace reluva

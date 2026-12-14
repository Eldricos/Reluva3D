// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva {

/** How much one package may unpack to; a package past any is refused whole. */
struct ContentPackageLimits {
    size_t files = 65536;
    uint64_t fileBytes = 1024ull * 1024 * 1024;      ///< one file, unpacked
    uint64_t totalBytes = 8ull * 1024 * 1024 * 1024; ///< every file, unpacked
    int depth = 32;                                  ///< folders above a file
};

/** What a package holds, as checked before anything is unpacked. */
struct ContentPackageInfo {
    /** The mod's name, for its folder and the manifest Reluva writes: the wrapping folder's, else the package's. */
    std::string name;
    /** The folder every file was in, left out when unpacked; empty if none. */
    std::string wrapper;
    size_t files = 0;
    uint64_t bytes = 0; ///< unpacked
    /** Whether it has its own Reluva manifest (reluva.mod.ini) at its top. */
    bool manifest = false;
    /** Its files' names as it has them, `wrapper` and all, '/' separated. */
    std::vector<std::string> names{};
    bool operator==(const ContentPackageInfo &) const = default;
};

/**
 * Check a mod's package (a .zip, 7-Zip or RAR package, told apart by its
 * first bytes) without unpacking it: every name a relative content name
 * (no absolute, drive or parent parts, no device names), no two the same
 * ignoring case, no file where another has a folder, no Reluva staging
 * name, and each size within `limits`. A 7-Zip or RAR package is read
 * through once too (ContentArchive), so one that can't be unpacked fails
 * here. A single folder holding everything is left out, as packages often
 * wrap a mod in one. Out is unchanged on failure.
 */
Error inspectContentPackage(const std::filesystem::path &package, const ContentPackageLimits &limits,
                            ContentPackageInfo &out);

/**
 * Unpack `package` into a new folder of `store`, as inspectContentPackage
 * checks it: each file's bytes checked against the package's CRC,
 * written as a plain file (never a link, whatever the package says), the
 * folder checked as mod discovery checks it, then put in place whole. A
 * package without its own manifest gets one naming it. A folder of the
 * store that holds the same files already is used instead. Nothing is
 * left in `store` on failure.
 * @param folder The mod's folder in `store`.
 * @param placement Where each file goes in the mod's folder, by its name
 *     in ContentPackageInfo::names (placeContentPackage), in place of
 *     leaving out a wrapping folder; a file it doesn't name is left out.
 *     Each name it gives is checked as the package's are, and one naming
 *     a file the package hasn't fails.
 */
Error importContentPackage(const std::filesystem::path &store, const std::filesystem::path &package,
                           const ContentPackageLimits &limits, std::filesystem::path &folder,
                           const std::map<std::string, std::string> *placement = nullptr);

} // namespace reluva

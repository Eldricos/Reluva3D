// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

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
    bool operator==(const ContentPackageInfo &) const = default;
};

/**
 * Check a mod's package (a .zip) without unpacking it: every name a
 * relative content name (no absolute, drive or parent parts, no device
 * names), no two the same ignoring case, no file where another has a
 * folder, no Reluva staging name, and each size within `limits`. A
 * single folder holding everything is left out, as packages often wrap
 * a mod in one. Out is unchanged on failure.
 */
Error inspectContentPackage(const std::filesystem::path &package, const ContentPackageLimits &limits,
                            ContentPackageInfo &out);

/**
 * Unpack `package` into a new folder of `store`, as inspectContentPackage
 * checks it: each file's bytes checked against the package's CRC-32,
 * written as a plain file (never a link, whatever the package says), the
 * folder checked as mod discovery checks it, then put in place whole. A
 * package without its own manifest gets one naming it. A folder of the
 * store that holds the same files already is used instead. Nothing is
 * left in `store` on failure.
 * @param folder The mod's folder in `store`.
 */
Error importContentPackage(const std::filesystem::path &store, const std::filesystem::path &package,
                           const ContentPackageLimits &limits, std::filesystem::path &folder);

} // namespace reluva

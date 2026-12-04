// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_names.h"
#include "common/types.h"

#include <filesystem>
#include <string_view>

namespace reluva {

/** Platform roots supplied by the application; no implicit directory creation. */
struct ContentStorageRoots {
    std::filesystem::path data;
    std::filesystem::path config;
    std::filesystem::path cache;
    std::filesystem::path state;
};

/** Logical management paths, independent of target names and source folders. */
struct ContentManagementPaths {
    std::filesystem::path registry;
    std::filesystem::path profiles;
    std::filesystem::path transactions;
    std::filesystem::path recovery;
    std::filesystem::path logs;
};

/** Writable paths for one target/profile/engine-defined compatibility namespace. */
struct ContentWritablePaths {
    std::filesystem::path saves;
    std::filesystem::path settings;
    std::filesystem::path redirected;
    std::filesystem::path cache;
    std::filesystem::path session;
};

/** Validate absolute root spelling before deriving paths. Does not authorize writes. */
inline bool validContentStorageRoot(const std::filesystem::path &root) {
    if (!root.is_absolute() || root == root.root_path())
        return false;
    for (const auto &part : root.relative_path())
        if (part == "." || part == "..")
            return false;
    return true;
}

/** Derive management paths without moving any existing files. */
inline Error contentManagementPaths(const ContentStorageRoots &roots, ContentManagementPaths &out) {
    if (!validContentStorageRoot(roots.data) || !validContentStorageRoot(roots.config) ||
        !validContentStorageRoot(roots.cache) || !validContentStorageRoot(roots.state))
        return Error::fail("Invalid content storage root");
    ContentManagementPaths next;
    next.registry = roots.config / "rms" / "registry.ini";
    next.profiles = roots.config / "rms" / "profiles";
    next.transactions = roots.state / "rms" / "transactions";
    next.recovery = roots.state / "rms" / "recovery";
    next.logs = roots.state / "rms" / "logs";
    out = std::move(next);
    return Error::success();
}

/** Derive isolated writable paths. Empty profile means explicit vanilla.
 * Temporary vanilla always uses a unique session root, never saved profile data.
 * Compatibility namespace is an engine-supplied canonical identifier.
 */
inline Error contentWritablePaths(const ContentStorageRoots &roots, std::string_view targetId,
                                  std::string_view profileId, std::string_view compatibility,
                                  std::string_view sessionId, bool temporaryVanilla,
                                  ContentWritablePaths &out) {
    ContentManagementPaths management;
    if (Error e = contentManagementPaths(roots, management))
        return e;
    if (!validLocalContentId(targetId) || (!profileId.empty() && !validLocalContentId(profileId)) ||
        !validContentId(compatibility) || !validContentName(compatibility) ||
        compatibility.size() > 128 || !validLocalContentId(sessionId))
        return Error::fail("Invalid content writable identity or namespace");
    const auto target = "target-" + std::string(targetId);
    const auto profile = profileId.empty() ? std::string("vanilla") : "profile-" + std::string(profileId);
    const auto scope = std::filesystem::path(target) / profile / ("compat-" + std::string(compatibility));
    ContentWritablePaths next;
    next.session = roots.state / "rms" / "sessions" / target / ("session-" + std::string(sessionId));
    if (temporaryVanilla) {
        next.saves = next.session / "saves";
        next.settings = next.session / "settings";
        next.redirected = next.session / "redirected";
        next.cache = next.session / "cache";
    } else {
        next.saves = roots.data / "rms" / "saves" / scope;
        next.settings = roots.config / "rms" / "settings" / scope;
        next.redirected = roots.data / "rms" / "redirected" / scope;
        next.cache = roots.cache / "rms" / "content" / scope;
    }
    out = std::move(next);
    return Error::success();
}

} // namespace reluva

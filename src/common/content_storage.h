// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_identity.h"
#include "common/content_profile.h"
#include "common/content_read.h"
#include "common/content_private_security.h"

#include <algorithm>
#include <map>
#include <iterator>
#include <functional>
#include <cstdio>
#include <cerrno>
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#endif
#include <set>
#include "common/types.h"

#include <filesystem>
#include <string_view>
#include <utility>
#include <vector>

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
    /** Each target's official layers, in target-<target ID>. */
    std::filesystem::path official;
    /** Copies of the add-ons each target's folder holds, as mods, in target-<target ID>. */
    std::filesystem::path addOns;
    /** Mods captured from installs patched outside Reluva (content_capture.h), in target-<target ID>. */
    std::filesystem::path captures;
    /** The last start of each target with a mod profile, as target-<target ID>.ini (content_launch.h). */
    std::filesystem::path launches;
    /** Mods unpacked from their packages (content_package.h), one folder each, for every game. */
    std::filesystem::path packages;
    /** Where each registered mod came from, as <local ID>.txt (content_provenance.h). */
    std::filesystem::path provenance;
    /** The key each mod's packages were first signed by, as signers.txt (content_signature.h). */
    std::filesystem::path signers;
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
        if (part.empty() || part == "." || part == "..")
            return false;
    return true;
}

/** Adapt the application's platform preference directory to RMS roots.
 * Existing Reluva configuration and data remain where they are. Cache and
 * state can share that platform root; their RMS logical subpaths differ.
 * No fallback to the working directory and no directory creation here.
 */
inline Error contentStorageRootsFromPreference(const std::filesystem::path &preference, ContentStorageRoots &out) {
    auto root = preference;
    while (root.has_relative_path() && root.filename().empty())
        root = root.parent_path();
    if (!validContentStorageRoot(root))
        return Error::fail("Absolute platform preference directory required for content storage");
    out = {root, root, root, root};
    return Error::success();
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
    next.official = roots.data / "rms" / "official";
    next.addOns = roots.data / "rms" / "addons";
    next.captures = roots.data / "rms" / "captures";
    next.launches = roots.state / "rms" / "launches";
    next.packages = roots.data / "rms" / "packages";
    next.provenance = roots.config / "rms" / "provenance";
    next.signers = roots.config / "rms" / "signers.txt";
    out = std::move(next);
    return Error::success();
}

/** Derive isolated writable paths. Empty profile means explicit vanilla.
 * Temporary vanilla always uses a unique session root, never saved profile data.
 * Compatibility namespace is an engine-supplied canonical identifier.
 */
inline Error contentWritablePaths(const ContentStorageRoots &roots, std::string_view targetId,
                                  std::string_view profileId, std::string_view compatibility,
                                  std::string_view sessionId, bool temporaryVanilla, ContentWritablePaths &out) {
    ContentManagementPaths management;
    if (Error e = contentManagementPaths(roots, management))
        return e;
    if (!validLocalContentId(targetId) || (!profileId.empty() && !validLocalContentId(profileId)) ||
        !validContentId(compatibility) || !validContentName(compatibility) || compatibility.size() > 128 ||
        !validLocalContentId(sessionId))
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

/** Immutable source categories, including inactive registered installations. */
enum class ProtectedContentKind { kBaseGame, kOfficial, kRegisteredMod, kExternalLibrary };

struct ProtectedContentRoot {
    std::filesystem::path path;
    ProtectedContentKind kind;
};

/** Collect all registry copies, regardless of availability or activation. */
inline void appendRegisteredProtectedRoots(const LocalModRegistry &registry, std::vector<ProtectedContentRoot> &out) {
    for (const auto &record : registry.records())
        out.push_back({record.folder, ProtectedContentKind::kRegisteredMod});
}

namespace content_storage_detail {

/** Observe every existing ancestor; reject links and non-directory entries.
 * Missing suffix components are allowed but are never created here.
 */
inline Error observeDirectory(const std::filesystem::path &path, std::vector<std::filesystem::path> &existing) {
    if (!validContentStorageRoot(path))
        return Error::fail("Invalid storage boundary path");
    auto current = path.root_path();
    for (const auto &part : path.relative_path()) {
        current /= part;
        std::error_code ec;
#if defined(_WIN32)
        const auto status = std::filesystem::symlink_status(std::filesystem::path(contentWindowsPath(current)), ec);
#else
        const auto status = std::filesystem::symlink_status(current, ec);
#endif
        if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status)))
            break;
        if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(current, status))
            return Error::fail("Unsafe or inaccessible storage boundary ancestor");
        existing.push_back(current);
    }
    return Error::success();
}

/** Observe the physical identity of an existing plain directory. */
inline Error directoryIdentity(const std::filesystem::path &path, std::pair<uint64_t, uint64_t> &out) {
    std::vector<std::filesystem::path> existing;
    if (Error e = observeDirectory(path, existing))
        return e;
    if (existing.empty() || existing.back() != path)
        return Error::fail("Save destination reservation disappeared");
#if defined(_WIN32)
    const HANDLE handle = CreateFileW(contentWindowsPath(path).c_str(), FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return Error::fail("Cannot observe save reservation identity");
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(handle, &info) != 0;
    const bool closed = CloseHandle(handle) != 0;
    const uint64_t index = (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
    if (!ok || !closed || !index || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
        return Error::fail("Unsafe save reservation identity");
    out = {info.dwVolumeSerialNumber, index};
#else
    struct stat info {};
    if (::lstat(path.c_str(), &info) != 0 || !S_ISDIR(info.st_mode) || !info.st_ino)
        return Error::fail("Cannot observe save reservation identity");
    out = {static_cast<uint64_t>(info.st_dev), static_cast<uint64_t>(info.st_ino)};
#endif
    return Error::success();
}

/** Compare ASCII case conservatively on macOS, including missing suffixes.
 * Existing aliases are additionally checked by physical identity below.
 * This does not establish equivalence for every Unicode filesystem spelling.
 */
inline bool prefix(const std::filesystem::path &parent, const std::filesystem::path &child) {
    auto a = parent.begin();
    auto b = child.begin();
    for (; a != parent.end() && b != child.end(); ++a, ++b) {
#if defined(_WIN32)
        if (CompareStringOrdinal(a->c_str(), -1, b->c_str(), -1, TRUE) != CSTR_EQUAL)
            return false;
#elif defined(__APPLE__)
        const auto fold = [](std::filesystem::path::string_type name) {
            for (auto &c : name)
                if (c >= 'A' && c <= 'Z')
                    c = static_cast<char>(c - 'A' + 'a');
            return name;
        };
        if (fold(a->native()) != fold(b->native()))
            return false;
#else
        if (*a != *b)
            return false;
#endif
    }
    return a == parent.end();
}

/** Compare existing ancestors by physical identity as well as path spelling. */
inline Error overlap(const std::filesystem::path &a, const std::filesystem::path &b, bool &out) {
    std::vector<std::filesystem::path> aa;
    std::vector<std::filesystem::path> bb;
    if (Error e = observeDirectory(a, aa))
        return e;
    if (Error e = observeDirectory(b, bb))
        return e;
    out = prefix(a, b) || prefix(b, a);
    if (out)
        return Error::success();
    // Compare suffixes beneath equivalent existing ancestors. This also
    // handles a missing destination beneath an existing aliased directory.
    for (const auto &x : aa) {
        for (const auto &y : bb) {
            std::error_code ec;
#if defined(_WIN32)
            const bool same = std::filesystem::equivalent(std::filesystem::path(contentWindowsPath(x)),
                                                          std::filesystem::path(contentWindowsPath(y)), ec);
#else
            const bool same = std::filesystem::equivalent(x, y, ec);
#endif
            if (ec)
                return Error::fail("Cannot verify physical storage boundary");
            if (!same)
                continue;
            const auto ax = a.lexically_relative(x);
            const auto by = b.lexically_relative(y);
            if (ax.empty() || by.empty())
                return Error::fail("Cannot compare storage suffixes");
            if (ax == "." || by == "." || prefix(ax, by) || prefix(by, ax)) {
                out = true;
                return Error::success();
            }
        }
    }
    return Error::success();
}

} // namespace content_storage_detail

/** Validate a proposed writable directory against every protected source.
 * The caller supplies the complete inventory, including external libraries.
 * This is an observation, not a race-proof write authorization.
 */
inline Error validateContentWriteBoundary(const std::filesystem::path &writable,
                                          const std::vector<ProtectedContentRoot> &sources) {
    std::vector<std::filesystem::path> existing;
    if (Error e = content_storage_detail::observeDirectory(writable, existing))
        return e;
    for (const auto &source : sources) {
        bool overlaps = false;
        if (Error e = content_storage_detail::overlap(writable, source.path, overlaps))
            return e;
        if (overlaps)
            return Error::fail("Writable storage overlaps protected content");
    }
    return Error::success();
}

/** Storage lifetime is independent of profile activation or deletion. */
enum class ContentStorageLifetime { kPersistent, kRebuildable, kSession };

/** Explicit directory purpose and corresponding cleanup policy. */
enum class ContentStoragePurpose { kSaves, kSettings, kRedirected, kCache, kSession };

inline ContentStorageLifetime contentStorageLifetime(ContentStoragePurpose purpose, bool temporaryVanilla) {
    if (temporaryVanilla || purpose == ContentStoragePurpose::kSession)
        return ContentStorageLifetime::kSession;
    if (purpose == ContentStoragePurpose::kCache)
        return ContentStorageLifetime::kRebuildable;
    return ContentStorageLifetime::kPersistent;
}

/** Validate all writable destinations before any preparation.
 * A temporary session owns its four child directories; persistent
 * destinations must be disjoint from one another and from the session.
 */
inline Error validateContentWritablePaths(const ContentWritablePaths &paths, bool temporaryVanilla,
                                          const std::vector<ProtectedContentRoot> &sources) {
    const std::vector<std::filesystem::path> dirs{paths.saves, paths.settings, paths.redirected, paths.cache,
                                                  paths.session};
    for (const auto &dir : dirs)
        if (Error e = validateContentWriteBoundary(dir, sources))
            return e;
    for (size_t i = 0; i < dirs.size(); ++i) {
        if (temporaryVanilla && i < 4) {
            constexpr const char *kNames[] = {"saves", "settings", "redirected", "cache"};
            if (dirs[i] != paths.session / kNames[i])
                return Error::fail("Temporary writable directory does not match its session purpose");
        }
        for (size_t j = i + 1; j < dirs.size(); ++j) {
            if (temporaryVanilla && j == 4)
                continue;
            bool overlaps = false;
            if (Error e = content_storage_detail::overlap(dirs[i], dirs[j], overlaps))
                return e;
            if (overlaps)
                return Error::fail("Writable content directories overlap");
        }
    }
    return Error::success();
}

/** Prepare missing directories one component at a time, rechecking each
 * ancestor and protected boundary. No existing files are removed.
 * On failure, empty directories already created may remain.
 * Concurrent hostile filesystem mutation requires stronger runtime controls.
 */
inline Error prepareContentWritablePaths(const ContentWritablePaths &paths, bool temporaryVanilla,
                                         const std::vector<ProtectedContentRoot> &sources) {
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return e;
    const std::vector<std::filesystem::path> dirs{paths.session, paths.saves, paths.settings, paths.redirected,
                                                  paths.cache};
    for (const auto &dir : dirs) {
        if (Error e = validateContentWriteBoundary(dir, sources))
            return e;
        auto current = dir.root_path();
        for (const auto &part : dir.relative_path()) {
            current /= part;
            std::error_code ec;
#if defined(_WIN32)
            const auto native = std::filesystem::path(contentWindowsPath(current));
#else
            const auto &native = current;
#endif
            auto status = std::filesystem::symlink_status(native, ec);
            if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
                // Creating a missing ancestor must not create a registered
                // missing source directory or an ancestor of one.
                if (Error e = validateContentWriteBoundary(current, sources))
                    return e;
                ec.clear();
                std::filesystem::create_directory(native, ec);
                if (ec)
                    return Error::fail("Cannot create content writable directory");
                status = std::filesystem::symlink_status(native, ec);
            }
            if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(current, status))
                return Error::fail("Unsafe content writable directory");
        }
        if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
            return e;
    }
    return Error::success();
}

/** Inspect persistent profile storage without authorizing deletion.
 * A missing directory is evidence of absence, never a reason to create it.
 */
struct ContentRetentionEntry {
    ContentStoragePurpose purpose;
    std::filesystem::path path;
    bool exists = false;
    std::pair<uint64_t, uint64_t> identity{};
    bool operator==(const ContentRetentionEntry &) const = default;
};

struct ContentRetentionObservation {
    std::string targetId;
    std::string profileId;
    std::string compatibility;
    std::vector<ContentRetentionEntry> entries;
    bool operator==(const ContentRetentionObservation &) const = default;
};

/** Retention is independent of profile configuration deletion or selection.
 * Caller supplies all protected sources and excludes concurrent writers.
 */
inline Error inspectContentRetention(const ContentStorageRoots &roots, std::string_view targetId,
                                     std::string_view profileId, std::string_view compatibility,
                                     const std::vector<ProtectedContentRoot> &sources,
                                     ContentRetentionObservation &out) {
    ContentWritablePaths paths;
    if (Error e = contentWritablePaths(roots, targetId, profileId, compatibility, std::string(32, '0'), false, paths))
        return e;
    if (Error e = validateContentWritablePaths(paths, false, sources))
        return e;
    ContentRetentionObservation next{std::string(targetId), std::string(profileId), std::string(compatibility), {}};
    for (const auto &[purpose, path] : {std::pair{ContentStoragePurpose::kSaves, paths.saves},
                                        std::pair{ContentStoragePurpose::kSettings, paths.settings},
                                        std::pair{ContentStoragePurpose::kRedirected, paths.redirected}}) {
        ContentRetentionEntry entry{purpose, path};
        std::vector<std::filesystem::path> observed;
        if (Error e = content_storage_detail::observeDirectory(path, observed))
            return e;
        entry.exists = !observed.empty() && observed.back() == path;
        if (entry.exists)
            if (Error e = content_storage_detail::directoryIdentity(path, entry.identity))
                return e;
        next.entries.push_back(std::move(entry));
    }
    out = std::move(next);
    return Error::success();
}

/** Confirm a reviewed keep-data decision, without modifying any files.
 * This does not certify unchanged file contents or authorize deletion.
 */
inline Error confirmContentRetention(const ContentStorageRoots &roots, const ContentRetentionObservation &expected,
                                     const std::vector<ProtectedContentRoot> &sources) {
    ContentRetentionObservation current;
    if (Error e = inspectContentRetention(roots, expected.targetId, expected.profileId, expected.compatibility, sources,
                                          current))
        return e;
    if (current != expected)
        return Error::fail("Persistent storage changed since retention inspection");
    return Error::success();
}

/** A separate reviewed deletion request for one persistent save namespace.
 * The result is an eligibility observation only, never permission to
 * recursively delete or follow links. Engine/session authority is required.
 */
inline Error inspectContentSaveDeletion(const ContentStorageRoots &roots, const ContentRetentionObservation &expected,
                                        bool explicitlyConfirmed, bool sessionEnded,
                                        const std::vector<ProtectedContentRoot> &sources, ContentRetentionEntry &out) {
    if (!explicitlyConfirmed || !sessionEnded || expected.profileId.empty())
        return Error::fail("Persistent save deletion requires explicit confirmation and an inactive named profile");
    if (Error e = confirmContentRetention(roots, expected, sources))
        return e;
    const auto entry = std::find_if(expected.entries.begin(), expected.entries.end(),
                                    [](const auto &item) { return item.purpose == ContentStoragePurpose::kSaves; });
    if (entry == expected.entries.end() || !entry->exists)
        return Error::fail("No inspected persistent save directory to delete");
    out = *entry;
    return Error::success();
}

/** Require current target authority and retired profile evidence before
 * exposing a persistent save deletion candidate. No data is removed.
 * The caller coordinates storage writers and active engine sessions.
 */
inline Error inspectRetiredProfileSaveDeletion(const Config &config, const std::string &target,
                                               const ContentStorageRoots &roots,
                                               const ContentRetentionObservation &expected, bool explicitlyConfirmed,
                                               bool sessionEnded, const std::vector<ProtectedContentRoot> &sources,
                                               ContentRetentionEntry &out) {
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    if (config.get(target, "content.target_id") != expected.targetId || !validLocalContentId(expected.profileId))
        return Error::fail("Save retention does not belong to the target");
    ContentManagementPaths management;
    if (Error e = contentManagementPaths(roots, management))
        return e;
    ConfigOperationLock lifecycle;
    if (Error e = acquireContentTargetLock(management.profiles, expected.targetId, lifecycle))
        return e;
    std::vector<ContentProfileInventoryEntry> inventory;
    if (Error e = inspectContentProfileInventory(config, target, management.profiles, inventory))
        return e;
    const auto profile = std::find_if(inventory.begin(), inventory.end(),
                                      [&](const auto &entry) { return entry.profile.profileId == expected.profileId; });
    if (profile == inventory.end() || !profile->primaryUsable || profile->state != ContentProfileLifecycle::kRetired)
        return Error::fail("Current retired profile required for save deletion review");
    ContentRetentionEntry next{};
    if (Error e = inspectContentSaveDeletion(roots, expected, explicitlyConfirmed, sessionEnded, sources, next))
        return e;
    if (Error e = lifecycle.check())
        return e;
    if (Error e = config.checkRecoverableSnapshot())
        return e;
    out = std::move(next);
    return Error::success();
}

/** Explicit cleanup eligibility, not permission to recursively delete files. */
inline Error validateContentCleanup(const ContentWritablePaths &paths, ContentStoragePurpose purpose,
                                    bool temporaryVanilla, bool sessionEnded,
                                    const std::vector<ProtectedContentRoot> &sources, std::filesystem::path &out) {
    if (contentStorageLifetime(purpose, temporaryVanilla) == ContentStorageLifetime::kPersistent)
        return Error::fail("Persistent content requires a separate retention decision");
    if (!sessionEnded)
        return Error::fail("Storage cannot be cleaned while a session may use it");
    if (Error e = validateContentWritablePaths(paths, temporaryVanilla, sources))
        return e;
    // Only whole temporary sessions or rebuildable persistent caches are
    // eligible. Never expose an individual temporary save as a cleanup root.
    if (temporaryVanilla || purpose == ContentStoragePurpose::kSession)
        out = paths.session;
    else if (purpose == ContentStoragePurpose::kCache)
        out = paths.cache;
    else
        return Error::fail("Unsupported cleanup purpose");
    return Error::success();
}

/** Check a non-destructive save-copy proposal. The engine performs format
 * validation and copying separately; this contract never overwrites data.
 */
inline Error validateContentSaveCopy(const std::filesystem::path &source, const std::filesystem::path &destination,
                                     const std::vector<ProtectedContentRoot> &sources) {
    std::vector<std::filesystem::path> observed;
    if (Error e = content_storage_detail::observeDirectory(source, observed))
        return e;
    if (observed.empty() || observed.back() != source)
        return Error::fail("Save copy source must exist");
    if (Error e = validateContentWriteBoundary(destination, sources))
        return e;
    bool overlaps = false;
    if (Error e = content_storage_detail::overlap(source, destination, overlaps))
        return e;
    if (overlaps)
        return Error::fail("Save copy source and destination overlap");
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(destination, ec);
    if (ec == std::errc::no_such_file_or_directory)
        return Error::success();
    if (ec)
        return Error::fail("Cannot inspect save copy destination");
    if (std::filesystem::exists(status))
        return Error::fail("Save copy destination already exists");
    return Error::success();
}

/** Engine-selected save files; common code does not infer save formats. */
struct ContentSaveCopyEntry {
    std::filesystem::path relative;
    std::vector<uint8_t> bytes;
};

/** A save path is a sequence of portable single components. On POSIX
 * a literal backslash in a filename must not become a separator on Windows.
 */
inline bool validContentSaveRelativePath(const std::filesystem::path &relative) {
    if (relative.empty() || relative.has_root_path())
        return false;
    size_t depth = 0;
    size_t bytes = 0;
    for (const auto &part : relative) {
        const auto raw = part.u8string();
        if (++depth > 32 || raw.size() > 255 || raw.size() + 1 > 4096 - bytes)
            return false;
        bytes += raw.size() + 1;
        const std::string name(raw.begin(), raw.end());
        if (name.find_first_of("/\\") != std::string::npos || !validContentName(name))
            return false;
    }
    return true;
}

namespace content_storage_detail {

// Use portable ASCII case equivalence even on case-sensitive hosts.
// Reject inconsistent directory spelling as well as file collisions.
class SavePathIndex {
public:
    Error add(const std::filesystem::path &relative) {
        if (!validContentSaveRelativePath(relative))
            return Error::fail("Invalid relative save path");
        std::string key;
        std::filesystem::path spelling;
        for (auto it = relative.begin(); it != relative.end(); ++it) {
            const auto raw = it->u8string();
            key += '/';
            for (const auto c : raw)
                key += static_cast<char>(c >= u8'A' && c <= u8'Z' ? c - u8'A' + u8'a' : c);
            spelling /= *it;
            const bool file = std::next(it) == relative.end();
            const auto found = _entries.find(key);
            if (found != _entries.end()) {
                if (file || found->second.file || found->second.spelling != spelling)
                    return Error::fail("Overlapping or inconsistently spelled save paths");
                continue;
            }
            if (_entries.size() >= 65536)
                return Error::fail("Save migration exceeds path inventory limit");
            _entries.emplace(key, Entry{spelling, file});
        }
        return Error::success();
    }

private:
    struct Entry {
        std::filesystem::path spelling;
        bool file;
    };
    std::map<std::string, Entry> _entries;
};

} // namespace content_storage_detail

/** A bounded, non-destructive save migration observation.
 * The engine supplies the explicit file list and validates/transforms the
 * resulting bytes. No destination is created and no source is modified.
 */
inline Error inspectContentSaveCopy(const std::filesystem::path &source, const std::filesystem::path &destination,
                                    const std::vector<ProtectedContentRoot> &sources,
                                    const std::vector<std::filesystem::path> &files, uint64_t byteLimit,
                                    std::vector<ContentSaveCopyEntry> &out) {
    if (Error e = validateContentSaveCopy(source, destination, sources))
        return e;
    if (files.empty() || files.size() > 10000 || byteLimit == 0)
        return Error::fail("Invalid save migration bounds");
    content_storage_detail::SavePathIndex index;
    for (const auto &relative : files)
        if (Error e = index.add(relative))
            return e;
    std::vector<ContentSaveCopyEntry> next;
    uint64_t remaining = byteLimit;
    for (const auto &relative : files) {
        const auto path = source / relative;
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(path, ec);
        if (ec || !plainContentFile(path, status))
            return Error::fail("Unsafe save migration source file");
        ContentSaveCopyEntry entry;
        entry.relative = relative;
        if (Error e = readContentFile(path, remaining, entry.bytes))
            return e;
        remaining -= entry.bytes.size();
        next.push_back(std::move(entry));
    }
    if (Error e = validateContentSaveCopy(source, destination, sources))
        return e;
    out = std::move(next);
    return Error::success();
}

/** Revalidate an engine-reviewed copy observation immediately before a
 * separate publication operation. The caller must coordinate writers.
 */
inline Error recheckContentSaveCopy(const std::filesystem::path &source, const std::filesystem::path &destination,
                                    const std::vector<ProtectedContentRoot> &sources,
                                    const std::vector<ContentSaveCopyEntry> &expected, uint64_t byteLimit) {
    std::vector<std::filesystem::path> files;
    for (const auto &entry : expected)
        files.push_back(entry.relative);
    std::vector<ContentSaveCopyEntry> current;
    if (Error e = inspectContentSaveCopy(source, destination, sources, files, byteLimit, current))
        return e;
    for (size_t i = 0; i < current.size(); ++i)
        if (current[i].bytes != expected[i].bytes)
            return Error::fail("Save migration source changed; inspect again");
    return Error::success();
}

/** Explicit engine review of an observed save set. The transformed bytes
 * are staged in memory only; no filesystem publication is implied.
 */
using ContentSaveMigrationAdapter =
    std::function<Error(const std::vector<ContentSaveCopyEntry> &, std::vector<ContentSaveCopyEntry> &)>;

/** Validate an engine migration result against destination path and byte
 * constraints. The adapter cannot select a different destination root.
 */
inline Error prepareContentSaveMigration(const std::filesystem::path &source, const std::filesystem::path &destination,
                                         const std::vector<ProtectedContentRoot> &sources,
                                         const std::vector<ContentSaveCopyEntry> &observed, uint64_t byteLimit,
                                         const ContentSaveMigrationAdapter &adapter,
                                         std::vector<ContentSaveCopyEntry> &out) {
    if (!adapter || !byteLimit)
        return Error::fail("Explicit save migration adapter and byte limit required");
    if (Error e = recheckContentSaveCopy(source, destination, sources, observed, byteLimit))
        return e;
    std::vector<ContentSaveCopyEntry> next;
    if (Error e = adapter(observed, next))
        return e;
    if (next.empty() || next.size() > 10000)
        return Error::fail("Invalid engine migration result count");
    content_storage_detail::SavePathIndex index;
    uint64_t remaining = byteLimit;
    for (const auto &entry : next) {
        if (Error e = index.add(entry.relative))
            return e;
        if (entry.bytes.size() > remaining)
            return Error::fail("Engine migration exceeds byte budget");
        remaining -= entry.bytes.size();
    }
    if (Error e = recheckContentSaveCopy(source, destination, sources, observed, byteLimit))
        return e;
    out = std::move(next);
    return Error::success();
}

/** Read-only recovery observations; matching output is not a completion receipt. */
enum class ContentSaveInspectionState { kAbsent, kPartial, kMatching, kDivergent };

struct ContentSaveInspection {
    ContentSaveInspectionState state = ContentSaveInspectionState::kAbsent;
    std::vector<std::filesystem::path> matching;
    std::vector<std::filesystem::path> missing;
    std::vector<std::filesystem::path> changed;
    std::vector<std::filesystem::path> unexpected;
};

/** Inspect bounded migration evidence without deleting, adopting or repairing
 * output. Unsafe or inaccessible entries prevent a successful observation.
 * The caller must coordinate writers and retain the reviewed byte inventory.
 */
inline Error inspectSaveMigrationEvidence(const std::filesystem::path &destination,
                                          const std::vector<ProtectedContentRoot> &sources,
                                          const std::vector<ContentSaveCopyEntry> &expected, uint64_t byteLimit,
                                          ContentSaveInspection &out) {
    if (Error e = validateContentWriteBoundary(destination, sources))
        return e;
    if (expected.empty() || expected.size() > 10000 || byteLimit == 0)
        return Error::fail("Invalid migration completion observation bounds");
    std::map<std::filesystem::path, const ContentSaveCopyEntry *> pending;
    std::set<std::filesystem::path> directories;
    content_storage_detail::SavePathIndex index;
    uint64_t expectedRemaining = byteLimit;
    for (const auto &entry : expected) {
        if (Error e = index.add(entry.relative))
            return e;
        if (entry.bytes.size() > expectedRemaining)
            return Error::fail("Migration observation exceeds byte budget");
        expectedRemaining -= entry.bytes.size();
        pending.emplace(entry.relative, &entry);
        for (auto parent = entry.relative.parent_path(); !parent.empty(); parent = parent.parent_path())
            directories.insert(parent);
    }
    ContentSaveInspection next;
    std::error_code ec;
    const auto rootStatus = std::filesystem::symlink_status(destination, ec);
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(rootStatus))) {
        for (const auto &[path, entry] : pending)
            next.missing.push_back(path);
        out = std::move(next);
        return Error::success();
    }
    if (ec || !std::filesystem::is_directory(rootStatus) || !plainContentEntry(destination, rootStatus))
        return Error::fail("Unsafe migration observation root");
    std::pair<uint64_t, uint64_t> identity;
    if (Error e = content_storage_detail::directoryIdentity(destination, identity))
        return e;
    std::filesystem::recursive_directory_iterator it(destination, ec);
    std::filesystem::recursive_directory_iterator end;
    if (ec)
        return Error::fail("Cannot enumerate published migration");
    size_t scanned = 0;
    for (; it != end; it.increment(ec)) {
        if (ec || ++scanned > 65536)
            return Error::fail("Cannot enumerate migration within entry limit");
        const auto relative = it->path().lexically_relative(destination);
        if (!validContentSaveRelativePath(relative))
            return Error::fail("Unsafe migration observation path");
        const auto status = it->symlink_status(ec);
        if (ec || !plainContentEntry(it->path(), status))
            return Error::fail("Unsafe published migration entry");
        if (std::filesystem::is_directory(status)) {
            if (!directories.erase(relative)) {
                next.unexpected.push_back(relative);
                it.disable_recursion_pending();
            }
            continue;
        }
        if (!plainContentFile(it->path(), status))
            return Error::fail("Unsafe published migration file");
        const auto entry = pending.find(relative);
        if (entry == pending.end()) {
            next.unexpected.push_back(relative);
            continue;
        }
        const auto size = std::filesystem::file_size(it->path(), ec);
        if (ec)
            return Error::fail("Cannot inspect migration file size");
        if (size != entry->second->bytes.size()) {
            next.changed.push_back(relative);
        } else {
            std::vector<uint8_t> actual;
            if (Error e = readContentFile(it->path(), size, actual))
                return e;
            if (actual == entry->second->bytes)
                next.matching.push_back(relative);
            else
                next.changed.push_back(relative);
        }
        pending.erase(entry);
    }
    if (ec)
        return Error::fail("Incomplete migration enumeration");
    for (const auto &[path, entry] : pending)
        next.missing.push_back(path);
    if (Error e = validateContentWriteBoundary(destination, sources))
        return e;
    std::pair<uint64_t, uint64_t> current;
    if (Error e = content_storage_detail::directoryIdentity(destination, current))
        return e;
    if (current != identity)
        return Error::fail("Migration observation root changed");
    if (!next.changed.empty() || !next.unexpected.empty())
        next.state = ContentSaveInspectionState::kDivergent;
    else if (!next.missing.empty() || !directories.empty())
        next.state = ContentSaveInspectionState::kPartial;
    else
        next.state = ContentSaveInspectionState::kMatching;
    for (auto *entries : {&next.matching, &next.missing, &next.changed, &next.unexpected})
        std::sort(entries->begin(), entries->end());
    out = std::move(next);
    return Error::success();
}

/** Require exact reviewed output; does not prove durable completion. */
inline Error inspectPublishedSaveMigration(const std::filesystem::path &destination,
                                           const std::vector<ProtectedContentRoot> &sources,
                                           const std::vector<ContentSaveCopyEntry> &expected, uint64_t byteLimit) {
    ContentSaveInspection observation;
    if (Error e = inspectSaveMigrationEvidence(destination, sources, expected, byteLimit, observation))
        return e;
    if (observation.state != ContentSaveInspectionState::kMatching)
        return Error::fail("Migration output is absent, incomplete or divergent");
    return Error::success();
}

/** Optional local completion evidence, outside the migrated save tree.
 * The caller supplies a trusted management directory and a fresh operation ID.
 */
struct ContentSaveReceipt {
    std::filesystem::path path;
    std::string operationId;
};

namespace content_storage_detail {

// Store exact bytes rather than treating a weak digest as identity evidence.
// The separate evidence budget leaves room for hexadecimal encoding and INI
// framing within the managed receipt limit. Format v1 remains unchanged.
inline Error encodeSaveReceipt(const ContentSaveReceipt &receipt, const std::filesystem::path &source,
                               const std::filesystem::path &destination,
                               const std::vector<ContentSaveCopyEntry> &reviewed, std::string &out) {
    if (!validLocalContentId(receipt.operationId) || reviewed.empty() || reviewed.size() > 10000)
        return Error::fail("Invalid save completion receipt request");
    constexpr size_t kLimit = kSaveReceiptEvidenceLimit;
    std::string next = "reluva-save-completion-v1\n";
    const auto append = [&](std::string_view value) {
        if (value.size() > kLimit || next.size() > kLimit - value.size() || kLimit - next.size() - value.size() < 32)
            return false;
        next += std::to_string(value.size()) + ":";
        next.append(value);
        return true;
    };
    const auto appendPath = [&](const std::filesystem::path &path) {
        const auto raw = path.u8string();
        return append(std::string(raw.begin(), raw.end()));
    };
    if (!append(receipt.operationId) || !appendPath(source) || !appendPath(destination) ||
        !append(std::to_string(reviewed.size())))
        return Error::fail("Save completion receipt exceeds resource limit");
    SavePathIndex index;
    for (const auto &entry : reviewed) {
        if (Error e = index.add(entry.relative))
            return e;
        const std::string_view bytes =
            entry.bytes.empty()
                ? std::string_view{}
                : std::string_view(reinterpret_cast<const char *>(entry.bytes.data()), entry.bytes.size());
        if (!appendPath(entry.relative) || !append(bytes))
            return Error::fail("Save completion receipt exceeds resource limit");
    }
    out = std::move(next);
    return Error::success();
}

inline Error checkReceiptLocation(const ContentSaveReceipt &receipt, const std::filesystem::path &source,
                                  const std::filesystem::path &destination,
                                  const std::vector<ProtectedContentRoot> &sources) {
    if (!validContentStorageRoot(receipt.path) ||
        receipt.path.filename() != std::filesystem::path(receipt.operationId + ".ini"))
        return Error::fail("Invalid save completion receipt location");
    const auto parent = receipt.path.parent_path();
    if (Error e = validateContentWriteBoundary(parent, sources))
        return e;
    std::vector<std::filesystem::path> existing;
    if (Error e = observeDirectory(parent, existing))
        return e;
    if (existing.empty() || existing.back() != parent)
        return Error::fail("Save completion receipt parent must exist");
    for (const auto &root : {source, destination}) {
        bool overlaps = false;
        if (Error e = overlap(parent, root, overlaps))
            return e;
        if (overlaps)
            return Error::fail("Save completion receipt overlaps save storage");
    }
    return Error::success();
}

inline std::string receiptHex(std::string_view bytes) {
    constexpr char kDigits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (unsigned char c : bytes) {
        result += kDigits[c >> 4];
        result += kDigits[c & 15];
    }
    return result;
}

} // namespace content_storage_detail

/** Reconcile an interrupted receipt transaction, never manufacture a receipt
 * from matching output alone. The caller retains the reviewed operation
 * and excludes competing writers throughout inspection and reconciliation.
 */
inline ConfigReconcileResult reconcileSaveCompletionReceipt(const ContentSaveReceipt &receipt,
                                                            const std::filesystem::path &source,
                                                            const std::filesystem::path &destination,
                                                            const std::vector<ProtectedContentRoot> &sources,
                                                            const std::vector<ContentSaveCopyEntry> &reviewed,
                                                            uint64_t byteLimit) {
    const auto blocked = [](Error error) {
        return ConfigReconcileResult{ConfigReconcileState::kBlocked, std::move(error)};
    };
    std::string evidence;
    if (Error e = content_storage_detail::encodeSaveReceipt(receipt, source, destination, reviewed, evidence))
        return blocked(std::move(e));
    if (Error e = content_storage_detail::checkReceiptLocation(receipt, source, destination, sources))
        return blocked(std::move(e));
    std::pair<uint64_t, uint64_t> identity;
    if (Error e = content_storage_detail::directoryIdentity(destination, identity))
        return blocked(std::move(e));
    if (Error e = inspectPublishedSaveMigration(destination, sources, reviewed, byteLimit))
        return blocked(std::move(e));
    const auto encoded = content_storage_detail::receiptHex(evidence);
    const auto validate = [&](const Config &file) -> Error {
        if (file.get("completion", "evidence") != encoded ||
            file.get("completion", "volume") != std::to_string(identity.first) ||
            file.get("completion", "object") != std::to_string(identity.second))
            return Error::fail("Receipt transaction does not match reviewed operation");
        std::pair<uint64_t, uint64_t> current;
        if (Error e = content_storage_detail::directoryIdentity(destination, current))
            return e;
        if (current != identity)
            return Error::fail("Receipt transaction destination identity changed");
        return inspectPublishedSaveMigration(destination, sources, reviewed, byteLimit);
    };
    return Config::reconcileSaveTransactionDetailed(receipt.path, kSaveReceiptIniLimit, IniValueEncoding::kManaged,
                                                    validate);
}

/** Verify a persisted receipt against exact reviewed bytes and current output.
 * This is local evidence, not authentication or permission to activate data.
 */
inline Error inspectSaveCompletionReceipt(const ContentSaveReceipt &receipt, const std::filesystem::path &source,
                                          const std::filesystem::path &destination,
                                          const std::vector<ProtectedContentRoot> &sources,
                                          const std::vector<ContentSaveCopyEntry> &reviewed, uint64_t byteLimit) {
    std::string evidence;
    if (Error e = content_storage_detail::encodeSaveReceipt(receipt, source, destination, reviewed, evidence))
        return e;
    if (Error e = content_storage_detail::checkReceiptLocation(receipt, source, destination, sources))
        return e;
    Config file;
    if (Error e = Config::checkNoPendingTransaction(receipt.path))
        return e;
    if (Error e = file.loadStrict(receipt.path, false, kSaveReceiptIniLimit, IniValueEncoding::kManaged))
        return e;
    if (Error e = file.checkRecoverableSnapshot())
        return e;
    std::pair<uint64_t, uint64_t> identity;
    if (Error e = content_storage_detail::directoryIdentity(destination, identity))
        return e;
    if (file.get("completion", "evidence") != content_storage_detail::receiptHex(evidence) ||
        file.get("completion", "volume") != std::to_string(identity.first) ||
        file.get("completion", "object") != std::to_string(identity.second))
        return Error::fail("Save completion receipt does not match reviewed operation");
    if (Error e = inspectPublishedSaveMigration(destination, sources, reviewed, byteLimit))
        return e;
    std::pair<uint64_t, uint64_t> current;
    if (Error e = content_storage_detail::directoryIdentity(destination, current))
        return e;
    if (current != identity)
        return Error::fail("Receipt destination changed during inspection");
    return file.checkRecoverableSnapshot();
}

namespace content_storage_detail {

#if defined(_WIN32)
/** Verify protected discretionary access on a newly created plain entry. */
inline bool privateSaveEntryMatches(const std::filesystem::path &path, bool directory,
                                    const PrivateContentSecurity &security) {
    const HANDLE handle = CreateFileW(contentWindowsPath(path).c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return false;
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileType(handle) == FILE_TYPE_DISK && GetFileInformationByHandle(handle, &info) &&
                    !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                    ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == directory &&
                    (directory || info.nNumberOfLinks == 1) && security.matches(handle);
    const bool closed = CloseHandle(handle) != 0;
    return ok && closed;
}
#endif

} // namespace content_storage_detail

/** Publication state distinguishes incomplete new data from a refused copy. */
enum class ContentSavePublicationState { kRefused, kIncomplete, kPublished };

/** Checkpoints for deterministic migration publication tests. */
enum class ContentSavePublicationPoint { kReserved, kBeforeFile, kAfterFile, kBeforeCompletion };
using ContentSavePublicationFault = std::function<bool(ContentSavePublicationPoint)>;

struct ContentSavePublicationResult {
    ContentSavePublicationState state;
    Error error;
};

/** Publish explicitly reviewed migration bytes into an exclusively created
 * destination directory. The parent must already exist. The caller must
 * exclude other writers and hostile mutation of the destination hierarchy.
 * Partial new files are retained for inspection, never silently deleted.
 */
inline ContentSavePublicationResult
publishContentSaveMigration(const std::filesystem::path &source, const std::filesystem::path &destination,
                            const std::vector<ProtectedContentRoot> &sources,
                            const std::vector<ContentSaveCopyEntry> &observed,
                            const std::vector<ContentSaveCopyEntry> &reviewed, uint64_t byteLimit,
                            const ContentSavePublicationFault &fault = {}, const ContentSaveReceipt *receipt = nullptr,
                            const ConfigSaveFault &receiptFault = {}) {
    const auto refused = [](Error e) {
        return ContentSavePublicationResult{ContentSavePublicationState::kRefused, std::move(e)};
    };
    const auto incomplete = [](Error e) {
        return ContentSavePublicationResult{ContentSavePublicationState::kIncomplete, std::move(e)};
    };
    std::vector<ContentSaveCopyEntry> checked;
    if (Error e = prepareContentSaveMigration(
            source, destination, sources, observed, byteLimit,
            [&](const auto &, auto &out) {
                out = reviewed;
                return Error::success();
            },
            checked))
        return refused(std::move(e));
    Config completion;
    std::string evidence;
    if (receiptFault && !receipt)
        return refused(Error::fail("Receipt fault requires a receipt"));
    if (receipt) {
        if (Error e = content_storage_detail::encodeSaveReceipt(*receipt, source, destination, checked, evidence))
            return refused(std::move(e));
        if (Error e = content_storage_detail::checkReceiptLocation(*receipt, source, destination, sources))
            return refused(std::move(e));
        if (Error e = Config::checkNoPendingTransaction(receipt->path))
            return refused(std::move(e));
        if (Error e = completion.loadStrict(receipt->path, true, kSaveReceiptIniLimit, IniValueEncoding::kManaged))
            return refused(std::move(e));
        if (completion.loadedFile())
            return refused(Error::fail("Save completion receipt already exists"));
    }
    std::vector<std::filesystem::path> ancestors;
    if (Error e = content_storage_detail::observeDirectory(destination.parent_path(), ancestors))
        return refused(std::move(e));
    if (ancestors.empty() || ancestors.back() != destination.parent_path())
        return refused(Error::fail("Save publication parent must exist"));
#if defined(_WIN32)
    PrivateContentSecurity security;
    if (!security.initialize())
        return refused(Error::fail("Cannot prepare private save output security"));
    if (!CreateDirectoryW(contentWindowsPath(destination).c_str(), security.attributes()))
        return refused(Error::fail("Cannot exclusively reserve save destination"));
    if (!content_storage_detail::privateSaveEntryMatches(destination, true, security))
        return incomplete(Error::fail("Cannot verify private save destination security"));
#else
    std::error_code ec;
    // Restrict permissions at creation, not merely after reservation.
    if (::mkdir(destination.c_str(), 0700) != 0)
        return refused(Error::fail("Cannot exclusively reserve save destination"));
    // Restore owner access if the process umask removed it.
    std::filesystem::permissions(destination, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace,
                                 ec);
    if (ec)
        return incomplete(Error::fail("Cannot restrict save destination permissions"));
#endif
    std::pair<uint64_t, uint64_t> reservation;
    if (Error e = content_storage_detail::directoryIdentity(destination, reservation))
        return incomplete(std::move(e));
    const auto checkReservation = [&]() -> Error {
        std::pair<uint64_t, uint64_t> current;
        if (Error e = content_storage_detail::directoryIdentity(destination, current))
            return e;
        if (current != reservation)
            return Error::fail("Save destination reservation identity changed");
#if defined(_WIN32)
        if (!content_storage_detail::privateSaveEntryMatches(destination, true, security))
            return Error::fail("Save destination access security changed");
#endif
        return Error::success();
    };
    std::map<std::filesystem::path, std::pair<uint64_t, uint64_t>> ownedParents;
    const auto checkParents = [&]() -> Error {
        if (Error e = checkReservation())
            return e;
        for (const auto &[path, identity] : ownedParents) {
            std::pair<uint64_t, uint64_t> current;
            if (Error e = content_storage_detail::directoryIdentity(path, current))
                return e;
            if (current != identity)
                return Error::fail("Save output parent identity changed");
#if defined(_WIN32)
            if (!content_storage_detail::privateSaveEntryMatches(path, true, security))
                return Error::fail("Save output parent access security changed");
#endif
        }
        return Error::success();
    };
    if (fault && fault(ContentSavePublicationPoint::kReserved))
        return incomplete(Error::fail("Injected save destination reservation interruption"));
    for (const auto &entry : checked) {
        if (fault && fault(ContentSavePublicationPoint::kBeforeFile))
            return incomplete(Error::fail("Injected save file publication interruption"));
        if (Error e = validateContentWriteBoundary(destination, sources))
            return incomplete(std::move(e));
        if (Error e = checkParents())
            return incomplete(std::move(e));
        const auto file = destination / entry.relative;
        auto parent = destination;
        for (const auto &part : entry.relative.parent_path()) {
            parent /= part;
            if (Error e = checkParents())
                return incomplete(std::move(e));
            if (Error e = validateContentWriteBoundary(parent, sources))
                return incomplete(std::move(e));
            if (ownedParents.contains(parent))
                continue;
#if defined(_WIN32)
            if (!CreateDirectoryW(contentWindowsPath(parent).c_str(), security.attributes()))
                return incomplete(Error::fail("Cannot exclusively create save output parent"));
            if (!content_storage_detail::privateSaveEntryMatches(parent, true, security))
                return incomplete(Error::fail("Cannot verify private save output parent"));
#else
            ec.clear();
            if (::mkdir(parent.c_str(), 0700) != 0)
                return incomplete(Error::fail("Cannot exclusively create save output parent"));
            std::filesystem::permissions(parent, std::filesystem::perms::owner_all,
                                         std::filesystem::perm_options::replace, ec);
            if (ec)
                return incomplete(Error::fail("Cannot restrict save output parent permissions"));
#endif
            std::pair<uint64_t, uint64_t> identity;
            if (Error e = content_storage_detail::directoryIdentity(parent, identity))
                return incomplete(std::move(e));
            ownedParents.emplace(parent, identity);
        }
        if (Error e = checkParents())
            return incomplete(std::move(e));
#if defined(_WIN32)
        const HANDLE handle = CreateFileW(contentWindowsPath(file).c_str(),
                                          GENERIC_WRITE | READ_CONTROL | FILE_READ_ATTRIBUTES, 0, security.attributes(),
                                          CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return incomplete(Error::fail("Cannot exclusively create private save output file"));
        bool written = security.matches(handle);
        size_t offset = 0;
        while (written && offset < entry.bytes.size()) {
            const auto chunk = static_cast<DWORD>(std::min<size_t>(entry.bytes.size() - offset, 65536));
            DWORD count = 0;
            written = WriteFile(handle, entry.bytes.data() + offset, chunk, &count, nullptr) != 0 && count == chunk;
            offset += count;
        }
        const bool synced = written && FlushFileBuffers(handle) != 0;
        const bool closed = CloseHandle(handle) != 0;
        if (!written || !synced || !closed || !content_storage_detail::privateSaveEntryMatches(file, false, security))
            return incomplete(Error::fail("Cannot write complete private save output"));
#else
        const int outputFd = ::open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
        if (outputFd >= 0 && ::fchmod(outputFd, 0600) != 0) {
            ::close(outputFd);
            return incomplete(Error::fail("Cannot restrict save output file permissions"));
        }
        auto *handle = outputFd < 0 ? nullptr : ::fdopen(outputFd, "wb");
        if (outputFd >= 0 && !handle)
            ::close(outputFd);
        if (!handle)
            return incomplete(Error::fail("Cannot exclusively create save output file"));
        const bool written =
            entry.bytes.empty() || std::fwrite(entry.bytes.data(), 1, entry.bytes.size(), handle) == entry.bytes.size();
        const bool synced = written && std::fflush(handle) == 0 && ::fsync(::fileno(handle)) == 0;
        const bool closed = std::fclose(handle) == 0;
        if (!written || !synced || !closed)
            return incomplete(Error::fail("Cannot write complete save output"));
#endif
        std::vector<uint8_t> actual;
        if (Error e = readContentFile(file, byteLimit, actual))
            return incomplete(std::move(e));
        if (actual != entry.bytes)
            return incomplete(Error::fail("Save output verification failed"));
        if (fault && fault(ContentSavePublicationPoint::kAfterFile))
            return incomplete(Error::fail("Injected save output verification interruption"));
    }
    if (Error e = checkParents())
        return incomplete(std::move(e));
    if (Error e = inspectPublishedSaveMigration(destination, sources, checked, byteLimit))
        return incomplete(std::move(e));
    if (fault && fault(ContentSavePublicationPoint::kBeforeCompletion))
        return incomplete(Error::fail("Injected save completion interruption"));
    if (Error e = checkParents())
        return incomplete(std::move(e));
    if (Error e = inspectPublishedSaveMigration(destination, sources, checked, byteLimit))
        return incomplete(std::move(e));
#if !defined(_WIN32)
    // Synchronize the directory entries bottom-up as well as the files.
    // The caller still owns exclusion of concurrent hierarchy mutation.
    std::set<std::filesystem::path> directories;
    directories.insert(destination);
    for (const auto &entry : checked) {
        auto parent = (destination / entry.relative).parent_path();
        while (parent != destination) {
            directories.insert(parent);
            parent = parent.parent_path();
        }
    }
    for (auto it = directories.rbegin(); it != directories.rend(); ++it) {
        const int fd = ::open(it->c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (fd < 0)
            return incomplete(Error::fail("Cannot open save output directory for synchronization"));
        const bool synced = ::fsync(fd) == 0;
        const bool closed = ::close(fd) == 0;
        if (!synced || !closed)
            return incomplete(Error::fail("Cannot synchronize save output directory"));
    }
    const int parent = ::open(destination.parent_path().c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (parent < 0)
        return incomplete(Error::fail("Cannot open save publication parent for synchronization"));
    const bool synced = ::fsync(parent) == 0;
    const bool closed = ::close(parent) == 0;
    if (!synced || !closed)
        return incomplete(Error::fail("Cannot synchronize save publication parent"));
#endif
    if (Error e = checkParents())
        return incomplete(std::move(e));
    if (Error e = inspectPublishedSaveMigration(destination, sources, checked, byteLimit))
        return incomplete(std::move(e));
    // The destination now exists; recheck source bytes without the absent
    // destination requirement used during preflight.
    for (const auto &input : observed) {
        std::vector<uint8_t> actual;
        if (Error e = readContentFile(source / input.relative, input.bytes.size(), actual))
            return incomplete(std::move(e));
        if (actual != input.bytes)
            return incomplete(Error::fail("Save migration source changed during publication"));
    }
    if (Error e = checkParents())
        return incomplete(std::move(e));
#if defined(_WIN32)
    for (const auto &entry : checked)
        if (!content_storage_detail::privateSaveEntryMatches(destination / entry.relative, false, security))
            return incomplete(Error::fail("Save output access security changed"));
#endif
    if (receipt) {
        if (Error e = content_storage_detail::checkReceiptLocation(*receipt, source, destination, sources))
            return incomplete(std::move(e));
        completion.set("completion", "evidence", content_storage_detail::receiptHex(evidence));
        completion.set("completion", "volume", std::to_string(reservation.first));
        completion.set("completion", "object", std::to_string(reservation.second));
        const auto saved = completion.saveRecoverableDetailed(receiptFault);
        if (saved.error)
            return incomplete(saved.error);
        if (Error e = inspectSaveCompletionReceipt(*receipt, source, destination, sources, checked, byteLimit))
            return incomplete(std::move(e));
    }
    return {ContentSavePublicationState::kPublished, Error::success()};
}

} // namespace reluva

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "common/config.h"

#include <filesystem>
#include <functional>
#include <string_view>

namespace reluva {

/** A random, opaque local identity, independent of names and paths. */
Error newContentIdentity(std::string &out);

/** Allocate a valid unused identity within a bounded number of attempts.
 * The occupancy callback may fail; output is unchanged on failure.
 * An optional generator allows deterministic collision regression tests.
 */
Error allocateContentIdentity(std::string &out,
                              const std::function<Error(std::string_view, bool &)> &occupied,
                              const std::function<Error(std::string &)> &generate = {});

/** Assign a target identity in memory if missing; reject ambiguous existing IDs. */
Error ensureContentTargetIdentity(Config &config, const std::string &target, std::string &out);

/** Last-known descriptive metadata, not compatibility evidence. */
struct LocalModMetadata {
    std::string displayName;
    std::string version;
    std::string folderName;
    std::string nativeName;
    bool operator==(const LocalModMetadata &) const = default;
};

/** One installed copy, not an author package identity. */
struct LocalModRecord {
    std::string id;
    std::string game;
    std::string packageId; // optional, not unique
    std::filesystem::path folder;
    // Explicit additional associations; game remains the installation game.
    std::vector<std::string> associatedGames;
    /** Association only, not a compatibility or enablement decision. */
    bool associatedWith(std::string_view gameId) const;
    LocalModMetadata metadata;
    bool operator==(const LocalModRecord &) const = default;
};

/** Current folder evidence, not a persistent identity or authorization. */
enum class LocalModFolderState {
    kAvailable,
    kMissing,
    kUnsafe,
    kUnknown
};

/** A fresh per-record filesystem observation. */
struct LocalModFolderDiagnostic {
    std::string id;
    LocalModFolderState state = LocalModFolderState::kUnknown;
    std::string message;
};

/** A validated registry backup and its exact recovery observation. */
class LocalModRecovery {
public:
    const std::vector<LocalModRecord> &records() const { return _records; }

private:
    friend class LocalModRegistry;
    std::filesystem::path _path;
    Config _snapshot;
    std::vector<LocalModRecord> _records;
};

/**
 * External local registry. Missing folders retain their identity.
 * Callers supply a trusted management directory. Recoverable saves
 * detect cooperating writers and stale snapshots.
 */
class LocalModRegistry {
public:
    /** Load a registry, or initialize an empty one if absent. */
    Error load(const std::filesystem::path &path);
    /** Save the registry by atomic replacement. */
    Error save();
    /** Detailed save outcome; snapshot changes only on committed publication. */
    ConfigSaveResult saveDetailed(ConfigSaveFault fault = {});
    /** Inspect an unusable registry generation for explicit quarantine. */
    /** Reconcile only domain-valid registry generations. */
    static ConfigReconcileResult reconcile(const std::filesystem::path &path);
    static Error inspectQuarantine(const std::filesystem::path &path, ConfigRecoveryFile which,
                                   ConfigQuarantine &out);
    /** Explicitly restore a validated previous registry generation. */
    Error recover(const std::filesystem::path &path);
    /** Inspect without changing the registry or its saved primary. */
    static Error inspectRecovery(const std::filesystem::path &path, LocalModRecovery &out);
    /** Restore only the inspected generation; success consumes the observation. */
    Error confirmRecovery(LocalModRecovery &inspection);
    /** Optionally preserve observed primary bytes before restoration. */
    Error confirmRecovery(LocalModRecovery &inspection, bool preservePrimary,
                          std::filesystem::path &preservedPath);
    /** Detailed recovery outcome; registry snapshot changes only on committed restore. */
    ConfigRecoveryResult confirmRecoveryDetailed(LocalModRecovery &inspection, bool preservePrimary,
                                                 ConfigSaveFault fault = {});
    /** All records, including currently missing installations. */
    const std::vector<LocalModRecord> &records() const { return _records; }
    /** Inspect each registered folder without changing the registry. */
    std::vector<LocalModFolderDiagnostic> folderDiagnostics() const;
    /** Register an existing folder or reuse its existing local ID. */
    Error registerFolder(std::string_view game, const std::filesystem::path &folder,
                         std::string_view packageId, std::string &out);
    /** Stage an explicit additional game association without copying or enabling content. */
    Error associateGame(std::string_view id, std::string_view game);
    /** Stage metadata changes only against the inspected record; package changes require confirmation. */
    Error reconcileMetadata(const LocalModRecord &expected, std::string_view packageId,
                            const LocalModMetadata &metadata, bool confirmPackageChange);
    /** Explicitly reconcile a missing folder with a new existing folder. */
    Error relocate(std::string_view id, const std::filesystem::path &folder);

private:
    std::filesystem::path _path;
    Config _snapshot;
    std::vector<LocalModRecord> _records;
};

} // namespace reluva

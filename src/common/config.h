// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "common/content_limits.h"
#include "common/input_actions.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace reluva {

/**
 * Reluva's INI-style settings file (reluva.ini). The `[reluva]` section holds
 * global settings, and the settings for every game; `[engine:<id>]` sections
 * hold the settings for one engine's games; every other section is a game
 * target (one installed game the user added), with its own settings. A
 * game's settings are all three merged, the most specific one set winning
 * (settingsFor).
 */
/** Nonblocking cooperating operation lock, independent of per-file save locks.
 * A lock file is persistent evidence; releasing a lock never deletes it.
 * Acquire once per outer operation, not again in nested persistence helpers.
 */
class ConfigOperationLock {
public:
    ConfigOperationLock();
    ~ConfigOperationLock();
    ConfigOperationLock(const ConfigOperationLock &) = delete;
    ConfigOperationLock &operator=(const ConfigOperationLock &) = delete;
    Error acquire(const std::filesystem::path &anchor);
    Error check() const;

private:
    struct State;
    std::unique_ptr<State> _state;
};

/** Managed value encoding; legacy main INI remains plain. */
enum class IniValueEncoding { kPlain, kManaged };

/** Publication status; an incomplete operation must be reconciled before retry. */
enum class ConfigSaveState { kCommitted, kFailed, kRecoveryRequired, kUncertain };

/** Recoverable save outcome, including whether publication is known. */
struct ConfigSaveResult {
    ConfigSaveState state;
    Error error;
};

/** Deterministic operation checkpoints for synthetic persistence tests. */
enum class ConfigSavePoint {
    kSerialize,
    kIntent,
    kPrimary,
    kBackup,
    kFinalize,
    kCreateTemporary,
    kWriteTemporary,
    kSyncTemporary,
    kReadbackTemporary,
    kReplaceDestination,
    kSyncDirectory,
    kPartialTemporaryWrite,
    kPreserveCreate,
    kPreservePartialWrite,
    kPreserveSync,
    kPreserveReadback,
    kPreserveDirectorySync,
    kApplyPermissions
};

/** Optional per-operation failure injection; null in ordinary callers. */
using ConfigSaveFault = std::function<bool(ConfigSavePoint)>;

/** Result of inspecting and reconciling a pending publication. */
enum class ConfigReconcileState { kNoTransaction, kAbandoned, kCompleted, kBlocked, kUncertain };

struct ConfigReconcileResult {
    ConfigReconcileState state;
    Error error;
};

/** Which managed generation an exceptional recovery operation targets. */
enum class ConfigRecoveryFile { kPrimary, kPrevious };

/** Preservation is independent of the outcome of the primary operation. */
enum class ConfigPreservationState { kNone, kIncomplete, kVerified, kUncertain };

struct ConfigRecoveryResult {
    ConfigSaveState state;
    Error error;
    std::filesystem::path preservedPath;
    ConfigPreservationState preservation = ConfigPreservationState::kNone;
};

class Config;

/** Domain validation for recovery. An error means the generation is unusable. */
using ConfigDomainValidator = std::function<Error(const Config &)>;

/** An inspected unusable file. No path or identity is supplied by file contents. */
class ConfigQuarantine {
public:
    uint64_t size() const { return _size; }
    bool oversized() const { return _oversized; }

private:
    friend class Config;
    std::filesystem::path _primary;
    std::filesystem::path _file;
    std::string _identity;
    uint64_t _size = 0;
    uint64_t _limit = 0;
    IniValueEncoding _encoding = IniValueEncoding::kPlain;
    bool _oversized = false;
    ConfigDomainValidator _validator;
    std::string _directoryIdentity;
};

/** Read-only evidence for an abandoned or unrecognized staging pathname. */
enum class ConfigStageState { kUnverified, kMatchingReceipt, kChanged, kReceiptOnly };

struct ConfigStageObservation {
    std::filesystem::path path;
    ConfigStageState state = ConfigStageState::kUnverified;
};

/** Name-based quarantine inventory, not proof of provenance or safe recovery. */
struct ConfigRecoveryDirectoryObservation {
    std::filesystem::path path;
    std::vector<std::filesystem::path> entries;
    bool safeDirectory = false;
};

/** Exact bounded observation for explicit orphan preservation. */
class ConfigStageRecovery {
public:
    const std::filesystem::path &path() const { return _stage; }

private:
    friend class Config;
    std::filesystem::path _primary;
    std::filesystem::path _stage;
    std::string _directory;
    std::string _stageIdentity;
    std::string _receiptIdentity;
    std::string _receiptBytes;
    std::vector<uint8_t> _bytes;
};

class Config {
public:
    static constexpr const char *kGlobalSection = "reluva";
    /** The section of an engine's settings, for all its games. */
    static std::string engineSection(const std::string &engineId) { return "engine:" + engineId; }
    /** Whether a section is one engineSection() names. */
    static bool isEngineSection(const std::string &section) { return section.rfind("engine:", 0) == 0; }

    /**
     * Reads the file, and remembers it for save(). A file that isn't there
     * isn't an error: it's a first run, with nothing set.
     */
    Error load(const std::filesystem::path &path);
    /**
     * Writes the settings back to the file load() read, sections and keys
     * sorted. Comments and lines that weren't settings aren't kept.
     */
    Error save() const;
    /** Whether the file still matches the last successful load or save. */
    bool fileUnchanged() const;
    /**
     * Takes the file as it is now as the one last loaded, keeping the
     * settings in memory: for after another Config in this process saved
     * it (a ContentManager's change), so save() replaces that file.
     */
    Error adoptFile();
    /**
     * Makes save() fail with `reason` until thaw(): while the settings
     * file is being copied elsewhere, is no longer the one in use, or
     * couldn't be read.
     */
    void freeze(std::string reason) { _frozen = std::move(reason); }
    void thaw() { _frozen.clear(); }

    /** Checked load: missing file is a first run; other failures preserve this object. */
    Error loadChecked(const std::filesystem::path &path);
    /**
     * Strict bounded UTF-8 INI load for managed files. Reject malformed
     * lines, duplicate sections/keys and invalid UTF-8. Missing files
     * are allowed only when requested. Failure preserves this object.
     */
    Error loadStrict(const std::filesystem::path &path, bool allowMissing = false, uint64_t limit = kMainIniLimit,
                     IniValueEncoding encoding = IniValueEncoding::kPlain);
    /** Reject unsupported required metadata features; ordinary unknown keys remain inert. */
    Error checkRequiredFeatures() const;
    /** Inspect whether an intent blocks ordinary managed operations, without replaying it. */
    static Error checkNoPendingTransaction(const std::filesystem::path &primary);
    /** Inspect staging evidence in the primary's directory without replay or deletion.
     * Matching receipts bind to this primary, its backup or its transaction intent.
     * Other entries may belong to other configurations or unrelated applications.
     * A matching receipt is not authentication or permission to remove a file.
     */
    static Error inspectStages(const std::filesystem::path &primary, std::vector<ConfigStageObservation> &out);
    /** Inventory direct entries of named quarantine directories without reading their contents.
     * Unsafe directory candidates are reported but not traversed.
     * Results never authorize recovery or cleanup.
     */
    static Error inspectRecoveryDirectories(const std::filesystem::path &primary,
                                            std::vector<ConfigRecoveryDirectoryObservation> &out);
    /** Inspect a matching sealed stage for explicit preservation, not publication. */
    static Error inspectStageRecovery(const std::filesystem::path &primary, const std::filesystem::path &stage,
                                      ConfigStageRecovery &out);
    /** Move the exact inspected stage into a reserved recovery directory.
     * The receipt remains at its original pathname as evidence.
     */
    static ConfigRecoveryResult confirmStageRecovery(ConfigStageRecovery &inspection,
                                                     const ConfigSaveFault &fault = {});
    /** All section names, including global and engine sections. */
    std::vector<std::string> sections() const;
    /** Replace the settings file only after a complete same-directory temporary write. */
    Error saveAtomic() const;
    /** Create a new managed INI through recoverable publication; never replace existing generations. */
    Error saveStrictAtomic() const;
    /**
     * Save against the last strict-load snapshot, with a cooperating
     * writer lock and a previous-generation backup. On success refresh
     * the snapshot. Caller must validate the loaded domain data first.
     */
    Error saveRecoverable();
    /** Detailed publication status; optional synthetic checkpoint failures. */
    ConfigSaveResult saveRecoverableDetailed(const ConfigSaveFault &fault = {},
                                             const ConfigDomainValidator &validator = {},
                                             std::string_view revisionSection = {});
    /**
     * Reconcile an interrupted recoverable save under the writer lock.
     * Compare exact recorded generations; refuse unexpected changes.
     * No pending transaction is a successful no-op. Reload afterward.
     */
    static Error reconcileSaveTransaction(const std::filesystem::path &primary, uint64_t limit = kMainIniLimit,
                                          IniValueEncoding encoding = IniValueEncoding::kPlain);
    /** Detailed reconciliation result; reload the configuration afterward. */
    static ConfigReconcileResult reconcileSaveTransactionDetailed(const std::filesystem::path &primary,
                                                                  uint64_t limit = kMainIniLimit,
                                                                  IniValueEncoding encoding = IniValueEncoding::kPlain,
                                                                  const ConfigDomainValidator &validator = {});
    /** Check a strict snapshot before preparing a multi-file operation. */
    Error checkRecoverableSnapshot() const;
    /** Read the previous generation and observe primary bytes for recovery. */
    Error loadBackup(const std::filesystem::path &primary, uint64_t limit = kMainIniLimit,
                     IniValueEncoding encoding = IniValueEncoding::kPlain);
    /**
     * Explicitly restore a backup already loaded and domain-validated.
     * Both the backup and observed primary must still match. Keep the backup.
     */
    Error restoreBackup(const std::filesystem::path &primary);
    /** Restore validated backup data with a fresh domain revision. */
    Error restoreBackup(const std::filesystem::path &primary, const std::string &section, const std::string &revision);
    /**
     * Restore the inspected backup, optionally preserving the exact
     * observed primary in a new sibling file. On preservation success,
     * preservedPath identifies the copy even if later restoration fails.
     */
    Error restoreBackup(const std::filesystem::path &primary, const std::string &section, const std::string &revision,
                        bool preservePrimary, std::filesystem::path &preservedPath);
    /** Detailed restoration outcome, including any preserved original. */
    ConfigRecoveryResult restoreBackupDetailed(const std::filesystem::path &primary, const std::string &section,
                                               const std::string &revision, bool preservePrimary,
                                               const ConfigSaveFault &fault = {},
                                               const ConfigDomainValidator &validator = {});
    /**
     * Inspect an oversized or syntactically invalid generation for
     * explicit quarantine. Readable regular files only; valid INIs
     * are not eligible. Oversized contents are not loaded.
     */
    static Error inspectQuarantine(const std::filesystem::path &primary, ConfigRecoveryFile which,
                                   ConfigQuarantine &out, uint64_t limit = kMainIniLimit,
                                   IniValueEncoding encoding = IniValueEncoding::kPlain);
    /** Inspect with a trusted domain validator, retained through confirmation. */
    static Error inspectDomainQuarantine(const std::filesystem::path &primary, ConfigRecoveryFile which,
                                         ConfigQuarantine &out, uint64_t limit, IniValueEncoding encoding,
                                         ConfigDomainValidator validator);
    /**
     * Move the inspected file into a new exclusive sibling directory.
     * No replacement of an existing destination. If the move occurred,
     * preservedPath identifies it even if synchronization fails.
     */
    static Error confirmQuarantine(ConfigQuarantine &inspection, std::filesystem::path &preservedPath);
    /** Detailed quarantine outcome, including a candidate path on uncertain move. */
    static ConfigRecoveryResult confirmQuarantineDetailed(ConfigQuarantine &inspection,
                                                          const ConfigSaveFault &fault = {});
    /**
     * Prepare an empty strict snapshot only when both generations are
     * absent. Caller supplies valid new domain settings and saves with
     * saveRecoverable; no saved generation is deleted by this operation.
     */
    Error prepareFreshConfiguration(const std::filesystem::path &primary, uint64_t limit = kMainIniLimit,
                                    IniValueEncoding encoding = IniValueEncoding::kPlain);
    /** Whether recovery inspection observed a primary file. */
    bool recoveryPrimaryExists() const { return _recoveryObserved && _recoveryPrimaryExists; }
    /** Whether the last strict load found a file. */
    bool loadedFile() const { return _loadedFile; }
    /** Generation of the strict snapshot, empty for older unmarked files. */
    const std::string &generation() const { return _generation; }

    /** A key's value, or `fallback` if the section or key isn't there. */
    std::string get(const std::string &section, const std::string &key, const std::string &fallback = {}) const;
    /** Sets a key, making the section if needed. */
    void set(const std::string &section, const std::string &key, const std::string &value);
    /** Removes a key (a setting goes back to what's set above it). */
    void unset(const std::string &section, const std::string &key);
    /** Whether a key is set in this section itself (not above it). */
    bool has(const std::string &section, const std::string &key) const;

    /** Whether there's such a section, and removing one with its keys. */
    ///@{
    bool hasSection(const std::string &section) const;
    void removeSection(const std::string &section);
    ///@}
    /** The game targets' sections, sorted: every section but the global and engine ones. */
    std::vector<std::string> targets() const;
    /** Every key and value of a section (none if there's no such section). */
    std::map<std::string, std::string> values(const std::string &section) const;
    /**
     * A game's settings: the global section's, then its engine's (named by
     * its "engine" key), then its own, each replacing the one before.
     */
    std::map<std::string, std::string> settingsFor(const std::string &target) const;

    /** Session-only native control synchronization outcome, never serialized. */
    void setBindingSyncOutcome(const std::string &target, const std::string &outcome) {
        _bindingSyncOutcomes[target] = outcome;
    }
    /** Last outcome for this target in the current frontend process. */
    std::string bindingSyncOutcome(const std::string &target) const {
        const auto it = _bindingSyncOutcomes.find(target);
        return it == _bindingSyncOutcomes.end() ? std::string() : it->second;
    }

    /** Reviewed conflicts and pending choices are process-local, like outcomes. */
    std::map<std::string, input::BindingConflictResolution> bindingConflictReviews;

    /** Consume a confirmed review once, leaving unconfirmed drafts untouched. */
    bool takeBindingConflictReview(const std::string &target, input::BindingConflictResolution &review) {
        const auto it = bindingConflictReviews.find(target);
        if (it == bindingConflictReviews.end() || !it->second.confirmed)
            return false;
        review = std::move(it->second);
        bindingConflictReviews.erase(it);
        return true;
    }

    /** Queue an explicitly confirmed whole-store authority for this process only. */
    void queueBindingAuthority(const std::string &target, const std::string &authority) {
        if (authority == "native" || authority == "launcher")
            _bindingAuthorities[target] = {authority, bindingAuthoritySettings(target)};
    }
    /** Inspect the pending authority without consuming it. */
    std::string bindingAuthority(const std::string &target) const {
        const auto it = _bindingAuthorities.find(target);
        return it == _bindingAuthorities.end() || it->second.second != bindingAuthoritySettings(target)
                   ? std::string()
                   : it->second.first;
    }
    /** Consume or cancel the pending authority. */
    std::string takeBindingAuthority(const std::string &target) {
        const auto authority = bindingAuthority(target);
        _bindingAuthorities.erase(target);
        return authority;
    }

private:
    Error parseStrict(std::string_view bytes);
    Error serializeAtomic(bool strict, std::string &out, std::string_view generation = {}) const;
    Error saveAtomicImpl(bool strict) const;
    std::string _frozen; ///< Why save() refuses; empty when it doesn't.
    /** Exclude frontend launch bookkeeping, which changes before engine entry. */
    std::map<std::string, std::string> bindingAuthoritySettings(const std::string &target) const {
        auto settings = settingsFor(target);
        settings.erase("launch_count");
        return settings;
    }

    std::map<std::string, std::pair<std::string, std::map<std::string, std::string>>> _bindingAuthorities;
    std::map<std::string, std::string> _bindingSyncOutcomes;
    std::filesystem::path _path;
    mutable bool _fileExists = false;
    mutable std::string _fileBytes;
    std::map<std::string, std::map<std::string, std::string>> _sections;
    std::map<std::string, std::map<std::string, std::string>> _loadedSections;
    uint64_t _iniLimit = kMainIniLimit;
    IniValueEncoding _encoding = IniValueEncoding::kPlain;
    bool _strictLoaded = false;
    bool _loadedFile = false;
    bool _recoveryObserved = false;
    bool _recoveryPrimaryExists = false;
    std::vector<uint8_t> _recoveryPrimaryBytes;
    std::string _loadedBytes;
    std::string _generation;
    std::string _directoryIdentity;
};

} // namespace reluva

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/mod_catalog.h"
#include "common/config.h"

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva {

class Config;

/** A target's saved content choices, independent of the catalog on disk. */
struct ContentProfile {
    std::vector<std::string> enabledMods;     // lowest priority first
    std::vector<std::string> officialContent; // dependency order
    std::string nativeMod;                    // empty for the base game
    /**
     * Per-resource choices (E7): by normalized resource name, the enabled
     * mod that supplies it however the mods are ordered, or empty for the
     * game's own release (its install and official layers). Applied only
     * while the chosen one has the file; contentSearchLayers says how.
     */
    std::map<std::string, std::string> resourceChoices = {};
    /**
     * The language the game is played in: a translation pack's local ID
     * (ContentKind::kTranslation), never one of enabledMods; empty for the
     * game's own. Kept only in a profile's own file.
     */
    std::string translation = {};
    /**
     * Whether Reluva's subtitles are shown over the game (T16): `off`,
     * `on`, `speaker` (on, with who speaks), or empty for the game's way
     * (subtitleChoiceMode). Kept in a profile's own file, and in a shared
     * one (PortableContentProfile::subtitles).
     */
    std::string subtitles = {};
    bool operator==(const ContentProfile &) const = default;
};

/** How many per-resource choices a profile may hold. */
inline constexpr size_t kMaxResourceChoices = 10000;

/**
 * Whether `name` can be a per-resource choice's key: a valid resource name
 * as normalizeArchiveName gives it, and not one of RMS's own.
 */
bool validResourceChoiceName(std::string_view name);

/** Reads only the target's own profile keys, never inherited settings. */
Error loadContentProfile(const Config &config, const std::string &target, const std::string &profileId,
                         ContentProfile &out);

/** Updates a target's profile keys in memory; the caller saves Config. */
Error storeContentProfile(Config &config, const std::string &target, const std::string &profileId,
                          const ContentProfile &profile);

/** Save a profile atomically, retaining the in-memory Config on failure. */
Error saveContentProfile(Config &config, const std::string &target, const std::string &profileId,
                         const ContentProfile &profile);

/** A persisted profile has stable identity independent of its display name. */
struct StoredContentProfile {
    std::string targetId;
    std::string profileId;
    std::string name;
    ContentProfile choices;
    std::string revision; // empty for new profiles only
};

/** Persistent selection is separate from session-only launch choices. */
enum class ContentSelectionState { kFirstRun, kExplicitVanilla, kSelected, kTemporaryVanilla, kUnavailable };

struct ContentSelection {
    ContentSelectionState state = ContentSelectionState::kUnavailable;
    StoredContentProfile profile;
    std::string diagnostic;
};

/** Inspect target-owned selection without changing saved configuration. */
ContentSelection inspectContentSelection(const Config &config, const std::string &target,
                                         const std::filesystem::path &root, bool temporaryVanilla = false);

/** Publish an explicit target-owned selection after checking the saved revision.
 * Empty profile ID selects vanilla. Does not authorize content compatibility.
 */
Error activateStoredContentProfile(Config &config, const std::string &target, const std::filesystem::path &root,
                                   std::string_view profileId, std::string_view expectedRevision);

/** Observed migration lifecycle; incomplete operations are not ordinary inactive profiles. */
enum class ContentMigrationState { kAbsent, kReserved, kProfileReady, kComplete, kRetained, kAbandoned, kBlocked };

struct ContentMigrationObservation {
    ContentMigrationState state = ContentMigrationState::kAbsent;
    std::string targetId;
    std::string legacyId;
    std::string profileId;
    std::string evidence;
    std::string revision;
    std::string diagnostic;
    bool operator==(const ContentMigrationObservation &) const = default;
};

/** Inspect a persisted operation without modifying files or selection. */
ContentMigrationObservation inspectContentMigration(const Config &config, const std::string &target,
                                                    std::string_view legacyId, const std::filesystem::path &root);

/** Retain an incomplete operation and its files without activation or deletion. */
Error retainContentMigration(Config &config, const std::string &target, const std::filesystem::path &root,
                             const ContentMigrationObservation &expected);

/** Explicitly reopen a retained operation; does not create or activate a profile. */
Error reopenContentMigration(Config &config, const std::string &target, const std::filesystem::path &root,
                             const ContentMigrationObservation &expected);

/** Abandon an empty reservation, preserving its identity and all legacy data.
 * Existing profiles must be retained, not deleted through this operation.
 */
Error abandonEmptyContentMigration(Config &config, const std::string &target, const std::filesystem::path &root,
                                   const ContentMigrationObservation &expected);

/** Enumerate saved primary profiles; errors leave output unchanged. */
Error listStoredContentProfiles(const std::filesystem::path &root, std::string_view targetId,
                                std::vector<StoredContentProfile> &out);

/** Saved profile lifecycle classification, independent of runtime compatibility. */
enum class ContentProfileLifecycle {
    kInactive,
    kSelected,
    kIncompleteMigration,
    kRetainedMigration,
    kBlocked,
    kReserved,
    kAbandoned,
    kRetired
};

struct ContentProfileInventoryEntry {
    StoredContentProfile profile;
    ContentProfileLifecycle state = ContentProfileLifecycle::kBlocked;
    std::string legacyId;
    std::string diagnostic;
    bool primaryUsable = false;
};

/** List target-owned profiles, reservations and recovery evidence.
 * Unusable rows carry identity but no usable choices. Ambiguous operation
 * metadata blocks the inventory. Output is unchanged on error.
 */
Error inspectContentProfileInventory(const Config &config, const std::string &target, const std::filesystem::path &root,
                                     std::vector<ContentProfileInventoryEntry> &out);

/** Inspect embedded choices and framed migration mappings in one main generation.
 * Invalid or incomplete evidence blocks reference removal.
 */
Error inspectEmbeddedModReferences(const Config &config, std::string_view localId, bool &referenced);

/** One saved profile reference, including inactive and recovery generations. */
struct StoredModReference {
    std::string targetId;
    std::string profileId;
    bool previous = false;
};

/** Scan all target directories, including those no longer named in main Config.
 * Fail closed on damaged generations or pending transactions.
 * Draft and other external reference inventories must also be checked before removal.
 */
Error inspectStoredModReferences(const std::filesystem::path &root, std::string_view localId,
                                 std::vector<StoredModReference> &out);

/** Acquire the shared target lifecycle lock before a multi-file operation.
 * Target directory must already exist. Cooperating callers must use the same root.
 */
Error acquireContentTargetLock(const std::filesystem::path &root, std::string_view targetId, ConfigOperationLock &lock);

/** Collect occupied profile identities from filesystem and draft evidence.
 * The optional main snapshot also contributes embedded migration and selection IDs.
 * Callers exclude competing writers; this is not a reservation lock.
 */
Error collectOccupiedProfileIds(const std::filesystem::path &root, std::string_view targetId, const Config *config,
                                std::set<std::string> &out);

/** Create an inactive profile with a fresh ID, without changing selection. */
Error createStoredContentProfile(const std::filesystem::path &root, std::string_view targetId, std::string_view name,
                                 const ContentProfile &choices, StoredContentProfile &out);

/** Create an inactive profile using current main configuration authority.
 * Caller coordinates main, profile and draft writers throughout.
 */
Error createTargetContentProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                 std::string_view name, const ContentProfile &choices, StoredContentProfile &out);

/** Retire an explicitly inspected inactive profile without deleting its
 * configuration, identity or persistent data. Reopening is explicit.
 * Caller excludes generic main/profile writers and active sessions.
 */
ConfigSaveResult retireTargetContentProfile(Config &config, const std::string &target,
                                            const std::filesystem::path &root, const StoredContentProfile &expected,
                                            const ConfigSaveFault &fault = {});
ConfigSaveResult reopenRetiredContentProfile(Config &config, const std::string &target,
                                             const std::filesystem::path &root, const StoredContentProfile &expected,
                                             const ConfigSaveFault &fault = {});

/** Copy a current saved revision into a fresh inactive profile. */
Error duplicateStoredContentProfile(const std::filesystem::path &root, const StoredContentProfile &source,
                                    std::string_view name, StoredContentProfile &out);

/** Rename a current ordinary profile without changing choices or selection.
 * The caller coordinates other main/profile writers for the entire operation.
 * Output changes only after committed publication.
 */
ConfigSaveResult renameTargetContentProfile(const Config &config, const std::string &target,
                                            const std::filesystem::path &root, const StoredContentProfile &expected,
                                            std::string_view name, StoredContentProfile &out,
                                            const ConfigSaveFault &fault = {});

/** Duplicate a current ordinary profile, refusing incomplete migration sources.
 * The caller coordinates other main/profile writers.
 */
Error duplicateTargetContentProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                    const StoredContentProfile &expected, std::string_view name,
                                    StoredContentProfile &out);

/** Derive the dedicated file path from stable, canonical ASCII IDs. */
Error contentProfilePath(const std::filesystem::path &root, std::string_view targetId, std::string_view profileId,
                         std::filesystem::path &out);

/** Load a named profile; missing or invalid files are errors, not vanilla. */
Error readStoredContentProfile(const std::filesystem::path &root, std::string_view targetId, std::string_view profileId,
                               StoredContentProfile &out);

/**
 * Save a dedicated profile atomically. The caller prepares a trusted
 * target directory. The loaded revision must match the saved file;
 * success updates the caller's revision. Unversioned provisional files
 * require explicit migration; an empty revision cannot overwrite them.
 * Does not change reluva.ini.
 */
Error writeStoredContentProfile(const std::filesystem::path &root, StoredContentProfile &profile);
/** Detailed save outcome; caller revision changes only on committed publication. */
ConfigSaveResult writeStoredContentProfileDetailed(const std::filesystem::path &root, StoredContentProfile &profile,
                                                   const ConfigSaveFault &fault = {});
/** Inspect a damaged or domain-invalid profile generation for quarantine. */
/** Reconcile only generations valid for this target and profile. */
ConfigReconcileResult reconcileStoredProfile(const std::filesystem::path &root, std::string_view targetId,
                                             std::string_view profileId);
Error inspectStoredProfileQuarantine(const std::filesystem::path &root, std::string_view targetId,
                                     std::string_view profileId, ConfigRecoveryFile which, ConfigQuarantine &out);

/** Inspect a previous generation without modifying the primary. */
Error readStoredContentProfileBackup(const std::filesystem::path &root, std::string_view targetId,
                                     std::string_view profileId, StoredContentProfile &out);

/** A validated profile backup and its exact recovery observation. */
class ContentProfileRecovery {
public:
    /** Inspect the choices that would be restored. */
    const StoredContentProfile &profile() const { return _profile; }

private:
    friend Error inspectContentProfileRecovery(const std::filesystem::path &, std::string_view, std::string_view,
                                               ContentProfileRecovery &);
    friend Error confirmContentProfileRecovery(ContentProfileRecovery &, StoredContentProfile &);
    friend Error confirmContentProfileRecovery(ContentProfileRecovery &, StoredContentProfile &, bool,
                                               std::filesystem::path &);
    friend ConfigRecoveryResult confirmContentProfileRecoveryDetailed(ContentProfileRecovery &, StoredContentProfile &,
                                                                      bool, const ConfigSaveFault &);
    std::filesystem::path _path;
    Config _snapshot;
    StoredContentProfile _profile;
};

/** Inspect a backup without changing the primary. */
Error inspectContentProfileRecovery(const std::filesystem::path &root, std::string_view targetId,
                                    std::string_view profileId, ContentProfileRecovery &out);
/** Restore only the inspected generation; success consumes the observation. */
Error confirmContentProfileRecovery(ContentProfileRecovery &inspection, StoredContentProfile &out);
/** Optionally preserve observed primary bytes before restoration. */
Error confirmContentProfileRecovery(ContentProfileRecovery &inspection, StoredContentProfile &out, bool preservePrimary,
                                    std::filesystem::path &preservedPath);

/** Detailed recovery result; caller profile changes only on committed restoration. */
ConfigRecoveryResult confirmContentProfileRecoveryDetailed(ContentProfileRecovery &inspection,
                                                           StoredContentProfile &out, bool preservePrimary,
                                                           const ConfigSaveFault &fault = {});

/** Explicit immediate restore; interactive callers use inspect/confirm. */
Error recoverStoredContentProfile(const std::filesystem::path &root, std::string_view targetId,
                                  std::string_view profileId, StoredContentProfile &out);

/**
 * Read a target's own RMS selection. No reference means first-run vanilla;
 * an explicitly empty reference means intentional vanilla. A named
 * reference must resolve to an existing valid profile. No inheritance.
 */
Error readSelectedContentProfile(const Config &config, const std::string &target, const std::filesystem::path &root,
                                 StoredContentProfile &out);

/**
 * Explicitly migrate one existing embedded profile. The main Config must
 * be a strict-loaded snapshot with a stable target ID already assigned.
 * The caller prepares the trusted target directory. Map every old mod ID to an explicitly chosen local ID.
 * Reserve an operation/profile identity in the main configuration before
 * creating the profile. Retry uses the same reservation and exact choices.
 * Publish the active reference only after verifying the profile.
 * Legacy keys remain intact; caller state tracks committed reservations.
 */
Error migrateContentProfile(Config &config, const std::string &target, const std::string &legacyId,
                            const std::filesystem::path &root, const std::string &displayName,
                            const std::map<std::string, std::string> &localIds, StoredContentProfile &out,
                            const ConfigSaveFault &activationFault = {});

/** A recognized official layer supplied by an engine's trusted catalog. */
struct OfficialContent {
    std::string id;
    ContentKind kind = ContentKind::kOfficialPatch;
    std::filesystem::path folder;
    std::string sourceRelease;
    std::string resultRelease;
    std::vector<std::string> required;
    std::vector<std::string> conflicts;
    /** Names hidden below it; one ending in '/' hides a folder. */
    std::unordered_set<std::string> deletions;
    /** Files below it shown under another name (from, to), all at once. */
    std::map<std::string, std::string> renames;
    /** The file each role runs (role, name) once it is applied. */
    std::map<std::string, std::string> executables;
    bool operator==(const OfficialContent &) const = default;
};

/**
 * Whether one layer's changes to what is below it can be made together:
 * valid names, no rename onto a name twice, and nothing both renamed and
 * deleted.
 */
Error validateOfficialChanges(const OfficialContent &item);

/** Trusted release identity; metadata does not prove installed bytes. */
struct OfficialRelease {
    std::string id;
    std::string edition;
    std::string language;
    std::vector<std::string> components;
    bool operator==(const OfficialRelease &) const = default;
};

struct OfficialReleaseGraph {
    std::vector<OfficialRelease> releases;
    std::vector<OfficialContent> transitions;
    bool operator==(const OfficialReleaseGraph &) const = default;
};

/** Validate a directed acyclic graph supplied by a trusted adapter. */
Error validateOfficialReleaseGraph(const OfficialReleaseGraph &graph);

/** Find reachable releases from an explicitly verified base identity.
 * Results are sorted by release ID; no downgrade edges are inferred.
 * On failure, output is unchanged.
 */
Error reachableOfficialReleases(const OfficialReleaseGraph &graph, std::string_view base,
                                std::vector<std::string> &out);

/** Reconstruct one official configuration from adapter-verified available layer IDs.
 * Prefer fewer transitions, then lexicographic layer order. No inferred edges.
 * A bounded search failure leaves output unchanged. Not launch authorization.
 */
Error reconstructOfficialRelease(const OfficialReleaseGraph &graph, std::string_view base, std::string_view target,
                                 const std::vector<std::string> &available, std::vector<OfficialContent> &out);

/** A reconstructable configuration, not a launch authorization. */
struct OfficialReleaseConfiguration {
    OfficialRelease release;
    std::vector<OfficialContent> layers;
    bool operator==(const OfficialReleaseConfiguration &) const = default;
};

/** Enumerate only configurations reconstructable using the supplied available
 * layers. One deterministic proposal per release; errors preserve output.
 */
Error enumerateOfficialConfigurations(const OfficialReleaseGraph &graph, std::string_view base,
                                      const std::vector<std::string> &available,
                                      std::vector<OfficialReleaseConfiguration> &out);

/** Adapter-observed installation evidence. Tokens are opaque equality evidence,
 * not cryptographic verification performed by the common resolver.
 */
struct OfficialInstallationEvidence {
    std::string baseRelease;
    std::string installationToken;
    std::map<std::string, std::string> layerTokens;
    bool operator==(const OfficialInstallationEvidence &) const = default;
};

struct OfficialConfigurationProposal {
    OfficialInstallationEvidence evidence;
    OfficialReleaseConfiguration configuration;
    bool operator==(const OfficialConfigurationProposal &) const = default;
};

/** Build a proposal from current trusted adapter evidence. */
Error proposeOfficialConfiguration(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &evidence,
                                   std::string_view target, OfficialConfigurationProposal &out);

/** Recheck exact evidence and reconstructed metadata before using a proposal.
 * Does not grant launch authority; caller excludes concurrent installation changes.
 */
Error recheckOfficialConfiguration(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                   const OfficialConfigurationProposal &proposal);

/** Revalidate an explicit ordered official choice against current adapter evidence.
 * Does not substitute a preferred path or change the caller's profile.
 */
Error validateOfficialConfigurationChoice(const OfficialReleaseGraph &graph,
                                          const OfficialInstallationEvidence &current,
                                          const OfficialConfigurationProposal &proposal, const ContentProfile &profile);

/** Adapter-owned identity for a single launch session, not persisted consent.
 * The adapter supplies a fresh session token and a revision covering the
 * target's reviewed choices, including temporary profiles.
 */
struct ContentReviewScope {
    std::string targetId;
    std::string profileId;
    std::string profileRevision;
    std::string sessionToken;
    bool operator==(const ContentReviewScope &) const = default;
};

/** Effective game metadata supplied by a trusted adapter. */
struct EffectiveGameCompatibility {
    std::string engine;
    std::string game;
    OfficialRelease release;
    std::vector<std::string> capabilities;
    ContentReviewScope scope{};
    bool operator==(const EffectiveGameCompatibility &) const = default;
};

struct ContentCompatibilityRequirements {
    std::string engine;
    std::string game;
    std::vector<std::string> releases;
    std::vector<std::string> editions;
    std::vector<std::string> languages;
    std::vector<std::string> components;
    std::vector<std::string> capabilities;
};

enum class CompatibilityDimension { kEngine, kGame, kRelease, kEdition, kLanguage, kComponent, kCapability };

struct ContentCompatibilityDiagnostic {
    CompatibilityDimension dimension;
    std::vector<std::string> expected;
    std::string observed;
    bool operator==(const ContentCompatibilityDiagnostic &) const = default;
};

/** Evaluate exact alternatives for identities and all required components and
 * capabilities. Missing evidence never satisfies a nonempty requirement.
 * Diagnostics are descriptive, not override or launch authorization.
 */
Error inspectContentCompatibility(const EffectiveGameCompatibility &effective,
                                  const ContentCompatibilityRequirements &requirements,
                                  std::vector<ContentCompatibilityDiagnostic> &out);

/** Inspect the declared requirements of a community mod. */
Error inspectModCompatibility(const EffectiveGameCompatibility &effective, const ModInfo &mod,
                              std::vector<ContentCompatibilityDiagnostic> &out);

/** Engine, game and capability mismatches cannot be overridden. */
enum class CompatibilitySeverity { kWarning, kBlocked };
CompatibilitySeverity compatibilitySeverity(CompatibilityDimension dimension);

/** Exact review scope for one selected local mod and effective game. */
struct ModCompatibilityReview {
    EffectiveGameCompatibility effective;
    ModInfo mod;
    std::vector<ContentCompatibilityDiagnostic> diagnostics;
    bool operator==(const ModCompatibilityReview &) const = default;
};

Error prepareModCompatibilityReview(const EffectiveGameCompatibility &effective, const ModInfo &mod,
                                    ModCompatibilityReview &out);

/** Accept only an exact current review with no hard failures.
 * This is a compatibility decision, not a launch authorization.
 */
Error acceptModCompatibilityReview(const EffectiveGameCompatibility &effective, const ModInfo &mod,
                                   const ModCompatibilityReview &accepted);

/** Exact review of one simultaneously mounted registered group. */
struct RegisteredGroupReview {
    EffectiveGameCompatibility effective;
    std::vector<RegisteredModObservation> selectedEvidence;
    std::vector<std::string> requestedOrder;
    std::vector<std::string> proposedOrder;
    std::vector<ModInfo> catalog;
    RegisteredModAdvice advice;
    std::vector<ModCompatibilityReview> compatibility;
    bool operator==(const RegisteredGroupReview &) const = default;
};

/** Reasons for refusal of an installed or registered review. */
enum class ReviewFailureCode {
    kNone,
    kInvalidCompatibility,
    kRegisteredGroup,
    kChangedEvidence,
    kOrderNotAccepted,
    kWarningsNotAccepted,
    kInvalidScope,
    kHardCompatibility,
    kOfficialConfiguration,
    kNativeAuthorization,
    kInvalidInventory,
    kBudget
};

/** Structured review failure, separate from the human-readable Error. */
struct ReviewFailure {
    ReviewFailureCode code = ReviewFailureCode::kNone;
    RegisteredFailure group;
    std::string localId;
};

Error prepareRegisteredGroupReview(const EffectiveGameCompatibility &effective,
                                   const std::vector<RegisteredModObservation> &observations,
                                   const std::vector<std::string> &selected, RegisteredGroupReview &out,
                                   ReviewFailure *failure = nullptr);

/** Recompute exact group evidence and require explicit acceptance of proposed order.
 * Hard failures cannot be accepted. Does not authorize mounting.
 */
Error acceptRegisteredGroupReview(const EffectiveGameCompatibility &effective,
                                  const std::vector<RegisteredModObservation> &observations,
                                  const std::vector<std::string> &selected,
                                  const std::vector<std::string> &acceptedOrder, const RegisteredGroupReview &accepted,
                                  ReviewFailure *failure = nullptr);

/** Bind a group review to the exact official installation proposal. */
struct InstalledGroupReview {
    OfficialConfigurationProposal official;
    RegisteredGroupReview group;

    /** Whether this group contains reviewable compatibility or package warnings. */
    bool hasWarnings() const;
    /** Record explicit consent to the current evidence for this session only.
     * This cannot authorize hard failures or replace fresh evidence checks.
     */
    void acceptWarnings();
    /** Consent cannot survive edits to the reviewed evidence. */
    bool warningsAccepted() const;

private:
    std::optional<RegisteredGroupReview> _acceptedWarnings;
    std::optional<OfficialConfigurationProposal> _acceptedOfficial;
};

Error prepareInstalledGroupReview(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                  const OfficialConfigurationProposal &official,
                                  const EffectiveGameCompatibility &effective,
                                  const std::vector<RegisteredModObservation> &observations,
                                  const std::vector<std::string> &selected, InstalledGroupReview &out,
                                  ReviewFailure *failure = nullptr);

Error acceptInstalledGroupReview(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                 const EffectiveGameCompatibility &effective,
                                 const std::vector<RegisteredModObservation> &observations,
                                 const ContentProfile &profile, const InstalledGroupReview &accepted,
                                 ReviewFailure *failure = nullptr);

/** Independent candidate reviews; empty key represents the base game.
 * Descriptive only: each successful review still requires explicit acceptance.
 */
struct InstalledNativeCandidates {
    std::map<std::string, InstalledGroupReview> reviews;
    std::map<std::string, std::string> failures;
    std::map<std::string, ReviewFailure> failureEvidence;
};

Error prepareInstalledNativeCandidates(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                       const OfficialConfigurationProposal &official,
                                       const EffectiveGameCompatibility &effective,
                                       const std::vector<RegisteredModObservation> &observations,
                                       const ContentProfile &profile, InstalledNativeCandidates &out,
                                       ReviewFailure *failure = nullptr);

/** A resolved snapshot. Only the resolver can populate its content choices. */
class ContentLaunchPlan {
public:
    /** Whether resolution has succeeded for this snapshot. */
    bool valid() const { return !_effectiveRelease.empty(); }
    /** The release after applying the selected official layers. */
    const std::string &effectiveRelease() const { return _effectiveRelease; }
    /** Official layers in increasing priority. */
    const std::vector<OfficialContent> &officialContent() const { return _officialContent; }
    /** Descriptive enabled inventory in reviewed request order.
     * Registered entries retain package references, not mounted precedence.
     */
    const std::vector<ModInfo> &enabledMods() const { return _enabledMods; }
    /** Base release used to resolve the plan. */
    const std::string &baseRelease() const { return _baseRelease; }
    /** Engine and game identity used during resolution. */
    const std::string &engine() const { return _engine; }
    /** Game identity used during resolution. */
    const std::string &game() const { return _game; }
    /** Descriptive inventory of independently authorized native alternatives. */
    const std::vector<ModInfo> &availableNativeMods() const { return _availableNativeMods; }
    /** Selected native mod and overlays in accepted increasing resource priority.
     * Registered package dependencies are translated to local copy IDs here.
     */
    const std::vector<ModInfo> &mountedMods() const { return _mountedMods; }
    /** Exact accepted registered evidence, absent for legacy plans. */
    const InstalledGroupReview *installedReview() const { return _installedReview ? &*_installedReview : nullptr; }
    /** Reasons why enabled native alternatives (or base) are ineligible. */
    const std::map<std::string, std::string> &nativeEligibilityFailures() const { return _nativeFailures; }
    /** Structured refusal evidence for registered native alternatives. */
    const std::map<std::string, ReviewFailure> &nativeFailureEvidence() const { return _nativeFailureEvidence; }
    /** Whether a native selection is authorized, including empty (base). */
    bool allowsNative(std::string_view id) const;
    /** Selected native mod ID, empty for the base game. */
    const std::string &nativeMod() const { return _nativeMod; }
    /** The profile's per-resource choices (ContentProfile::resourceChoices), frozen. */
    const std::map<std::string, std::string> &resourceChoices() const { return _resourceChoices; }

private:
    friend Error resolveContent(const ContentProfile &, const std::vector<OfficialContent> &,
                                const std::vector<ModInfo> &, std::string_view, std::string_view, std::string_view,
                                ContentLaunchPlan &);

    friend Error resolveInstalledContent(const OfficialReleaseGraph &, const OfficialInstallationEvidence &,
                                         const EffectiveGameCompatibility &,
                                         const std::vector<RegisteredModObservation> &, const ContentProfile &,
                                         const InstalledGroupReview &, ContentLaunchPlan &, ReviewFailure *);

    friend Error resolveInstalledNativeContent(const OfficialReleaseGraph &, const OfficialInstallationEvidence &,
                                               const EffectiveGameCompatibility &,
                                               const std::vector<RegisteredModObservation> &, const ContentProfile &,
                                               const std::map<std::string, InstalledGroupReview> &, ContentLaunchPlan &,
                                               ReviewFailure *);
    friend Error selectNativeContent(const ContentLaunchPlan &, std::string_view, ContentLaunchPlan &, ReviewFailure *);
    std::map<std::string, InstalledGroupReview> _nativeReviews;
    std::optional<InstalledGroupReview> _installedReview;
    std::string _baseRelease;
    std::string _engine;
    std::string _game;
    std::vector<ModInfo> _enabledMods;
    std::string _effectiveRelease;
    std::vector<OfficialContent> _officialContent;
    std::vector<ModInfo> _availableNativeMods;
    std::vector<ModInfo> _mountedMods;
    std::string _nativeMod;
    std::map<std::string, std::string> _resourceChoices;
    std::map<std::string, std::string> _nativeFailures;
    std::map<std::string, ReviewFailure> _nativeFailureEvidence;
};

/**
 * Resolves official layers first, then community choices. The official
 * catalog must contain only layers verified by the engine/importer.
 * On failure, out is unchanged.
 */
Error resolveContent(const ContentProfile &profile, const std::vector<OfficialContent> &officialCatalog,
                     const std::vector<ModInfo> &modCatalog, std::string_view baseRelease, std::string_view engine,
                     std::string_view game, ContentLaunchPlan &out);

/** Resolve an explicitly accepted non-native registered group.
 * The adapter must supply fresh verified observations and exclude mutation.
 * On failure, the previous launch plan remains unchanged.
 */
Error resolveInstalledContent(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                              const EffectiveGameCompatibility &effective,
                              const std::vector<RegisteredModObservation> &observations, const ContentProfile &profile,
                              const InstalledGroupReview &accepted, ContentLaunchPlan &out,
                              ReviewFailure *failure = nullptr);

/** Authorize explicitly accepted candidate groups against fresh evidence.
 * Each supplied review must match its candidate and the enabled profile.
 * Warning-bearing reviews require explicit session consent.
 * Unaccepted alternatives are not selectable. The selected group must be accepted.
 */
Error resolveInstalledNativeContent(const OfficialReleaseGraph &graph, const OfficialInstallationEvidence &current,
                                    const EffectiveGameCompatibility &effective,
                                    const std::vector<RegisteredModObservation> &observations,
                                    const ContentProfile &profile,
                                    const std::map<std::string, InstalledGroupReview> &accepted, ContentLaunchPlan &out,
                                    ReviewFailure *failure = nullptr);

/** Resolve a launch against a rechecked official proposal and explicit profile.
 * The adapter must verify current evidence and exclude installation mutation.
 * Community compatibility remains subject to the existing resolver.
 */
Error resolveProposedContent(const ContentProfile &profile, const OfficialReleaseGraph &graph,
                             const OfficialInstallationEvidence &current, const OfficialConfigurationProposal &proposal,
                             const std::vector<ModInfo> &modCatalog, std::string_view engine, std::string_view game,
                             ContentLaunchPlan &out);

/**
 * Resolves a native restart against the unchanged profile and trusted
 * catalogs. Does not persist changes or grant new mod availability.
 * The previous plan must belong to the same running target/profile.
 */
Error resolveNativeSelection(const ContentLaunchPlan &current, const ContentProfile &profile,
                             const std::vector<OfficialContent> &officialCatalog,
                             const std::vector<ModInfo> &modCatalog, std::string_view baseRelease,
                             std::string_view engine, std::string_view game, std::string_view requested,
                             ContentLaunchPlan &out);

/**
 * Selects a native alternative from a running plan's own frozen catalog.
 * Revalidates dependencies and conflicts without accepting new content
 * choices or consulting a mutable profile. Empty selection means base.
 * The adapter must bind the plan to its running installation and verify
 * resource integrity before switching. On failure, out is unchanged.
 */
Error selectNativeContent(const ContentLaunchPlan &current, std::string_view requested, ContentLaunchPlan &out,
                          ReviewFailure *failure = nullptr);

} // namespace reluva

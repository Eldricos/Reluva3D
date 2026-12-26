// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_stack.h"
#include "common/content_identity.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva {

enum class ModVersionOperator { kExact, kAtLeast, kAtMost, kGreater, kLess };
enum class ModVersionMatch { kMatch, kMismatch, kUnknown, kInvalidConstraint };

struct PackageVersionConstraint {
    std::string packageId;
    ModVersionOperator op = ModVersionOperator::kExact;
    std::string version;
    bool operator==(const PackageVersionConstraint &) const = default;
};

/** Metadata for a discovered community mod, not an official release. */
class ModInfo {
public:
    std::string id;
    std::string name;
    std::filesystem::path folder;
    std::string version;
    std::string author;
    std::string description;
    ContentKind kind = ContentKind::kCommunityOverlay;
    std::string engine;
    std::string game;
    std::vector<std::string> required;
    std::vector<std::string> conflicts;
    std::vector<std::string> softConflicts;
    std::vector<PackageVersionConstraint> versions;
    std::vector<std::string> optional;
    std::vector<std::string> before;
    std::vector<std::string> after;
    std::vector<std::string> releases; // exact effective release IDs; empty means unrestricted
    std::vector<std::string> editions;
    std::vector<std::string> languages;
    std::vector<std::string> components;
    std::vector<std::string> capabilities;
    /** A translation pack's language, as "fr" or "pt-br"; empty for any other kind. */
    std::string translationLanguage;
    /** Registered metadata cannot be used as a legacy launch catalog. */
    bool requiresRegisteredAuthorization() const { return _registeredAuthorization; }
    /** Preserve the restriction on copies and derived metadata. */
    void requireRegisteredAuthorization() { _registeredAuthorization = true; }
    bool operator==(const ModInfo &) const = default;

private:
    bool _registeredAuthorization = false;
};

/** Limits for one complete discovery scan, including immediate root entries. */
struct ModDiscoveryLimits {
    size_t entries = 65536;
    int depth = 32;
};

/** Reads a mod's `reluva.mod.ini` at `path` into `mod`'s fields, as discovery does. */
Error readModManifest(const std::filesystem::path &path, ModInfo &mod);

/** Discovers immediate folders; invalid folders fail the scan without replacing out. */
Error discoverMods(const std::filesystem::path &root, std::vector<ModInfo> &out);
/** Explicit smaller budgets for callers and deterministic boundary tests. */
Error discoverMods(const std::filesystem::path &root, std::vector<ModInfo> &out, const ModDiscoveryLimits &limits);

/** Engine-supplied descriptive evidence for a manifestless installation.
 * Empty nativeName means no recognition. Recognition grants no permissions.
 */
using NativeModClassifier = std::function<Error(const LocalModRecord &, std::string &nativeName)>;

/** Fresh observation of one registered installation, not a launch catalog. */
struct RegisteredModObservation {
    LocalModRecord record;
    LocalModFolderState folderState = LocalModFolderState::kUnknown;
    uint64_t folderVolume = 0;
    uint64_t folderObject = 0;
    bool metadataUsable = false;
    ModInfo observed;
    std::string packageId;
    bool manifestPresent = false;
    bool packageMismatch = false;
    std::string nativeName;
    std::string diagnostic;
    bool operator==(const RegisteredModObservation &) const = default;
};

/** Inspect registered copies without changing registry, associations or selection.
 * Package IDs may repeat. Unusable rows retain their registered identity.
 * Rows are sorted by local ID. Aggregate budget failure leaves out unchanged.
 */
Error inspectRegisteredMods(const LocalModRegistry &registry, std::vector<RegisteredModObservation> &out,
                            const ModDiscoveryLimits &limits = {}, const NativeModClassifier &classify = {});

/** Filter descriptive observations by explicit game association, retaining
 * unavailable copies and duplicate package IDs. Association is not eligibility.
 */
Error registeredModsForGame(const std::vector<RegisteredModObservation> &observations, std::string_view game,
                            std::vector<RegisteredModObservation> &out);

/** Stage descriptive refresh against a freshly rechecked observation.
 * Does not save the registry or authorize content. Native hints are retained.
 */
Error refreshRegisteredModMetadata(LocalModRegistry &registry, const RegisteredModObservation &expected,
                                   bool confirmPackageChange, const NativeModClassifier &classify = {});

/** Append every registered source, including missing or unusable copies.
 * Existing caller-supplied game and official roots are retained.
 */
Error collectRegisteredProtectedRoots(const LocalModRegistry &registry, std::vector<std::filesystem::path> &out);

/** Machine-readable reason for a blocked registered group. */
enum class RegisteredFailureCode {
    kNone,
    kInvalidInventory,
    kInvalidSelection,
    kMissingCopy,
    kUnusableCopy,
    kAmbiguousPackage,
    kInvalidPackageReference,
    kMissingRequiredPackage,
    kHardConflict,
    kDependencyCycle,
    kInvalidVersionRequirement,
    kInvalidVersionConstraint,
    kIncompatibleGame,
    kInvalidCatalog
};

/** Local copy and package identities, when known, for a resolution failure. */
struct RegisteredFailure {
    RegisteredFailureCode code = RegisteredFailureCode::kNone;
    std::string localId;
    std::string packageId;
    std::string relatedLocalId;
    bool operator==(const RegisteredFailure &) const = default;
};

/** Select exact local copies in caller order from fresh observations.
 * Reject unavailable, mismatched or ambiguous selected packages.
 * Unselected unusable rows do not block selection. No dependency
 * translation, compatibility decision or launch authorization occurs.
 * Caller coordinates registry and filesystem mutation.
 * Optional failure evidence is reset on entry and filled on refusal.
 */
Error selectRegisteredModCopies(const std::vector<RegisteredModObservation> &observations,
                                const std::vector<std::string> &selected, std::string_view game,
                                std::vector<RegisteredModObservation> &out, RegisteredFailure *failure = nullptr);

/** Version comparison is descriptive, not an override or authorization.
 * Exact labels are case-sensitive. Ordered comparisons accept only
 * dot-separated unsigned decimal components, with trailing zero equivalence.
 */
ModVersionMatch matchModVersion(std::string_view installed, ModVersionOperator op, std::string_view required);

/** A caller-supplied requirement bound to a selected dependent copy. */
struct ModVersionRequirement {
    std::string dependentId;
    std::string packageId;
    ModVersionOperator op = ModVersionOperator::kExact;
    std::string version;
    bool operator==(const ModVersionRequirement &) const = default;
};

struct ModVersionDiagnostic {
    ModVersionRequirement requirement;
    std::string installedId;
    std::string installedVersion;
    ModVersionMatch match = ModVersionMatch::kUnknown;
    bool operator==(const ModVersionDiagnostic &) const = default;
};

/** Evaluate version requirements against explicit selected package copies.
 * Missing packages and invalid requirement ownership fail transactionally.
 * Mismatch and unknown results are evidence, never authorization.
 */
Error inspectRegisteredModVersions(const std::vector<RegisteredModObservation> &observations,
                                   const std::vector<std::string> &selected, std::string_view game,
                                   const std::vector<ModVersionRequirement> &requirements,
                                   std::vector<ModVersionDiagnostic> &out, RegisteredFailure *failure = nullptr);

struct ModSoftConflict {
    std::string dependentId;
    std::string installedId;
    std::string packageId;
    bool operator==(const ModSoftConflict &) const = default;
};

struct RegisteredModAdvice {
    std::vector<ModVersionDiagnostic> versions;
    std::vector<ModSoftConflict> softConflicts;
    bool operator==(const RegisteredModAdvice &) const = default;
};

/** Inspect manifest-declared warnings for an explicitly selected group.
 * No warning is accepted or overridden by this operation.
 */
Error inspectRegisteredModAdvice(const std::vector<RegisteredModObservation> &observations,
                                 const std::vector<std::string> &selected, std::string_view game,
                                 RegisteredModAdvice &out, RegisteredFailure *failure = nullptr);

/** Translate selected package references to local IDs and suggest a stable
 * dependency order for a single simultaneously mounted group. Missing
 * requirements, conflicts and cycles fail without replacing either output.
 * The caller must explicitly accept the order; no activation occurs.
 * Native alternatives must be evaluated separately.
 */
Error suggestRegisteredModOrder(const std::vector<RegisteredModObservation> &observations,
                                const std::vector<std::string> &selected, std::string_view game,
                                std::vector<ModInfo> &catalog, std::vector<std::string> &order,
                                RegisteredFailure *failure = nullptr);

/** Descriptive resolution of one selected group, never launch authority. */
enum class RegisteredResolutionState { kReady, kReviewRequired, kBlocked };

struct RegisteredModResolution {
    RegisteredResolutionState state = RegisteredResolutionState::kBlocked;
    std::string diagnostic;
    RegisteredFailure failure;
    std::vector<ModInfo> catalog;
    std::vector<std::string> order;
    RegisteredModAdvice advice;
    bool orderChanged = false;
};

/** Produce a complete proposal or a blocked result with no partial catalog.
 * A changed order or any warning requires explicit review. No saved or
 * active configuration is changed.
 */
RegisteredModResolution resolveRegisteredModGroup(const std::vector<RegisteredModObservation> &observations,
                                                  const std::vector<std::string> &selected, std::string_view engine,
                                                  std::string_view game);

/** Validates a low-to-high priority list of enabled community IDs for a game. */
Error validateMods(const std::vector<ModInfo> &catalog, const std::vector<std::string> &enabled,
                   std::string_view engine, std::string_view game);

} // namespace reluva

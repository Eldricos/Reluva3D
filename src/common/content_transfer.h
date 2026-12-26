// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_profile.h"
#include "common/content_identity.h"
#include "common/content_signature.h"

#include <optional>
#include <set>

namespace reluva {

/**
 * What tells a shared mod's package from another and where to find it:
 * each part is empty where the sharer's Reluva didn't know it.
 */
struct PortableModSource {
    std::string sha256; ///< of the whole package, lowercase hex
    std::string fileName;
    /** The package's checked signer; format empty for none. */
    ContentSigner signer{};
    /** A web page the sharer's browser said it came from (shareableContentLink); not checked. */
    std::string link;
    bool operator==(const PortableModSource &) const = default;
};

/** Metadata for an installed copy validated by the caller's discovery adapter. */
struct PortableModCandidate {
    std::string localId;
    std::string packageId;
    std::string version;
    std::string name;
    std::string engine;
    std::string game;
    /** The SHA-256 of each package the copy was imported from (content_provenance.h). */
    std::vector<std::string> packages{};
    /** Its latest package, as an export names it. */
    PortableModSource source{};
    /** A translation pack, which a profile chooses as its language, not as a mod. */
    bool translation = false;
};

/** A portable reference, with a display hint for manifestless mods. */
struct PortableModReference {
    std::string packageId;
    std::string version;
    std::string name;
    bool lastKnown = false; // descriptive evidence, not a verified match
    PortableModSource source{};
    bool operator==(const PortableModReference &) const = default;
};

/** Ordered choices only: no local paths, permissions, saves or target IDs. */
struct PortableContentProfile {
    std::string engine;
    std::string game;
    std::string name;
    std::vector<PortableModReference> mods;
    std::vector<std::string> officialContent;
    std::optional<size_t> nativeIndex;
    /** The index in `mods` of the profile's translation, chosen as its language and not enabled. */
    std::optional<size_t> translationIndex;
    /**
     * Per-resource choices (ContentProfile::resourceChoices) by normalized
     * name: the index in `mods` of the one that supplies it, or none for
     * the game's own release.
     */
    std::map<std::string, std::optional<size_t>> resourceChoices;
    /**
     * Its subtitles setting (ContentProfile::subtitles): a key of its
     * own that a Reluva without subtitles leaves, as it shows none.
     */
    std::string subtitles;
    // Inert portable metadata, scoped to the original section.
    std::map<std::string, std::map<std::string, std::string>> metadata;
    bool operator==(const PortableContentProfile &) const = default;
};

/** The copies chosen for a portable profile's slots that it enables: all but its translation's. */
std::vector<std::string> portableEnabledMods(const PortableContentProfile &profile,
                                             const std::vector<std::string> &selected);

/** Export choices using a caller-validated installed-copy catalog. */
Error exportContentProfile(const StoredContentProfile &profile, std::string_view engine, std::string_view game,
                           const std::vector<PortableModCandidate> &catalog, PortableContentProfile &out);

/** Export missing copies from their registry records without asserting compatibility. */
Error exportContentProfileWithRegistry(const StoredContentProfile &profile, std::string_view engine,
                                       std::string_view game, const std::vector<PortableModCandidate> &catalog,
                                       const LocalModRegistry &registry, PortableContentProfile &out);

/** Candidate proposal never grants activation or resolves a slot automatically. */
enum class PortableMatchState { kMissing, kUnique, kAmbiguous, kManifestless };

/** How a candidate's package compares with the one a shared profile names. */
enum class PortableSourceMatch {
    kUnknown,   ///< the profile or the copy doesn't say
    kSame,      ///< imported from that very package
    kDifferent, ///< from other packages: another build, or another mod
};

/** One candidate's package and signer against the reference's. */
struct PortableCandidateSource {
    PortableSourceMatch package = PortableSourceMatch::kUnknown;
    /** The reference names a signer and the copy's latest package has another, or none. */
    bool otherSigner = false;
    bool operator==(const PortableCandidateSource &) const = default;
};

struct PortableMatchProposal {
    PortableMatchState state = PortableMatchState::kMissing;
    std::vector<std::string> candidates;
    /** One for each of candidates. */
    std::vector<PortableCandidateSource> sources{};
};

/** Classify every ordered slot, preserving ambiguous and missing references.
 * Manifestless candidates are descriptive exact display-name hints in catalog
 * order, never exact package matches or automatic selections; a copy
 * imported from the very package the reference names is one too, whatever
 * its name. Each candidate's package is compared with the reference's.
 */
Error proposePortableMatches(const PortableContentProfile &profile, const std::vector<PortableModCandidate> &catalog,
                             std::vector<PortableMatchProposal> &out);

/**
 * Return exact package/version matches in catalog order for one reference.
 * Manifestless references never match automatically. A missing version
 * is unconstrained. Invalid candidates are rejected.
 */
Error portableModCandidates(const PortableContentProfile &profile, size_t index,
                            const std::vector<PortableModCandidate> &catalog, std::vector<std::string> &out);

/**
 * Convert a portable profile to a new local profile. Every slot requires
 * an explicit local selection, including unique matches. Manifestless
 * slots may map to any compatible candidate after user confirmation.
 * No saving, activation or compatibility override is performed.
 */
Error importContentProfile(const PortableContentProfile &profile, std::string_view engine, std::string_view game,
                           std::string_view targetId, const std::vector<PortableModCandidate> &catalog,
                           const std::vector<std::string> &selected, StoredContentProfile &out);

/** Explicit disposition of an unfinished draft; never releases an identity. */
enum class ContentDraftDisposition { kOpen, kRetained, kAbandoned };

/** A local-only unresolved import, never a launchable profile. */
struct ContentImportDraft {
    std::string targetId;
    std::string draftId;
    std::string revision;
    PortableContentProfile portable;
    std::vector<std::string> selected;    // empty slots remain unresolved
    std::string reservedProfileId;        // immutable after explicit finalization starts
    std::string completedProfileRevision; // original committed revision, not current profile authorization
    ContentDraftDisposition disposition = ContentDraftDisposition::kOpen;
    bool operator==(const ContentImportDraft &) const = default;
};

/** Read a draft from its dedicated identity-derived path. */
Error readContentImportDraft(const std::filesystem::path &root, std::string_view targetId, std::string_view draftId,
                             ContentImportDraft &out);

/** Persist a draft with revision checks, without activating anything. */
Error writeContentImportDraft(const std::filesystem::path &root, ContentImportDraft &draft);

/** Detailed publication result for callers handling uncertain saves. */
ConfigSaveResult writeContentImportDraftDetailed(const std::filesystem::path &root, ContentImportDraft &draft,
                                                 const ConfigSaveFault &fault = {});

/** Resolve a saved draft against the current catalog and publish a fresh inactive profile.
 * Reserves a persistent profile ID before publication; retries reuse it.
 * Records the original profile revision after publication; reload the draft
 * after completion or uncertain persistence. Completed retries read the
 * current profile without restoring old choices. Caller coordinates writers.
 * Does not delete the draft or activate the resulting profile.
 */
Error materializeContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &draft,
                                    std::string_view engine, std::string_view game,
                                    const std::vector<PortableModCandidate> &catalog, StoredContentProfile &out,
                                    const ConfigSaveFault &reservationFault = {},
                                    const ConfigSaveFault &profileFault = {},
                                    const ConfigSaveFault &completionFault = {});

/** Finalize using current target authority, including embedded migration
 * reservations and selection. Caller coordinates all relevant writers.
 */
Error materializeTargetContentImportDraft(const Config &config, const std::string &target,
                                          const std::filesystem::path &root, const ContentImportDraft &draft,
                                          std::string_view engine, std::string_view game,
                                          const std::vector<PortableModCandidate> &catalog, StoredContentProfile &out,
                                          const ConfigSaveFault &reservationFault = {},
                                          const ConfigSaveFault &profileFault = {},
                                          const ConfigSaveFault &completionFault = {});

/** Explicitly replace the choices of an inspected existing profile.
 * Revalidate draft and profile revisions; preserve the existing profile name
 * and identity. Does not publish a selection or authorize launch.
 */
Error updateProfileFromImportDraft(const std::filesystem::path &root, const ContentImportDraft &draft,
                                   std::string_view engine, std::string_view game,
                                   const std::vector<PortableModCandidate> &catalog,
                                   const StoredContentProfile &expected, StoredContentProfile &out);

/** Update an ordinary existing profile under current main target authority.
 * Preserve its identity, name and selection. The caller coordinates writers.
 * Output changes only on committed publication.
 */
ConfigSaveResult updateTargetProfileFromImportDraft(const Config &config, const std::string &target,
                                                    const std::filesystem::path &root, const ContentImportDraft &draft,
                                                    std::string_view engine, std::string_view game,
                                                    const std::vector<PortableModCandidate> &catalog,
                                                    const StoredContentProfile &expected, StoredContentProfile &out,
                                                    const ConfigSaveFault &fault = {});

/** Retain an unfinished draft without changing choices or deleting output.
 * Reopen explicitly before further editing or finalization.
 * All transitions require the exact saved draft and coordinated writers.
 */
ConfigSaveResult retainContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected,
                                          ContentImportDraft &out, const ConfigSaveFault &fault = {});
/** Reopen a retained or abandoned draft; does not publish a profile. */
ConfigSaveResult reopenContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected,
                                          ContentImportDraft &out, const ConfigSaveFault &fault = {});
/** Abandon only an unfinished draft without reserved profile artifacts.
 * Retains the draft, all references and any reserved identity.
 */
ConfigSaveResult abandonEmptyContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected,
                                                ContentImportDraft &out, const ConfigSaveFault &fault = {});

/** Delete a finished or discarded draft's files, so its mods are no longer
 * referenced. Refused for a draft still open or retained, one whose reserved
 * profile has artifacts, or one with an unreconciled save.
 */
Error deleteContentImportDraft(const std::filesystem::path &root, const ContentImportDraft &expected);

/** Reconcile an interrupted draft save without activating or materializing it. */
ConfigReconcileResult reconcileContentImportDraft(const std::filesystem::path &root, std::string_view targetId,
                                                  std::string_view draftId);

/** Draft progress is distinct from saved profile activation. */
enum class ContentDraftLifecycle {
    kUnresolved,
    kReady,
    kReserved,
    kMatchingProfile,
    kDivergent,
    kBlocked,
    kCompleted,
    kRetained,
    kAbandoned
};

struct ContentDraftInventoryEntry {
    ContentImportDraft draft;
    ContentDraftLifecycle state = ContentDraftLifecycle::kBlocked;
    bool primaryUsable = false;
    std::string diagnostic;
};

/** Read-only target inventory; matching profile output is not a launch authorization. */
struct ContentTargetInventory {
    std::vector<ContentProfileInventoryEntry> profiles;
    std::vector<ContentDraftInventoryEntry> drafts;
};

/** Inspect profile and draft evidence under one target identity.
 * Caller excludes concurrent writers. Output is unchanged on inventory failure.
 */
Error inspectContentTargetInventory(const Config &config, const std::string &target, const std::filesystem::path &root,
                                    ContentTargetInventory &out);

/** Collect all observed draft reservations, including completed and abandoned ones.
 * Unreadable or ambiguous draft evidence blocks allocation.
 */
Error collectDraftProfileReservations(const std::filesystem::path &root, std::string_view targetId,
                                      std::set<std::string> &out, std::string_view exceptDraft = {});

/** Refuse ordinary use of incomplete draft output or ambiguous draft evidence.
 * Caller coordinates writers; low-level persistence/recovery remains separate.
 */
Error checkDraftProfileUse(const std::filesystem::path &root, std::string_view targetId, std::string_view profileId);

/** Reference evidence from a saved unresolved draft generation. */
struct DraftModReference {
    std::string targetId;
    std::string draftId;
    bool previous = false;
};

/** Scan current and previous draft generations; fail closed on recovery evidence. */
Error inspectDraftModReferences(const std::filesystem::path &root, std::string_view localId,
                                std::vector<DraftModReference> &out);

/** Combine saved profile and draft references. Other reference authorities
 * (legacy operations, external data and concurrent writers) remain caller responsibilities.
 */
Error inspectProfileAndDraftReferences(const std::filesystem::path &root, std::string_view localId, bool &referenced);

/** Check main primary/previous embedded evidence plus all stored profiles and drafts.
 * Caller must exclude all reference writers, including external authorities.
 */
Error inspectManagedModReferences(const std::filesystem::path &main, const std::filesystem::path &root,
                                  std::string_view localId, bool &referenced);

/** Commit registry-only removal after checking all managed reference generations.
 * Holds existing target lifecycle locks through publication. Caller still
 * excludes generic main/registry/profile writers, creation of target
 * directories and external reference writers. No mod files are deleted.
 */
ConfigSaveResult removeUnreferencedLocalMod(const std::filesystem::path &registryPath,
                                            const std::filesystem::path &main, const std::filesystem::path &root,
                                            const LocalModRecord &expected, const ConfigSaveFault &fault = {});

/** Read a versioned portable INI. Failure leaves out unchanged. */
Error readPortableContentProfile(const std::filesystem::path &path, PortableContentProfile &out);

/** Create a portable INI in trusted management storage; never overwrite an existing file. */
Error writePortableContentProfile(const std::filesystem::path &path, const PortableContentProfile &profile);

} // namespace reluva

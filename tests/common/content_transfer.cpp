// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_transfer.h"

#include "common/content_limits.h"
#include "tests/support/test.h"

#include <fstream>
#include <iterator>

using namespace reluva;

namespace {

void testTransfer(const std::filesystem::path &tmp) {
    const std::string a(32, 'a');
    const std::string b(32, 'b');
    const std::string c(32, 'c');
    const std::string d(32, 'd');
    const std::string target(32, 'e');
    const std::vector<PortableModCandidate> catalog{
        {a, "pack", "1", "Pack", "engine", "game"},
        {b, "pack", "1", "Another copy", "engine", "game"},
        {c, "pack", "2", "Newer copy", "engine", "game"},
        {d, "", "", "Legacy", "engine", "game"},
    };
    StoredContentProfile source{target, a, "Example", {{a, d}, {"patch"}, a}, b};
    PortableContentProfile portable;
    CHECK(!exportContentProfile(source, "engine", "game", catalog, portable));
    CHECK(portable.nativeIndex && *portable.nativeIndex == 0);
    CHECK(portable.mods.size() == 2 && portable.mods[1].packageId.empty());
    std::vector<std::string> candidates;
    CHECK(!portableModCandidates(portable, 0, catalog, candidates));
    CHECK((candidates == std::vector<std::string>{a, b}));
    CHECK(!portableModCandidates(portable, 1, catalog, candidates));
    CHECK(candidates.empty());
    std::vector<PortableMatchProposal> proposals;
    CHECK(!proposePortableMatches(portable, catalog, proposals));
    CHECK(proposals.size() == 2);
    CHECK(proposals[0].state == PortableMatchState::kAmbiguous);
    CHECK(proposals[1].state == PortableMatchState::kManifestless);
    CHECK((proposals[1].candidates == std::vector<std::string>{d}));
    auto hintCatalog = catalog;
    hintCatalog[1].name = "Legacy";
    hintCatalog[2].name = "Legacy";
    hintCatalog[2].game = "other";
    CHECK(!proposePortableMatches(portable, hintCatalog, proposals));
    CHECK(proposals[1].state == PortableMatchState::kManifestless);
    CHECK((proposals[1].candidates == std::vector<std::string>{b, d}));
    const std::vector<PortableModCandidate> uniqueCatalog{catalog[0], catalog[3]};
    CHECK(!proposePortableMatches(portable, uniqueCatalog, proposals));
    CHECK(proposals[0].state == PortableMatchState::kUnique);
    CHECK((proposals[0].candidates == std::vector<std::string>{a}));
    StoredContentProfile unconfirmed;
    CHECK(importContentProfile(portable, "engine", "game", target, uniqueCatalog, {}, unconfirmed));
    CHECK(unconfirmed.profileId.empty());
    auto excessive = portable;
    excessive.mods.resize(10001, portable.mods.front());
    CHECK(proposePortableMatches(excessive, catalog, proposals));
    CHECK(proposals.size() == 2 && proposals[0].state == PortableMatchState::kUnique);
    CHECK(writePortableContentProfile(tmp / "too-many-mods.ini", excessive));
    CHECK(!std::filesystem::exists(tmp / "too-many-mods.ini"));
    excessive = portable;
    excessive.officialContent.clear();
    for (size_t i = 0; i < 10000; ++i)
        excessive.officialContent.push_back("patch-" + std::to_string(i));
    CHECK(!proposePortableMatches(excessive, uniqueCatalog, proposals));
    excessive.officialContent.push_back("patch-over-limit");
    CHECK(proposePortableMatches(excessive, uniqueCatalog, proposals));
    CHECK(writePortableContentProfile(tmp / "too-many-official.ini", excessive));
    CHECK(!std::filesystem::exists(tmp / "too-many-official.ini"));
    CHECK(!proposePortableMatches(portable, {}, proposals));
    CHECK(proposals[0].state == PortableMatchState::kMissing);
    portable.mods[1].lastKnown = true;
    portable.metadata["portable"]["meta.note"] = "  preserved text  ";
    portable.metadata["mod:0"]["meta.hint"] = "example";
    const auto path = tmp / "portable.ini";
    CHECK(!writePortableContentProfile(path, portable));
    CHECK(writePortableContentProfile(path, portable));
    PortableContentProfile loaded;
    CHECK(!readPortableContentProfile(path, loaded));
    CHECK(loaded == portable);
    Config exported;
    CHECK(!exported.loadStrict(path, false, kPortableIniLimit, IniValueEncoding::kManaged));
    CHECK(!exported.has("portable", "target_id"));
    CHECK(!exported.has("portable", "profile_id"));
    CHECK(!exported.has("mod:0", "local_id"));
    CHECK(!exported.has("mod:0", "path"));
    CHECK(!exported.has("mod:0", "permissions"));
    auto prohibited = portable;
    prohibited.metadata["mod:0"]["local_id"] = a;
    CHECK(writePortableContentProfile(tmp / "prohibited.ini", prohibited));
    CHECK(!std::filesystem::exists(tmp / "prohibited.ini"));
    StoredContentProfile imported;
    CHECK(importContentProfile(loaded, "engine", "other", target, catalog, {b, d}, imported));
    CHECK(importContentProfile(loaded, "engine", "game", target, catalog, {}, imported));
    CHECK(importContentProfile(loaded, "engine", "game", target, catalog, {c, d}, imported));
    CHECK(importContentProfile(loaded, "engine", "game", target, catalog, {b, b}, imported));
    CHECK(!importContentProfile(loaded, "engine", "game", target, catalog, {b, d}, imported));
    CHECK((imported.choices.enabledMods == std::vector<std::string>{b, d}));
    CHECK(imported.choices.nativeMod == b);
    CHECK(imported.choices.officialContent == source.choices.officialContent);
    CHECK(imported.profileId != source.profileId && imported.revision.empty());
    CHECK(importContentProfile(loaded, "engine", "game", target, {}, {b, d}, imported));
    CHECK(imported.choices.nativeMod == b);
    const auto root = std::filesystem::canonical(tmp);
    std::filesystem::create_directory(root / ("target-" + target));
    ContentImportDraft draft{target, a, "", loaded, {b, ""}, {}, {}};
    {
        ConfigOperationLock held;
        CHECK(!acquireContentTargetLock(root, target, held));
        CHECK(!held.check());
        ConfigOperationLock contender;
        CHECK(acquireContentTargetLock(root, target, contender));
        CHECK(writeContentImportDraft(root, draft));
        StoredContentProfile blocked;
        CHECK(createStoredContentProfile(root, target, "Blocked", {}, blocked));
        CHECK(blocked.profileId.empty());
    }
    CHECK(!writeContentImportDraft(root, draft));
    ContentImportDraft reopened;
    CHECK(!readContentImportDraft(root, target, a, reopened));
    CHECK(reopened.selected == draft.selected);
    CHECK(reopened.portable == loaded);
    Config targetConfig;
    targetConfig.set("game", "engine", "engine");
    targetConfig.set("game", "content.target_id", target);
    ContentTargetInventory inventory;
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.profiles.empty() && inventory.drafts.size() == 1);
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kUnresolved);
    std::vector<DraftModReference> draftReferences;
    CHECK(!inspectDraftModReferences(root, b, draftReferences));
    CHECK(draftReferences.size() == 1);
    // A newly created draft has no previous generation. Missing backup
    // is normal and must not poison the directory iterator error state.
    CHECK(!inspectDraftModReferences(root, d, draftReferences));
    CHECK(draftReferences.empty());
    bool referenced = false;
    CHECK(!inspectProfileAndDraftReferences(root, b, referenced));
    CHECK(referenced);
    CHECK(!inspectProfileAndDraftReferences(root, d, referenced));
    CHECK(!referenced);
    CHECK(materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported));
    auto stale = reopened;
    reopened.selected[1] = d;
    const auto beforeFailure = reopened.revision;
    const auto failed = writeContentImportDraftDetailed(
        root, reopened, [](ConfigSavePoint point) { return point == ConfigSavePoint::kSerialize; });
    CHECK(failed.state == ConfigSaveState::kFailed);
    CHECK(reopened.revision == beforeFailure);
    const auto interrupted = writeContentImportDraftDetailed(
        root, reopened, [](ConfigSavePoint point) { return point == ConfigSavePoint::kFinalize; });
    CHECK(interrupted.state == ConfigSaveState::kRecoveryRequired);
    CHECK(reopened.revision == beforeFailure);
    ContentImportDraft blockedRead = reopened;
    CHECK(readContentImportDraft(root, target, a, blockedRead));
    CHECK(blockedRead.revision == beforeFailure);
    CHECK(materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported));
    CHECK(writeContentImportDraftDetailed(root, reopened).state == ConfigSaveState::kRecoveryRequired);
    {
        ConfigOperationLock held;
        CHECK(!acquireContentTargetLock(root, target, held));
        CHECK(reconcileContentImportDraft(root, target, a).state == ConfigReconcileState::kBlocked);
    }
    CHECK(reconcileContentImportDraft(root, target, a).state == ConfigReconcileState::kCompleted);
    CHECK(!readContentImportDraft(root, target, a, reopened));
    CHECK(reopened.selected[1] == d);
    CHECK(reopened.revision != beforeFailure);
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kReady);
    CHECK(!inspectDraftModReferences(root, b, draftReferences));
    CHECK(draftReferences.size() == 2);
    CHECK(!inspectDraftModReferences(root, d, draftReferences));
    CHECK(draftReferences.size() == 1);
    // A damaged previous generation must not turn a reference scan into
    // a successful negative result, even when the primary is readable.
    const auto previousDraft = root / ("target-" + target) / ("draft-" + a + ".ini.previous");
    const auto savedPrevious = root / "saved-draft-previous.ini";
    std::filesystem::copy_file(previousDraft, savedPrevious);
    std::filesystem::resize_file(previousDraft, kPortableIniLimit + 1);
    CHECK(inspectDraftModReferences(root, d, draftReferences));
    CHECK(draftReferences.size() == 1);
    CHECK(draftReferences[0].draftId == a);
    CHECK(draftReferences[0].targetId == target);
    CHECK(!draftReferences[0].previous);
    referenced = true;
    CHECK(inspectProfileAndDraftReferences(root, d, referenced));
    CHECK(referenced);
    referenced = false;
    CHECK(inspectProfileAndDraftReferences(root, b, referenced));
    CHECK(!referenced);
    CHECK(std::filesystem::file_size(previousDraft) == kPortableIniLimit + 1);
    std::filesystem::copy_file(savedPrevious, previousDraft, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::remove(savedPrevious);
    CHECK(!inspectDraftModReferences(root, d, draftReferences));
    CHECK(draftReferences.size() == 1);
    CHECK(writeContentImportDraft(root, stale));
    CHECK(materializeContentImportDraft(root, stale, "engine", "game", catalog, imported));
    // Interrupt after the reservation has been published but before its
    // transaction is finalized. No profile may be created on this call.
    CHECK(materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported,
                                        [](ConfigSavePoint point) { return point == ConfigSavePoint::kFinalize; }));
    CHECK(reconcileContentImportDraft(root, target, a).state == ConfigReconcileState::kCompleted);
    CHECK(!readContentImportDraft(root, target, a, reopened));
    CHECK(!reopened.reservedProfileId.empty());
    const auto reservedAfterFailure = reopened.reservedProfileId;
    Config authority;
    CHECK(!authority.loadStrict(root / "main.ini", true));
    authority.set("game", "engine", "engine");
    authority.set("game", "content.target_id", target);
    authority.set("game", "content.active_profile", reservedAfterFailure);
    CHECK(!authority.saveRecoverable());
    CHECK(materializeTargetContentImportDraft(authority, "game", root, reopened, "engine", "game", catalog, imported));
    authority.unset("game", "content.active_profile");
    authority.set("game", "content.migration.other.id", reservedAfterFailure);
    authority.set("game", "content.migration.other.state", "reserved");
    authority.set("game", "content.migration.other.evidence", "test");
    CHECK(!authority.saveRecoverable());
    CHECK(materializeTargetContentImportDraft(authority, "game", root, reopened, "engine", "game", catalog, imported));
    authority.unset("game", "content.migration.other.id");
    authority.unset("game", "content.migration.other.state");
    authority.unset("game", "content.migration.other.evidence");
    CHECK(!authority.saveRecoverable());
    // Previous main generations retain migration mapping references.
    bool managedReference = false;
    CHECK(inspectManagedModReferences(root / "main.ini", root, b, managedReference));
    Config legacy = authority;
    legacy.set("game", "content.old.schema", "1");
    legacy.set("game", "content.old.mods", c);
    legacy.set("game", "content.old.official", "");
    legacy.set("game", "content.old.native", "");
    CHECK(!inspectEmbeddedModReferences(legacy, c, managedReference));
    CHECK(managedReference);
    legacy.set("game", "content.migration.old.id", reservedAfterFailure);
    legacy.set("game", "content.migration.old.state", "reserved");
    legacy.set("game", "content.migration.old.evidence", "4:Name32:" + c + "0:0:3:old32:" + c);
    CHECK(!inspectEmbeddedModReferences(legacy, c, managedReference));
    CHECK(managedReference);
    legacy.set("game", "content.migration.old.evidence", "99:short");
    CHECK(inspectEmbeddedModReferences(legacy, c, managedReference));
    Config shortId = authority;
    shortId.set("game", "content.migration.x.id", reservedAfterFailure);
    shortId.set("game", "content.migration.x.state", "reserved");
    shortId.set("game", "content.migration.x.evidence", "4:Name32:" + c + "0:0:1:x32:" + c);
    CHECK(!inspectEmbeddedModReferences(shortId, c, managedReference));
    CHECK(managedReference);
    shortId.set("game", "content.mods", c);
    CHECK(inspectEmbeddedModReferences(shortId, c, managedReference));
    auto staleAuthority = authority;
    authority.set("game", "unrelated", "new");
    CHECK(!authority.saveRecoverable());
    CHECK(!inspectManagedModReferences(root / "main.ini", root, b, managedReference));
    CHECK(managedReference);
    std::filesystem::create_directory(root / "registered-copy");
    LocalModRegistry removalRegistry;
    CHECK(!removalRegistry.load(root / "registry.ini"));
    std::string removalId;
    CHECK(!removalRegistry.registerFolder("game", root / "registered-copy", "unused", removalId));
    CHECK(!removalRegistry.save());
    const auto removalRecord = removalRegistry.records().front();
    const auto mainPrevious = root / "main.ini.previous";
    const auto savedMainPrevious = root / "saved-main-previous.ini";
    std::filesystem::copy_file(mainPrevious, savedMainPrevious);
    std::filesystem::resize_file(mainPrevious, kMainIniLimit + 1);
    managedReference = true;
    CHECK(inspectManagedModReferences(root / "main.ini", root, removalId, managedReference));
    CHECK(managedReference);
    CHECK(removeUnreferencedLocalMod(root / "registry.ini", root / "main.ini", root, removalRecord).error);
    CHECK(!removalRegistry.load(root / "registry.ini"));
    CHECK(removalRegistry.records().size() == 1);
    CHECK(removalRegistry.records().front() == removalRecord);
    CHECK(std::filesystem::file_size(mainPrevious) == kMainIniLimit + 1);
    std::filesystem::copy_file(savedMainPrevious, mainPrevious, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::remove(savedMainPrevious);
    CHECK(!inspectManagedModReferences(root / "main.ini", root, removalId, managedReference));
    CHECK(!managedReference);
    StoredContentProfile missingSource{target, a, "Missing", {{a, removalId}, {}, removalId}, b};
    PortableContentProfile missingExport;
    CHECK(!exportContentProfileWithRegistry(missingSource, "engine", "game", catalog, removalRegistry, missingExport));
    CHECK(missingExport.mods.size() == 2 && missingExport.nativeIndex == 1);
    CHECK(!missingExport.mods[0].lastKnown && missingExport.mods[1].lastKnown);
    CHECK(missingExport.mods[1].packageId == "unused");
    {
        ConfigOperationLock held;
        CHECK(!acquireContentTargetLock(root, target, held));
        CHECK(removeUnreferencedLocalMod(root / "registry.ini", root / "main.ini", root, removalRecord).error);
        CHECK(!removalRegistry.load(root / "registry.ini"));
        CHECK(removalRegistry.records().size() == 1);
    }
    CHECK(removeUnreferencedLocalMod(root / "registry.ini", root / "main.ini", root, removalRecord,
                                     [](ConfigSavePoint point) { return point == ConfigSavePoint::kSerialize; })
              .error);
    CHECK(!removalRegistry.load(root / "registry.ini"));
    CHECK(removalRegistry.records().size() == 1);
    CHECK(!removeUnreferencedLocalMod(root / "registry.ini", root / "main.ini", root, removalRecord).error);
    CHECK(!removalRegistry.load(root / "registry.ini"));
    CHECK(removalRegistry.records().empty());
    CHECK(std::filesystem::exists(root / "registered-copy"));
    CHECK(materializeTargetContentImportDraft(staleAuthority, "game", root, reopened, "engine", "game", catalog,
                                              imported));
    std::set<std::string> occupied;
    CHECK(!collectOccupiedProfileIds(root, target, nullptr, occupied));
    CHECK(occupied.contains(reservedAfterFailure));
    targetConfig.set("game", "content.migration.other.id", c);
    CHECK(!collectOccupiedProfileIds(root, target, &targetConfig, occupied));
    CHECK(occupied.contains(c) && occupied.contains(reservedAfterFailure));
    targetConfig.unset("game", "content.migration.other.id");
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kReserved);
    ContentImportDraft disposition;
    CHECK(!retainContentImportDraft(root, reopened, disposition).error);
    CHECK(disposition.reservedProfileId == reservedAfterFailure);
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kRetained);
    CHECK(materializeContentImportDraft(root, disposition, "engine", "game", catalog, imported));
    CHECK(writeContentImportDraft(root, disposition));
    CHECK(reopenContentImportDraft(root, reopened, disposition).error);
    CHECK(!abandonEmptyContentImportDraft(root, disposition, disposition).error);
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kAbandoned);
    CHECK(materializeContentImportDraft(root, disposition, "engine", "game", catalog, imported));
    CHECK(!reopenContentImportDraft(root, disposition, reopened).error);
    CHECK(reopened.reservedProfileId == reservedAfterFailure);
    const auto outputBeforeInterruption = imported;
    // Interrupt publication of the reserved profile itself, then reconcile
    // using the profile recovery API and retry the original draft.
    CHECK(materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported, {},
                                        [](ConfigSavePoint point) { return point == ConfigSavePoint::kFinalize; }));
    CHECK(imported.profileId == outputBeforeInterruption.profileId);
    CHECK(imported.revision == outputBeforeInterruption.revision);
    CHECK(imported.name == outputBeforeInterruption.name);
    CHECK(reconcileStoredProfile(root, target, reservedAfterFailure).state == ConfigReconcileState::kCompleted);
    // A matching profile is not yet a completed draft if recording fails.
    CHECK(materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported, {}, {},
                                        [](ConfigSavePoint point) { return point == ConfigSavePoint::kSerialize; }));
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kMatchingProfile);
    CHECK(imported.profileId == outputBeforeInterruption.profileId);
    CHECK(imported.revision == outputBeforeInterruption.revision);
    CHECK(imported.name == outputBeforeInterruption.name);
    CHECK(checkDraftProfileUse(root, target, reservedAfterFailure));
    Config selected = targetConfig;
    selected.set("game", "content.active_profile", reservedAfterFailure);
    StoredContentProfile unfinished;
    CHECK(!readStoredContentProfile(root, target, reservedAfterFailure, unfinished));
    CHECK(readSelectedContentProfile(selected, "game", root, imported));
    CHECK(inspectContentSelection(selected, "game", root).state == ContentSelectionState::kUnavailable);
    CHECK(updateProfileFromImportDraft(root, reopened, "engine", "game", catalog, unfinished, imported));
    CHECK(abandonEmptyContentImportDraft(root, reopened, disposition).error);
    CHECK(!retainContentImportDraft(root, reopened, disposition).error);
    CHECK(!reopenContentImportDraft(root, disposition, reopened).error);
    CHECK(materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported, {}, {},
                                        [](ConfigSavePoint point) { return point == ConfigSavePoint::kFinalize; }));
    CHECK(reconcileContentImportDraft(root, target, a).state == ConfigReconcileState::kCompleted);
    CHECK(!readContentImportDraft(root, target, a, reopened));
    CHECK(!reopened.completedProfileRevision.empty());
    CHECK(!materializeTargetContentImportDraft(authority, "game", root, reopened, "engine", "game", catalog, imported));
    CHECK(imported.profileId == reservedAfterFailure);
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.profiles.size() == 1);
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kCompleted);
    CHECK(!checkDraftProfileUse(root, target, reservedAfterFailure));
    CHECK(!readSelectedContentProfile(selected, "game", root, imported));
    CHECK(reopened.completedProfileRevision == imported.revision);
    CHECK(retainContentImportDraft(root, reopened, disposition).error);
    CHECK(abandonEmptyContentImportDraft(root, reopened, disposition).error);
    CHECK(imported.choices.nativeMod == b);
    CHECK(imported.profileId != a);
    const auto reserved = imported.profileId;
    CHECK(!readContentImportDraft(root, target, a, reopened));
    CHECK(reopened.reservedProfileId == reserved);
    auto tampered = reopened;
    tampered.reservedProfileId.clear();
    CHECK(materializeContentImportDraft(root, tampered, "engine", "game", catalog, imported));
    CHECK(!materializeContentImportDraft(root, reopened, "engine", "game", catalog, imported));
    CHECK(imported.profileId == reserved);
    auto changed = reopened;
    changed.selected[1].clear();
    CHECK(writeContentImportDraft(root, changed));
    const auto previous = imported;
    CHECK(updateProfileFromImportDraft(root, stale, "engine", "game", catalog, previous, imported));
    CHECK(updateTargetProfileFromImportDraft(staleAuthority, "game", root, reopened, "engine", "game", catalog,
                                             previous, imported)
              .error);
    CHECK(imported.revision == previous.revision);
    CHECK(updateTargetProfileFromImportDraft(authority, "game", root, reopened, "engine", "game", catalog, previous,
                                             imported,
                                             [](ConfigSavePoint point) { return point == ConfigSavePoint::kSerialize; })
              .error);
    CHECK(imported.revision == previous.revision);
    CHECK(!updateTargetProfileFromImportDraft(authority, "game", root, reopened, "engine", "game", catalog, previous,
                                              imported)
               .error);
    CHECK(!authority.has("game", "content.active_profile"));
    CHECK(imported.profileId == previous.profileId);
    CHECK(imported.name == previous.name);
    CHECK(imported.revision != previous.revision);
    CHECK(updateProfileFromImportDraft(root, reopened, "engine", "game", catalog, previous, imported));
    CHECK(imported.choices.nativeMod == b);
    imported.name = "Renamed after import";
    CHECK(!writeStoredContentProfile(root, imported));
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kCompleted);
    // Damaged evidence on an unrelated target cannot silently alter the
    // selected target's saved choices or prevent ordinary selection.
    Config unrelated = selected;
    unrelated.set("other", "content.migration.x.state", "broken");
    CHECK(!readSelectedContentProfile(unrelated, "game", root, imported));
    CHECK(!materializeContentImportDraft(root, reopened, "engine", "game", {}, imported));
    CHECK(imported.name == "Renamed after import");
    StoredContentProfile fresh;
    CHECK(createTargetContentProfile(staleAuthority, "game", root, "Stale", {}, fresh));
    CHECK(!createTargetContentProfile(authority, "game", root, "Fresh", {}, fresh));
    CHECK(fresh.profileId != reserved && fresh.targetId == target);
    CHECK(!authority.has("game", "content.active_profile"));
    authority.set("game", "gameid", "different");
    CHECK(!authority.saveRecoverable());
    CHECK(materializeTargetContentImportDraft(authority, "game", root, reopened, "engine", "game", catalog, imported));
    authority.set("game", "gameid", "game");
    CHECK(!authority.saveRecoverable());
    CHECK(!retireTargetContentProfile(authority, "game", root, imported).error);
    CHECK(!inspectContentTargetInventory(authority, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kCompleted);
    CHECK(updateTargetProfileFromImportDraft(authority, "game", root, reopened, "engine", "game", catalog, imported,
                                             imported)
              .error);
    CHECK(!reopenRetiredContentProfile(authority, "game", root, imported).error);
    auto forged = reopened;
    forged.completedProfileRevision = b;
    CHECK(writeContentImportDraft(root, forged));
    const auto draftFile = root / ("target-" + target) / ("draft-" + a + ".ini");
    std::filesystem::resize_file(draftFile, kPortableIniLimit + 1);
    auto oversizedDraft = reopened;
    CHECK(readContentImportDraft(root, target, a, oversizedDraft));
    CHECK(oversizedDraft == reopened);
    CHECK(writeContentImportDraft(root, oversizedDraft));
    CHECK(oversizedDraft == reopened);
    CHECK(std::filesystem::file_size(draftFile) == kPortableIniLimit + 1);
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kBlocked);
    CHECK(!inventory.drafts[0].primaryUsable);
    CHECK(checkDraftProfileUse(root, target, reserved));
    std::ofstream(draftFile) << "invalid draft";
    CHECK(!inspectContentTargetInventory(targetConfig, "game", root, inventory));
    CHECK(inventory.drafts[0].state == ContentDraftLifecycle::kBlocked);
    CHECK(!inventory.drafts[0].primaryUsable);
    CHECK(checkDraftProfileUse(root, target, reserved));
    CHECK(readSelectedContentProfile(selected, "game", root, imported));
    const auto oversizedPortable = tmp / "oversized-portable.ini";
    CHECK(!writePortableContentProfile(oversizedPortable, portable));
    std::filesystem::resize_file(oversizedPortable, kPortableIniLimit + 1);
    CHECK(readPortableContentProfile(oversizedPortable, loaded));
    CHECK(loaded == portable);
    CHECK(writePortableContentProfile(oversizedPortable, portable));
    CHECK(std::filesystem::file_size(oversizedPortable) == kPortableIniLimit + 1);
    Config edited;
    CHECK(!edited.loadStrict(path, false, kPortableIniLimit, IniValueEncoding::kManaged));
    edited.set("mod:0", "required_features", "future.feature");
    CHECK(!edited.saveRecoverable());
    CHECK(readPortableContentProfile(path, loaded));
    CHECK(loaded == portable);
    std::ofstream(path) << "[portable]\nschema=2\n";
    CHECK(readPortableContentProfile(path, loaded));
    CHECK(loaded == portable);
}

// A portable profile's per-resource choices (P6.1): by slot or release,
// kept through the file, refused when damaged.
void testPortableChoices(const std::filesystem::path &tmp) {
    PortableContentProfile portable;
    portable.engine = "engine";
    portable.game = "game";
    portable.name = "Chosen";
    portable.mods = {{"pack", "1", "Pack"}, {"", "", "Legacy"}};
    portable.resourceChoices = {{"maps/a.map", 1}, {"sound/b.wav", std::nullopt}};
    const auto path = tmp / "chosen.ini";
    CHECK(!writePortableContentProfile(path, portable));
    PortableContentProfile loaded;
    CHECK(!readPortableContentProfile(path, loaded));
    CHECK(loaded == portable);
    std::string original;
    {
        std::ifstream in(path, std::ios::binary);
        original.assign(std::istreambuf_iterator<char>(in), {});
    }
    // The file with `from` changed to `to`; whether it is refused.
    const auto refused = [&](const std::string &from, const std::string &to) {
        std::string text = original;
        const auto at = text.find(from);
        CHECK(at != std::string::npos);
        if (at != std::string::npos)
            text.replace(at, from.size(), to);
        const auto changed = tmp / "changed.ini";
        std::filesystem::remove(changed);
        std::ofstream(changed, std::ios::binary) << text;
        PortableContentProfile out;
        return bool(readPortableContentProfile(changed, out));
    };
    CHECK(refused("1:maps/a.map", "2:maps/a.map"));
    CHECK(refused("1:maps/a.map", "x:maps/a.map"));
    CHECK(refused("1:maps/a.map", "1:../a.map"));
    CHECK(refused("1:maps/a.map", "release:sound/b.wav"));
    CHECK(refused("resource-choices", "resource-choices,more"));
    CHECK(!refused("1:maps/a.map", "0:maps/a.map"));

    // A slot past the mods isn't written.
    portable.resourceChoices = {{"a", 2}};
    CHECK(writePortableContentProfile(tmp / "bad.ini", portable));
}

void testPortableSources(const std::filesystem::path &tmp) {
    const std::string a(32, 'a');
    const std::string b(32, 'b');
    const std::string c(32, 'c');
    const std::string target(32, 'e');
    const std::string shared(64, '1');
    const std::string other(64, '2');
    const ContentSigner signer{"minisign", "B2FF1E45E6228E8A", "RWSKji"};
    const PortableModSource source{shared, "car pack.zip", signer, "https://mods.example/car"};
    std::vector<PortableModCandidate> catalog{
        {a, "car", "1", "Car", "engine", "game", {other, shared}, source},
        {b, "car", "1", "Car", "engine", "game", {other}, {other, "car.zip", {}, ""}},
        {c, "", "", "Renamed", "engine", "game", {shared}, {shared, "x.zip", signer, ""}},
    };

    // An export names the copy's package.
    StoredContentProfile profile{target, a, "Shared", {{a}, {}, ""}, a};
    PortableContentProfile portable;
    CHECK(!exportContentProfile(profile, "engine", "game", catalog, portable));
    CHECK(portable.mods.size() == 1 && portable.mods[0].source == source);

    // Written and read back as it was; a file without them reads as before.
    const auto path = tmp / "shared.ini";
    CHECK(!writePortableContentProfile(path, portable));
    PortableContentProfile read;
    CHECK(!readPortableContentProfile(path, read) && read == portable);
    {
        std::ifstream in(path, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), {}};
        CHECK(text.find("source.sha256=" + shared) != std::string::npos &&
              text.find("source.link=https://mods.example/car") != std::string::npos &&
              text.find("source.signer_key=RWSKji") != std::string::npos);
    }
    auto plain = portable;
    plain.mods[0].source = {};
    CHECK(!writePortableContentProfile(tmp / "plain.ini", plain));
    CHECK(!readPortableContentProfile(tmp / "plain.ini", read) && read == plain);
    {
        std::ifstream in(tmp / "plain.ini", std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), {}};
        CHECK(text.find("source.") == std::string::npos);
    }

    // A draft keeps each mod's source.
    const auto drafts = std::filesystem::canonical(tmp);
    std::filesystem::create_directory(drafts / ("target-" + target));
    ContentImportDraft draft{target, b, "", portable, {""}, {}, {}};
    CHECK(!writeContentImportDraft(drafts, draft));
    ContentImportDraft reopened;
    CHECK(!readContentImportDraft(drafts, target, b, reopened));
    CHECK(reopened.portable == portable);

    // Each copy compared with the package named: the same, another, or not known.
    std::vector<PortableMatchProposal> proposals;
    catalog.push_back({std::string(32, 'd'), "car", "1", "Car", "engine", "game"});
    CHECK(!proposePortableMatches(portable, catalog, proposals));
    CHECK(proposals.size() == 1 && proposals[0].state == PortableMatchState::kAmbiguous);
    const std::vector<std::string> cars{a, b, std::string(32, 'd')};
    CHECK(proposals[0].candidates == cars);
    CHECK((proposals[0].sources == std::vector<PortableCandidateSource>{{PortableSourceMatch::kSame, false},
                                                                        {PortableSourceMatch::kDifferent, true},
                                                                        {PortableSourceMatch::kUnknown, true}}));
    // A profile that names no package compares nothing, and no signer, none.
    CHECK(!proposePortableMatches(plain, catalog, proposals));
    CHECK((proposals[0].sources == std::vector<PortableCandidateSource>(3)));

    // Without a package ID, the very package is a candidate whatever its name.
    auto legacy = portable;
    legacy.mods[0].packageId.clear();
    legacy.mods[0].version.clear();
    legacy.mods[0].name = "Old name";
    CHECK(!proposePortableMatches(legacy, catalog, proposals));
    CHECK(proposals[0].state == PortableMatchState::kManifestless);
    CHECK((proposals[0].candidates == std::vector<std::string>{a, c}));
    CHECK((proposals[0].sources == std::vector<PortableCandidateSource>{{PortableSourceMatch::kSame, false},
                                                                        {PortableSourceMatch::kSame, false}}));

    // Only what Reluva writes is read: a part that isn't is a profile refused.
    for (const auto &bad : std::vector<PortableModSource>{
             {std::string(63, '1'), "", {}, ""},
             {std::string(64, 'A'), "", {}, ""},
             {"", "two\nlines", {}, ""},
             {"", "", {"PGP", "x", "y"}, ""},
             {"", "", {"SSH", "x", ""}, ""},
             {"", "", {"", "x", ""}, ""},
             {"", "", {}, "ftp://mods.example/car"},
             {"", "", {}, "https://mods.example/car?token=secret"},
             {"", "", {}, "https://user:pass@mods.example/car"},
             {"", "", {}, "https://mods.example/car#part"},
         }) {
        auto refused = portable;
        refused.mods[0].source = bad;
        CHECK(writePortableContentProfile(tmp / "refused.ini", refused));
        CHECK(proposePortableMatches(refused, catalog, proposals));
        auto badCatalog = catalog;
        badCatalog[0].source = bad;
        CHECK(proposePortableMatches(portable, badCatalog, proposals));
    }
    std::ofstream(tmp / "edited.ini", std::ios::binary)
        << "[portable]\nschema=1\nengine=engine\ngame=game\nname=Edited\nmods=1\nofficial=0\nnative=\n"
           "[mod:0]\npackage=car\nversion=1\nname=Car\nsource.link=https://a.example/?id=1\n";
    CHECK(readPortableContentProfile(tmp / "edited.ini", read));
}

// A profile's language goes with it: a slot of its own after the mods,
// chosen again on import as the language, and refused by a Reluva that
// doesn't know it.
void testPortableTranslation(const std::filesystem::path &tmp) {
    const std::string mod(32, 'a');
    const std::string french(32, 'b');
    const std::string target(32, 'e');
    std::vector<PortableModCandidate> catalog{{mod, "pack", "1", "Pack", "engine", "game"},
                                              {french, "motoe-fr", "2", "French", "engine", "game"}};
    catalog[1].translation = true;
    StoredContentProfile source{target, std::string(32, 'c'), "En français", {{mod}, {}, ""}, ""};
    source.choices.resourceChoices = {{"text/a.txt", mod}};
    source.choices.translation = french;
    PortableContentProfile portable;
    CHECK(!exportContentProfile(source, "engine", "game", catalog, portable));
    CHECK(portable.mods.size() == 2 && portable.mods[1].packageId == "motoe-fr");
    CHECK(portable.translationIndex == 1u);
    CHECK(portable.resourceChoices.at("text/a.txt") == 0u);
    // Only a translation is a language.
    auto notOne = catalog;
    notOne[1].translation = false;
    PortableContentProfile refused;
    CHECK(exportContentProfile(source, "engine", "game", notOne, refused));

    const auto path = tmp / "french.ini";
    CHECK(!writePortableContentProfile(path, portable));
    PortableContentProfile loaded;
    CHECK(!readPortableContentProfile(path, loaded));
    CHECK(loaded == portable);
    StoredContentProfile imported;
    CHECK(!importContentProfile(loaded, "engine", "game", target, catalog, {mod, french}, imported));
    CHECK(imported.choices.enabledMods == std::vector<std::string>{mod});
    CHECK(imported.choices.translation == french);
    CHECK(imported.choices.resourceChoices == source.choices.resourceChoices);
    CHECK((portableEnabledMods(loaded, {mod, french}) == std::vector<std::string>{mod}));
    // The copies swapped: the translation as a mod, the mod as the language.
    CHECK(importContentProfile(loaded, "engine", "game", target, catalog, {french, mod}, imported));
    CHECK(importContentProfile(loaded, "engine", "game", target, notOne, {mod, french}, imported));

    std::string original;
    {
        std::ifstream in(path, std::ios::binary);
        original.assign(std::istreambuf_iterator<char>(in), {});
    }
    const auto readChanged = [&](const std::string &from, const std::string &to) {
        std::string text = original;
        const auto at = text.find(from);
        CHECK(at != std::string::npos);
        if (at != std::string::npos)
            text.replace(at, from.size(), to);
        const auto changed = tmp / "changed.ini";
        std::filesystem::remove(changed);
        std::ofstream(changed, std::ios::binary) << text;
        PortableContentProfile out;
        return bool(readPortableContentProfile(changed, out));
    };
    CHECK(original.find("[translation]") != std::string::npos);
    CHECK(readChanged("slot=1", "slot=2"));
    CHECK(readChanged("slot=1", "slot=x"));
    CHECK(readChanged("required_features=translation", "required_features=translation,more"));
    CHECK(readChanged("required_features=translation", "kind=translation"));
    CHECK(!readChanged("slot=1", "slot=1"));
    // A per-resource choice can't be the language's.
    auto choice = portable;
    choice.resourceChoices = {{"text/a.txt", 1}};
    CHECK(writePortableContentProfile(tmp / "bad.ini", choice));
    // Nor can the mod that runs as the game.
    choice = portable;
    choice.nativeIndex = 1;
    CHECK(writePortableContentProfile(tmp / "bad.ini", choice));

    // A draft keeps it.
    const auto drafts = std::filesystem::canonical(tmp);
    std::filesystem::create_directory(drafts / ("target-" + target));
    ContentImportDraft draft{target, std::string(32, 'd'), "", portable, {mod, ""}, {}, {}};
    CHECK(!writeContentImportDraft(drafts, draft));
    ContentImportDraft reopened;
    CHECK(!readContentImportDraft(drafts, target, draft.draftId, reopened));
    CHECK(reopened.portable.translationIndex == 1u);
}

// Its subtitles setting goes with it too: a key of [portable], which a
// Reluva without subtitles leaves; none written for the game's way.
void testPortableSubtitles(const std::filesystem::path &tmp) {
    const std::string target(32, 'e');
    StoredContentProfile source{target, std::string(32, 'c'), "Spoken", {{}, {}, ""}, ""};
    source.choices.subtitles = "speaker";
    PortableContentProfile portable;
    CHECK(!exportContentProfile(source, "engine", "game", {}, portable));
    CHECK(portable.subtitles == "speaker");
    const auto path = tmp / "spoken.ini";
    CHECK(!writePortableContentProfile(path, portable));
    std::string text;
    {
        std::ifstream in(path, std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), {});
    }
    CHECK(text.find("subtitles=speaker") != std::string::npos);
    PortableContentProfile loaded;
    CHECK(!readPortableContentProfile(path, loaded) && loaded.subtitles == "speaker");
    StoredContentProfile imported;
    CHECK(!importContentProfile(loaded, "engine", "game", target, {}, {}, imported));
    CHECK(imported.choices.subtitles == "speaker");

    source.choices.subtitles.clear();
    CHECK(!exportContentProfile(source, "engine", "game", {}, portable) && portable.subtitles.empty());
    CHECK(!writePortableContentProfile(tmp / "gameway.ini", portable));
    {
        std::ifstream in(tmp / "gameway.ini", std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), {});
    }
    CHECK(text.find("subtitles") == std::string::npos);
    // Only the settings a profile can hold.
    portable.subtitles = "loud";
    CHECK(writePortableContentProfile(tmp / "loud.ini", portable));
    std::ofstream(tmp / "edited.ini", std::ios::binary)
        << "[portable]\nschema=1\nengine=engine\ngame=game\nname=Edited\nmods=0\nofficial=0\nnative=\n"
           "subtitles=loud\n";
    CHECK(readPortableContentProfile(tmp / "edited.ini", loaded));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_transfer",
                                        {
                                            {"portable profile transfer", testTransfer},
                                            {"portable choices", testPortableChoices},
                                            {"portable sources", testPortableSources},
                                            {"portable translation", testPortableTranslation},
                                            {"portable subtitles", testPortableSubtitles},
                                        });

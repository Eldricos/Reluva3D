// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mod_catalog.h"
#include "common/content_profile.h"
#include "common/content_mount.h"
#include "common/content_path_checks.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <cstdio>

using namespace reluva;

namespace {

void testCatalog(const std::filesystem::path &tmp) {
    const auto root = tmp / "mods";
    std::vector<ModInfo> mods;
    CHECK(!discoverMods(root, mods) && mods.empty());
    std::filesystem::create_directories(root / "My Mod");
    std::filesystem::create_directories(root / "Patch");
    std::ofstream(root / "Patch" / "Reluva.Mod.INI")
        << "[mod]\nschema=1\nid=patch\nname=Better Patch\ntype=patch\n"
           "[dependencies]\nrequired=folder.my_20mod\n[compatibility]\nengine=test\n";
    CHECK(!discoverMods(root, mods));
    CHECK(mods.size() == 2);
    if (mods.size() != 2)
        return;
    CHECK(mods[0].name == "My Mod" && mods[0].id == "folder.my_20mod");
    CHECK(mods[1].name == "Better Patch" && mods[1].kind == ContentKind::kCompatibilityPatch);
    CHECK(!validateMods(mods, {"folder.my_20mod", "patch"}, "test", "game"));
    CHECK(validateMods(mods, {"patch"}, "test", "game"));
    CHECK(validateMods(mods, {"patch", "folder.my_20mod"}, "test", "game"));
    CHECK(validateMods(mods, {"folder.my_20mod", "patch"}, "other", "game"));
    CHECK(!validateMods(mods, {}, "test", "game"));
    auto invalid = mods;
    invalid[0].id = "../bad";
    CHECK(validateMods(invalid, {}, "test", "game"));
    invalid = mods;
    invalid[0].kind = ContentKind::kOfficialPatch;
    CHECK(validateMods(invalid, {}, "test", "game"));
    invalid = mods;
    invalid[0].engine = "../bad";
    CHECK(validateMods(invalid, {}, "test", "game"));
    invalid = mods;
    invalid[0].game = "bad/game";
    CHECK(validateMods(invalid, {}, "test", "game"));
    invalid = mods;
    invalid[0].conflicts = {"bad/id"};
    CHECK(validateMods(invalid, {}, "test", "game"));
    invalid[0].conflicts = {"patch", "patch"};
    CHECK(validateMods(invalid, {}, "test", "game"));
    mods[0].required = {"patch"};
    CHECK(validateMods(mods, {"folder.my_20mod", "patch"}, "test", "game"));
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=2\n";
    CHECK(discoverMods(root, mods));
    CHECK(mods.size() == 2);
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\ntype=official_patch\n";
    CHECK(discoverMods(root, mods));
    // Optional enhancements are Reluva's own; a community manifest cannot claim the class.
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\ntype=enhancement\n";
    CHECK(discoverMods(root, mods));
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\nid=same\n";
    std::ofstream(root / "My Mod" / "reluva.mod.ini") << "[mod]\nschema=1\nid=SAME\n";
    CHECK(discoverMods(root, mods));
    std::filesystem::remove(root / "My Mod" / "reluva.mod.ini");
    std::ofstream(root / "Patch" / "Reluva.Mod.INI", std::ios::binary) << "\xef\xbb\xbf[mod]\nschema=1\nid=patch\n";
    CHECK(!discoverMods(root, mods));
    std::ofstream(root / "Patch" / "Reluva.Mod.INI", std::ios::binary) << std::string(65537, 'x');
    CHECK(discoverMods(root, mods));
    CHECK(mods.size() == 2 && mods.back().id == "patch");
    // Dotted extension sections/keys cannot impersonate real schema fields.
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\nid=patch\n"
                                                        "[compatibility]\nengine=test\nengine.extra=one\n"
                                                        "[compatibility.engine]\nextra=two\n";
    CHECK(!discoverMods(root, mods));
    CHECK(mods.back().engine == "test");
    const auto previous = mods;
    for (const auto *invalidManifest :
         {"[mod]\nschema=1\nrequired_features=future\n", "[mod]\nschema=1\n[extension]\nrequired_features=future\n",
          "[mod]\nschema=1\n[MOD]\nname=duplicate\n", "[mod]\nschema=1\n[compatibility]\nengine=../bad\n",
          "[mod]\nschema=1\n[compatibility]\ngame=bad/game\n"}) {
        std::ofstream(root / "Patch" / "Reluva.Mod.INI") << invalidManifest;
        CHECK(discoverMods(root, mods));
        CHECK(mods == previous);
    }
    std::ofstream(root / "Patch" / "Reluva.Mod.INI")
        << "[mod]\nschema=1\nrequired_features=\n[extension]\noptional=unknown\n";
    CHECK(!discoverMods(root, mods));
    mods = previous;
    for (const auto *invalidUtf8 : {"\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe2\x82", "\x80"}) {
        std::ofstream(root / "Patch" / "Reluva.Mod.INI", std::ios::binary)
            << "[mod]\nschema=1\nname=" << invalidUtf8 << "\n";
        CHECK(discoverMods(root, mods));
        CHECK(mods == previous);
    }
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\nID=patch\nid=other\n";
    CHECK(discoverMods(root, mods));
    CHECK(mods == previous);
    std::ofstream(root / "Patch" / "Reluva.Mod.INI", std::ios::binary)
        << "[mod]\nschema=1\nname=bad" << '\0' << "name\n";
    CHECK(discoverMods(root, mods));
    CHECK(mods == previous);
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\nid=folder.reserved\n";
    CHECK(discoverMods(root, mods));
    CHECK(mods == previous);
    std::ofstream(root / "Patch" / "Reluva.Mod.INI") << "[mod]\nschema=1\n[dependencies]\nrequired=one,ONE\n";
    CHECK(discoverMods(root, mods));
    CHECK(mods == previous);
}

void testDiscoveryDepth(const std::filesystem::path &tmp) {
    const auto root = tmp / "mods";
    auto nested = root / "Example";
    std::filesystem::create_directories(nested);
    for (int i = 0; i < 32; ++i)
        nested /= "d";
    std::filesystem::create_directories(nested);
    std::vector<ModInfo> mods;
    CHECK(!discoverMods(root, mods));
    CHECK(mods.size() == 1);
    const auto previous = mods;
    std::filesystem::create_directory(nested / "d");
    CHECK(discoverMods(root, mods));
    CHECK(mods == previous);
}

void testDiscoveryBudget(const std::filesystem::path &tmp) {
    const auto root = tmp / "mods";
    std::filesystem::create_directories(root / "First");
    std::filesystem::create_directories(root / "Second");
    std::ofstream(root / "First" / "one.txt") << "one";
    std::ofstream(root / "Second" / "two.txt") << "two";
    std::vector<ModInfo> mods;
    CHECK(!discoverMods(root, mods, {4, 1}));
    CHECK(mods.size() == 2);
    const auto previous = mods;
    CHECK(discoverMods(root, mods, {3, 1}));
    CHECK(mods == previous);
    CHECK(discoverMods(root, mods, {0, 1}));
    CHECK(mods == previous);
    CHECK(discoverMods(root, mods, {65537, 1}));
    CHECK(mods == previous);
    CHECK(discoverMods(root, mods, {4, 0}));
    CHECK(mods == previous);
    CHECK(discoverMods(root, mods, {4, 33}));
    CHECK(mods == previous);
}

void testVersionMatching(const std::filesystem::path &) {
    using Op = ModVersionOperator;
    using Match = ModVersionMatch;
    CHECK(matchModVersion("release-beta", Op::kExact, "release-beta") == Match::kMatch);
    CHECK(matchModVersion("Release-beta", Op::kExact, "release-beta") == Match::kMismatch);
    CHECK(matchModVersion("", Op::kExact, "1") == Match::kUnknown);
    CHECK(matchModVersion("1.10", Op::kGreater, "1.2") == Match::kMatch);
    CHECK(matchModVersion("1.02.0", Op::kAtMost, "1.2") == Match::kMatch);
    CHECK(matchModVersion("1.2", Op::kGreater, "1.2.0") == Match::kMismatch);
    CHECK(matchModVersion("999999999999999999999999", Op::kGreater, "18446744073709551615") == Match::kMatch);
    CHECK(matchModVersion("beta", Op::kAtLeast, "1") == Match::kUnknown);
    CHECK(matchModVersion("1.", Op::kAtLeast, "1") == Match::kUnknown);
    CHECK(matchModVersion("1", Op::kLess, "1..2") == Match::kInvalidConstraint);
    CHECK(matchModVersion("1", Op::kExact, "") == Match::kInvalidConstraint);
    CHECK(matchModVersion("1", Op::kLess, "2") == Match::kMatch);
    CHECK(matchModVersion("2", Op::kAtLeast, "3") == Match::kMismatch);
}

void testRegisteredOrder(const std::filesystem::path &tmp) {
    const auto base = tmp / "Base";
    const auto copy = tmp / "Copy";
    const auto patch = tmp / "Patch";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(copy);
    std::filesystem::create_directories(patch);
    std::ofstream(base / "reluva.mod.ini") << "[mod]\nschema=1\nid=base\n";
    std::ofstream(copy / "reluva.mod.ini") << "[mod]\nschema=1\nid=base\n";
    std::ofstream(patch / "reluva.mod.ini") << "[mod]\nschema=1\nid=patch\n[dependencies]\nrequired=base\n";
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string baseId;
    std::string copyId;
    std::string patchId;
    CHECK(!registry.registerFolder("game", base, "base", baseId));
    CHECK(!registry.registerFolder("game", copy, "base", copyId));
    CHECK(!registry.registerFolder("game", patch, "patch", patchId));
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    std::vector<ModInfo> catalog;
    std::vector<std::string> order;
    CHECK(!suggestRegisteredModOrder(rows, {patchId, copyId}, "game", catalog, order));
    CHECK((order == std::vector<std::string>{copyId, patchId}));
    CHECK(!validateMods(catalog, order, "test", "game"));
    for (auto &row : rows)
        if (row.record.id == copyId)
            row.observed.version = "2.1";
    std::vector<ModVersionDiagnostic> versions;
    const std::vector<ModVersionRequirement> requirements{
        {patchId, "base", ModVersionOperator::kAtLeast, "2"},
        {patchId, "base", ModVersionOperator::kLess, "2"},
    };
    CHECK(!inspectRegisteredModVersions(rows, {patchId, copyId}, "game", requirements, versions));
    CHECK(versions.size() == 2);
    if (versions.size() == 2) {
        CHECK(versions[0].installedId == copyId);
        CHECK(versions[0].match == ModVersionMatch::kMatch);
        CHECK(versions[1].match == ModVersionMatch::kMismatch);
    }
    CHECK(inspectRegisteredModVersions(rows, {patchId}, "game", requirements, versions));
    CHECK(inspectRegisteredModVersions(rows, {patchId, copyId}, "game",
                                       {{copyId, "base", ModVersionOperator::kExact, "2"}}, versions));
    CHECK(versions.size() == 2);
    CHECK(validateMods(catalog, {patchId, copyId}, "test", "game"));
    const auto previous = catalog;
    const auto previousOrder = order;
    CHECK(suggestRegisteredModOrder(rows, {patchId}, "game", catalog, order));
    CHECK(suggestRegisteredModOrder(rows, {baseId, copyId, patchId}, "game", catalog, order));
    for (auto &row : rows)
        if (row.record.id == copyId)
            row.observed.required = {"patch"};
    CHECK(suggestRegisteredModOrder(rows, {patchId, copyId}, "game", catalog, order));
    for (auto &row : rows)
        if (row.record.id == copyId) {
            row.observed.required.clear();
            row.observed.conflicts = {"patch"};
        }
    CHECK(suggestRegisteredModOrder(rows, {patchId, copyId}, "game", catalog, order));
    CHECK(catalog == previous);
    CHECK(order == previousOrder);
    CHECK(!suggestRegisteredModOrder(rows, {}, "game", catalog, order));
    CHECK(catalog.empty());
    CHECK(order.empty());
    std::ofstream(patch / "reluva.mod.ini")
        << "[mod]\nschema=1\nid=patch\n[dependencies]\noptional=base\n[ordering]\nafter=base\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    CHECK(!suggestRegisteredModOrder(rows, {patchId}, "game", catalog, order));
    CHECK((order == std::vector<std::string>{patchId}));
    CHECK(!suggestRegisteredModOrder(rows, {patchId, copyId}, "game", catalog, order));
    CHECK((order == std::vector<std::string>{copyId, patchId}));
    std::ofstream(patch / "reluva.mod.ini") << "[mod]\nschema=1\nid=patch\n[ordering]\nbefore=base\nafter=base\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    CHECK(suggestRegisteredModOrder(rows, {patchId, copyId}, "game", catalog, order));
    CHECK((order == std::vector<std::string>{copyId, patchId}));
    std::ofstream(patch / "reluva.mod.ini")
        << "[mod]\nschema=1\nid=patch\n[dependencies]\nrequired=base\n[versions]\nbase=>=2\n[conflicts]\nsoft=base\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    RegisteredModAdvice advice;
    CHECK(!inspectRegisteredModAdvice(rows, {patchId, copyId}, "game", advice));
    CHECK(advice.versions.size() == 1);
    CHECK(advice.softConflicts.size() == 1);
    if (advice.versions.size() == 1)
        CHECK(advice.versions.front().match == ModVersionMatch::kUnknown);
    CHECK(inspectRegisteredModAdvice(rows, {patchId}, "game", advice));
    CHECK(advice.versions.size() == 1);
    CHECK(advice.softConflicts.size() == 1);
    const auto proposal = resolveRegisteredModGroup(rows, {patchId, copyId}, "test", "game");
    CHECK(proposal.state == RegisteredResolutionState::kReviewRequired);
    CHECK(proposal.orderChanged);
    CHECK((proposal.order == std::vector<std::string>{copyId, patchId}));
    CHECK(proposal.advice.versions.size() == 1);
    CHECK(proposal.advice.softConflicts.size() == 1);
    EffectiveGameCompatibility effective{
        "test", "game", {"release", "standard", "en", {}}, {}, {"target", "profile", "revision", "session"}};
    RegisteredGroupReview review;
    CHECK(!prepareRegisteredGroupReview(effective, rows, {patchId, copyId}, review));
    CHECK(!acceptRegisteredGroupReview(effective, rows, {patchId, copyId}, {copyId, patchId}, review));
    ReviewFailure failure;
    CHECK(acceptRegisteredGroupReview(effective, rows, {patchId, copyId}, {patchId, copyId}, review, &failure));
    CHECK(failure.code == ReviewFailureCode::kOrderNotAccepted);
    auto altered = review;
    altered.advice.versions.clear();
    CHECK(acceptRegisteredGroupReview(effective, rows, {patchId, copyId}, {copyId, patchId}, altered, &failure));
    CHECK(failure.code == ReviewFailureCode::kChangedEvidence);
    auto changedRows = rows;
    for (auto &row : changedRows)
        if (row.record.id == copyId)
            ++row.folderObject;
    CHECK(acceptRegisteredGroupReview(effective, changedRows, {patchId, copyId}, {copyId, patchId}, review));
    OfficialReleaseGraph graph;
    graph.releases = {effective.release};
    OfficialInstallationEvidence evidence{"release", "installation", {}};
    OfficialConfigurationProposal official;
    CHECK(!proposeOfficialConfiguration(graph, evidence, "release", official));
    InstalledGroupReview installed;
    CHECK(!prepareInstalledGroupReview(graph, evidence, official, effective, rows, {patchId, copyId}, installed));
    ContentProfile profile;
    profile.enabledMods = {copyId, patchId};
    CHECK(installed.hasWarnings());
    CHECK(!installed.warningsAccepted());
    CHECK(acceptInstalledGroupReview(graph, evidence, effective, rows, profile, installed, &failure));
    CHECK(failure.code == ReviewFailureCode::kWarningsNotAccepted);
    installed.acceptWarnings();
    CHECK(installed.warningsAccepted());
    CHECK(!acceptInstalledGroupReview(graph, evidence, effective, rows, profile, installed));
    auto otherScope = effective;
    otherScope.scope.targetId = "another-target";
    CHECK(acceptInstalledGroupReview(graph, evidence, otherScope, rows, profile, installed, &failure));
    CHECK(failure.code == ReviewFailureCode::kChangedEvidence);
    otherScope = effective;
    otherScope.scope.profileId = "another-profile";
    CHECK(acceptInstalledGroupReview(graph, evidence, otherScope, rows, profile, installed));
    otherScope = effective;
    otherScope.scope.profileRevision = "another-revision";
    CHECK(acceptInstalledGroupReview(graph, evidence, otherScope, rows, profile, installed));
    otherScope = effective;
    otherScope.scope.sessionToken = "another-session";
    CHECK(acceptInstalledGroupReview(graph, evidence, otherScope, rows, profile, installed));
    otherScope.scope = {};
    CHECK(acceptInstalledGroupReview(graph, evidence, otherScope, rows, profile, installed, &failure));
    CHECK(failure.code == ReviewFailureCode::kInvalidScope);
    auto editedReview = installed;
    editedReview.group.effective.scope.sessionToken = "another-session";
    CHECK(!editedReview.warningsAccepted());
    InstalledNativeCandidates candidates;
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, rows, profile, candidates));
    CHECK(candidates.reviews.count("") == 1);
    CHECK(candidates.failures.empty());
    auto nativeRows = rows;
    for (auto &row : nativeRows)
        if (row.record.id == copyId)
            row.observed.kind = ContentKind::kNativeMod;
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, nativeRows, profile, candidates));
    CHECK(candidates.failures.count("") == 1);
    CHECK(candidates.failureEvidence.count("") == 1);
    if (candidates.failureEvidence.count("")) {
        CHECK(candidates.failureEvidence.at("").code == ReviewFailureCode::kRegisteredGroup);
        CHECK(candidates.failureEvidence.at("").group.code == RegisteredFailureCode::kMissingRequiredPackage);
    }
    CHECK(candidates.reviews.count(copyId) == 1);
    CHECK(candidates.reviews.count("") == 0);
    auto nativeProfile = profile;
    nativeProfile.nativeMod = copyId;
    ContentLaunchPlan nativeLaunch;
    CHECK(resolveInstalledNativeContent(graph, evidence, effective, nativeRows, nativeProfile, candidates.reviews,
                                        nativeLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kWarningsNotAccepted);
    CHECK(!nativeLaunch.valid());
    candidates.reviews.at(copyId).acceptWarnings();
    CHECK(!resolveInstalledNativeContent(graph, evidence, effective, nativeRows, nativeProfile, candidates.reviews,
                                         nativeLaunch));
    CHECK(nativeLaunch.nativeMod() == copyId);
    otherScope = effective;
    otherScope.scope.sessionToken = "new-session";
    CHECK(resolveInstalledNativeContent(graph, evidence, otherScope, nativeRows, nativeProfile, candidates.reviews,
                                        nativeLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kChangedEvidence);
    CHECK(nativeLaunch.nativeMod() == copyId);
    CHECK(nativeLaunch.allowsNative(copyId));
    CHECK(!nativeLaunch.allowsNative(""));
    CHECK(selectNativeContent(nativeLaunch, "", nativeLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kRegisteredGroup);
    CHECK(failure.group.code == RegisteredFailureCode::kMissingRequiredPackage);
    CHECK(nativeLaunch.nativeMod() == copyId);
    CHECK(!selectNativeContent(nativeLaunch, copyId, nativeLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kNone);
    CHECK(nativeLaunch.mountedMods().size() == 2);
    CHECK(resolveInstalledNativeContent(graph, evidence, effective, nativeRows, nativeProfile, {}, nativeLaunch,
                                        &failure));
    CHECK(failure.code == ReviewFailureCode::kNativeAuthorization);
    CHECK(nativeLaunch.nativeMod() == copyId);
    // Independent native alternatives with no shared overlay dependency.
    auto alternatives = nativeRows;
    for (auto &row : alternatives) {
        if (row.record.id == patchId) {
            row.observed.kind = ContentKind::kNativeMod;
            row.observed.required.clear();
            row.observed.versions.clear();
        }
    }
    nativeProfile.nativeMod = copyId;
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, alternatives, nativeProfile,
                                            candidates));
    CHECK(candidates.reviews.size() == 3);
    for (auto &[id, candidate] : candidates.reviews)
        candidate.acceptWarnings();
    CHECK(candidates.failures.empty());
    CHECK(!candidates.reviews.at("").hasWarnings());
    CHECK(!resolveInstalledNativeContent(graph, evidence, effective, alternatives, nativeProfile, candidates.reviews,
                                         nativeLaunch));
    CHECK(nativeLaunch.availableNativeMods().size() == 2);
    const auto enabledInventory = nativeLaunch.enabledMods();
    const auto nativeInventory = nativeLaunch.availableNativeMods();
    ContentLaunchPlan rejected;
    CHECK(resolveContent(nativeProfile, {}, nativeInventory, "release", "test", "game", rejected));
    CHECK(!rejected.valid());
    CHECK(!selectNativeContent(nativeLaunch, patchId, nativeLaunch));
    CHECK(nativeLaunch.enabledMods() == enabledInventory);
    CHECK(nativeLaunch.availableNativeMods() == nativeInventory);
    CHECK(nativeLaunch.nativeMod() == patchId);
    CHECK(nativeLaunch.mountedMods().size() == 1);
    CHECK(!selectNativeContent(nativeLaunch, "", nativeLaunch));
    CHECK(nativeLaunch.mountedMods().empty());
    CHECK(!selectNativeContent(nativeLaunch, copyId, nativeLaunch));
    CHECK(nativeLaunch.nativeMod() == copyId);
    auto hardAlternative = alternatives;
    for (auto &row : hardAlternative)
        if (row.record.id == patchId)
            row.observed.capabilities = {"unsupported"};
    InstalledNativeCandidates isolated;
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, hardAlternative, nativeProfile,
                                            isolated));
    CHECK(isolated.reviews.size() == 2);
    CHECK(isolated.failureEvidence.at(patchId).code == ReviewFailureCode::kHardCompatibility);
    CHECK(resolveInstalledNativeContent(graph, evidence, effective, hardAlternative, nativeProfile, candidates.reviews,
                                        nativeLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kHardCompatibility);
    CHECK(nativeLaunch.nativeMod() == copyId);
    CHECK(nativeLaunch.availableNativeMods() == nativeInventory);
    ContentLaunchPlan isolatedLaunch;
    CHECK(!resolveInstalledNativeContent(graph, evidence, effective, hardAlternative, nativeProfile, isolated.reviews,
                                         isolatedLaunch));
    CHECK(isolatedLaunch.allowsNative(copyId));
    CHECK(!isolatedLaunch.allowsNative(patchId));
    CHECK(selectNativeContent(isolatedLaunch, patchId, isolatedLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kHardCompatibility);
    CHECK(isolatedLaunch.nativeMod() == copyId);
    CHECK(!selectNativeContent(isolatedLaunch, "", isolatedLaunch));
    CHECK(isolatedLaunch.mountedMods().empty());
    auto conflictingRows = nativeRows;
    for (auto &row : conflictingRows)
        if (row.record.id == patchId)
            row.observed.conflicts = {"base"};
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, conflictingRows, nativeProfile,
                                            isolated));
    CHECK(isolated.reviews.empty());
    CHECK(isolated.failureEvidence.at(copyId).group.code == RegisteredFailureCode::kHardConflict);
    CHECK(isolated.failureEvidence.at("").group.code == RegisteredFailureCode::kMissingRequiredPackage);
    auto swapped = candidates.reviews;
    std::swap(swapped.at(copyId), swapped.at(patchId));
    CHECK(resolveInstalledNativeContent(graph, evidence, effective, alternatives, nativeProfile, swapped, nativeLaunch,
                                        &failure));
    CHECK(failure.code == ReviewFailureCode::kChangedEvidence);
    CHECK(nativeLaunch.nativeMod() == copyId);
    CHECK(nativeLaunch.mountedMods().size() == 1);
    auto duplicateRows = alternatives;
    duplicateRows.push_back(duplicateRows.front());
    CHECK(prepareInstalledNativeCandidates(graph, evidence, official, effective, duplicateRows, nativeProfile, isolated,
                                           &failure));
    CHECK(failure.code == ReviewFailureCode::kInvalidInventory);
    CHECK(isolated.reviews.empty());
    CHECK(isolated.failureEvidence.at(copyId).group.code == RegisteredFailureCode::kHardConflict);
    auto tooMany = alternatives;
    auto largeProfile = nativeProfile;
    for (int i = 0; i < 257; ++i) {
        auto row = alternatives.front();
        row.record.id = "candidate-" + std::to_string(i);
        row.observed.kind = ContentKind::kNativeMod;
        largeProfile.enabledMods.push_back(row.record.id);
        tooMany.push_back(std::move(row));
    }
    CHECK(prepareInstalledNativeCandidates(graph, evidence, official, effective, tooMany, largeProfile, isolated,
                                           &failure));
    CHECK(failure.code == ReviewFailureCode::kBudget);
    CHECK(isolated.reviews.empty());
    CHECK(isolated.failureEvidence.at(copyId).group.code == RegisteredFailureCode::kHardConflict);
    CHECK(!selectNativeContent(nativeLaunch, patchId, nativeLaunch));
    CHECK(nativeLaunch.mountedMods().size() == 1);
    CHECK(nativeLaunch.nativeMod() == patchId);
    CHECK(!selectNativeContent(nativeLaunch, copyId, nativeLaunch));
    auto partial = candidates.reviews;
    partial.erase(patchId);
    CHECK(
        !resolveInstalledNativeContent(graph, evidence, effective, alternatives, nativeProfile, partial, nativeLaunch));
    CHECK(!nativeLaunch.allowsNative(patchId));
    CHECK(selectNativeContent(nativeLaunch, patchId, nativeLaunch, &failure));
    CHECK(failure.code == ReviewFailureCode::kNativeAuthorization);
    CHECK(failure.localId == patchId);
    auto disabled = nativeProfile;
    disabled.enabledMods = {copyId};
    CHECK(resolveInstalledNativeContent(graph, evidence, effective, alternatives, disabled, candidates.reviews,
                                        nativeLaunch));
    CHECK(nativeLaunch.nativeMod() == copyId);
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, alternatives, disabled, candidates));
    for (auto &[id, candidate] : candidates.reviews)
        candidate.acceptWarnings();
    CHECK(!resolveInstalledNativeContent(graph, evidence, effective, alternatives, disabled, candidates.reviews,
                                         nativeLaunch));
    CHECK(nativeLaunch.enabledMods().size() == 1);
    CHECK(!nativeLaunch.allowsNative(patchId));
    CHECK(selectNativeContent(nativeLaunch, patchId, nativeLaunch));
    auto changedAlternative = alternatives;
    for (auto &row : changedAlternative)
        if (row.record.id == copyId)
            ++row.folderObject;
    CHECK(resolveInstalledNativeContent(graph, evidence, effective, changedAlternative, disabled, candidates.reviews,
                                        nativeLaunch));
    CHECK(nativeLaunch.nativeMod() == copyId);
    ContentLaunchPlan launch;
    CHECK(!resolveInstalledContent(graph, evidence, effective, rows, profile, installed, launch));
    CHECK(launch.valid());
    CHECK(launch.mountedMods().size() == 2);
    CHECK(launch.enabledMods().size() == 2);
    if (launch.enabledMods().size() == 2 && launch.mountedMods().size() == 2) {
        CHECK(launch.enabledMods()[0].id == patchId);
        CHECK(launch.mountedMods()[0].id == copyId);
        CHECK(launch.enabledMods()[0].required == std::vector<std::string>{"base"});
        CHECK(launch.mountedMods()[1].required == std::vector<std::string>{copyId});
    }
    CHECK(launch.availableNativeMods().empty());
    ContentLaunchPlan unified;
    auto reviewedProfile = profile;
    reviewedProfile.enabledMods = installed.group.requestedOrder;
    CHECK(
        !resolveInstalledNativeContent(graph, evidence, effective, rows, reviewedProfile, {{"", installed}}, unified));
    CHECK(unified.mountedMods() == launch.mountedMods());
    CHECK(unified.enabledMods() == launch.enabledMods());
    CHECK(unified.allowsNative("") == launch.allowsNative(""));
    CHECK(launch.installedReview() != nullptr);
    if (launch.installedReview())
        CHECK(launch.installedReview()->group == installed.group);
    ContentLaunchPlan legacy;
    CHECK(resolveContent(profile, {}, installed.group.catalog, "release", "test", "game", legacy));
    CHECK(!legacy.valid());
    // Copies of raw observation, inventory and mounted metadata remain restricted.
    ContentProfile single;
    single.enabledMods = {copyId};
    for (const auto &row : rows)
        if (row.record.id == copyId) {
            CHECK(row.observed.requiresRegisteredAuthorization());
            CHECK(resolveContent(single, {}, {row.observed}, "release", "test", "game", legacy));
        }
    CHECK(resolveContent(profile, {}, launch.enabledMods(), "release", "test", "game", legacy));
    CHECK(resolveContent(profile, {}, launch.mountedMods(), "release", "test", "game", legacy));
    CHECK(resolveContent({}, {}, launch.enabledMods(), "release", "test", "game", legacy));
    CHECK(!legacy.valid());
    ContentLaunchPlan same;
    CHECK(!selectNativeContent(launch, "", same));
    CHECK(same.installedReview() != nullptr);
    CHECK(same.mountedMods() == launch.mountedMods());
    CHECK(selectNativeContent(launch, patchId, same));
    CHECK(same.mountedMods() == launch.mountedMods());
    const auto frozen = launch.mountedMods();
    auto stale = evidence;
    stale.installationToken = "changed";
    CHECK(acceptInstalledGroupReview(graph, stale, effective, rows, profile, installed, &failure));
    CHECK(failure.code == ReviewFailureCode::kOfficialConfiguration);
    CHECK(resolveInstalledContent(graph, stale, effective, rows, profile, installed, launch));
    CHECK(launch.mountedMods() == frozen);
    profile.enabledMods = {patchId, copyId};
    CHECK(resolveInstalledContent(graph, evidence, effective, rows, profile, installed, launch));
    CHECK(launch.mountedMods() == frozen);
    CHECK(acceptInstalledGroupReview(graph, evidence, effective, rows, profile, installed));
    const auto blocked = resolveRegisteredModGroup(rows, {patchId}, "test", "game");
    CHECK(blocked.state == RegisteredResolutionState::kBlocked);
    CHECK(!blocked.diagnostic.empty());
    CHECK(blocked.catalog.empty());
    CHECK(blocked.order.empty());
    const auto ready = resolveRegisteredModGroup(rows, {copyId}, "test", "game");
    CHECK(ready.state == RegisteredResolutionState::kReady);
    CHECK(!ready.orderChanged);
    CHECK((ready.order == std::vector<std::string>{copyId}));
}

void testRegisteredFailures(const std::filesystem::path &tmp) {
    const auto provider = tmp / "Provider";
    const auto alternate = tmp / "Alternate";
    const auto dependent = tmp / "Dependent";
    std::filesystem::create_directories(provider);
    std::filesystem::create_directories(alternate);
    std::filesystem::create_directories(dependent);
    for (const auto &folder : {provider, alternate})
        std::ofstream(folder / "reluva.mod.ini") << "[mod]\nschema=1\nid=provider\n";
    std::ofstream(dependent / "reluva.mod.ini") << "[mod]\nschema=1\nid=dependent\n[dependencies]\nrequired=provider\n";
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string providerId;
    std::string alternateId;
    std::string dependentId;
    CHECK(!registry.registerFolder("game", provider, "provider", providerId));
    CHECK(!registry.registerFolder("game", alternate, "provider", alternateId));
    CHECK(!registry.registerFolder("game", dependent, "dependent", dependentId));
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    const std::vector<std::string> selected{dependentId, providerId};
    const auto checkFailure = [&](const std::vector<RegisteredModObservation> &input,
                                  const std::vector<std::string> &ids, const RegisteredFailure &expected) {
        const auto result = resolveRegisteredModGroup(input, ids, "test", "game");
        CHECK(result.state == RegisteredResolutionState::kBlocked);
        CHECK(result.failure == expected);
        CHECK(!result.diagnostic.empty());
        CHECK(result.order.empty() && result.catalog.empty());
    };
    checkFailure(rows, {"missing"}, {RegisteredFailureCode::kMissingCopy, "missing", {}, {}});
    checkFailure(rows, {providerId, providerId}, {RegisteredFailureCode::kInvalidSelection, {}, {}, {}});
    checkFailure(rows, {providerId, alternateId},
                 {RegisteredFailureCode::kAmbiguousPackage, alternateId, "provider", providerId});
    checkFailure(rows, {dependentId}, {RegisteredFailureCode::kMissingRequiredPackage, dependentId, "provider", {}});
    auto alteredRows = rows;
    for (auto &row : alteredRows)
        if (row.record.id == providerId)
            row.metadataUsable = false;
    checkFailure(alteredRows, selected, {RegisteredFailureCode::kUnusableCopy, providerId, "provider", {}});
    alteredRows = rows;
    for (auto &row : alteredRows)
        if (row.record.id == providerId)
            row.observed.required = {"dependent"};
    checkFailure(alteredRows, selected, {RegisteredFailureCode::kDependencyCycle, {}, {}, {}});
    alteredRows = rows;
    for (auto &row : alteredRows)
        if (row.record.id == dependentId)
            row.observed.conflicts = {"provider"};
    checkFailure(alteredRows, selected, {RegisteredFailureCode::kHardConflict, dependentId, "provider", providerId});
    alteredRows = rows;
    for (auto &row : alteredRows)
        if (row.record.id == dependentId)
            row.observed.versions = {{"provider", ModVersionOperator::kAtLeast, "invalid"}};
    checkFailure(alteredRows, selected,
                 {RegisteredFailureCode::kInvalidVersionConstraint, dependentId, "provider", providerId});
    alteredRows = rows;
    for (auto &row : alteredRows)
        if (row.record.id == dependentId)
            row.observed.engine = "other";
    checkFailure(alteredRows, selected, {RegisteredFailureCode::kIncompatibleGame, dependentId, {}, {}});
    alteredRows = rows;
    if (rows.empty())
        return;
    alteredRows.push_back(rows.front());
    checkFailure(alteredRows, selected, {RegisteredFailureCode::kInvalidInventory, {}, {}, {}});
    const auto valid = resolveRegisteredModGroup(rows, selected, "test", "game");
    CHECK(valid.state == RegisteredResolutionState::kReviewRequired);
    CHECK(valid.failure.code == RegisteredFailureCode::kNone);
    std::vector<ModInfo> catalog = valid.catalog;
    std::vector<std::string> order = valid.order;
    RegisteredFailure failure;
    CHECK(suggestRegisteredModOrder(rows, {dependentId}, "game", catalog, order, &failure));
    CHECK(failure.code == RegisteredFailureCode::kMissingRequiredPackage);
    CHECK(catalog == valid.catalog && order == valid.order);
    CHECK(!suggestRegisteredModOrder(rows, selected, "game", catalog, order, &failure));
    CHECK(failure.code == RegisteredFailureCode::kNone);
}

void testRegisteredDiscovery(const std::filesystem::path &tmp) {
    const auto first = tmp / "First";
    const auto second = tmp / "Second";
    const auto missing = tmp / "Missing";
    std::filesystem::create_directories(first);
    std::filesystem::create_directories(second);
    std::filesystem::create_directories(missing);
    std::ofstream(first / "reluva.mod.ini") << "[mod]\nschema=1\nid=shared\nname=First copy\n";
    std::ofstream(second / "reluva.mod.ini") << "[mod]\nschema=1\nid=shared\nname=Second copy\n";
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string firstId;
    std::string secondId;
    std::string missingId;
    CHECK(!registry.registerFolder("game", first, "shared", firstId));
    CHECK(!registry.registerFolder("game", second, "shared", secondId));
    CHECK(!registry.registerFolder("game", missing, "", missingId));
    CHECK(firstId != secondId);
    std::filesystem::remove(missing);
    std::vector<std::filesystem::path> protectedRoots{tmp / "Base"};
    CHECK(!collectRegisteredProtectedRoots(registry, protectedRoots));
    CHECK(protectedRoots.size() == 4);
    const auto protectedBefore = protectedRoots;
    CHECK(!collectRegisteredProtectedRoots(registry, protectedRoots));
    CHECK(protectedRoots == protectedBefore);
    for (const auto &record : registry.records())
        CHECK(std::find(protectedRoots.begin(), protectedRoots.end(), record.folder) != protectedRoots.end());
    const auto before = registry.records();
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    CHECK(rows.size() == 3);
    if (rows.size() != 3)
        return;
    for (const auto &row : rows) {
        if (row.record.id == missingId) {
            CHECK(row.folderState == LocalModFolderState::kMissing);
            CHECK(!row.metadataUsable);
        } else {
            CHECK(row.metadataUsable);
            CHECK(row.packageId == "shared");
            CHECK(row.manifestPresent);
            CHECK(!row.packageMismatch);
            CHECK(row.observed.id == row.record.id);
        }
    }
    CHECK(registry.records() == before);
    std::vector<RegisteredModObservation> chosen;
    CHECK(!selectRegisteredModCopies(rows, {secondId}, "game", chosen));
    CHECK(chosen.size() == 1);
    if (chosen.size() == 1)
        CHECK(chosen.front().record.id == secondId);
    const auto chosenBefore = chosen;
    CHECK(selectRegisteredModCopies(rows, {firstId, secondId}, "game", chosen));
    CHECK(selectRegisteredModCopies(rows, {missingId}, "game", chosen));
    CHECK(selectRegisteredModCopies(rows, {secondId, secondId}, "game", chosen));
    CHECK(selectRegisteredModCopies(rows, {secondId}, "other", chosen));
    CHECK(chosen == chosenBefore);
    CHECK(!selectRegisteredModCopies(rows, {}, "game", chosen));
    CHECK(chosen.empty());
    std::vector<RegisteredModObservation> gameRows;
    CHECK(!registeredModsForGame(rows, "game", gameRows));
    CHECK(gameRows == rows);
    CHECK(!registeredModsForGame(rows, "other", gameRows));
    CHECK(gameRows.empty());
    CHECK(!registry.associateGame(firstId, "other"));
    std::vector<RegisteredModObservation> associated;
    CHECK(!inspectRegisteredMods(registry, associated));
    CHECK(!registeredModsForGame(associated, "other", gameRows));
    CHECK(gameRows.size() == 1);
    if (gameRows.size() == 1)
        CHECK(gameRows.front().record.id == firstId);
    const auto gameBefore = gameRows;
    CHECK(registeredModsForGame(associated, "../bad", gameRows));
    CHECK(gameRows == gameBefore);
    const auto associatedRecords = registry.records();
    const auto associatedSnapshot = associated;
    if (associated.empty())
        return;
    associated.push_back(associated.front());
    CHECK(registeredModsForGame(associated, "other", gameRows));
    CHECK(gameRows == gameBefore);
    CHECK(rows[0].record.id < rows[1].record.id);
    CHECK(rows[1].record.id < rows[2].record.id);
    const auto previous = rows;
    CHECK(!inspectRegisteredMods(registry, rows, {5, 1}));
    CHECK(rows == associatedSnapshot);
    CHECK(rows.size() == previous.size());
    const auto associatedPrevious = rows;
    CHECK(inspectRegisteredMods(registry, rows, {4, 1}));
    CHECK(rows == associatedPrevious);
    CHECK(inspectRegisteredMods(registry, rows, {2, 1}));
    CHECK(rows == associatedPrevious);
    std::ofstream(second / "reluva.mod.ini") << "[mod]\nschema=1\nid=changed\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    for (const auto &row : rows)
        if (row.record.id == secondId) {
            CHECK(row.metadataUsable);
            CHECK(row.packageMismatch);
            CHECK(row.packageId == "changed");
            CHECK(row.record.packageId == "shared");
        }
    std::filesystem::remove(second / "reluva.mod.ini");
    CHECK(!inspectRegisteredMods(registry, rows));
    for (const auto &row : rows)
        if (row.record.id == secondId) {
            CHECK(row.metadataUsable);
            CHECK(!row.manifestPresent);
            CHECK(row.packageId.empty());
            CHECK(row.packageMismatch);
        }
    std::ofstream(second / "reluva.mod.ini") << "[mod]\nschema=2\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    for (const auto &row : rows) {
        if (row.record.id == secondId) {
            CHECK(!row.metadataUsable);
            CHECK(!row.diagnostic.empty());
        }
        if (row.record.id == firstId)
            CHECK(row.metadataUsable);
    }
    CHECK(registry.records() == associatedRecords);
    CHECK(!registeredModsForGame(rows, "game", gameRows));
    CHECK(gameRows == rows);
    const auto unusableSnapshot = rows;
    CHECK(inspectRegisteredMods(registry, rows, {0, 1}));
    CHECK(rows == unusableSnapshot);
    CHECK(inspectRegisteredMods(registry, rows, {65537, 1}));
    CHECK(rows == unusableSnapshot);
    CHECK(inspectRegisteredMods(registry, rows, {5, 0}));
    CHECK(rows == unusableSnapshot);
    CHECK(inspectRegisteredMods(registry, rows, {5, 33}));
    CHECK(rows == unusableSnapshot);
    CHECK(registry.records() == associatedRecords);
}

void testRegisteredRefresh(const std::filesystem::path &tmp) {
    const auto folder = tmp / "Copy";
    std::filesystem::create_directories(folder);
    const auto manifest = folder / "reluva.mod.ini";
    std::ofstream(manifest) << "[mod]\nschema=1\nid=original\nname=Original\nversion=1\n";
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "original", id));
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    if (rows.size() != 1) {
        CHECK(rows.size() == 1);
        return;
    }
    const auto stale = rows.front();
    const auto before = registry.records();
    CHECK(stale.folderObject != 0);
    // Keep the original directory alive so its identity cannot be recycled.
    std::filesystem::rename(folder, tmp / "OriginalCopy");
    std::filesystem::create_directory(folder);
    std::ofstream(manifest) << "[mod]\nschema=1\nid=original\nname=Original\nversion=1\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    CHECK(rows.front().observed == stale.observed);
    CHECK(rows.front().folderObject != stale.folderObject || rows.front().folderVolume != stale.folderVolume);
    CHECK(refreshRegisteredModMetadata(registry, stale, true));
    CHECK(registry.records() == before);
    const auto replaced = rows.front();
    std::ofstream(manifest) << "[mod]\nschema=1\nid=changed\nname=Updated\nversion=2\n";
    CHECK(refreshRegisteredModMetadata(registry, replaced, true));
    CHECK(registry.records() == before);
    CHECK(!inspectRegisteredMods(registry, rows));
    CHECK(refreshRegisteredModMetadata(registry, rows.front(), false));
    CHECK(registry.records() == before);
    CHECK(!refreshRegisteredModMetadata(registry, rows.front(), true));
    CHECK(registry.records().front().id == id);
    CHECK(registry.records().front().packageId == "changed");
    CHECK(registry.records().front().metadata.displayName == "Updated");
    CHECK(registry.records().front().metadata.version == "2");
    CHECK(registry.records().front().metadata.folderName == "Copy");
    CHECK(registry.records().front().game == "game");
    CHECK(refreshRegisteredModMetadata(registry, rows.front(), true));
    CHECK(!registry.save());
    LocalModRegistry reopened;
    CHECK(!reopened.load(tmp / "registry.ini"));
    CHECK(reopened.records() == registry.records());
}

void testRegisteredStorage(const std::filesystem::path &tmp) {
    const auto base = tmp / "Base";
    const auto data = tmp / "Data";
    const auto folder = data / "Mod";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(folder);
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "", id));
    std::filesystem::path profile = tmp / "unchanged";
    const auto previous = profile;
    CHECK(prepareRegisteredProfileDirectory(data, id, registry, {base}, profile));
    CHECK(profile == previous);
    ContentPaths paths{previous, previous, previous};
    CHECK(prepareRegisteredContentPaths(data, id, id, "", "cache", registry, {base}, paths));
    CHECK(paths.saves == previous && paths.settings == previous && paths.cache == previous);
    CHECK(!std::filesystem::exists(data / "content"));
    std::filesystem::remove(folder);
    CHECK(prepareRegisteredProfileDirectory(data, id, registry, {base}, profile));
    CHECK(profile == previous);
    CHECK(prepareRegisteredContentPaths(data, id, id, "save", "cache", registry, {base}, paths));
    CHECK(paths.saves == previous && paths.settings == previous && paths.cache == previous);
    CHECK(!std::filesystem::exists(data / "content"));
    const auto separate = tmp / "Separate";
    std::filesystem::create_directory(separate);
    CHECK(!prepareRegisteredProfileDirectory(separate, id, registry, {base}, profile));
    CHECK(std::filesystem::is_directory(profile));
    const auto prepared = prepareRegisteredContentPaths(separate, id, id, "save", "cache", registry, {base}, paths);
    if (prepared)
        std::fprintf(stderr, "Registered storage preparation: %s\n", prepared.message.c_str());
    CHECK(!prepared);
#if defined(_WIN32)
    CHECK(std::filesystem::is_directory(std::filesystem::path(contentWindowsPath(paths.saves))));
    CHECK(std::filesystem::is_directory(std::filesystem::path(contentWindowsPath(paths.settings))));
    CHECK(std::filesystem::is_directory(std::filesystem::path(contentWindowsPath(paths.cache))));
#else
    CHECK(std::filesystem::is_directory(paths.saves));
    CHECK(std::filesystem::is_directory(paths.settings));
    CHECK(std::filesystem::is_directory(paths.cache));
#endif
    CHECK(!std::filesystem::exists(folder));
    const auto savedPaths = paths;
    CHECK(prepareRegisteredContentPaths(separate, id, id, "save", "cache", registry, {separate}, paths));
    CHECK(paths.saves == savedPaths.saves && paths.settings == savedPaths.settings && paths.cache == savedPaths.cache);
    CHECK(!std::filesystem::exists(folder));
}

void testNativeClassification(const std::filesystem::path &tmp) {
    const auto folder = tmp / "Native";
    std::filesystem::create_directories(folder);
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "", id));
    const NativeModClassifier classify = [](const LocalModRecord &, std::string &hint) {
        hint = "Native layout";
        return Error::success();
    };
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows, {}, classify));
    if (rows.size() != 1) {
        CHECK(rows.size() == 1);
        return;
    }
    CHECK(rows.front().metadataUsable);
    CHECK(rows.front().observed.kind == ContentKind::kNativeMod);
    CHECK(rows.front().nativeName == "Native layout");
    CHECK(refreshRegisteredModMetadata(registry, rows.front(), false));
    CHECK(!refreshRegisteredModMetadata(registry, rows.front(), false, classify));
    CHECK(registry.records().front().metadata.nativeName == "Native layout");
    std::ofstream(folder / "reluva.mod.ini") << "[mod]\nschema=1\ntype=assets\n";
    CHECK(!inspectRegisteredMods(registry, rows, {}, classify));
    CHECK(rows.front().observed.kind == ContentKind::kCommunityOverlay);
    CHECK(rows.front().nativeName.empty());
    std::filesystem::remove(folder / "reluva.mod.ini");
    const NativeModClassifier failure = [](const LocalModRecord &, std::string &) {
        return Error::fail("Recognition failed");
    };
    CHECK(!inspectRegisteredMods(registry, rows, {}, failure));
    CHECK(!rows.front().metadataUsable);
    CHECK(rows.front().diagnostic == "Recognition failed");
    const NativeModClassifier invalid = [](const LocalModRecord &, std::string &hint) {
        hint = std::string(65537, 'x');
        return Error::success();
    };
    CHECK(!inspectRegisteredMods(registry, rows, {}, invalid));
    CHECK(!rows.front().metadataUsable);
    CHECK(registry.records().front().metadata.nativeName == "Native layout");
    for (const auto &badHint : {std::string("bad\0hint", 8), std::string("\xc0\xaf")}) {
        const NativeModClassifier bad = [&](const LocalModRecord &, std::string &hint) {
            hint = badHint;
            return Error::success();
        };
        CHECK(!inspectRegisteredMods(registry, rows, {}, bad));
        CHECK(!rows.front().metadataUsable);
        CHECK(rows.front().nativeName.empty());
        CHECK(refreshRegisteredModMetadata(registry, rows.front(), true, bad));
    }
    const auto previous = rows;
    const NativeModClassifier changed = [&](const LocalModRecord &, std::string &hint) {
        hint = "Changed";
        return registry.associateGame(id, "other");
    };
    CHECK(inspectRegisteredMods(registry, rows, {}, changed));
    CHECK(rows == previous);
}

void testUnicodeFolderMetadata(const std::filesystem::path &tmp) {
    const auto folder = tmp / std::filesystem::path(u8"mod-\u00e9-\u6c34");
    std::filesystem::create_directories(folder);
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "", id));
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    if (rows.size() != 1) {
        CHECK(rows.size() == 1);
        return;
    }
    const std::string expected = "mod-\xc3\xa9-\xe6\xb0\xb4";
    CHECK(rows.front().observed.name == expected);
    CHECK(!refreshRegisteredModMetadata(registry, rows.front(), false));
    CHECK(registry.records().front().metadata.folderName == expected);
    CHECK(registry.records().front().metadata.displayName == expected);
}

void testRegisteredAncestorReplacement(const std::filesystem::path &tmp) {
    const auto parent = tmp / "Parent";
    const auto folder = parent / "Copy";
    std::filesystem::create_directories(folder);
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "", id));
    std::filesystem::rename(parent, tmp / "Moved");
    std::error_code ec;
    std::filesystem::create_directory_symlink(tmp / "Moved", parent, ec);
    if (ec)
        return; // Some Windows test accounts cannot create directory links.
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    if (rows.size() != 1) {
        CHECK(rows.size() == 1);
        return;
    }
    CHECK(rows.front().folderState == LocalModFolderState::kUnsafe);
    CHECK(!rows.front().metadataUsable);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.mod_catalog",
                                        {
                                            {"discovery and dependencies", testCatalog},
                                            {"bounded discovery depth", testDiscoveryDepth},
                                            {"aggregate discovery budget", testDiscoveryBudget},
                                            {"registered discovery", testRegisteredDiscovery},
                                            {"registered package order", testRegisteredOrder},
                                            {"registered resolution failures", testRegisteredFailures},
                                            {"version matching", testVersionMatching},
                                            {"registered metadata refresh", testRegisteredRefresh},
                                            {"registered storage protection", testRegisteredStorage},
                                            {"native classification", testNativeClassification},
                                            {"Unicode folder metadata", testUnicodeFolderMetadata},
                                            {"registered ancestor replacement", testRegisteredAncestorReplacement},
                                        });

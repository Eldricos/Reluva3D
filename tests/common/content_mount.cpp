// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_mount.h"
#include "common/content_authorization.h"
#include "common/content_copy.h"
#include "common/content_path_checks.h"
#include "common/content_write.h"

#include "common/mod_directory_archive.h"
#include "common/zip.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <fstream>
#include <iterator>

using namespace reluva;

namespace {

// Derived writable paths can exceed MAX_PATH on the Windows CI runner.
std::filesystem::path nativeTestPath(const std::filesystem::path &path) {
#if defined(_WIN32)
    return std::filesystem::path(contentWindowsPath(path));
#else
    return path;
#endif
}

std::unique_ptr<Archive> openBase(const std::filesystem::path &root) {
    auto base = std::make_unique<DirectoryArchive>();
    if (base->open(root))
        return nullptr;
    return base;
}

void testMount(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto patchDir = tmp / "patch";
    const auto mods = tmp / "mods";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(patchDir);
    std::filesystem::create_directories(mods / "enabled");
    std::filesystem::create_directories(mods / "disabled");
    std::ofstream(base / "asset") << "base";
    std::filesystem::create_directories(base / "obsolete");
    std::ofstream(base / "obsolete" / "asset") << "old";
    std::ofstream(patchDir / "asset") << "patch";
    std::ofstream(mods / "enabled" / "asset") << "mod";
    std::ofstream(mods / "disabled" / "asset") << "disabled";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    CHECK(catalog.size() == 2);
    for (const auto &mod : catalog)
        CHECK(mod.folder.is_absolute());
    OfficialContent patch;
    patch.id = "patch";
    patch.folder = patchDir;
    patch.sourceRelease = "1";
    patch.resultRelease = "2";
    patch.deletions = {"obsolete/"};
    ContentProfile profile{{"folder.enabled"}, {"patch"}, {}};
    ContentLaunchPlan plan;
    CHECK(!resolveContent(profile, {patch}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(mountLooseContent(ContentLaunchPlan{}, openBase(base), stack));
    // A stack hides names but can't move one.
    patch.renames = {{"asset", "moved"}};
    ContentLaunchPlan renaming;
    CHECK(!resolveContent(profile, {patch}, catalog, "1", "test", "game", renaming));
    CHECK(mountLooseContent(renaming, openBase(base), stack) && stack.source("asset").empty());
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:folder.enabled");
    CHECK(stack.source("obsolete/asset").empty());
    const auto conflicts = stack.conflicts();
    CHECK(conflicts.size() == 2);
    if (conflicts.size() == 2) {
        CHECK(conflicts[0].name == "asset" && conflicts[0].layers.size() == 3);
        CHECK(conflicts[0].layers.back().id == "mod:folder.enabled");
        CHECK(conflicts[1].name == "obsolete/asset" && conflicts[1].layers.back().deleted);
    }
    std::string fingerprint;
    std::string changed;
    CHECK(!stack.fingerprint("release2/adapter1", fingerprint));
    CHECK(!stack.fingerprint("release2/adapter1", changed) && changed == fingerprint);
    CHECK(!stack.fingerprint("release2/adapter2", changed) && changed != fingerprint);
    std::ofstream(mods / "disabled" / "asset") << "still disabled";
    CHECK(!stack.fingerprint("release2/adapter1", changed) && changed == fingerprint);
    std::ofstream(mods / "enabled" / "asset") << "changed";
    CHECK(!stack.fingerprint("release2/adapter1", changed) && changed != fingerprint);
    std::filesystem::remove_all(mods / "enabled");
    CHECK(stack.fingerprint("release2/adapter1", changed));
    CHECK(mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:folder.enabled");
    CHECK(!resolveContent({}, {patch}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    std::vector<uint8_t> bytes;
    CHECK(!stack.read("asset", bytes) && std::string(bytes.begin(), bytes.end()) == "base");
    CHECK(stack.source("obsolete/asset") == "base");
    CHECK(stack.conflicts().empty());
    CHECK(!stack.read("obsolete/asset", bytes) && std::string(bytes.begin(), bytes.end()) == "old");
    CHECK(std::filesystem::is_regular_file(base / "asset"));
    CHECK(std::filesystem::is_regular_file(patchDir / "asset"));
}

void testLooseBudget(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    const auto overlay = mods / "overlay";
    const auto patchDir = tmp / "patch";
    for (const auto &folder : {base, overlay, patchDir})
        std::filesystem::create_directories(folder);
    std::ofstream(base / "asset") << "b";
    std::ofstream(overlay / "asset") << "long";
    std::ofstream(overlay / "empty");
    std::ofstream(patchDir / "patch") << "123";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    OfficialContent patch;
    patch.id = "patch";
    patch.folder = patchDir;
    patch.sourceRelease = "1";
    patch.resultRelease = "2";
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.overlay"}, {"patch"}, {}}, {patch}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), 3, stack));
    auto bytes = test::toBytes("unchanged");
    CHECK(stack.read("asset", bytes) && bytes == test::toBytes("unchanged"));
    CHECK(stack.source("asset") == "mod:folder.overlay");
    CHECK(!stack.read("patch", bytes) && bytes == test::toBytes("123"));
    CHECK(!mountLooseContent(plan, openBase(base), 2, stack));
    CHECK(stack.read("patch", bytes) && bytes == test::toBytes("123"));
    CHECK(!mountLooseContent(plan, openBase(base), 4, stack));
    CHECK(!stack.read("asset", bytes) && bytes == test::toBytes("long"));
    CHECK(!mountLooseContent(plan, openBase(base), 0, stack));
    CHECK(!stack.read("empty", bytes) && bytes.empty());
    CHECK(stack.read("asset", bytes) && bytes.empty());
}

void testBaseReader(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    const auto overlay = mods / "overlay";
    for (const auto &folder : {base, overlay})
        std::filesystem::create_directories(folder);
    std::ofstream(base / "asset") << "base";
    std::ofstream(overlay / "asset") << "mod";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.overlay"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), 2, stack));
    std::unique_ptr<ContentReader> reader;
    CHECK(!stack.openReader("asset", {2, 4}, reader));
    if (!reader)
        return;
    std::vector<uint8_t> bytes;
    CHECK(!reader->read(2, bytes) && bytes == test::toBytes("mo"));
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), 2, stack));
    CHECK(reader->read(1, bytes) && bytes == test::toBytes("mo"));
    CHECK(!stack.readRange("ASSET", 1, 2, 2, bytes) && bytes == test::toBytes("as"));
    CHECK(!stack.openReader("asset", {2, 3}, reader));
    if (!reader)
        return;
    CHECK(reader->size() == 4);
    CHECK(!reader->read(2, bytes) && bytes == test::toBytes("ba"));
    CHECK(reader->read(2, bytes) && bytes == test::toBytes("ba"));
    reader.reset();
    std::filesystem::remove(base / "asset");
    std::error_code ec;
    std::filesystem::create_symlink(overlay / "asset", base / "asset", ec);
    if (!ec) {
        CHECK(stack.openReader("asset", {2, 2}, reader));
        CHECK(stack.readRange("asset", 0, 1, 2, bytes));
        CHECK(bytes == test::toBytes("ba"));
    }
}

void testRegisteredMount(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto overlay = tmp / "overlay";
    const auto native = tmp / "native";
    const auto disabled = tmp / "disabled";
    for (const auto &folder : {base, overlay, native, disabled})
        std::filesystem::create_directories(folder);
    std::ofstream(base / "asset") << "base";
    std::ofstream(overlay / "asset") << "overlay";
    std::ofstream(native / "native-only") << "native";
    std::ofstream(disabled / "disabled-only") << "disabled";
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string overlayId;
    std::string nativeId;
    std::string disabledId;
    CHECK(!registry.registerFolder("game", overlay, "", overlayId));
    CHECK(!registry.registerFolder("game", native, "", nativeId));
    CHECK(!registry.registerFolder("game", disabled, "", disabledId));
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    for (auto &row : rows)
        if (row.record.id == nativeId)
            row.observed.kind = ContentKind::kNativeMod;
    EffectiveGameCompatibility effective{
        "test", "game", {"release", "standard", "en", {}}, {}, {"target", "profile", "revision", "session"}};
    OfficialReleaseGraph graph;
    graph.releases = {effective.release};
    OfficialInstallationEvidence evidence{"release", "installation", {}};
    OfficialConfigurationProposal official;
    CHECK(!proposeOfficialConfiguration(graph, evidence, "release", official));
    ContentProfile profile{{overlayId, nativeId}, {}, {}};
    InstalledNativeCandidates candidates;
    CHECK(!prepareInstalledNativeCandidates(graph, evidence, official, effective, rows, profile, candidates));
    CHECK(candidates.reviews.size() == 2);
    ContentLaunchPlan plan;
    CHECK(!resolveInstalledNativeContent(graph, evidence, effective, rows, profile, candidates.reviews, plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:" + overlayId);
    CHECK(stack.source("native-only").empty());
    CHECK(stack.source("disabled-only").empty());
    ContentEntry entry;
    CHECK(stack.attributes("native-only", entry));
    CHECK(stack.attributes("disabled-only", entry));
    std::vector<ContentHistoryEntry> history;
    CHECK(!stack.history("disabled-only", true, history) && history.empty());
    CHECK(!stack.history("native-only", true, history) && history.empty());
    std::vector<ContentEntry> children;
    CHECK(!stack.listDirectory("", children) && children.size() == 1);
    if (children.size() == 1)
        CHECK(children[0].name == "asset" && children[0].source == "mod:" + overlayId);
    ContentContainers containers;
    std::vector<ContainerContribution> archiveRows;
    archiveRows.push_back({"pak/base.pk3", "base", openBase(base), {}});
    CHECK(!mountContentContainers(plan, std::move(archiveRows), containers));
    archiveRows.clear();
    archiveRows.push_back({"pak/native.pk3", "mod:" + nativeId, openBase(native), {}});
    CHECK(mountContentContainers(plan, std::move(archiveRows), containers));
    CHECK(!containers.find("pak/native.pk3"));
    archiveRows.clear();
    archiveRows.push_back({"pak/disabled.pk3", "mod:" + disabledId, openBase(disabled), {}});
    CHECK(mountContentContainers(plan, std::move(archiveRows), containers));
    CHECK(!containers.find("pak/disabled.pk3"));
    CHECK(!selectNativeContent(plan, nativeId, plan));
    archiveRows.clear();
    archiveRows.push_back({"pak/native.pk3", "mod:" + nativeId, openBase(native), {}});
    CHECK(!mountContentContainers(plan, std::move(archiveRows), containers));
    const auto *active = containers.find("pak/native.pk3");
    CHECK(active && active->source("native-only") == "mod:" + nativeId);
    CHECK(!containers.find("pak/base.pk3"));
    CHECK(mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:" + overlayId);
    CHECK(stack.source("native-only").empty());
    CHECK(!selectNativeContent(plan, "", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("disabled-only").empty());
}

// Enhancements and native mods need an engine adapter; the generic mount refuses
// them rather than treating them as ordinary overlays.
void testAdapterOnlyKinds(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto extra = tmp / "extra";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(extra);
    std::ofstream(base / "asset") << "base";
    std::ofstream(extra / "asset") << "extra";
    for (const auto kind : {ContentKind::kEnhancement, ContentKind::kNativeMod}) {
        ModInfo mod;
        mod.id = "extra";
        mod.folder = extra;
        mod.kind = kind;
        ContentLaunchPlan plan;
        CHECK(!resolveContent({{"extra"}, {}, kind == ContentKind::kNativeMod ? "extra" : ""}, {}, {mod}, "1", "test",
                              "game", plan));
        ContentStack stack;
        CHECK(!stack.add({"previous", ContentKind::kBase, openBase(base), {}}));
        CHECK(mountLooseContent(plan, openBase(base), stack));
        CHECK(stack.source("asset") == "previous");
    }
}

void testExecutableReview(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto overlay = tmp / "overlay";
    const auto disabled = tmp / "disabled";
    for (const auto &folder : {base, overlay, disabled})
        std::filesystem::create_directories(folder);
    std::ofstream(base / "code") << "base";
    std::ofstream(base / "game") << "exe";
    std::ofstream(overlay / "code") << "abc";
    std::ofstream(disabled / "code") << "abc";
    std::ofstream(overlay / "reluva.mod.ini") << "[mod]\nschema=1\nversion=1\n";
    std::ofstream(disabled / "reluva.mod.ini") << "[mod]\nschema=1\nversion=1\n";
    LocalModRegistry registry;
    CHECK(!registry.load(tmp / "registry.ini"));
    std::string overlayId;
    std::string disabledId;
    CHECK(!registry.registerFolder("game", overlay, "", overlayId));
    CHECK(!registry.registerFolder("game", disabled, "", disabledId));
    std::vector<RegisteredModObservation> rows;
    CHECK(!inspectRegisteredMods(registry, rows));
    EffectiveGameCompatibility effective{
        "test",
        "game",
        {"release", "standard", "en", {}},
        {"guest-code-load"},
        {std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c'), std::string(32, 'd')}};
    OfficialReleaseGraph graph;
    graph.releases = {effective.release};
    OfficialInstallationEvidence evidence{"release", "installation", {}};
    OfficialConfigurationProposal official;
    CHECK(!proposeOfficialConfiguration(graph, evidence, "release", official));
    ContentProfile profile{{overlayId}, {}, {}};
    const auto resolve = [&](const EffectiveGameCompatibility &compatibility, ContentLaunchPlan &out) {
        InstalledGroupReview review;
        if (Error e = prepareInstalledGroupReview(graph, evidence, official, compatibility, rows, profile.enabledMods,
                                                  review))
            return e;
        return resolveInstalledContent(graph, evidence, compatibility, rows, profile, review, out);
    };
    ContentLaunchPlan plan;
    CHECK(!resolve(effective, plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    ContentExecutableRequest request{ContentExecutableOperation::kGuestLoad, overlayId, "CODE", {}, {}};
    ContentExecutableReview review;
    std::vector<uint8_t> bytes{'x'};
    CHECK(review.confirm(plan, stack, request.operation, {1, 3}, bytes));
    CHECK(bytes == test::toBytes("x"));
    CHECK(ContentExecutableReview::inspect(ContentLaunchPlan{}, stack, request, {1, 3}, review));
    CHECK(ContentExecutableReview::inspect(plan, stack, request, {1, 2}, review));
    CHECK(!ContentExecutableReview::inspect(plan, stack, request, {1, 3}, review));
    CHECK(review.request().name == "code" && review.version() == "1");
    CHECK(review.digest() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(review.scope() == effective.scope);
    CHECK(review.confirm(plan, stack, ContentExecutableOperation::kGuestModify, {1, 3}, bytes));
    auto other = request;
    other.localId = disabledId;
    CHECK(ContentExecutableReview::inspect(plan, stack, other, {1, 3}, review));
    other = request;
    other.operation = ContentExecutableOperation::kHostNative;
    CHECK(ContentExecutableReview::inspect(plan, stack, other, {1, 3}, review));
    other.operation = ContentExecutableOperation::kGuestModify;
    CHECK(ContentExecutableReview::inspect(plan, stack, other, {1, 3}, review));
    other = request;
    other.name = "reluva.mod.ini";
    CHECK(ContentExecutableReview::inspect(plan, stack, other, {1, 100}, review));
    other = request;
    other.target = "game";
    CHECK(ContentExecutableReview::inspect(plan, stack, other, {1, 6}, review));
    other = request;
    other.container = "pak/code.pk3";
    CHECK(ContentExecutableReview::inspect(plan, stack, other, {1, 3}, review));
    auto changed = effective;
    changed.scope.sessionToken = std::string(32, 'e');
    ContentLaunchPlan changedPlan;
    CHECK(!resolve(changed, changedPlan));
    CHECK(review.confirm(changedPlan, stack, request.operation, {1, 3}, bytes));
    CHECK(bytes == test::toBytes("x"));
    std::ofstream(overlay / "code") << "xyz";
    CHECK(review.confirm(plan, stack, request.operation, {1, 3}, bytes));
    CHECK(bytes == test::toBytes("x"));
    std::ofstream(overlay / "code") << "abc";
    CHECK(!review.confirm(plan, stack, request.operation, {1, 3}, bytes));
    CHECK(bytes == test::toBytes("abc"));
    CHECK(review.confirm(plan, stack, request.operation, {1, 3}, bytes));
    CHECK(!ContentExecutableReview::inspect(plan, stack, request, {1, 3}, review));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(review.confirm(plan, stack, request.operation, {1, 3}, bytes));
    changed = effective;
    changed.capabilities.clear();
    CHECK(!resolve(changed, changedPlan));
    CHECK(ContentExecutableReview::inspect(changedPlan, stack, request, {1, 3}, review));
    changed.capabilities = {"guest-code-load", "guest-code-modify"};
    CHECK(!resolve(changed, changedPlan));
    other = request;
    other.operation = ContentExecutableOperation::kGuestModify;
    CHECK(ContentExecutableReview::inspect(changedPlan, stack, other, {1, 6}, review));
    other.target = "CODE";
    CHECK(ContentExecutableReview::inspect(changedPlan, stack, other, {1, 6}, review));
    other.target = "missing";
    CHECK(ContentExecutableReview::inspect(changedPlan, stack, other, {1, 6}, review));
    other.target = "game";
    CHECK(ContentExecutableReview::inspect(changedPlan, stack, other, {1, 5}, review));
    CHECK(!ContentExecutableReview::inspect(changedPlan, stack, other, {1, 6}, review));
    CHECK(review.targetOrigin() == "base");
    CHECK(review.targetDigest() == "9095bdb859308b62acf04036ffd4adfe366d7f737d276eb6c46ae434f3816c9b");
    CHECK(review.confirm(changedPlan, stack, request.operation, {1, 6}, bytes));
    CHECK(review.confirm(changedPlan, stack, other.operation, {1, 6}, bytes));
    CHECK(bytes == test::toBytes("abc"));
    ContentExecutableModification modification;
    CHECK(!review.confirmModification(changedPlan, stack, {1, 6}, modification));
    CHECK(modification.snapshots.size() == 2);
    if (modification.snapshots.size() == 2)
        CHECK(modification.snapshots[0].bytes == test::toBytes("exe") &&
              modification.snapshots[1].bytes == test::toBytes("abc"));
    CHECK(review.confirmModification(changedPlan, stack, {1, 6}, modification));
    CHECK(!ContentExecutableReview::inspect(plan, stack, request, {1, 3}, review));
    std::ofstream(overlay / "reluva.mod.ini") << "[mod]\nschema=1\nversion=2\n";
    CHECK(!inspectRegisteredMods(registry, rows));
    CHECK(!resolve(effective, changedPlan));
    CHECK(review.confirm(changedPlan, stack, request.operation, {1, 3}, bytes));
    CHECK(!ContentExecutableReview::inspect(changedPlan, stack, request, {1, 3}, review));
    CHECK(review.version() == "2");
}

struct ExecutableFixture {
    std::filesystem::path base;
    std::filesystem::path overlay;
    std::string overlayId;
    LocalModRegistry registry;
    std::vector<RegisteredModObservation> rows;
    EffectiveGameCompatibility effective{
        "test",
        "game",
        {"release", "standard", "en", {}},
        {"guest-code-load", "guest-code-modify"},
        {std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c'), std::string(32, 'd')}};
    OfficialReleaseGraph graph;
    OfficialInstallationEvidence evidence{"release", "installation", {}};
    OfficialConfigurationProposal official;

    explicit ExecutableFixture(const std::filesystem::path &tmp) : base(tmp / "base"), overlay(tmp / "overlay") {
        std::filesystem::create_directories(base);
        std::filesystem::create_directories(overlay);
        std::ofstream(base / "game") << "exe";
        std::ofstream(overlay / "patch") << "abc";
        std::ofstream(overlay / "reluva.mod.ini") << "[mod]\nschema=1\nversion=1\n";
        CHECK(!registry.load(tmp / "registry.ini"));
        CHECK(!registry.registerFolder("game", overlay, "", overlayId));
        CHECK(!inspectRegisteredMods(registry, rows));
        graph.releases = {effective.release};
        CHECK(!proposeOfficialConfiguration(graph, evidence, "release", official));
    }

    Error resolve(const EffectiveGameCompatibility &compatibility, ContentLaunchPlan &out) {
        const ContentProfile profile{{overlayId}, {}, {}};
        InstalledGroupReview review;
        if (Error e = prepareInstalledGroupReview(graph, evidence, official, compatibility, rows, profile.enabledMods,
                                                  review))
            return e;
        return resolveInstalledContent(graph, evidence, compatibility, rows, profile, review, out);
    }
};

void testExecutableModification(const std::filesystem::path &tmp) {
    ExecutableFixture fixture(tmp);
    ContentLaunchPlan plan;
    CHECK(!fixture.resolve(fixture.effective, plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(fixture.base), stack));
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{fixture.base, ProtectedContentKind::kBaseGame},
                                                    {fixture.overlay, ProtectedContentKind::kRegisteredMod}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), std::string(32, 'b'), "v1", std::string(32, 'c'), false,
                                paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));

    const ContentExecutableRequest request{
        ContentExecutableOperation::kGuestModify, fixture.overlayId, "patch", "game", {}};
    const auto confirmed = [&](ContentExecutableModification &out) {
        ContentExecutableReview review;
        if (Error e = ContentExecutableReview::inspect(plan, stack, request, {2, 6}, review))
            return e;
        return review.confirmModification(plan, stack, {2, 6}, out);
    };
    ContentExecutableModification modification;
    CHECK(!confirmed(modification));
    CHECK(modification.inputs.size() == 2 && modification.snapshots.size() == 2);
    if (modification.inputs.size() != 2 || modification.snapshots.size() != 2)
        return;
    CHECK(modification.inputs[0].origin == "base" && modification.inputs[1].origin == "mod:" + fixture.overlayId);

    ContentTransformRequest transform;
    transform.descriptor = {"target", "release", "1", "guest-patch", "1", "code", "", {}};
    for (const auto &snapshot : modification.snapshots)
        transform.descriptor.dependencies.push_back(snapshot.dependency);
    transform.inputs = modification.inputs;
    transform.inputBudget = {2, 6};
    transform.outputLimit = 6;
    transform.expectedSize = 6;
    transform.expectedDigest = "a4d841f4035856db2a06868af15f67fb0511085c8414fbacb0a77014b81cd785";
    bool called = false;
    const ContentTransformAdapter patch = [&](std::span<const ContentTransformInput> inputs,
                                              ContentTransformOutput &output) {
        called = true;
        for (const auto &input : inputs)
            if (Error e = output.append(input.bytes))
                return e;
        return Error::success();
    };
    std::string key = "unchanged";
    const auto run = [&](const ContentExecutableModification &grant, const ContentTransformRequest &request) {
        return executeContentModification(stack, grant, request, paths, false, sources, patch, key);
    };

    auto swapped = transform;
    std::swap(swapped.inputs[0], swapped.inputs[1]);
    std::swap(swapped.descriptor.dependencies[0], swapped.descriptor.dependencies[1]);
    CHECK(run(modification, swapped).error);
    auto extra = transform;
    extra.inputs.push_back({"extra", "game", "base"});
    extra.descriptor.dependencies.push_back(transform.descriptor.dependencies.front());
    CHECK(run(modification, extra).error);
    auto forged = transform;
    forged.descriptor.dependencies[1].identity = std::string(64, 'a');
    CHECK(run(modification, forged).error);
    CHECK(run({}, transform).error);
    auto untrusted = transform;
    untrusted.expectedDigest = std::string(64, 'a');
    CHECK(run(modification, untrusted).error);
    CHECK(called && key == "unchanged");
    called = false;

    std::ofstream(fixture.base / "game") << "new";
    CHECK(run(modification, transform).error);
    CHECK(!called && key == "unchanged");
    std::ofstream(fixture.base / "game") << "exe";
    CHECK(run(modification, transform).state == ContentReplaceState::kReplaced);
    CHECK(called && key.size() == 64);
    std::vector<uint8_t> bytes;
    CHECK(!readDerivedCache(stack, transform.descriptor, transform.inputs, transform.inputBudget, paths, false, sources,
                            transform.outputLimit, transform.expectedDigest, bytes));
    CHECK(bytes == test::toBytes("exeabc"));
    CHECK(!readContentFile(fixture.base / "game", 3, bytes) && bytes == test::toBytes("exe"));
    CHECK(!readContentFile(fixture.overlay / "patch", 3, bytes) && bytes == test::toBytes("abc"));

    ContentExecutableReview review;
    CHECK(!ContentExecutableReview::inspect(plan, stack, request, {2, 6}, review));
    review.revoke();
    CHECK(review.confirmModification(plan, stack, {2, 6}, modification));
    CHECK(!ContentExecutableReview::inspect(plan, stack, request, {2, 6}, review));
    auto ended = fixture.effective;
    ended.scope.sessionToken = std::string(32, 'e');
    ContentLaunchPlan endedPlan;
    CHECK(!fixture.resolve(ended, endedPlan));
    CHECK(review.confirmModification(endedPlan, stack, {2, 6}, modification));
    std::ofstream(fixture.overlay / "patch") << "xyz";
    CHECK(review.confirmModification(plan, stack, {2, 6}, modification));
    std::ofstream(fixture.overlay / "patch") << "abc";
    CHECK(!review.confirmModification(plan, stack, {2, 6}, modification));
}

void testContainerExecutable(const std::filesystem::path &tmp) {
    ExecutableFixture fixture(tmp);
    const auto member = tmp / "member";
    std::filesystem::create_directories(member);
    std::ofstream(member / "code") << "abc";
    std::ofstream(fixture.base / "code") << "base";
    ContentLaunchPlan plan;
    CHECK(!fixture.resolve(fixture.effective, plan));
    const auto mount = [&](ContentContainers &out) {
        std::vector<ContainerContribution> rows;
        rows.push_back({"pak/code.pk3", "base", openBase(fixture.base), {}});
        rows.push_back({"pak/code.pk3", "mod:" + fixture.overlayId, openBase(member), {}});
        return mountContentContainers(plan, std::move(rows), out);
    };
    ContentContainers containers;
    CHECK(!mount(containers));
    ContentExecutableRequest request{
        ContentExecutableOperation::kGuestLoad, fixture.overlayId, "code", {}, "PAK/CODE.PK3"};
    ContentExecutableReview review;
    auto other = request;
    other.container = "pak/other.pk3";
    CHECK(ContentExecutableReview::inspect(plan, containers, other, {1, 3}, review));
    other.container.clear();
    CHECK(ContentExecutableReview::inspect(plan, containers, other, {1, 3}, review));
    CHECK(!ContentExecutableReview::inspect(plan, containers, request, {1, 3}, review));
    CHECK(review.digest() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    ContentStack loose;
    CHECK(!mountLooseContent(plan, openBase(fixture.base), loose));
    std::vector<uint8_t> bytes;
    CHECK(review.confirm(plan, loose, request.operation, {1, 3}, bytes));
    CHECK(!review.confirm(plan, containers, request.operation, {1, 3}, bytes));
    CHECK(bytes == test::toBytes("abc"));
    CHECK(!ContentExecutableReview::inspect(plan, containers, request, {1, 3}, review));
    CHECK(!mount(containers));
    CHECK(review.confirm(plan, containers, request.operation, {1, 3}, bytes));
    CHECK(!ContentExecutableReview::inspect(plan, containers, request, {1, 3}, review));
    std::ofstream(member / "code") << "xyz";
    CHECK(review.confirm(plan, containers, request.operation, {1, 3}, bytes));
    CHECK(bytes == test::toBytes("abc"));
}

void testContainers(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    const auto overlay = mods / "overlay";
    const auto disabled = mods / "disabled";
    for (const auto &folder : {base, overlay, disabled})
        std::filesystem::create_directories(folder);
    std::ofstream(base / "asset") << "base";
    std::ofstream(base / "old") << "old";
    std::ofstream(overlay / "asset") << "overlay";
    std::ofstream(disabled / "secret") << "disabled";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.overlay"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentContainers containers;
    std::vector<ContainerContribution> rows;
    rows.push_back({"PAK/ONE.PK3", "mod:folder.overlay", openBase(overlay), {"old"}});
    rows.push_back({"pak/one.pk3", "base", openBase(base), {}});
    rows.push_back({"pak/two.pk3", "base", openBase(base), {}});
    CHECK(!mountContentContainers(plan, std::move(rows), containers));
    CHECK((containers.list() == std::vector<std::string>{"pak/one.pk3", "pak/two.pk3"}));
    const auto *one = containers.find("PAK\\ONE.PK3");
    const auto *two = containers.find("pak/two.pk3");
    CHECK(one && two);
    std::unique_ptr<ContentReader> memberReader;
    if (one && two) {
        CHECK(one->source("asset") == "mod:folder.overlay");
        CHECK(one->source("old").empty());
        CHECK(two->source("asset") == "base");
        CHECK(two->source("old") == "base");
        std::vector<ContentHistoryEntry> history;
        CHECK(!one->history("asset", true, history) && history.size() == 2);
        if (history.size() == 2)
            CHECK(history.back().winning && history.back().comparison == ContentComparison::kDifferent);
        CHECK(!two->history("asset", true, history) && history.size() == 1);
        std::vector<uint8_t> bytes;
        CHECK(!one->read("asset", bytes));
        CHECK(std::string(bytes.begin(), bytes.end()) == "overlay");
        CHECK(!one->openReader("asset", {2, 4}, memberReader));
        CHECK(!two->readRange("asset", 1, 2, 2, bytes) && bytes == test::toBytes("as"));
        CHECK(!one->read("asset", bytes));
        CHECK(one->read("old", bytes));
        CHECK(std::string(bytes.begin(), bytes.end()) == "overlay");
    }
    CHECK(!containers.find("../pak/one.pk3"));
    CHECK(!containers.find("pak/three.pk3"));
    rows.clear();
    rows.push_back({"pak/three.pk3", "mod:folder.disabled", openBase(disabled), {}});
    CHECK(mountContentContainers(plan, std::move(rows), containers));
    CHECK(containers.list().size() == 2);
    CHECK(!containers.find("pak/three.pk3"));
    rows.clear();
    rows.push_back({"pak/one.pk3", "base", openBase(base), {}});
    rows.push_back({"PAK/ONE.PK3", "base", openBase(base), {}});
    CHECK(mountContentContainers(plan, std::move(rows), containers));
    CHECK(containers.list().size() == 2);
    rows.clear();
    rows.push_back({"../bad", "base", openBase(base), {}});
    CHECK(mountContentContainers(plan, std::move(rows), containers));
    CHECK(containers.list().size() == 2);
    for (const auto *reserved : {"reluva.mod.ini", "pak/.rms-stage-one.pk3"}) {
        rows.clear();
        rows.push_back({reserved, "base", openBase(base), {}});
        CHECK(mountContentContainers(plan, std::move(rows), containers));
        CHECK(containers.list().size() == 2);
    }
    if (memberReader) {
        std::vector<uint8_t> bytes;
        CHECK(!memberReader->read(2, bytes) && bytes == test::toBytes("ov"));
        rows.clear();
        rows.push_back({"pak/one.pk3", "base", openBase(base), {}});
        CHECK(!mountContentContainers(plan, std::move(rows), containers));
        CHECK(memberReader->read(2, bytes) && bytes == test::toBytes("ov"));
    }
}

void testCompositeResources(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    const auto composite = mods / "composite";
    for (const auto &folder : {base, composite})
        std::filesystem::create_directories(folder);
    std::ofstream(base / "asset") << "base";
    std::ofstream(composite / "asset") << "mod";
    const auto baseZip = base / "base.pk3";
    const auto modZip = composite / "mod.pk3";
    const auto baseBytes = test::buildZip({{"maps/asset", test::toBytes("base"), {}}});
    const auto modBytes = test::buildZip({{"maps/asset", test::toBytes("mod"), {}},
                                          {"maps/extra", test::toBytes("extra"), {}},
                                          {"reluva.mod.ini", test::toBytes("metadata"), {}}});
    test::writeFile(baseZip, baseBytes);
    test::writeFile(modZip, modBytes);
    const auto openZip = [](const std::filesystem::path &path) -> std::unique_ptr<Archive> {
        auto zip = std::make_unique<ZipArchive>();
        if (zip->open(path))
            return nullptr;
        return zip;
    };
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.composite"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentStack loose;
    CHECK(!mountLooseContent(plan, openBase(base), loose));
    CHECK(loose.source("asset") == "mod:folder.composite");
    ContentContainers containers;
    std::vector<ContainerContribution> rows;
    rows.push_back({"pak.pk3", "base", openZip(baseZip), {}});
    rows.push_back({"pak.pk3", "mod:folder.composite", openZip(modZip), {}});
    CHECK(!mountContentContainers(plan, std::move(rows), containers));
    const auto *members = containers.find("pak.pk3");
    CHECK(members);
    if (members) {
        CHECK(members->source("maps/asset") == "mod:folder.composite");
        CHECK(members->source("maps/extra") == "mod:folder.composite");
        CHECK(members->source("reluva.mod.ini").empty());
        std::vector<uint8_t> bytes;
        CHECK(!members->read("maps/asset", bytes) && bytes == test::toBytes("mod"));
    }
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), loose));
    CHECK(loose.source("asset") == "base");
    CHECK(loose.source("mod.pk3").empty());
    rows.clear();
    rows.push_back({"pak.pk3", "base", openZip(baseZip), {}});
    CHECK(!mountContentContainers(plan, std::move(rows), containers));
    members = containers.find("pak.pk3");
    CHECK(members);
    if (members) {
        CHECK(members->source("maps/asset") == "base");
        CHECK(members->source("maps/extra").empty());
        std::vector<uint8_t> bytes;
        CHECK(!members->read("maps/asset", bytes) && bytes == test::toBytes("base"));
        std::vector<ContentHistoryEntry> history;
        CHECK(!members->history("maps/asset", true, history) && history.size() == 1);
        CHECK(!members->history("maps/extra", true, history) && history.empty());
    }
    rows.clear();
    rows.push_back({"pak.pk3", "mod:folder.composite", openZip(modZip), {}});
    CHECK(mountContentContainers(plan, std::move(rows), containers));
    const auto readBytes = [](const std::filesystem::path &path) {
        std::ifstream input(path, std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(input), {});
    };
    CHECK(readBytes(baseZip) == baseBytes);
    CHECK(readBytes(modZip) == modBytes);
    CHECK(readBytes(base / "asset") == test::toBytes("base"));
    CHECK(readBytes(composite / "asset") == test::toBytes("mod"));
}

void testExclusiveWrites(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mod = tmp / "mod";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(mod);
    std::ofstream(base / "asset") << "base";
    std::ofstream(mod / "asset") << "mod";
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame},
                                                    {mod, ProtectedContentKind::kRegisteredMod}};
    const auto data = tmp / "data";
    ContentStorageRoots roots{data, data, data, data};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), std::string(32, 'b'), "v1", std::string(32, 'c'), false,
                                paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    const auto bytes = test::toBytes("write");
    const auto create = [&](std::string_view name, uint64_t limit) {
        return createContentFile(paths, false, ContentStoragePurpose::kRedirected, name, sources, bytes, limit);
    };
    CHECK(create("asset", 4).state == ContentCreateState::kRefused);
    CHECK(!std::filesystem::exists(paths.redirected / "asset"));
    CHECK(create("../asset", 5).state == ContentCreateState::kRefused);
    CHECK(create("reluva.mod.ini", 5).state == ContentCreateState::kRefused);
    CHECK(create("missing/asset", 5).state == ContentCreateState::kRefused);
    CHECK(create("ASSET", 5).state == ContentCreateState::kCreated);
    CHECK(create("asset", 5).state == ContentCreateState::kRefused);
    std::vector<uint8_t> checkBytes;
    CHECK(!readContentFile(paths.redirected / "asset", 5, checkBytes));
    CHECK(checkBytes == bytes);
    CHECK(createContentFile(paths, false, ContentStoragePurpose::kSaves, "asset", sources, bytes, 5).state ==
          ContentCreateState::kCreated);
    auto unsafe = paths;
    unsafe.redirected = base;
    CHECK(createContentFile(unsafe, false, ContentStoragePurpose::kRedirected, "new", sources, bytes, 5).state ==
          ContentCreateState::kRefused);
    CHECK(!std::filesystem::exists(base / "new"));
    std::error_code ec;
    std::filesystem::create_hard_link(base / "asset", paths.redirected / "hard", ec);
    if (!ec) {
        CHECK(create("hard", 5).state == ContentCreateState::kRefused);
        std::filesystem::remove(paths.redirected / "hard");
    }
    ec.clear();
    std::filesystem::create_directory_symlink(mod, paths.redirected / "link", ec);
    if (!ec) {
        CHECK(create("link/new", 5).state == ContentCreateState::kRefused);
        CHECK(!std::filesystem::exists(mod / "new"));
    }
    CHECK(!readContentFile(base / "asset", 4, checkBytes) && checkBytes == test::toBytes("base"));
    CHECK(!readContentFile(mod / "asset", 3, checkBytes) && checkBytes == test::toBytes("mod"));
    ContentWritablePaths temporary;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), "", "v1", std::string(32, 'd'), true, temporary));
    CHECK(!prepareContentWritablePaths(temporary, true, sources));
    CHECK(createContentFile(temporary, true, ContentStoragePurpose::kSession, "saves/asset", sources, bytes, 5).state ==
          ContentCreateState::kRefused);
    CHECK(createContentFile(temporary, true, ContentStoragePurpose::kSaves, "asset", sources, bytes, 5).state ==
          ContentCreateState::kCreated);
}

void testNestedWrites(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mod = tmp / "mod";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(mod);
    std::ofstream(base / "original") << "base";
    std::ofstream(mod / "original") << "mod";
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame},
                                                    {mod, ProtectedContentKind::kRegisteredMod}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), "", "v1", std::string(32, 'b'), true, paths));
    CHECK(!prepareContentWritablePaths(paths, true, sources));
    const auto prepare = [&](std::string_view name) {
        return prepareContentDirectory(paths, true, ContentStoragePurpose::kRedirected, name, sources);
    };
    CHECK(!prepare("Maps/Nested"));
    CHECK(std::filesystem::is_directory(paths.redirected / "maps" / "nested"));
    CHECK(!prepare("maps/nested"));
    const auto bytes = test::toBytes("new");
    CHECK(createContentFile(paths, true, ContentStoragePurpose::kRedirected, "maps/nested/asset", sources, bytes, 3)
              .state == ContentCreateState::kCreated);
    CHECK(prepare("maps/nested/asset/child"));
    CHECK(prepare("../base"));
    CHECK(prepare("reluva.mod.ini"));
    CHECK(prepareContentDirectory(paths, true, ContentStoragePurpose::kSession, "saves/sub", sources));
    CHECK(!std::filesystem::exists(paths.saves / "sub"));
    std::error_code ec;
    std::filesystem::create_directory_symlink(mod, paths.redirected / "linked", ec);
    if (!ec) {
        CHECK(prepare("linked/new"));
        CHECK(!std::filesystem::exists(mod / "new"));
    }
    auto protectedPaths = sources;
    protectedPaths.push_back({paths.redirected / "future" / "protected", ProtectedContentKind::kRegisteredMod});
    CHECK(prepareContentDirectory(paths, true, ContentStoragePurpose::kRedirected, "future/other", protectedPaths));
    CHECK(!std::filesystem::exists(paths.redirected / "future"));
    std::vector<uint8_t> actual;
    CHECK(!readContentFile(base / "original", 4, actual) && actual == test::toBytes("base"));
    CHECK(!readContentFile(mod / "original", 3, actual) && actual == test::toBytes("mod"));
}

void testReplacement(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base);
    std::ofstream(base / "asset") << "base";
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), "", "v1", std::string(32, 'b'), true, paths));
    CHECK(!prepareContentWritablePaths(paths, true, sources));
    const auto old = test::toBytes("old");
    const auto next = test::toBytes("next");
    const auto file = paths.redirected / "asset";
    CHECK(createContentFile(paths, true, ContentStoragePurpose::kRedirected, "asset", sources, old, 3).state ==
          ContentCreateState::kCreated);
    const auto replace = [&](std::span<const uint8_t> expected, uint64_t limit,
                             const std::function<bool()> &fault = {}) {
        return replaceContentFile(paths, true, ContentStoragePurpose::kRedirected, "asset", sources, expected, next,
                                  limit, fault);
    };
    CHECK(replace(next, 4).state == ContentReplaceState::kRefused);
    CHECK(replace(old, 3).state == ContentReplaceState::kRefused);
    const auto interrupted = replace(old, 4, [] { return true; });
    CHECK(interrupted.state == ContentReplaceState::kStaged && interrupted.error);
    std::vector<uint8_t> actual;
    CHECK(!readContentFile(file, 4, actual) && actual == old);
    CHECK(!readContentFile(interrupted.stage, 4, actual) && actual == next);
    CHECK(
        createContentFile(paths, true, ContentStoragePurpose::kRedirected, ".rms-stage-user", sources, old, 3).state ==
        ContentCreateState::kRefused);
    const auto changed = replace(old, 4, [&] {
        std::ofstream(file, std::ios::binary | std::ios::trunc) << "edit";
        return false;
    });
    CHECK(changed.state == ContentReplaceState::kStaged && changed.error);
    CHECK(!readContentFile(file, 4, actual) && actual == test::toBytes("edit"));
    CHECK(!readContentFile(changed.stage, 4, actual) && actual == next);
    CHECK(replace(test::toBytes("edit"), 4).state == ContentReplaceState::kReplaced);
    CHECK(!readContentFile(file, 4, actual) && actual == next);
    CHECK(replace(old, 4).state == ContentReplaceState::kRefused);
    std::filesystem::remove(file);
    std::error_code ec;
    std::filesystem::create_hard_link(base / "asset", file, ec);
    if (!ec) {
        CHECK(replace(test::toBytes("base"), 4).state == ContentReplaceState::kRefused);
        std::filesystem::remove(file);
    }
    ec.clear();
    std::filesystem::create_symlink(base / "asset", file, ec);
    if (!ec) {
        CHECK(replace(test::toBytes("base"), 4).state == ContentReplaceState::kRefused);
        std::filesystem::remove(file);
    }
    CHECK(replace(old, 4).state == ContentReplaceState::kRefused);
    CHECK(!readContentFile(base / "asset", 4, actual) && actual == test::toBytes("base"));
}

void testWritableVisibility(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base);
    std::ofstream(base / "asset") << "base";
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), "", "v1", std::string(32, 'b'), true, paths));
    CHECK(!prepareContentWritablePaths(paths, true, sources));
    const auto bytes = test::toBytes("data");
    CHECK(!prepareContentDirectory(paths, true, ContentStoragePurpose::kRedirected, "nested", sources));
    CHECK(createContentFile(paths, true, ContentStoragePurpose::kRedirected, "nested/asset", sources, bytes, 4).state ==
          ContentCreateState::kCreated);
    std::vector<uint8_t> out;
    const auto read = [&](std::string_view name, uint64_t limit) {
        return readWritableContentFile(paths, true, ContentStoragePurpose::kRedirected, name, sources, limit, out);
    };
    CHECK(!read("NESTED/ASSET", 4) && out == bytes);
    CHECK(read("nested/asset", 3) && out == bytes);
    const auto replacement = test::toBytes("new");
    const auto retained = replaceContentFile(paths, true, ContentStoragePurpose::kRedirected, "nested/asset", sources,
                                             bytes, replacement, 4, [] { return true; });
    CHECK(retained.state == ContentReplaceState::kStaged);
    const auto relative = retained.stage.lexically_relative(paths.redirected).generic_string();
    CHECK(isContentStageName(relative));
    CHECK(isContentStageName("nested/\\.RMS-STAGE-test/file"));
    CHECK(!isContentStageName("nested/ordinary.rms-stage-test"));
    CHECK(read(relative, 4) && out == bytes);
#if defined(_WIN32)
    wchar_t shortPath[32768]{};
    const auto length = GetShortPathNameW(contentWindowsPath(retained.stage).c_str(), shortPath, 32768);
    if (length > 0 && length < 32768) {
        const auto shortLeaf = std::filesystem::path(shortPath).filename().generic_u8string();
        const std::string alias(shortLeaf.begin(), shortLeaf.end());
        if (!isContentStageName(alias))
            CHECK(read("nested/" + alias, 4) && out == bytes);
    }
#endif
    CHECK(prepareContentDirectory(paths, true, ContentStoragePurpose::kRedirected, "nested/.RMS-STAGE-test/sub",
                                  sources));
    CHECK(createContentFile(paths, true, ContentStoragePurpose::kRedirected, "nested/.rms-stage-test/sub", sources,
                            bytes, 4)
              .state == ContentCreateState::kRefused);
    CHECK(replaceContentFile(paths, true, ContentStoragePurpose::kRedirected, relative, sources, replacement, bytes, 4)
              .state == ContentReplaceState::kRefused);
    CHECK(read("../asset", 4) && out == bytes);
    CHECK(readWritableContentFile(paths, true, ContentStoragePurpose::kSession, "redirected/nested/asset", sources, 4,
                                  out));
    CHECK(out == bytes);
    auto unsafe = paths;
    unsafe.redirected = base;
    CHECK(readWritableContentFile(unsafe, true, ContentStoragePurpose::kRedirected, "asset", sources, 4, out));
    CHECK(out == bytes);
    CHECK(!readContentFile(retained.stage, 4, out) && out == replacement);
    CHECK(!readContentFile(base / "asset", 4, out) && out == test::toBytes("base"));
}

void testCopyProvenance(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    const auto overlay = mods / "overlay";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(overlay);
    std::ofstream(base / "asset") << "base";
    std::ofstream(base / "independent") << "base-only";
    std::ofstream(overlay / "asset") << "mod";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.overlay"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    ContentCopyIndex copies;
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    CHECK(!copies.begin(stack, scope));
    ContentCopyRecord record;
    CHECK(!copies.record(stack, scope, "ASSET", std::string(32, 'd'), record));
    CHECK(record.name == "asset" && record.origin == "mod:folder.overlay" && !record.published);
    const auto first = record;
    CHECK(copies.record(stack, scope, "asset", std::string(32, 'e'), record));
    CHECK(copies.record(stack, scope, "independent", first.storageId, record));
    CHECK(copies.record(stack, scope, "missing", std::string(32, 'e'), record));
    CHECK(copies.record(stack, scope, "../asset", std::string(32, 'e'), record));
    CHECK(copies.record(stack, scope, ".RMS-STAGE-test", std::string(32, 'e'), record));
    CHECK(record == first);
    CHECK(!copies.record(stack, scope, "independent", std::string(32, 'e'), record));
    CHECK(record.origin == "base");
    auto other = scope;
    other.profileId = std::string(32, 'f');
    CHECK(copies.lookup(stack, other, "asset", record));
    other = scope;
    other.sessionId = std::string(32, 'f');
    CHECK(copies.lookup(stack, other, "asset", record));
    CHECK(copies.begin(ContentStack{}, scope));
    CHECK(!copies.lookup(stack, scope, "asset", record) && record == first);
    CHECK(mountLooseContent(ContentLaunchPlan{}, openBase(base), stack));
    CHECK(!copies.lookup(stack, scope, "asset", record) && record == first);
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "base");
    CHECK(copies.lookup(stack, scope, "asset", record));
    CHECK(copies.lookup(stack, scope, "independent", record));
    CHECK(record == first);
    CHECK(!copies.begin(stack, scope));
    CHECK(copies.lookup(stack, scope, "asset", record));
    CHECK(!copies.record(stack, scope, "asset", std::string(32, 'f'), record));
    CHECK(record.origin == "base");
}

void testAuthorizedCopy(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    const auto overlay = mods / "overlay";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(overlay);
    std::ofstream(base / "asset") << "base";
    std::ofstream(base / "independent") << "base-only";
    std::ofstream(overlay / "asset") << "mod";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.overlay"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    ContentCopyIndex copies;
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    CHECK(!copies.begin(stack, scope));
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame},
                                                    {mods, ProtectedContentKind::kRegisteredMod}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyRecord record;
    const auto initial = record;
    CHECK(copies.copy(stack, scope, "asset", roots, "v1", false, sources, 2, record).state ==
          ContentCopyState::kRefused);
    CHECK(copies.copy(stack, scope, "asset", roots, "v1", false, {}, 3, record).state == ContentCopyState::kRefused);
    CHECK(record == initial && std::filesystem::is_empty(nativeTestPath(paths.redirected)));
    CHECK(copies.copy(stack, scope, "ASSET", roots, "v1", false, sources, 3, record).state ==
          ContentCopyState::kPublished);
    CHECK(record.published && record.name == "asset" && record.origin == "mod:folder.overlay");
    CHECK(record.storageRoot == paths.redirected && validLocalContentId(record.storageId));
    const auto first = record;
    const auto file = paths.redirected / ("copy-" + record.storageId);
    std::vector<uint8_t> bytes;
    CHECK(!readContentFile(file, 3, bytes) && bytes == test::toBytes("mod"));
    CHECK(!readContentFile(overlay / "asset", 3, bytes) && bytes == test::toBytes("mod"));
    CHECK(!readContentFile(base / "asset", 4, bytes) && bytes == test::toBytes("base"));
    CHECK(copies.copy(stack, scope, "asset", roots, "v1", false, sources, 3, record).state ==
          ContentCopyState::kRefused);
    auto other = scope;
    other.sessionId = std::string(32, 'f');
    CHECK(copies.copy(stack, other, "independent", roots, "v1", false, sources, 9, record).state ==
          ContentCopyState::kRefused);
    CHECK(record == first);
    CHECK(copies.copy(stack, scope, "independent", roots, "v1", false, sources, 9, record).state ==
          ContentCopyState::kPublished);
    CHECK(record.published && record.origin == "base" && record.storageId != first.storageId);
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(copies.lookup(stack, scope, "asset", record));
    CHECK(!readContentFile(file, 8, bytes) && bytes == test::toBytes("mod"));
}

void testWritableOverlay(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base / "nested");
    std::ofstream(base / "nested" / "asset") << "original";
    std::ofstream(base / "metadata") << "base";
    ContentStack stack;
    ContentLaunchPlan plan;
    CHECK(!resolveContent({}, {}, {}, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyRecord record;
    CHECK(!copies.record(stack, scope, "metadata", std::string(32, 'd'), record));
    CHECK(copies.copy(stack, scope, "nested/asset", roots, "v1", false, sources, 8, record).state ==
          ContentCopyState::kPublished);
    const auto physical = "copy-" + record.storageId;
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kRedirected, physical, sources,
                             test::toBytes("original"), test::toBytes("changed"), 8)
              .state == ContentReplaceState::kReplaced);
    std::ofstream(nativeTestPath(paths.redirected / "unregistered")) << "hidden";
    std::vector<uint8_t> unregistered;
    CHECK(!readContentFile(paths.redirected / "unregistered", 6, unregistered) &&
          unregistered == test::toBytes("hidden"));
    std::vector<uint8_t> bytes;
    const auto read = [&](std::string_view name, uint64_t limit) {
        return copies.read(stack, scope, name, roots, "v1", false, sources, limit, bytes);
    };
    CHECK(!read("NESTED/ASSET", 8) && bytes == test::toBytes("changed"));
    CHECK(!read("metadata", 4) && bytes == test::toBytes("base"));
    CHECK(read(physical, 8) && bytes == test::toBytes("base"));
    CHECK(read("unregistered", 8));
    CHECK(read("nested/asset", 6));
    ContentOverlayEntry entry;
    CHECK(!copies.attributes(stack, scope, "nested/asset", entry) && entry.redirected && entry.entry.source == "base");
    CHECK(!copies.attributes(stack, scope, "metadata", entry) && !entry.redirected);
    std::vector<ContentOverlayEntry> children;
    CHECK(!copies.listDirectory(stack, scope, "", children) && children.size() == 2);
    CHECK(children[1].entry.name == "nested" && children[1].entry.directory && !children[1].redirected);
    CHECK(!copies.listDirectory(stack, scope, "NESTED", children) && children.size() == 1 && children[0].redirected &&
          children[0].entry.name == "nested/asset");
    CHECK(std::filesystem::remove(nativeTestPath(paths.redirected / physical)));
    CHECK(read("nested/asset", 8) && bytes == test::toBytes("base"));
    auto other = scope;
    other.sessionId = std::string(32, 'e');
    CHECK(copies.listDirectory(stack, other, "", children) && children.size() == 1);
    CHECK(!copies.begin(stack, scope));
    CHECK(!read("nested/asset", 8) && bytes == test::toBytes("original"));
}

void testOverlayTransitions(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(mods / "first");
    std::filesystem::create_directories(mods / "second");
    std::ofstream(base / "asset") << "base";
    std::ofstream(mods / "first" / "asset") << "first";
    std::ofstream(mods / "second" / "asset") << "second";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    ContentStack stack;
    CHECK(!resolveContent({{"folder.first"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame},
                                                    {mods, ProtectedContentKind::kRegisteredMod}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    std::unique_ptr<ContentReader> original;
    CHECK(!copies.openReader(stack, scope, "asset", roots, "v1", false, sources, {2, 6}, original));
    std::vector<uint8_t> bytes;
    CHECK(!original->read(2, bytes) && bytes == test::toBytes("fi"));
    ContentCopyRecord record;
    CHECK(copies.copy(stack, scope, "asset", roots, "v1", false, sources, 6, record).state ==
          ContentCopyState::kPublished);
    CHECK(original->read(1, bytes) && bytes == test::toBytes("fi"));
    CHECK(original->seek(0) && original->size() == 0 && original->remainingBudget() == 0);
    const auto file = paths.redirected / ("copy-" + record.storageId);
    std::unique_ptr<ContentReader> redirected;
    CHECK(!copies.openReader(stack, scope, "asset", roots, "v1", false, sources, {2, 6}, redirected));
    CHECK(!redirected->read(2, bytes) && bytes == test::toBytes("fi"));
    CHECK(redirected->read(3, bytes));
    CHECK(mountLooseContent(ContentLaunchPlan{}, openBase(base), stack));
    CHECK(!redirected->read(2, bytes) && bytes == test::toBytes("rs"));
    CHECK(!resolveContent({{"folder.first", "folder.second"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(redirected->read(1, bytes) && redirected->seek(0));
    CHECK(copies.read(stack, scope, "asset", roots, "v1", false, sources, 6, bytes));
    CHECK(!copies.begin(stack, scope));
    CHECK(!copies.read(stack, scope, "asset", roots, "v1", false, sources, 6, bytes));
    CHECK(bytes == test::toBytes("second"));
    CHECK(!resolveContent({{"folder.second", "folder.first"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(!copies.begin(stack, scope));
    CHECK(!copies.read(stack, scope, "asset", roots, "v1", false, sources, 6, bytes));
    CHECK(bytes == test::toBytes("first"));
    std::unique_ptr<ContentReader> switched;
    CHECK(!copies.openReader(stack, scope, "asset", roots, "v1", false, sources, {6, 6}, switched));
    auto profile = scope;
    profile.profileId = std::string(32, 'd');
    CHECK(!copies.begin(stack, profile));
    CHECK(switched->read(1, bytes));
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    auto vanilla = scope;
    vanilla.profileId.clear();
    vanilla.sessionId = std::string(32, 'e');
    CHECK(!copies.begin(stack, vanilla));
    CHECK(!copies.read(stack, vanilla, "asset", roots, "v1", true, sources, 6, bytes));
    CHECK(bytes == test::toBytes("base"));
    CHECK(!copies.openReader(stack, vanilla, "asset", roots, "v1", true, sources, {6, 6}, switched));
    copies.revoke();
    CHECK(switched->read(1, bytes));
    CHECK(copies.read(stack, vanilla, "asset", roots, "v1", true, sources, 6, bytes));
    CHECK(!readContentFile(file, 5, bytes) && bytes == test::toBytes("first"));
}

void testOverlayRecovery(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(mods / "overlay");
    std::ofstream(base / "asset") << "base";
    std::ofstream(mods / "overlay" / "asset") << "mod";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.overlay"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame},
                                                    {mods, ProtectedContentKind::kRegisteredMod}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    ContentCopyRecord record;
    CHECK(copies.copy(stack, scope, "asset", roots, "v1", false, sources, 8, record).state ==
          ContentCopyState::kPublished);
    const auto physical = "copy-" + record.storageId;
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kRedirected, physical, sources, test::toBytes("mod"),
                             test::toBytes("changed"), 8)
              .state == ContentReplaceState::kReplaced);
    std::string checkpoint;
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 8, checkpoint).state == ContentCreateState::kRefused);
    CHECK(checkpoint.empty());
    std::ofstream(mods / "overlay" / "asset", std::ios::trunc) << "new";
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kRefused);
    std::ofstream(mods / "overlay" / "asset", std::ios::trunc) << "mod";
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
    CHECK(validLocalContentId(checkpoint));
    copies.revoke();
    auto session = scope;
    session.sessionId = std::string(32, 'd');
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(!copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    std::vector<uint8_t> bytes;
    CHECK(!copies.read(stack, session, "asset", roots, "v1", false, sources, 8, bytes));
    CHECK(bytes == test::toBytes("changed"));
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 8));
    CHECK(!copies.read(stack, session, "asset", roots, "v1", false, sources, 8, bytes));
    auto other = session;
    other.profileId = std::string(32, 'e');
    CHECK(copies.recover(stack, other, roots, "v1", sources, checkpoint, 4096));
    other.profileId.clear();
    CHECK(copies.recover(stack, other, roots, "v1", sources, checkpoint, 4096));
    CHECK(copies.recover(stack, session, roots, "v2", sources, checkpoint, 4096));
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kRedirected, physical, sources,
                             test::toBytes("changed"), test::toBytes("altered"), 8)
              .state == ContentReplaceState::kReplaced);
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kRedirected, physical, sources,
                             test::toBytes("altered"), test::toBytes("changed"), 8)
              .state == ContentReplaceState::kReplaced);
    std::ofstream(base / "asset", std::ios::trunc) << "different";
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    std::ofstream(base / "asset", std::ios::trunc) << "base";
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    CHECK(!resolveContent({{"folder.overlay"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(!copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    const auto receipt = paths.redirected / ("checkpoint-" + checkpoint);
    CHECK(!readContentFile(receipt, 4096, bytes));
    CHECK(bytes.size() >= 8);
    if (bytes.size() < 8)
        return;
    std::filesystem::resize_file(nativeTestPath(receipt), bytes.size() - 8);
    CHECK(std::filesystem::file_size(nativeTestPath(receipt)) == bytes.size() - 8);
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    CHECK(!copies.read(stack, session, "asset", roots, "v1", false, sources, 8, bytes));
    CHECK(bytes == test::toBytes("changed"));
}

void testVirtualCreate(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base / "nested");
    std::ofstream(base / "asset") << "base";
    std::ofstream(base / "nested" / "original") << "original";
    ContentLaunchPlan plan;
    CHECK(!resolveContent({}, {}, {}, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    ContentCopyRecord record;
    const auto payload = test::toBytes("new");
    const auto create = [&](std::string_view name, uint64_t limit) {
        return copies.create(stack, scope, name, roots, "v1", false, sources, payload, limit, record);
    };
    for (const auto name : {"asset", "ASSET/child", "nested", "../escape", ".rms-stage-test", "reluva.mod.ini"})
        CHECK(create(name, 3).state == ContentCopyState::kRefused);
    CHECK(create("newdir/file", 2).state == ContentCopyState::kRefused);
    CHECK(std::filesystem::is_empty(nativeTestPath(paths.redirected)));
    std::unique_ptr<ContentReader> original;
    CHECK(!copies.openReader(stack, scope, "asset", roots, "v1", false, sources, {4, 4}, original));
    CHECK(create("NewDir/File", 3).state == ContentCopyState::kPublished);
    CHECK(record.origin.empty() && record.name == "newdir/file" && record.published);
    const auto first = record;
    std::vector<uint8_t> bytes;
    CHECK(original->read(1, bytes));
    CHECK(!copies.read(stack, scope, "newdir/file", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == payload);
    CHECK(!copies.lookup(stack, scope, "NEWDir/File", record) && record == first);
    CHECK(create("newdir", 3).state == ContentCopyState::kRefused);
    CHECK(create("newdir/file/child", 3).state == ContentCopyState::kRefused);
    CHECK(create("NEWDIR/FILE", 3).state == ContentCopyState::kRefused);
    CHECK(create("nested/created", 3).state == ContentCopyState::kPublished);
    ContentOverlayEntry entry;
    CHECK(!copies.attributes(stack, scope, "newdir", entry) && entry.entry.directory);
    CHECK(!copies.attributes(stack, scope, "newdir/file", entry) && entry.redirected && entry.entry.source.empty());
    std::vector<ContentOverlayEntry> children;
    CHECK(!copies.listDirectory(stack, scope, "nested", children) && children.size() == 2);
    CHECK(children[0].entry.name == "nested/created" && children[0].redirected);
    CHECK(children[1].entry.name == "nested/original" && !children[1].redirected);
    CHECK(!std::filesystem::exists(base / "newdir"));
    CHECK(!readContentFile(base / "asset", 4, bytes) && bytes == test::toBytes("base"));
    std::string checkpoint;
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
    CHECK(validLocalContentId(checkpoint));
    const auto physical = paths.redirected / ("copy-" + first.storageId);
    CHECK(std::filesystem::exists(nativeTestPath(physical)));
    CHECK(!copies.begin(stack, scope));
    CHECK(copies.attributes(stack, scope, "newdir/file", entry));
    CHECK(std::filesystem::exists(nativeTestPath(physical)));
}

void testVirtualDeletion(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base / "dir");
    std::filesystem::create_directories(base / "dir2");
    std::ofstream(base / "dir" / "first") << "first";
    std::ofstream(base / "dir" / "second") << "second";
    std::ofstream(base / "dir2" / "asset") << "base";
    ContentLaunchPlan plan;
    CHECK(!resolveContent({}, {}, {}, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    ContentCopyRecord record;
    CHECK(copies.copy(stack, scope, "dir/first", roots, "v1", false, sources, 5, record).state ==
          ContentCopyState::kPublished);
    const auto copied = paths.redirected / ("copy-" + record.storageId);
    CHECK(copies.create(stack, scope, "dir/generated", roots, "v1", false, sources, test::toBytes("new"), 3, record)
              .state == ContentCopyState::kPublished);
    const auto generated = paths.redirected / ("copy-" + record.storageId);
    std::unique_ptr<ContentReader> reader;
    CHECK(!copies.openReader(stack, scope, "dir/first", roots, "v1", false, sources, {5, 5}, reader));
    CHECK(copies.remove(stack, scope, "", true));
    CHECK(copies.remove(stack, scope, "dir", false));
    std::vector<uint8_t> bytes;
    CHECK(!reader->read(1, bytes) && bytes == test::toBytes("f"));
    CHECK(!copies.remove(stack, scope, "DIR/FIRST", false));
    CHECK(reader->read(1, bytes));
    CHECK(copies.lookup(stack, scope, "dir/first", record));
    CHECK(copies.read(stack, scope, "dir/first", roots, "v1", false, sources, 5, bytes));
    CHECK(copies.copy(stack, scope, "dir/first", roots, "v1", false, sources, 5, record).state ==
          ContentCopyState::kRefused);
    CHECK(!copies.remove(stack, scope, "dir", true));
    ContentOverlayEntry entry;
    CHECK(copies.attributes(stack, scope, "dir", entry));
    CHECK(copies.attributes(stack, scope, "dir/generated", entry));
    CHECK(!copies.attributes(stack, scope, "dir2/asset", entry));
    CHECK(copies.create(stack, scope, "dir/new", roots, "v1", false, sources, test::toBytes("new"), 3, record).state ==
          ContentCopyState::kRefused);
    CHECK(copies.create(stack, scope, "dir", roots, "v1", false, sources, {}, 0, record).state ==
          ContentCopyState::kRefused);
    std::vector<ContentOverlayEntry> children;
    CHECK(!copies.listDirectory(stack, scope, "", children) && children.size() == 1);
    CHECK(children[0].entry.name == "dir2");
    CHECK(copies.restore(stack, scope, "dir", false));
    CHECK(!copies.restore(stack, scope, "DIR", true));
    CHECK(copies.attributes(stack, scope, "dir/first", entry));
    CHECK(!copies.listDirectory(stack, scope, "dir", children) && children.size() == 2);
    CHECK(!copies.restore(stack, scope, "dir/first", false));
    CHECK(!copies.read(stack, scope, "dir/first", roots, "v1", false, sources, 5, bytes));
    CHECK(bytes == test::toBytes("first"));
    CHECK(!copies.remove(stack, scope, "dir/generated", false));
    CHECK(copies.attributes(stack, scope, "dir/generated", entry));
    CHECK(!copies.restore(stack, scope, "dir/generated", false));
    CHECK(!copies.read(stack, scope, "dir/generated", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == test::toBytes("new"));
    CHECK(std::filesystem::exists(nativeTestPath(copied)) && std::filesystem::exists(nativeTestPath(generated)));
    CHECK(!readContentFile(base / "dir" / "first", 5, bytes) && bytes == test::toBytes("first"));
    CHECK(!copies.remove(stack, scope, "dir2/asset", false));
    CHECK(!copies.remove(stack, scope, "dir/first", false));
    CHECK(!copies.remove(stack, scope, "dir", true));
    std::string checkpoint;
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
    CHECK(!copies.begin(stack, scope));
    CHECK(!copies.attributes(stack, scope, "dir2/asset", entry));
    CHECK(copies.attributes(stack, scope, "dir/generated", entry));
    CHECK(!copies.recover(stack, scope, roots, "v1", sources, checkpoint, 4096));
    CHECK(copies.attributes(stack, scope, "dir2/asset", entry));
    CHECK(copies.attributes(stack, scope, "dir", entry));
    CHECK(!copies.restore(stack, scope, "dir", true));
    CHECK(copies.attributes(stack, scope, "dir/first", entry));
    CHECK(!copies.restore(stack, scope, "dir/first", false));
    CHECK(!copies.read(stack, scope, "dir/generated", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == test::toBytes("new"));
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
}

void testVirtualRename(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base / "dir");
    std::ofstream(base / "dir" / "first") << "first";
    std::ofstream(base / "other") << "other";
    ContentLaunchPlan plan;
    CHECK(!resolveContent({}, {}, {}, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    ContentCopyRecord record;
    const auto rename = [&](std::string_view from, std::string_view to, uint64_t limit) {
        return copies.rename(stack, scope, from, to, roots, "v1", false, sources, limit, record).state;
    };
    std::unique_ptr<ContentReader> reader;
    CHECK(!copies.openReader(stack, scope, "dir/first", roots, "v1", false, sources, {5, 5}, reader));
    CHECK(rename("dir", "new", 5) == ContentCopyState::kRefused);
    CHECK(rename("dir/first", "DIR/FIRST", 5) == ContentCopyState::kRefused);
    CHECK(rename("dir/first", "other", 5) == ContentCopyState::kRefused);
    CHECK(rename("dir/first", "other/child", 5) == ContentCopyState::kRefused);
    CHECK(rename("dir/first", "../escape", 5) == ContentCopyState::kRefused);
    CHECK(rename("dir/first", "new/file", 4) == ContentCopyState::kRefused);
    CHECK(record.name.empty());
    std::vector<uint8_t> bytes;
    CHECK(!reader->read(1, bytes) && bytes == test::toBytes("f"));
    CHECK(rename("DIR/FIRST", "new/file", 5) == ContentCopyState::kPublished);
    CHECK(reader->read(1, bytes));
    const auto first = record;
    CHECK(first.name == "new/file" && first.originName == "dir/first" && first.origin == stack.source("dir/first"));
    CHECK(copies.lookup(stack, scope, "dir/first", record));
    CHECK(copies.restore(stack, scope, "dir/first", false));
    CHECK(!copies.read(stack, scope, "new/file", roots, "v1", false, sources, 5, bytes));
    CHECK(bytes == test::toBytes("first"));
    std::vector<ContentOverlayEntry> children;
    CHECK(!copies.listDirectory(stack, scope, "new", children) && children.size() == 1);
    CHECK(children[0].redirected && children[0].entry.source == first.origin);
    CHECK(rename("new/file", "final", 5) == ContentCopyState::kPublished);
    CHECK(record.storageId == first.storageId && record.originName == first.originName);
    CHECK(rename("final", "dir/first", 5) == ContentCopyState::kRefused);
    CHECK(
        copies.create(stack, scope, "generated", roots, "v1", false, sources, test::toBytes("new"), 3, record).state ==
        ContentCopyState::kPublished);
    const auto generated = record.storageId;
    CHECK(rename("generated", "created", 3) == ContentCopyState::kPublished);
    CHECK(record.storageId == generated && record.origin.empty() && record.originName.empty());
    CHECK(copies.restore(stack, scope, "generated", false));
    CHECK(copies.create(stack, scope, "generated/child", roots, "v1", false, sources, {}, 0, record).state ==
          ContentCopyState::kRefused);
    CHECK(!copies.remove(stack, scope, "created", false));
    CHECK(!copies.restore(stack, scope, "created", false));
    CHECK(!copies.read(stack, scope, "created", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == test::toBytes("new"));
    CHECK(!readContentFile(base / "dir" / "first", 5, bytes) && bytes == test::toBytes("first"));
    std::string checkpoint;
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
    CHECK(!copies.begin(stack, scope));
    ContentOverlayEntry entry;
    CHECK(!copies.attributes(stack, scope, "dir/first", entry));
    CHECK(copies.attributes(stack, scope, "final", entry));
    auto session = scope;
    session.sessionId = std::string(32, 'd');
    CHECK(!copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    CHECK(copies.attributes(stack, session, "dir/first", entry));
    CHECK(copies.restore(stack, session, "dir/first", false));
    CHECK(!copies.read(stack, session, "final", roots, "v1", false, sources, 5, bytes));
    CHECK(bytes == test::toBytes("first"));
    CHECK(!copies.read(stack, session, "created", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == test::toBytes("new"));
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 8));
    CHECK(!copies.read(stack, session, "final", roots, "v1", false, sources, 5, bytes));
}

void testWritableMapping(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base);
    std::ofstream(base / "asset") << "base";
    ContentLaunchPlan plan;
    CHECK(!resolveContent({}, {}, {}, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    ContentWriteMapping mapping;
    ContentWriteMapping competing;
    const auto open = [&](std::string_view name, uint64_t limit, ContentWriteMapping &out) {
        return copies.mapWrite(stack, scope, name, roots, "v1", false, sources, limit, out);
    };
    ContentCopyRecord record;
    const auto commit = [&](const ContentWriteMapping &edit) {
        return copies.commitMapping(stack, scope, roots, "v1", false, sources, edit, record).state;
    };
    CHECK(commit(mapping) == ContentCopyState::kRefused);
    CHECK(open("asset", 3, mapping));
    CHECK(!open("ASSET", 4, mapping));
    CHECK(!open("asset", 4, competing));
    CHECK(mapping.bytes().size() == 4);
    mapping.bytes()[0] = 'B';
    std::vector<uint8_t> bytes;
    CHECK(!copies.read(stack, scope, "asset", roots, "v1", false, sources, 4, bytes));
    CHECK(bytes == test::toBytes("base"));
    std::unique_ptr<ContentReader> reader;
    CHECK(!copies.openReader(stack, scope, "asset", roots, "v1", false, sources, {4, 4}, reader));
    CHECK(commit(mapping) == ContentCopyState::kPublished);
    CHECK(reader->read(1, bytes));
    CHECK(commit(competing) == ContentCopyState::kRefused);
    CHECK(commit(mapping) == ContentCopyState::kRefused);
    CHECK(!copies.read(stack, scope, "asset", roots, "v1", false, sources, 4, bytes));
    CHECK(bytes == test::toBytes("Base"));
    const auto first = record;
    CHECK(!open("asset", 4, mapping));
    mapping.bytes()[1] = 'A';
    CHECK(!copies.openReader(stack, scope, "asset", roots, "v1", false, sources, {4, 4}, reader));
    CHECK(commit(mapping) == ContentCopyState::kPublished);
    CHECK(reader->read(1, bytes));
    CHECK(record.storageId != first.storageId && record.originName == first.originName);
    CHECK(!readContentFile(paths.redirected / ("copy-" + first.storageId), 4, bytes));
    CHECK(bytes == test::toBytes("Base"));
    CHECK(!readContentFile(base / "asset", 4, bytes) && bytes == test::toBytes("base"));
    std::string checkpoint;
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
    reader.reset();
    const auto current = record;
    CHECK(!open("asset", 4, mapping));
    CHECK(copies.commitMapping(stack, scope, roots, "v2", false, sources, mapping, record).state ==
          ContentCopyState::kRefused);
    CHECK(record == current);
    const auto physical = "copy-" + record.storageId;
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kRedirected, physical, sources, test::toBytes("BAse"),
                             test::toBytes("edit"), 4)
              .state == ContentReplaceState::kReplaced);
    CHECK(commit(mapping) == ContentCopyState::kRefused);
    CHECK(record == current);
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kRedirected, physical, sources, test::toBytes("edit"),
                             test::toBytes("BAse"), 4)
              .state == ContentReplaceState::kReplaced);
    CHECK(!open("asset", 4, mapping));
    CHECK(!copies.remove(stack, scope, "asset", false));
    CHECK(commit(mapping) == ContentCopyState::kRefused);
    CHECK(!copies.restore(stack, scope, "asset", false));
    CHECK(commit(mapping) == ContentCopyState::kRefused);
    CHECK(copies.rename(stack, scope, "asset", "renamed", roots, "v1", false, sources, 4, record).state ==
          ContentCopyState::kPublished);
    CHECK(!open("renamed", 4, mapping));
    mapping.bytes()[2] = 'S';
    CHECK(commit(mapping) == ContentCopyState::kPublished);
    CHECK(record.originName == "asset");
    CHECK(!copies.read(stack, scope, "renamed", roots, "v1", false, sources, 4, bytes));
    CHECK(bytes == test::toBytes("BASe"));
    CHECK(copies.create(stack, scope, "empty", roots, "v1", false, sources, {}, 0, record).state ==
          ContentCopyState::kPublished);
    CHECK(!open("empty", 0, mapping));
    CHECK(commit(mapping) == ContentCopyState::kPublished);
    CHECK(record.origin.empty() && record.originName.empty());
}

void testOverlayLifecycle(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    const auto mods = tmp / "mods";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(mods / "first");
    std::ofstream(base / "asset") << "base";
    std::ofstream(mods / "first" / "asset") << "mod";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    ContentLaunchPlan plan;
    CHECK(!resolveContent({{"folder.first"}, {}, {}}, {}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    const ContentCopyScope scope{std::string(32, 'a'), std::string(32, 'b'), std::string(32, 'c')};
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame},
                                                    {mods, ProtectedContentKind::kRegisteredMod}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, scope.targetId, scope.profileId, "v1", scope.sessionId, false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentCopyIndex copies;
    CHECK(!copies.begin(stack, scope));
    ContentWriteMapping mapping;
    CHECK(copies.mapWrite(stack, scope, "asset", roots, "v1", false, sources, 2, mapping));
    CHECK(!copies.mapWrite(stack, scope, "asset", roots, "v1", false, sources, 3, mapping));
    mapping.bytes()[0] = 'M';
    ContentCopyRecord record;
    CHECK(copies.commitMapping(stack, scope, roots, "v1", false, sources, mapping, record).state ==
          ContentCopyState::kPublished);
    CHECK(record.origin == stack.source("asset"));
    CHECK(copies.rename(stack, scope, "asset", "moved/asset", roots, "v1", false, sources, 3, record).state ==
          ContentCopyState::kPublished);
    CHECK(
        copies.create(stack, scope, "moved/new", roots, "v1", false, sources, test::toBytes("new"), 3, record).state ==
        ContentCopyState::kPublished);
    CHECK(!copies.remove(stack, scope, "moved/new", false));
    CHECK(!copies.remove(stack, scope, "moved", true));
    std::string checkpoint;
    CHECK(copies.checkpoint(stack, scope, roots, "v1", sources, 4096, checkpoint).state ==
          ContentCreateState::kCreated);
    auto session = scope;
    session.sessionId = std::string(32, 'd');
    CHECK(!copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    CHECK(!copies.restore(stack, session, "moved", true));
    std::vector<uint8_t> bytes;
    CHECK(!copies.read(stack, session, "moved/asset", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == test::toBytes("Mod"));
    CHECK(copies.read(stack, session, "moved/new", roots, "v1", false, sources, 3, bytes));
    CHECK(!copies.restore(stack, session, "moved/new", false));
    CHECK(!copies.read(stack, session, "moved/new", roots, "v1", false, sources, 3, bytes));
    CHECK(bytes == test::toBytes("new"));
    std::unique_ptr<ContentReader> reader;
    CHECK(!copies.openReader(stack, session, "moved/asset", roots, "v1", false, sources, {3, 3}, reader));
    CHECK(!resolveContent({}, {}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(reader->read(1, bytes));
    CHECK(copies.recover(stack, session, roots, "v1", sources, checkpoint, 4096));
    CHECK(!copies.begin(stack, session));
    CHECK(copies.read(stack, session, "moved/asset", roots, "v1", false, sources, 3, bytes));
    CHECK(!copies.read(stack, session, "asset", roots, "v1", false, sources, 4, bytes));
    CHECK(bytes == test::toBytes("base"));
    CHECK(!readContentFile(mods / "first" / "asset", 3, bytes) && bytes == test::toBytes("mod"));
}

void testTransformExecution(const std::filesystem::path &tmp) {
    const auto base = tmp / "base";
    std::filesystem::create_directories(base);
    std::ofstream(base / "asset") << "abc";
    ContentStack stack;
    CHECK(!stack.add({"base", ContentKind::kBase, openBase(base), {}}));
    const auto data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), std::string(32, 'b'), "v1", std::string(32, 'c'), false,
                                paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    ContentTransformRequest request;
    request.descriptor = {"target", "1", "1", "copy", "1", "output", "", {}};
    request.inputs = {{"source", "asset", "base"}};
    request.inputBudget = {2, 3};
    request.outputLimit = 3;
    request.expectedSize = 3;
    request.expectedDigest = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    CHECK(!stack.resolveCacheDependencies(request.inputs, request.inputBudget, request.descriptor.dependencies));
    bool called = false;
    const ContentTransformAdapter copy = [&](std::span<const ContentTransformInput> inputs,
                                             ContentTransformOutput &output) {
        called = true;
        return output.append(inputs.front().bytes);
    };
    std::string key = "unchanged";
    const auto run = [&](const ContentTransformAdapter &adapter) {
        return executeContentTransform(stack, request, paths, false, sources, adapter, key);
    };
    auto invalid = request;
    invalid.descriptor.dependencies.front().identity = std::string(64, 'a');
    CHECK(executeContentTransform(stack, invalid, paths, false, sources, copy, key).error);
    CHECK(!called && key == "unchanged");
    CHECK(run([](auto, auto &) { return Error::fail("adapter failure"); }).error);
    CHECK(key == "unchanged");
    CHECK(run([](auto, auto &output) { return output.append(test::toBytes("bad")); }).error);
    CHECK(key == "unchanged");
    auto limited = request;
    limited.inputBudget.total = 2;
    CHECK(executeContentTransform(stack, limited, paths, false, sources, copy, key).error);
    CHECK(!called && key == "unchanged");
    ContentStack disabled;
    CHECK(executeContentTransform(disabled, request, paths, false, sources, copy, key).error);
    CHECK(!called && key == "unchanged");
    CHECK(run([](auto inputs, auto &output) {
              if (Error e = output.append(inputs.front().bytes))
                  return e;
              if (!output.append(test::toBytes("x")))
                  return Error::fail("Expected overflow refusal");
              return Error::success();
          }).error);
    CHECK(key == "unchanged");
    CHECK(run(copy).state == ContentReplaceState::kReplaced);
    CHECK(called && key.size() == 64);
    const auto published = key;
    CHECK(run(copy).error);
    CHECK(key == published);
    std::vector<uint8_t> bytes;
    CHECK(!readDerivedCache(stack, request.descriptor, request.inputs, request.inputBudget, paths, false, sources,
                            request.outputLimit, request.expectedDigest, bytes));
    CHECK(bytes == test::toBytes("abc"));
    auto empty = request;
    empty.descriptor.outputRole = "empty";
    empty.outputLimit = 0;
    empty.expectedSize = 0;
    empty.expectedDigest = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    std::string emptyKey;
    CHECK(executeContentTransform(
              stack, empty, paths, false, sources, [](auto, auto &) { return Error::success(); }, emptyKey)
              .state == ContentReplaceState::kReplaced);
    CHECK(emptyKey != published && emptyKey.size() == 64);
    CHECK(!readDerivedCache(stack, empty.descriptor, empty.inputs, empty.inputBudget, paths, false, sources, 0,
                            empty.expectedDigest, bytes));
    CHECK(bytes.empty());
    CHECK(run([](auto, auto &) { return Error::fail("adapter failure"); }).error);
    CHECK(key == published);
    CHECK(!readDerivedCache(stack, request.descriptor, request.inputs, request.inputBudget, paths, false, sources,
                            request.outputLimit, request.expectedDigest, bytes));
    CHECK(bytes == test::toBytes("abc"));
    request.descriptor.options = "changed";
    CHECK(run([&](auto inputs, auto &output) {
              std::ofstream(base / "asset") << "xyz";
              return output.append(inputs.front().bytes);
          }).error);
    CHECK(key == published);
    CHECK(!readContentFile(base / "asset", 3, bytes) && bytes == test::toBytes("xyz"));
}

void testPaths(const std::filesystem::path &tmp) {
    ContentPaths first;
    ContentPaths second;
    CHECK(!contentPaths(tmp, "Game A", "default", "release1", first));
    CHECK(!contentPaths(tmp, "Game A", "default", "release2", second));
    CHECK(first.saves == second.saves && first.cache != second.cache);
    CHECK(!contentPaths(tmp, "Game A", "other", "release1", second));
    CHECK(first.saves != second.saves);
    CHECK(!contentPaths(tmp, "../Game A", "default", "release1", second));
    CHECK(second.saves.lexically_relative(tmp).generic_string().find("..") == std::string::npos);
    CHECK(!std::filesystem::exists(first.saves));
    CHECK(contentPaths("relative", "game", "default", "release1", second));
    CHECK(!contentPathsForSave(tmp, "target", "profile", "compatible-v1", "cache1", first));
    CHECK(!contentPathsForSave(tmp, "target", "profile", "compatible-v1", "cache2", second));
    CHECK(first.saves == second.saves && first.cache != second.cache);
    CHECK(!contentPathsForSave(tmp, "target", "profile", "compatible-v2", "cache1", second));
    CHECK(first.saves != second.saves && first.settings == second.settings);
    CHECK(contentPathsForSave(tmp, "target", "profile", "", "cache1", second));
}

void testPreparation(const std::filesystem::path &tmp) {
    const auto data = tmp / "data";
    const auto base = tmp / "base";
    std::filesystem::create_directories(data);
    std::filesystem::create_directories(base);
    ContentPaths paths;
    CHECK(prepareContentPaths(base, "game", "default", "cache", {base}, paths));
    CHECK(prepareContentPaths(data, "game", "default", "cache", {}, paths));
    CHECK(!prepareContentPaths(data, "game", "default", "cache", {base}, paths));
    CHECK(std::filesystem::is_directory(paths.saves));
    CHECK(std::filesystem::is_directory(paths.settings));
    CHECK(std::filesystem::is_directory(paths.cache));
    CHECK(!std::filesystem::exists(base / "content"));
    ContentPaths namespaced;
    CHECK(!prepareContentPathsForSave(data, "game", "default", "compat-v1", "cache", {base}, namespaced));
    CHECK(std::filesystem::is_directory(namespaced.saves));
    CHECK(namespaced.saves.parent_path() == paths.saves);
    const std::string targetId(32, 'a');
    std::filesystem::path management;
    CHECK(!prepareProfileDirectory(data, targetId, {base}, management));
    CHECK(std::filesystem::is_directory(management));
    const auto prepared = management;
    CHECK(prepareProfileDirectory(base, targetId, {base}, management));
    CHECK(management == prepared);
    CHECK(prepareProfileDirectory(data, "../bad", {base}, management));
    CHECK(management == prepared);
    const auto saved = paths.saves;
    CHECK(prepareContentPaths(data / ".." / "data", "game", "default", "cache", {base}, paths));
    CHECK(paths.saves == saved);
    CHECK(prepareContentPaths(tmp, "game", "default", "cache", {base}, paths));
    CHECK(paths.saves == saved);
    const auto nested = base / "nested";
    std::filesystem::create_directory(nested);
    CHECK(prepareContentPaths(nested, "game", "default", "cache", {base}, paths));
    CHECK(paths.saves == saved);
    CHECK(!prepareContentPaths(data, "game", "default", "cache", {base}, paths));
    const auto cache = paths.cache;
    std::filesystem::remove(cache);
    std::error_code ec;
    std::filesystem::create_directory_symlink(base, cache, ec);
    if (!ec) {
        CHECK(prepareContentPaths(data, "game", "default", "cache", {base}, paths));
        CHECK(paths.saves == saved);
        CHECK(!std::filesystem::exists(base / "content"));
    }
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_mount",
                                        {
                                            {"resolved loose content", testMount},
                                            {"engine loose resource budget", testLooseBudget},
                                            {"bounded base and mod readers", testBaseReader},
                                            {"registered mount authorization", testRegisteredMount},
                                            {"adapter-only content kinds", testAdapterOnlyKinds},
                                            {"registered executable authorization", testExecutableReview},
                                            {"authorized guest code modification", testExecutableModification},
                                            {"container executable authorization", testContainerExecutable},
                                            {"authorized archive containers", testContainers},
                                            {"composite resource exclusion", testCompositeResources},
                                            {"operation-level exclusive writes", testExclusiveWrites},
                                            {"operation-level nested directories", testNestedWrites},
                                            {"checked replacement publication", testReplacement},
                                            {"writable resource staging isolation", testWritableVisibility},
                                            {"copy provenance scope and revocation", testCopyProvenance},
                                            {"authorized bounded initial copy", testAuthorizedCopy},
                                            {"merged writable overlay", testWritableOverlay},
                                            {"writable overlay configuration transitions", testOverlayTransitions},
                                            {"persistent overlay recovery validation", testOverlayRecovery},
                                            {"virtual file creation", testVirtualCreate},
                                            {"virtual file and subtree deletion", testVirtualDeletion},
                                            {"virtual file rename", testVirtualRename},
                                            {"writable mapping transactions", testWritableMapping},
                                            {"overlay mutation lifecycle", testOverlayLifecycle},
                                            {"verified transformation execution", testTransformExecution},
                                            {"isolated path identities", testPaths},
                                            {"writable directory preparation", testPreparation},
                                        });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_mount.h"

#include "common/mod_directory_archive.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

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
    std::vector<ContentEntry> children;
    CHECK(!stack.listDirectory("", children) && children.size() == 1);
    if (children.size() == 1)
        CHECK(children[0].name == "asset" && children[0].source == "mod:" + overlayId);
    CHECK(!selectNativeContent(plan, nativeId, plan));
    CHECK(mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:" + overlayId);
    CHECK(stack.source("native-only").empty());
    CHECK(!selectNativeContent(plan, "", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("disabled-only").empty());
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
                                            {"registered mount authorization", testRegisteredMount},
                                            {"isolated path identities", testPaths},
                                            {"writable directory preparation", testPreparation},
                                        });

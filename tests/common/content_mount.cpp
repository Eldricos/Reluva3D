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
    std::ofstream(base / "obsolete") << "old";
    std::ofstream(patchDir / "asset") << "patch";
    std::ofstream(mods / "enabled" / "asset") << "mod";
    std::ofstream(mods / "disabled" / "asset") << "disabled";
    std::vector<ModInfo> catalog;
    CHECK(!discoverMods(mods, catalog));
    OfficialContent patch;
    patch.id = "patch";
    patch.folder = patchDir;
    patch.sourceRelease = "1";
    patch.resultRelease = "2";
    patch.deletions = {"obsolete"};
    ContentProfile profile{{"folder.enabled"}, {"patch"}, {}};
    ContentLaunchPlan plan;
    CHECK(!resolveContent(profile, {patch}, catalog, "1", "test", "game", plan));
    ContentStack stack;
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:folder.enabled");
    CHECK(stack.source("obsolete").empty());
    const auto conflicts = stack.conflicts();
    CHECK(conflicts.size() == 2);
    if (conflicts.size() == 2) {
        CHECK(conflicts[0].name == "asset" && conflicts[0].layers.size() == 3);
        CHECK(conflicts[0].layers.back().id == "mod:folder.enabled");
        CHECK(conflicts[1].name == "obsolete" && conflicts[1].layers.back().deleted);
    }
    std::filesystem::remove_all(mods / "enabled");
    CHECK(mountLooseContent(plan, openBase(base), stack));
    CHECK(stack.source("asset") == "mod:folder.enabled");
    CHECK(!resolveContent({}, {patch}, catalog, "1", "test", "game", plan));
    CHECK(!mountLooseContent(plan, openBase(base), stack));
    std::vector<uint8_t> bytes;
    CHECK(!stack.read("asset", bytes) && std::string(bytes.begin(), bytes.end()) == "base");
    CHECK(stack.source("obsolete") == "base");
    CHECK(stack.conflicts().empty());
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
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_mount", {
    {"resolved loose content", testMount},
    {"isolated path identities", testPaths},
});

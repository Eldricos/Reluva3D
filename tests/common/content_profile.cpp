// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_profile.h"

#include "common/config.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void testProfiles(const std::filesystem::path &tmp) {
    Config config;
    CHECK(!config.load(tmp / "profiles.ini"));
    config.set("one", "engine", "test");
    config.set("two", "engine", "test");
    config.set(Config::kGlobalSection, "content.default.mods", "unwanted");
    ContentProfile profile{{"a", "b"}, {"patch"}, "b"};
    CHECK(!storeContentProfile(config, "one", "default", profile));
    CHECK(!storeContentProfile(config, "one", "vanilla", {}));
    CHECK(storeContentProfile(config, "one", "../bad", profile));
    CHECK(storeContentProfile(config, "one", "bad", {{"a"}, {}, "b"}));
    CHECK(!config.save());
    Config restored;
    CHECK(!restored.load(tmp / "profiles.ini"));
    ContentProfile loaded;
    CHECK(!loadContentProfile(restored, "one", "default", loaded));
    CHECK(loaded.enabledMods == profile.enabledMods && loaded.officialContent == profile.officialContent &&
          loaded.nativeMod == "b");
    CHECK(!loadContentProfile(restored, "two", "default", loaded) && loaded.enabledMods.empty());
    CHECK(!loadContentProfile(restored, "one", "vanilla", loaded) && loaded.officialContent.empty());
    restored.set("one", "content.broken.mods", "a");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
    CHECK(loaded.enabledMods.empty());
    restored.set("one", "content.broken.schema", "");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
    restored.set("one", "content.broken.schema", "1");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
    CHECK(loaded.enabledMods.empty());
    restored.set("one", "content.broken.schema", "2");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
}

void testResolution() {
    OfficialContent patch;
    patch.id = "patch";
    patch.sourceRelease = "1.0";
    patch.resultRelease = "1.2";
    OfficialContent expansion;
    expansion.id = "expansion";
    expansion.kind = ContentKind::kOfficialExpansion;
    expansion.sourceRelease = "1.2";
    expansion.resultRelease = "exp";
    expansion.required = {"patch"};
    ModInfo first;
    first.id = "first";
    first.kind = ContentKind::kNativeMod;
    first.conflicts = {"second"};
    ModInfo second;
    second.id = "second";
    second.kind = ContentKind::kNativeMod;
    ModInfo overlay;
    overlay.id = "overlay";
    const std::vector<OfficialContent> official{patch, expansion};
    const std::vector<ModInfo> mods{first, second, overlay};
    ContentProfile profile{{"first", "second", "overlay"}, {"patch", "expansion"}, "first"};
    ContentLaunchPlan plan;
    CHECK(!plan.valid());
    CHECK(!resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.valid());
    CHECK(plan.effectiveRelease() == "exp" && plan.availableNativeMods().size() == 2);
    CHECK(plan.mountedMods().size() == 2 && plan.nativeMod() == "first");
    CHECK(plan.allowsNative("first"));
    CHECK(plan.allowsNative("second"));
    CHECK(plan.allowsNative(""));
    CHECK(!plan.allowsNative("overlay"));
    CHECK(!plan.allowsNative("missing"));
    ContentLaunchPlan restart;
    CHECK(!resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "game", "second", restart));
    CHECK(restart.nativeMod() == "second" && profile.nativeMod == "first");
    CHECK(resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "game", "missing", restart));
    CHECK(restart.nativeMod() == "second");
    auto changedProfile = profile;
    changedProfile.enabledMods.pop_back();
    CHECK(resolveNativeSelection(plan, changedProfile, official, mods, "1.0", "test", "game", "", restart));
    CHECK(!resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "game", "", restart));
    CHECK(restart.nativeMod().empty() && restart.mountedMods().size() == 1);
    const auto snapshot = plan;
    profile.nativeMod = "second";
    CHECK(!resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.nativeMod() == "second" && plan.mountedMods().size() == 2);
    CHECK(snapshot.nativeMod() == "first");
    profile.nativeMod = "overlay";
    CHECK(resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.nativeMod() == "second");
    profile.nativeMod.clear();
    profile.officialContent = {"expansion"};
    CHECK(resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    profile.officialContent.clear();
    CHECK(!resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.effectiveRelease() == "1.0" && plan.mountedMods().size() == 1);
    auto restricted = mods;
    restricted.back().releases = {"exp"};
    CHECK(resolveContent(profile, official, restricted, "1.0", "test", "game", plan));
    profile.officialContent = {"patch", "expansion"};
    CHECK(!resolveContent(profile, official, restricted, "1.0", "test", "game", plan));
    profile.enabledMods = {"overlay"};
    profile.nativeMod = "first";
    CHECK(resolveContent(profile, official, mods, "1.0", "test", "game", plan));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_profile", {
    {"profile persistence", testProfiles},
    {"official and native selection", [](const std::filesystem::path &) { testResolution(); }},
});

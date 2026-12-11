// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_native.h"
#include "common/content_search.h"

#include "tests/support/content_fixture.h"

using namespace reluva;
using namespace reluva::test;

namespace {

// Profile "Main" with both native mods enabled and campaign chosen.
std::shared_ptr<const ContentSession> startNative(ContentFixture &fixture) {
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.story, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    return fixture.start();
}

// Every layer as loose files, native ones included, as an engine would.
Error openAll(const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
    auto archive = std::make_unique<DirectoryArchive>();
    if (Error e = archive->open(layer.folder))
        return e;
    out.push_back({std::move(archive), 0});
    return Error::success();
}

void testSwitches(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto started = startNative(fixture);
    if (!started)
        return;
    NativeContentBridge bridge;
    CHECK(succeeded(bridge.bind(started)));
    CHECK(bridge.active() && bridge.session() == started);
    const auto &choices = bridge.choices();
    CHECK(choices.size() == 2);
    if (choices.size() == 2) {
        CHECK(choices[0].localId == fixture.campaign && choices[0].nativeName == "campaign" &&
              choices[0].title == "Campaign");
        CHECK(choices[1].localId == fixture.story && choices[1].nativeName == "Story" && choices[1].title == "Story");
        CHECK(std::filesystem::equivalent(choices[1].folder, fixture.mods / "Story"));
    }
    CHECK(bridge.current() == "campaign");
    // Overlays and mods outside the profile aren't the game's to switch to.
    CHECK(bridge.allows("CAMPAIGN") && bridge.allows("story") && bridge.allows(""));
    CHECK(!bridge.allows("alpha") && !bridge.allows("unused") && !bridge.allows("baseEF"));

    CHECK(succeeded(bridge.select("STORY")));
    CHECK(bridge.current() == "Story" && bridge.session()->plan().nativeMod() == fixture.story);
    CHECK(started->plan().nativeMod() == fixture.campaign);
    SearchSet set;
    fixture.base(set);
    CHECK(succeeded(mountContentSession(*bridge.session(), set, 100, 10, openAll)));
    CHECK(readFile(set, "asset") == "story" && !set.has("secret"));

    ReviewFailure failure;
    CHECK(bridge.select("unused", &failure));
    CHECK(bridge.select("alpha"));
    // Only the game's names count, not Reluva's own IDs.
    CHECK(bridge.select(fixture.campaign));
    CHECK(bridge.current() == "Story");
    CHECK(succeeded(bridge.select("")));
    CHECK(bridge.current().empty() && bridge.session()->plan().nativeMod().empty());
    CHECK(succeeded(bridge.select("campaign")) && bridge.current() == "campaign");
    // Switching in the game never changes what was saved.
    CHECK(fixture.manager.findProfile(fixture.profile)->choices.nativeMod == fixture.campaign);
}

void testUnbound(const std::filesystem::path &tmp) {
    NativeContentBridge bridge;
    CHECK(!bridge.active() && bridge.choices().empty() && bridge.current().empty());
    CHECK(!bridge.allows("") && !bridge.allows("campaign"));
    CHECK(bridge.select("campaign") && bridge.select(""));
    CHECK(bridge.bind(nullptr) && !bridge.active());

    // An engine without a native mod switch: enabled native mods stay out.
    ContentFixture fixture(tmp);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    const auto session = fixture.start({true, false});
    if (!session)
        return;
    CHECK(succeeded(bridge.bind(session)));
    CHECK(bridge.active() && bridge.choices().empty());
    CHECK(bridge.allows("") && !bridge.allows("campaign"));
    CHECK(bridge.select("campaign") && bridge.current().empty());
}

void testNames(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto started = startNative(fixture);
    if (!started)
        return;
    NativeContentBridge bridge;
    CHECK(succeeded(bridge.bind(started)));

    // An engine's own rule for names, refusing one: the session is refused.
    const auto refuseStory = [](const ModInfo &mod, const std::filesystem::path &folder, std::string &name) {
        if (Error e = nativeContentFolderName(mod, folder, name))
            return e;
        return name == "Story" ? Error::fail("reserved") : Error::success();
    };
    NativeContentBridge strict;
    CHECK(strict.bind(started, refuseStory) && !strict.active());

    // Two folders the game would call the same: only one could be reached.
    writeFile(fixture.mods / "other" / "CAMPAIGN" / "reluva.mod.ini", "[mod]\nschema=1\ntype=native\n");
    std::string twin;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "other" / "CAMPAIGN", twin)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, twin, true)));
    const auto clashing = fixture.start();
    if (!clashing)
        return;
    CHECK(bridge.bind(clashing));
    // The bridge keeps the session it had.
    CHECK(bridge.session() == started && bridge.choices().size() == 2);
}

void testBaseBlocked(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    // An overlay that needs the campaign can't run on the base game.
    writeFile(fixture.mods / "addon" / "reluva.mod.ini",
              "[mod]\nschema=1\nname=Addon\n[dependencies]\nrequired=campaign\n");
    std::string addon;
    CHECK(succeeded(fixture.manager.addModFolder(fixture.mods / "addon", addon)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, addon, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const auto session = fixture.start();
    if (!session)
        return;
    NativeContentBridge bridge;
    CHECK(succeeded(bridge.bind(session)));
    CHECK(bridge.allows("campaign") && !bridge.allows(""));
    CHECK(bridge.select("") && bridge.current() == "campaign");
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_native", {
                                                                          {"switches", testSwitches},
                                                                          {"unbound", testUnbound},
                                                                          {"names", testNames},
                                                                          {"base game blocked", testBaseBlocked},
                                                                      });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the questions the launcher asks when a game starts with its
// mod profile (content_start.h): safe mode, after a start that went
// wrong or when asked for; the profile's warnings; the mods' game code,
// and how far each script may go. Each is answered as a player would
// (tests/gui/screen.h), and what the launcher would start is checked.

#include "common/content_launch.h"
#include "engines/registry.h"
#include "tests/gui/screen.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <filesystem>
#include <memory>
#include <string>

namespace {

using namespace reluva;
using test::ContentFixture;
using test::openMods;
using test::Screen;

void writePak(const std::filesystem::path &path, const std::string &name, const std::string &text) {
    test::writeFile(path, test::buildZip({{name, test::toBytes(text), {}}}));
}

// The fixture's game as an Elite Force install, its Campaign a native
// mod with game code of its own.
void makeInstall(const ContentFixture &fixture) {
    writePak(fixture.game / "baseEF" / "pak0.pk3", "scripts/base.txt", "pak");
    writePak(fixture.mods / "alpha" / "zz.pk3", "scripts/loose.txt", "alpha pak");
    writePak(fixture.mods / "campaign" / "pak0.pk3", "maps/campaign.bsp", "campaign");
    writePak(fixture.mods / "campaign" / "pak2.pk3", "vm/cgame.qvm", "campaign code");
}

// The launcher, on the main window, with `fixture`'s game selected.
std::unique_ptr<Screen> launcher(ContentFixture &fixture) {
    auto screen = openMods(fixture);
    screen->frame();
    return screen;
}

// Start (or Start in Safe Mode) pressed: nothing started yet, the
// launcher's question shown or the game handed over.
bool start(Screen &screen, const std::string &button = "Start") {
    screen.started.reset();
    // The Mods window, over the list, is closed first.
    if (screen.find("Add Mod Folder..."))
        screen.escape();
    return screen.click(screen.findIf([&](const ui::Item &item) { return item.label == button && item.x0 > 1000; }));
}

const ContentStorageRoots roots(const ContentFixture &fixture) {
    return {fixture.data, fixture.data, fixture.data, fixture.data};
}

// No question: the game with its profile.
void testPlain(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    auto screen = launcher(fixture);
    CHECK(start(*screen));
    CHECK(screen->started && screen->started->content);
    CHECK(screen->started && screen->started->content &&
          screen->started->content->scope().profileId == fixture.profile);
}

// Start in Safe Mode: the game as it is, its profile left selected.
void testSafe(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    auto screen = launcher(fixture);
    CHECK(start(*screen, "Start in Safe Mode"));
    CHECK(screen->started && !screen->started->content);
    CHECK(test::succeeded(fixture.manager.refresh()) &&
          fixture.manager.selection().profile.profileId == fixture.profile);
}

// After a start with the profile that didn't end: cancel, safe mode, or
// the mods again, which forgets it.
void testRecover(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    auto screen = launcher(fixture);
    // The content system's own id for the game, which the launcher keeps with it.
    const std::string target = screen->config.get(fixture.target, "content.target_id");
    CHECK(!target.empty());
    CHECK(test::succeeded(beginContentLaunch(roots(fixture), target, fixture.profile)));
    const auto remembered = [&] { return test::succeeded(fixture.manager.refresh()) && fixture.manager.lastLaunch(); };

    CHECK(start(*screen));
    CHECK(!screen->started && screen->find("Safe Mode"));
    CHECK(screen->click("Cancel"));
    CHECK(!screen->started && screen->launcher->status() == "Not started" && remembered());

    CHECK(start(*screen));
    CHECK(screen->click("Safe Mode"));
    CHECK(screen->started && !screen->started->content && remembered());

    CHECK(start(*screen));
    CHECK(screen->click("Start with the Mods"));
    CHECK(screen->started && screen->started->content && !remembered());
}

// The profile's warnings: started only once the player agrees.
void testWarnings(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    test::writeFile(fixture.mods / "one" / "reluva.mod.ini", "[mod]\nschema=1\nid=one\nname=One\n");
    test::writeFile(fixture.mods / "two" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=two\nname=Two\n[conflicts]\nsoft=one\n");
    for (const char *name : {"one", "two"}) {
        std::string id;
        CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / name, id)));
        CHECK(test::succeeded(fixture.manager.setEnabled(fixture.profile, id, true)));
    }
    auto screen = launcher(fixture);
    CHECK(start(*screen));
    CHECK(!screen->started && screen->find("Start Anyway"));
    CHECK(screen->click("Cancel"));
    CHECK(!screen->started && screen->launcher->status() == "Not started");
    CHECK(start(*screen));
    CHECK(screen->click("Start Anyway"));
    CHECK(screen->started && screen->started->content);
}

// The Campaign with a version, as its code is run only from a known one.
void versioned(const ContentFixture &fixture) {
    test::writeFile(fixture.mods / "campaign" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=campaign\nname=Campaign\ntype=native\nversion=2.0\n");
}

// The mods' game code: run, left out, or not started at all.
void testCode(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    CHECK(test::succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(test::succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    auto screen = launcher(fixture);

    // Code it can't run, without a version to tell it by: left out, and
    // nothing to agree to but the start.
    CHECK(start(*screen));
    CHECK(!screen->started && !screen->find("Run Their Code") && !screen->find("Start Without It"));
    CHECK(screen->click(screen->findIf([](const ui::Item &item) { return item.label == "Start" && item.x0 < 1000; })));
    CHECK(screen->started && screen->started->content && !screen->started->content->hasApprovedCode());

    versioned(fixture);
    CHECK(start(*screen));
    CHECK(!screen->started && screen->find("Run Their Code"));
    CHECK(screen->click("Cancel"));
    CHECK(!screen->started && screen->launcher->status() == "Not started");

    CHECK(start(*screen));
    CHECK(screen->click("Start Without It"));
    CHECK(screen->started && screen->started->content && !screen->started->content->hasApprovedCode());

    CHECK(start(*screen));
    CHECK(screen->click("Run Their Code"));
    CHECK(screen->started && screen->started->content && screen->started->content->hasApprovedCode());
}

// A script's level: the player may let it do less than it asks.
void testScriptLevel(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    test::writeFile(fixture.mods / "scripted" / "reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n");
    test::writeFile(fixture.mods / "scripted" / "reluva.mod.lua",
                    "-- reluva-script 1\n-- level settings\nfunction build() end\n");
    std::string scripted;
    CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / "scripted", scripted)));
    CHECK(test::succeeded(fixture.manager.setEnabled(fixture.profile, scripted, true)));
    auto screen = launcher(fixture);
    const auto level = [&] {
        const auto &scripts = screen->started->content->approvedScripts();
        return scripts.size() == 1 ? scripts[0].level : ContentScriptLevel::kNone;
    };
    const auto allow = [&](const std::string &label) {
        return screen->choose(screen->byId({"Run these mods' game code?", 0, "Allow"}), label);
    };

    // As it asks.
    CHECK(start(*screen));
    CHECK(screen->click("Run Their Code"));
    CHECK(screen->started && screen->started->content && level() == ContentScriptLevel::kSettings);

    CHECK(start(*screen));
    CHECK(allow("Files only"));
    CHECK(screen->click("Run Their Code"));
    CHECK(screen->started && screen->started->content && level() == ContentScriptLevel::kContent);

    CHECK(start(*screen));
    CHECK(allow("Don't run it"));
    CHECK(screen->click("Run Their Code"));
    CHECK(screen->started && screen->started->content && level() == ContentScriptLevel::kNone);
}

// Warnings first, then the code: both asked, in turn.
void testBoth(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    test::writeFile(fixture.mods / "campaign" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=campaign\nname=Campaign\ntype=native\nversion=2.0\n[conflicts]\nsoft=one\n");
    test::writeFile(fixture.mods / "one" / "reluva.mod.ini", "[mod]\nschema=1\nid=one\nname=One\n");
    std::string one;
    CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / "one", one)));
    CHECK(test::succeeded(fixture.manager.setEnabled(fixture.profile, one, true)));
    CHECK(test::succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(test::succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    auto screen = launcher(fixture);
    CHECK(start(*screen));
    CHECK(screen->click("Start Anyway"));
    CHECK(!screen->started && screen->find("Run Their Code"));
    CHECK(screen->click("Run Their Code"));
    CHECK(screen->started && screen->started->content && screen->started->content->hasApprovedCode());
}

// Mods that can't be used together: nothing starts, and the status says why.
void testFailed(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    makeInstall(fixture);
    test::writeFile(fixture.mods / "one" / "reluva.mod.ini", "[mod]\nschema=1\nid=one\nname=One\n");
    test::writeFile(fixture.mods / "two" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=two\nname=Two\n[conflicts]\nmods=one\n");
    for (const char *name : {"one", "two"}) {
        std::string id;
        CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / name, id)));
        CHECK(test::succeeded(fixture.manager.setEnabled(fixture.profile, id, true)));
    }
    auto screen = launcher(fixture);
    CHECK(start(*screen));
    CHECK(!screen->started);
    // The game by the name its detection gives it.
    const std::string &status = screen->launcher->status();
    CHECK(status.starts_with("Can't start ") && status.find(" with its mods: ") != std::string::npos);
    CHECK(!screen->find("Start Anyway") && !screen->find("Run Their Code"));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.start", {
                                                              {"plain", testPlain},
                                                              {"safe mode", testSafe},
                                                              {"recover", testRecover},
                                                              {"warnings", testWarnings},
                                                              {"code", testCode},
                                                              {"script level", testScriptLevel},
                                                              {"both", testBoth},
                                                              {"failed", testFailed},
                                                          });

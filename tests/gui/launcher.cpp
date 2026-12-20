// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the launcher's main window, drawn and clicked as a player
// would (tests/gui/screen.h).

#include "tests/gui/screen.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <filesystem>
#include <system_error>

namespace {

using namespace reluva;
using test::ContentFixture;
using test::Screen;

// An empty list: nothing to start or change, and Quit ends it; with no
// content storage, no Mods button.
void testEmpty(const std::filesystem::path &tmp) {
    Screen screen(tmp / "reluva.ini");
    const ui::Item *start = screen.find("Start");
    CHECK(start && start->disabled);
    CHECK(screen.find("Add Game...") && !screen.find("Add Game...")->disabled);
    CHECK(!screen.find("Mods..."));
    CHECK(!screen.quit);
    CHECK(screen.click("Quit"));
    CHECK(screen.quit && !screen.started);
}

// Add Game... asks for a folder; cancelled, nothing is added, and the
// button can be used again.
void testCancelledDialog(const std::filesystem::path &tmp) {
    Screen screen(tmp / "reluva.ini");
    CHECK(screen.click("Add Game..."));
    CHECK(screen.asked.size() == 1 && screen.asked[0] == LauncherDialog::kOpenFolder);
    CHECK(screen.config.targets().empty());
    CHECK(!screen.find("Add Game...")->disabled);
}

// With content storage and a game selected, Mods... opens its window, with
// its mods; Add Mod Folder... takes the folder the dialog
// answers as a mod, kept in the content system's files.
void testModsWindow(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    {
        Config config;
        CHECK(!config.load(fixture.main));
        config.set(Config::kGlobalSection, "last_target", fixture.target);
        config.set(fixture.target, "description", "Elite Force");
        CHECK(!config.save());
    }
    test::writeFile(fixture.mods / "gamma" / "reluva.mod.ini", "[mod]\nschema=1\nname=Gamma\n");
    Screen screen(fixture.main);
    screen.launcher->setContentStorage({fixture.data, fixture.data, fixture.data, fixture.data}, fixture.main);
    screen.frame();
    CHECK(screen.click("Mods..."));
    CHECK(screen.find("Alpha") && screen.find("Beta") && !screen.find("Gamma"));
    CHECK(screen.find("Add Mod Folder..."));
    screen.answer = (fixture.mods / "gamma").string();
    CHECK(screen.click("Add Mod Folder..."));
    screen.frame();
    CHECK(screen.asked.size() == 1 && screen.asked[0] == LauncherDialog::kOpenFolder);
    CHECK(screen.find("Gamma"));

    CHECK(test::succeeded(fixture.manager.refresh()));
    // As the same folder, not the same text: Windows keeps it in its own
    // spelling.
    bool found = false;
    for (const RegisteredModObservation &mod : fixture.manager.mods()) {
        std::error_code error;
        found = found || std::filesystem::equivalent(mod.record.folder, fixture.mods / "gamma", error);
    }
    CHECK(found);
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.launcher", {
                                                                 {"empty", testEmpty},
                                                                 {"cancelled dialog", testCancelledDialog},
                                                                 {"mods window", testModsWindow},
                                                             });

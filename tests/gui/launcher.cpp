// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the launcher's main window, drawn and clicked as a player
// would (tests/gui/screen.h).

#include "engines/registry.h"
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

// A game's mod profiles stay its own through library upkeep (P9.3), done
// in the windows: Remove keeps its content ID for Add Game to give back,
// and Backup Game... takes the profiles that Restore Backup... returns.
void testUpkeepKeepsProfiles(const std::filesystem::path &tmp) {
    namespace fs = std::filesystem;
    if (!findEngine("sith"))
        return;
    const fs::path install = tmp / "Jedi Knight";
    for (const char *name : {"JK.EXE", "Resource/Res2.gob", "Episode/JK1.GOB"})
        test::writeFile(install / name, "x");
    const fs::path data = tmp / "data";
    const fs::path main = data / "reluva.ini";
    fs::create_directories(data);
    Screen screen(main);
    screen.launcher->setContentStorage({data, data, data, data}, main);
    screen.launcher->setLibraryDir(data / "library");
    screen.answer = install.string();
    CHECK(test::clickAction(screen, "Add Game..."));
    // Without its CDs, Jedi Knight is added only when asked to be.
    screen.frame();
    CHECK(screen.click("Add Folder as It Is"));
    const std::vector<std::string> targets = screen.config.targets();
    CHECK(targets.size() == 1);
    if (targets.size() != 1)
        return;
    const std::string target = targets.front();
    CHECK(test::clickAction(screen, "Mods..."));
    CHECK(screen.click("New..."));
    screen.type("Walkthrough");
    CHECK(screen.click("OK"));
    screen.escape();
    const std::string id = screen.config.get(target, "content.target_id");
    const fs::path profiles = data / "rms" / "profiles" / ("target-" + id);
    CHECK(!id.empty() && fs::is_directory(profiles));

    CHECK(test::clickAction(screen, "More..."));
    const fs::path backups = tmp / "backups";
    fs::create_directories(backups);
    screen.answer = backups.string();
    CHECK(screen.click("Backup Game..."));
    fs::path backup;
    for (const auto &entry : fs::directory_iterator(backups))
        backup = entry.path();
    CHECK(fs::is_directory(backup / "profiles"));
    // Sized to its message the first frame, drawn the next.
    screen.frame();
    CHECK(screen.click("OK"));
    screen.escape();

    CHECK(test::clickAction(screen, "Remove..."));
    CHECK(screen.click("Remove from Library Only"));
    CHECK(screen.config.targets().empty() && fs::is_directory(profiles));
    screen.answer = install.string();
    CHECK(test::clickAction(screen, "Add Game..."));
    screen.frame();
    CHECK(screen.click("Add Folder as It Is"));
    CHECK((screen.config.targets() == std::vector<std::string>{target}));
    CHECK(screen.config.get(target, "content.target_id") == id);

    fs::remove_all(profiles);
    CHECK(test::clickAction(screen, "More..."));
    screen.answer = backup.string();
    CHECK(screen.click("Restore Backup..."));
    screen.frame();
    CHECK(screen.click("Restore"));
    CHECK(fs::is_directory(profiles) && !fs::is_empty(profiles));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.launcher", {
                                                                 {"empty", testEmpty},
                                                                 {"cancelled dialog", testCancelledDialog},
                                                                 {"mods window", testModsWindow},
                                                                 {"upkeep keeps profiles", testUpkeepKeepsProfiles},
                                                             });

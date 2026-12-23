// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for sharing mod profiles in the launcher: Export..., Import...
// and its window, a mod the player hasn't got, and imports saved to
// finish later; each clicked as a player would (tests/gui/screen.h),
// with the content system's own files read after.

#include "tests/gui/screen.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using test::ContentFixture;
using test::openMods;
using test::Screen;
using test::writeZip;

const ContentProfileInventoryEntry *profileNamed(ContentFixture &fixture, const std::string &name) {
    CHECK(test::succeeded(fixture.manager.refresh()));
    for (const ContentProfileInventoryEntry &entry : fixture.manager.profiles())
        if (entry.profile.name == name)
            return &entry;
    return nullptr;
}

bool selected(ContentFixture &fixture, const ContentProfileInventoryEntry *entry) {
    const ContentSelection &selection = fixture.manager.selection();
    return entry && selection.state == ContentSelectionState::kSelected &&
           selection.profile.profileId == entry->profile.profileId;
}

// Export... to `file`.
bool exportTo(Screen &screen, const std::filesystem::path &file) {
    screen.answer = file.string();
    const bool clicked = screen.click("Export...");
    screen.frame();
    return clicked && screen.asked.back() == LauncherDialog::kSaveFile && std::filesystem::exists(file);
}

// Import... of `file`.
bool importFrom(Screen &screen, const std::filesystem::path &file) {
    screen.answer = file.string();
    const bool clicked = screen.click("Import...");
    screen.frame();
    return clicked && screen.asked.back() == LauncherDialog::kOpenFile;
}

// `file`, an exported profile, renamed and asking also for a mod the
// player hasn't got, Absent.
void addAbsent(const std::filesystem::path &file, const std::string &name) {
    Config shared;
    CHECK(!shared.load(file));
    const std::string count = shared.get("portable", "mods");
    shared.set("portable", "name", name);
    shared.set("portable", "mods", std::to_string(std::stoi(count) + 1));
    shared.set("mod:" + count, "package", "absent");
    shared.set("mod:" + count, "version", "1.0");
    shared.set("mod:" + count, "name", "Absent");
    shared.set("mod:" + count, "evidence", "observed");
    CHECK(!shared.save());
}

// In the Import profile window, the copy of each of the shared profile's
// mods, by its place in it: the fixture's have no package ID, so any mod
// may be the one meant, and the player says which.
bool chooseCopies(Screen &screen, const std::vector<std::string> &labels) {
    bool chosen = true;
    for (size_t i = 0; i < labels.size(); ++i)
        chosen = screen.choose(screen.byId({"Import profile", static_cast<int>(i), "##copy"}), labels[i]) && chosen;
    return chosen;
}

// A shared profile's link to where its sharer got a mod: Open hands it to
// the browser. One that isn't a web page's refuses the file.
void testOpenLink(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const auto file = tmp / "out" / "main.ini";
    std::filesystem::create_directories(file.parent_path());
    CHECK(exportTo(*screen, file));
    const auto linkTo = [&](const std::string &link) {
        Config shared;
        CHECK(!shared.load(file));
        shared.set("mod:0", "source.link", link);
        CHECK(!shared.save());
    };
    linkTo("https://mods.example/alpha/");
    CHECK(importFrom(*screen, file));
    CHECK(screen->click("Open"));
    CHECK(screen->opened == std::vector<std::string>{"https://mods.example/alpha/"});
    CHECK(screen->click("Cancel"));

    linkTo("file:///etc/passwd");
    CHECK(importFrom(*screen, file));
    CHECK(!screen->find("Open") && !screen->find("Import profile"));
    CHECK(screen->opened.size() == 1);
}

// Export..., then Import... of it: the same mods, in a profile of its own.
void testRoundTrip(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const auto file = tmp / "out" / "main.ini";
    std::filesystem::create_directories(file.parent_path());
    CHECK(exportTo(*screen, file));

    CHECK(importFrom(*screen, file));
    CHECK(screen->click("Cancel"));
    CHECK(test::succeeded(fixture.manager.refresh()) && fixture.manager.profiles().size() == 1);

    // Alpha and Beta, the player's only mods by those names, filled in.
    CHECK(importFrom(*screen, file));
    const ui::Item *import = screen->find("Import");
    CHECK(import && !import->disabled);
    CHECK(screen->click("Import"));
    CHECK(test::succeeded(fixture.manager.refresh()) && fixture.manager.profiles().size() == 2);
    const ContentSelection &now = fixture.manager.selection();
    CHECK(now.state == ContentSelectionState::kSelected && now.profile.profileId != fixture.profile);
    const StoredContentProfile *imported = fixture.manager.findProfile(now.profile.profileId);
    CHECK(imported && imported->choices.enabledMods == (std::vector<std::string>{fixture.alpha, fixture.beta}));
    CHECK(imported && imported->name == "Main (2)");

    // With two mods called Alpha, the player says which.
    test::writeFile(tmp / "mods" / "second alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\n");
    std::string second;
    CHECK(test::succeeded(fixture.manager.addModFolder(tmp / "mods" / "second alpha", second)));
    CHECK(screen->click("Refresh"));
    CHECK(importFrom(*screen, file));
    import = screen->find("Import");
    CHECK(import && import->disabled);
    CHECK(chooseCopies(*screen, {"Alpha", "Beta"}));
    import = screen->find("Import");
    CHECK(import && !import->disabled);
}

// A mod the player hasn't got: located where it is, then imported.
void testLocate(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    test::writeFile(tmp / "elsewhere" / "absent" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=absent\nname=Absent\nversion=1.0\n");
    auto screen = openMods(fixture);
    const auto file = tmp / "out" / "shared.ini";
    std::filesystem::create_directories(file.parent_path());
    CHECK(exportTo(*screen, file));
    addAbsent(file, "Shared");

    CHECK(importFrom(*screen, file));
    const ui::Item *import = screen->find("Import");
    CHECK(import && import->disabled);
    CHECK(screen->find("Not Installed") != nullptr);
    screen->answer = (tmp / "elsewhere" / "absent").string();
    CHECK(screen->click("Locate..."));
    screen->frame();
    CHECK(screen->asked.back() == LauncherDialog::kOpenFolder);
    CHECK(chooseCopies(*screen, {"Alpha", "Beta"}));
    CHECK(screen->click("Import"));
    const ContentProfileInventoryEntry *shared = profileNamed(fixture, "Shared");
    CHECK(shared && shared->profile.choices.enabledMods.size() == 3 && selected(fixture, shared));
}

// The same, with the mod's package added from the window.
void testAddPackage(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const auto file = tmp / "out" / "shared.ini";
    std::filesystem::create_directories(file.parent_path());
    CHECK(exportTo(*screen, file));
    addAbsent(file, "Shared");
    CHECK(importFrom(*screen, file));
    screen->answer = writeZip(tmp / "in" / "absent.zip",
                              {{"Absent/reluva.mod.ini", "[mod]\nschema=1\nid=absent\nname=Absent\nversion=1.0\n"},
                               {"Absent/asset", "absent"}})
                         .string();
    CHECK(screen->click("Add Package..."));
    screen->frame();
    CHECK(screen->asked.back() == LauncherDialog::kOpenFile);
    CHECK(chooseCopies(*screen, {"Alpha", "Beta"}));
    CHECK(screen->click("Import"));
    const ContentProfileInventoryEntry *shared = profileNamed(fixture, "Shared");
    CHECK(shared && shared->profile.choices.enabledMods.size() == 3 && selected(fixture, shared));
}

// Imported without the missing mod, once the player says so.
void testWithout(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const auto file = tmp / "out" / "shared.ini";
    std::filesystem::create_directories(file.parent_path());
    CHECK(exportTo(*screen, file));
    addAbsent(file, "Shared");
    CHECK(importFrom(*screen, file));
    CHECK(chooseCopies(*screen, {"Alpha", "Beta"}));
    CHECK(screen->click("Import Without Them..."));
    CHECK(screen->click("Go Back"));
    CHECK(!profileNamed(fixture, "Shared"));
    CHECK(screen->click("Import Without Them..."));
    CHECK(screen->click("Import Without Them"));
    const ContentProfileInventoryEntry *shared = profileNamed(fixture, "Shared");
    CHECK(shared && shared->profile.choices.enabledMods == (std::vector<std::string>{fixture.alpha, fixture.beta}));
    CHECK(selected(fixture, shared));
}

// Saved to finish later: continued, or discarded.
void testDrafts(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const auto file = tmp / "out" / "shared.ini";
    std::filesystem::create_directories(file.parent_path());
    CHECK(exportTo(*screen, file));
    addAbsent(file, "Shared");

    CHECK(importFrom(*screen, file));
    CHECK(screen->click("Save for Later"));
    CHECK(test::succeeded(fixture.manager.refresh()) && fixture.manager.drafts().size() == 1);
    CHECK(screen->click("Discard"));
    CHECK(test::succeeded(fixture.manager.refresh()) && fixture.manager.drafts().empty());

    CHECK(importFrom(*screen, file));
    CHECK(screen->click("Save for Later"));
    test::writeFile(tmp / "elsewhere" / "absent" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=absent\nname=Absent\nversion=1.0\n");
    CHECK(screen->click("Continue"));
    screen->answer = (tmp / "elsewhere" / "absent").string();
    CHECK(screen->click("Locate..."));
    screen->frame();
    CHECK(chooseCopies(*screen, {"Alpha", "Beta"}));
    CHECK(screen->click("Import"));
    const ContentProfileInventoryEntry *shared = profileNamed(fixture, "Shared");
    CHECK(shared && shared->profile.choices.enabledMods.size() == 3);
    CHECK(fixture.manager.drafts().empty());
}

// A file that isn't a shared profile: told, and nothing opened.
void testNotProfile(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    test::writeFile(tmp / "in" / "notes.ini", "[notes]\ntext=hello\n");
    CHECK(importFrom(*screen, tmp / "in" / "notes.ini"));
    CHECK(screen->launcher->status().starts_with("notes.ini: "));
    CHECK(!screen->find("Import"));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.sharing", {
                                                                {"round trip", testRoundTrip},
                                                                {"open link", testOpenLink},
                                                                {"locate", testLocate},
                                                                {"add package", testAddPackage},
                                                                {"without", testWithout},
                                                                {"drafts", testDrafts},
                                                                {"not a profile", testNotProfile},
                                                            });

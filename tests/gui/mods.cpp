// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the launcher's Mods window and its profiles' windows: each
// control clicked as a player would (tests/gui/screen.h), and the content
// system's own files read after, by a manager of their own.

#include "engines/registry.h"
#include "engines/registry.h"
#include "tests/gui/screen.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using namespace reluva;
using test::ContentFixture;
using test::Screen;
using test::openMods;

// The content system's files as they are now.
ContentManager &reread(ContentFixture &fixture) {
    CHECK(test::succeeded(fixture.manager.refresh()));
    return fixture.manager;
}

const ContentProfileInventoryEntry *profileNamed(const ContentManager &manager, const std::string &name) {
    for (const ContentProfileInventoryEntry &entry : manager.profiles())
        if (entry.profile.name == name)
            return &entry;
    return nullptr;
}

const std::vector<std::string> &enabled(ContentFixture &fixture) {
    static const std::vector<std::string> kNone;
    const ContentSelection &selection = reread(fixture).selection();
    const StoredContentProfile *profile = fixture.manager.findProfile(selection.profile.profileId);
    return selection.state == ContentSelectionState::kSelected && profile ? profile->choices.enabledMods : kNone;
}

const RegisteredModObservation *modIn(const ContentManager &manager, const std::string &id) {
    for (const RegisteredModObservation &mod : manager.mods())
        if (mod.record.id == id)
            return &mod;
    return nullptr;
}

bool sameFolder(const std::filesystem::path &a, const std::filesystem::path &b) {
    std::error_code error;
    return std::filesystem::equivalent(a, b, error);
}

// The profile box: playing without mods, then the profile again.
void testSelect(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Vanilla (No Mods)"));
    CHECK(reread(fixture).selection().state != ContentSelectionState::kSelected);
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Main"));
    CHECK(reread(fixture).selection().state == ContentSelectionState::kSelected);
    CHECK(fixture.manager.selection().profile.profileId == fixture.profile);
}

// New..., Rename... and Duplicate...: each asks a name, and the profile
// it makes is the one selected after.
void testNames(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);

    CHECK(screen->click("New..."));
    CHECK(screen->find("OK") && screen->find("OK")->disabled);
    screen->type("Second");
    CHECK(screen->click("OK"));
    const ContentProfileInventoryEntry *second = profileNamed(reread(fixture), "Second");
    CHECK(second && second->profile.choices.enabledMods.empty());
    CHECK(second && fixture.manager.selection().profile.profileId == second->profile.profileId);

    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Main"));
    CHECK(screen->click("Rename..."));
    // The name it had, all of it selected, so what is typed replaces it.
    screen->type("Renamed");
    screen->press(SDLK_RETURN, SDL_SCANCODE_RETURN);
    screen->frame();
    const ContentProfileInventoryEntry *renamed = profileNamed(reread(fixture), "Renamed");
    CHECK(renamed && renamed->profile.profileId == fixture.profile && !profileNamed(fixture.manager, "Main"));

    CHECK(screen->click("Duplicate..."));
    CHECK(screen->click("Cancel"));
    CHECK(!profileNamed(reread(fixture), "Renamed copy"));
    CHECK(screen->click("Duplicate..."));
    CHECK(screen->click("OK"));
    const ContentProfileInventoryEntry *copy = profileNamed(reread(fixture), "Renamed copy");
    CHECK(copy && copy->profile.choices.enabledMods == (std::vector<std::string>{fixture.alpha, fixture.beta}));
    CHECK(copy && fixture.manager.selection().profile.profileId == copy->profile.profileId);
}

// Retire...: only once a profile isn't in use.
void testRetire(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(!screen->find("Retire..."));
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Vanilla (No Mods)"));
    CHECK(screen->choose(screen->find("Retire..."), "Main"));
    const ContentProfileInventoryEntry *main = profileNamed(reread(fixture), "Main");
    CHECK(!main || main->state == ContentProfileLifecycle::kRetired);
    CHECK(!screen->find("Retire..."));
}

// The list's boxes enable and disable a mod in the profile shown.
void testEnable(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(screen->click(screen->inRow("Unused", "##on")));
    CHECK(enabled(fixture) == (std::vector<std::string>{fixture.alpha, fixture.beta, fixture.unused}));
    CHECK(screen->click(screen->inRow("Alpha", "##on")));
    CHECK(enabled(fixture) == (std::vector<std::string>{fixture.beta, fixture.unused}));

    // Without a profile, there is nothing to enable them in.
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Vanilla (No Mods)"));
    const ui::Item *box = screen->inRow("Beta", "##on");
    CHECK(box && box->disabled);
}

// The load order's arrows, a native mod run as the game, and the order
// the mods' own requirements suggest.
void testOrder(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    test::writeFile(fixture.mods / "first" / "reluva.mod.ini", "[mod]\nschema=1\nid=first\nname=First\n");
    test::writeFile(fixture.mods / "second" / "reluva.mod.ini",
                    "[mod]\nschema=1\nid=second\nname=Second\n[ordering]\nafter=first\n");
    std::string first;
    std::string second;
    CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / "first", first)));
    CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / "second", second)));
    auto screen = openMods(fixture);

    // Highest first: Beta, whose up arrow can't be used, then Alpha.
    CHECK(screen->click(screen->findUsable("##up")));
    CHECK(enabled(fixture) == (std::vector<std::string>{fixture.beta, fixture.alpha}));
    CHECK(screen->click(screen->findUsable("##down")));
    CHECK(enabled(fixture) == (std::vector<std::string>{fixture.alpha, fixture.beta}));

    CHECK(!screen->find("Runs as the Game"));
    CHECK(screen->click(screen->inRow("Campaign", "##on")));
    CHECK(screen->click("Runs as the Game"));
    CHECK(reread(fixture).findProfile(fixture.profile)->choices.nativeMod == fixture.campaign);
    CHECK(screen->click("Run the Base Game Instead"));
    CHECK(reread(fixture).findProfile(fixture.profile)->choices.nativeMod.empty());
    CHECK(screen->click(screen->inRow("Campaign", "##on")));

    // Second after First, as Second asks, though enabled before it.
    CHECK(!screen->find("Use This Order"));
    CHECK(screen->click(screen->inRow("Second", "##on")));
    CHECK(screen->click(screen->inRow("First", "##on")));
    std::vector<std::string> order = enabled(fixture);
    const auto at = [&](const std::string &id) { return std::find(order.begin(), order.end(), id) - order.begin(); };
    CHECK(at(second) < at(first));
    CHECK(screen->click("Use This Order"));
    order = enabled(fixture);
    CHECK(at(first) < at(second) && order.size() == 4);
    CHECK(!screen->find("Use This Order"));
}

// Conflicts: which mod, or the game, supplies a file both mods have.
void testConflicts(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const ui::Item *header = screen->findIf([](const ui::Item &item) { return item.label.starts_with("Conflicts ("); });
    CHECK(screen->click(header));
    const auto chosen = [&] { return reread(fixture).findProfile(fixture.profile)->choices.resourceChoices; };
    CHECK(chosen().empty());
    CHECK(screen->choose(screen->byId({"###mods", "asset", "##from"}), "Alpha"));
    CHECK(chosen().size() == 1 && chosen().begin()->second == fixture.alpha);
    CHECK(screen->choose(screen->byId({"###mods", "asset", "##from"}), "The Game's Own"));
    CHECK(chosen().size() == 1 && chosen().begin()->second.empty());
    CHECK(screen->click(screen->byId({"###mods", "asset", "##from"})));
    const ui::Item *order = screen->findIf([](const ui::Item &item) { return item.label.starts_with("The Order ("); });
    CHECK(screen->click(order));
    CHECK(chosen().empty());
}

// A mod's details: Remove from List forgets it, its folder kept.
void testRemove(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(!screen->find("Remove from List"));
    CHECK(screen->click("Unused"));
    CHECK(screen->click("Remove from List"));
    CHECK(!modIn(reread(fixture), fixture.unused) && !screen->find("Unused"));
    CHECK(std::filesystem::exists(fixture.mods / "unused" / "secret"));
    CHECK(modIn(fixture.manager, fixture.alpha));
}

// The path a file: URL names, its escapes undone.
std::filesystem::path pathOfUrl(const std::string &url) {
    std::string path = url.substr(std::string("file://").size());
    // Windows' "file:///C:/...".
    if (path.size() > 2 && path[0] == '/' && path[2] == ':')
        path.erase(0, 1);
    std::string bytes;
    for (size_t i = 0; i < path.size(); ++i)
        if (path[i] == '%' && i + 2 < path.size()) {
            bytes += char(std::stoi(path.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            bytes += path[i];
        }
    return std::filesystem::path(std::u8string(bytes.begin(), bytes.end()));
}

// A mod's details: Open Folder hands its folder to the file manager, as a
// file: URL; gone, it can't. The folder is the mod's as stored, which
// Windows may spell another way, so it's compared as a folder.
void testOpenFolder(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(screen->click("Unused"));
    CHECK(screen->click("Open Folder"));
    CHECK(screen->opened.size() == 1);
    if (screen->opened.size() != 1)
        return;
    const std::string &url = screen->opened[0];
    std::error_code ec;
    CHECK(url.starts_with("file://") && url.find(' ') == std::string::npos);
    CHECK(std::filesystem::equivalent(pathOfUrl(url), fixture.mods / "unused", ec) && !ec);
    std::filesystem::rename(fixture.mods / "unused", fixture.mods / "moved");
    CHECK(screen->click("Refresh"));
    const ui::Item *open = screen->find("Open Folder");
    CHECK(open && open->disabled);
    CHECK(!screen->click("Open Folder") && screen->opened.size() == 1);
}

// A mod's folder moved: Refresh finds it gone, and Find... where it went.
void testFind(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(!screen->find("Find..."));
    std::filesystem::rename(fixture.mods / "unused", fixture.mods / "moved");
    CHECK(screen->click("Refresh"));
    CHECK(screen->find("Find..."));
    screen->answer = (fixture.mods / "moved").string();
    CHECK(screen->click("Find..."));
    screen->frame();
    CHECK(screen->asked.size() == 1 && screen->asked[0] == LauncherDialog::kOpenFolder);
    const RegisteredModObservation *mod = modIn(reread(fixture), fixture.unused);
    CHECK(mod && sameFolder(mod->record.folder, fixture.mods / "moved"));
    CHECK(mod && mod->folderState == LocalModFolderState::kAvailable);
    CHECK(!screen->find("Find..."));
}

// A profile whose mods can't all be found is used only when the player
// says so.
void testMissing(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Vanilla (No Mods)"));
    std::filesystem::rename(fixture.mods / "alpha", fixture.mods / "gone");
    CHECK(screen->click("Refresh"));
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Main"));
    CHECK(screen->click("Cancel"));
    CHECK(reread(fixture).selection().state != ContentSelectionState::kSelected);
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Main"));
    CHECK(screen->click("Use Anyway"));
    CHECK(reread(fixture).selection().state == ContentSelectionState::kSelected);
    CHECK(fixture.manager.selection().profile.profileId == fixture.profile);
}

// Add-ons in the game's own folder (Midtown Madness 2's archives): taken
// as mods, copied, the folder left as it was.
void testAddOns(const std::filesystem::path &tmp) {
    if (!findEngine("age"))
        return;
    ContentFixture fixture(tmp, "age", "mm2", "Midtown Madness 2");
    test::writeFile(fixture.game / "zz-car.ar", "an add-on");
    auto screen = openMods(fixture);
    CHECK(screen->click("Take Them as Mods"));
    CHECK(!screen->find("Take Them as Mods"));
    bool taken = false;
    for (const RegisteredModObservation &mod : reread(fixture).mods())
        taken = taken || std::filesystem::exists(mod.record.folder / "zz-car.ar");
    CHECK(taken);
    std::ifstream left(fixture.game / "zz-car.ar");
    CHECK(std::string(std::istreambuf_iterator<char>(left), {}) == "an add-on");
}

// A profile's language, chosen under Language, not turned on as a mod;
// how far it is with the game's text shown beside it.
void testLanguage(const std::filesystem::path &tmp) {
    if (!findEngine("awe"))
        return;
    ContentFixture fixture(tmp, "awe", "motoe", "Orient Express");
    // A table as the game's are saved: UTF-16 with its mark.
    std::string items = "\xff\xfe";
    for (const char c : std::string("Item Name\tIn-game Item Description\tTranslation\r\n"
                                    "knife\tA knife.\t0\r\nrope\tA rope.\t0\r\n"))
        items += std::string{c, '\0'};
    test::writeFile(fixture.game / "Text" / "itemlist.txt", items);
    test::writeFile(fixture.mods / "French" / "reluva.mod.ini",
                    "[mod]\nschema=1\nname=French\ntype=translation\n[compatibility]\nengine=awe\ngame=motoe\n"
                    "[translation]\nlanguage=fr\n");
    // One line translated, one from English the game no longer has.
    test::writeFile(fixture.mods / "French" / "items.tsv",
                    "file\tkey\tcolumn\tenglish\ttranslation\n"
                    "text/itemlist.txt\tknife\tIn-game Item Description\tA knife.\tUn couteau.\n"
                    "text/itemlist.txt\trope\tIn-game Item Description\tAn old rope.\tUne vieille corde.\n");
    // Two subtitles: Reluva doesn't know the game's spoken lines, so they're counted alone.
    test::writeFile(fixture.mods / "French" / "subtitles.tsv",
                    "sound\tfrom\tto\tspeaker\tenglish\ttranslation\n"
                    "sound/a.wav\t\t\t\tTest one.\tTest un.\nsound/b.wav\t\t\t\tTest two.\tTest deux.\n");
    std::string french;
    CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / "French", french)));
    auto screen = openMods(fixture);
    CHECK(!screen->inRow("French", "##on"));
    CHECK(screen->choose(screen->byId({"###mods", "##language"}), "French (fr)"));
    const auto translation = [&] {
        const StoredContentProfile *profile = reread(fixture).findProfile(fixture.profile);
        return profile ? profile->choices.translation : std::string("(no profile)");
    };
    CHECK(translation() == french);
    for (int i = 0; i < 500 && screen->launcher->languageText().find("translated") == std::string::npos; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        screen->frame();
    }
    CHECK(screen->launcher->languageText() == "1 of the game's 2 lines translated; 1 out of date, shown in English; "
                                              "2 subtitles, the game's spoken lines not known");
    CHECK(screen->choose(screen->byId({"###mods", "##language"}), "The Game's Own Text"));
    CHECK(translation().empty());
    CHECK(screen->launcher->languageText().empty());
}

// A game that can't show one has no choice of language.
void testNoLanguage(const std::filesystem::path &tmp) {
    if (!findEngine("legoisland"))
        return;
    ContentFixture fixture(tmp, "legoisland", "legoisland", "LEGO Island");
    auto screen = openMods(fixture);
    CHECK(!screen->byId({"###mods", "##language"}));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.mods", {
                                                             {"select", testSelect},
                                                             {"language", testLanguage},
                                                             {"no language", testNoLanguage},
                                                             {"names", testNames},
                                                             {"retire", testRetire},
                                                             {"enable", testEnable},
                                                             {"order", testOrder},
                                                             {"conflicts", testConflicts},
                                                             {"remove", testRemove},
                                                             {"open folder", testOpenFolder},
                                                             {"find", testFind},
                                                             {"missing", testMissing},
                                                             {"add-ons", testAddOns},
                                                         });

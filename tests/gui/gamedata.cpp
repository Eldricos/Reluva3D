// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The launcher with a real game's install, the way a player would use it
// (tests/gui/screen.h): the game added, a profile made, a mod added from
// a folder and one from a package, a conflict chosen, the profile shared
// and taken back, a patched copy's changes kept, a script's settings set,
// and the game started with its code agreed to, and in safe mode; and a
// game's own patch kept apart as a release a profile chooses; and an
// add-on applied with the content system on, kept as layers. Each game's
// case runs when its variable names its folder (docs/DEVELOPMENT.md,
// Engine tests), and is skipped without it.

#include "common/content_launch.h"
#include "common/content_manager.h"
#include "common/content_official.h"
#include "common/content_script.h"
#include "common/text.h"
#include "engines/registry.h"
#include "gui/library_maintenance.h"
#include "gui/library_view.h"
#include "tests/gui/screen.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using test::Screen;

namespace stdfs = std::filesystem;

/** What one game's walkthrough uses of its install. */
struct Walkthrough {
    const char *variable;
    const char *engine;
    /** A file of the game's that the folder mod and the patched copy both change. */
    std::string changed;
    /** The package: its files, as a player would get them, not laid out for Reluva. */
    std::vector<std::pair<std::string, std::string>> package;
    /** What the package's file is called once it's in, to find it by. */
    std::string packaged;
    /** Answers the package's question, if it asks one. */
    std::function<bool(Screen &)> place;
};

std::string bytesOf(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// The game's own spelling of `name`, which may differ in case.
stdfs::path inInstall(const stdfs::path &install, const std::string &name) {
    stdfs::path at = install;
    for (const auto &part : stdfs::path(name)) {
        stdfs::path found = at / part;
        std::error_code error;
        for (stdfs::directory_iterator it(at, error), end; !error && it != end; it.increment(error))
            if (text::toLower(it->path().filename().string()) == text::toLower(part.string()))
                found = it->path();
        at = found;
    }
    return at;
}

const ContentProfileInventoryEntry *profileNamed(const ContentManager &manager, const std::string &name) {
    for (const ContentProfileInventoryEntry &entry : manager.profiles())
        if (entry.profile.name == name)
            return &entry;
    return nullptr;
}

// A mod's name as the Mods window lists it.
std::string nameOf(const RegisteredModObservation &mod) {
    return mod.metadataUsable ? mod.observed.name : mod.record.folder.filename().string();
}

const RegisteredModObservation *modNamed(const ContentManager &manager, const std::string &name) {
    for (const RegisteredModObservation &mod : manager.mods())
        if (nameOf(mod) == name)
            return &mod;
    return nullptr;
}

// The folder of the mod with `file`.
const RegisteredModObservation *modWith(const ContentManager &manager, const std::string &file) {
    for (const RegisteredModObservation &mod : manager.mods())
        if (stdfs::exists(mod.record.folder / file))
            return &mod;
    return nullptr;
}

// The launcher, its content system's files in `tmp`/data, with the game
// in `install` added by Add Game... as `target`.
std::unique_ptr<Screen> addGame(const stdfs::path &tmp, const stdfs::path &install, const stdfs::path &library,
                                std::string &target) {
    const stdfs::path data = tmp / "data";
    const stdfs::path main = data / "reluva.ini";
    stdfs::create_directories(data);
    auto screen = std::make_unique<Screen>(main);
    screen->launcher->setContentStorage({data, data, data, data}, main);
    screen->launcher->setLibraryDir(library);
    screen->frame();
    screen->answer = install.string();
    CHECK(screen->click("Add Game..."));
    screen->frame();
    // A folder with more than one game, Clue's CD with Cluedo too: the first.
    if (const ui::Item *choices = screen->find("Choose Game"))
        CHECK(screen->click(screen->after(screen->after(choices))));
    const std::vector<std::string> targets = screen->config.targets();
    if (targets.empty())
        std::printf("  not added: %s\n", screen->launcher->status().c_str());
    CHECK(targets.size() == 1);
    target = targets.empty() ? std::string() : targets.front();
    std::printf("  %s: %s\n", target.c_str(), screen->config.get(target, "description").c_str());
    return screen;
}

// Start (or Start in Safe Mode) in the main window, beside the list.
bool start(Screen &screen, const std::string &button) {
    screen.started.reset();
    // The Mods window, over the list, is closed first.
    if (screen.find("Add Mod Folder..."))
        screen.escape();
    return screen.click(screen.findIf([&](const ui::Item &item) { return item.label == button && item.x0 > 1000; }));
}

void walk(const stdfs::path &tmp, const Walkthrough &game) {
    const char *folder = std::getenv(game.variable);
    if (!folder || !*folder || !findEngine(game.engine)) {
        std::printf("  skipped: %s isn't set, or the engine isn't built\n", game.variable);
        return;
    }
    const stdfs::path install = stdfs::absolute(folder);
    // As if Reluva had imported it: only then has it the game's own files
    // to tell a patched copy's changes by.
    std::string target;
    auto shown = addGame(tmp, install, install.parent_path(), target);
    Screen &screen = *shown;
    CHECK(screen.config.get(target, "engine") == game.engine);
    if (screen.config.get(target, "engine") != game.engine)
        return;
    const stdfs::path data = tmp / "data";
    const stdfs::path main = data / "reluva.ini";
    const ContentStorageRoots roots{data, data, data, data};
    const std::string gameId = screen.config.get(target, "gameid");
    ContentManager manager;
    const auto reread = [&]() -> ContentManager & {
        CHECK(test::succeeded(manager.refresh()));
        return manager;
    };

    // A profile of its own.
    CHECK(screen.click("Mods..."));
    CHECK(screen.click("New..."));
    screen.type("Walkthrough");
    CHECK(screen.click("OK"));
    CHECK(test::succeeded(manager.open(roots, main, target, gameId, install)));
    const ContentProfileInventoryEntry *made = profileNamed(manager, "Walkthrough");
    CHECK(made && manager.selection().profile.profileId == made->profile.profileId);
    if (!made)
        return;
    const std::string profile = made->profile.profileId;

    // A mod from a folder: a changed copy of the game's file, and a script
    // with a setting, which runs only from a mod with a version.
    const stdfs::path original = inInstall(install, game.changed);
    CHECK(stdfs::is_regular_file(original));
    const stdfs::path modFolder = tmp / "mods" / "Changed";
    test::writeFile(modFolder / "reluva.mod.ini", "[mod]\nschema=1\nname=Changed\nversion=1\n");
    test::writeFile(modFolder / game.changed, bytesOf(original) + "\r\nchanged by the walkthrough's mod\r\n");
    test::writeFile(modFolder / std::string(kContentScriptName),
                    "-- reluva-script 1\n-- level settings\n"
                    "local loud = reluva.option{id = 'loud', label = 'Louder', kind = 'toggle', default = false}\n"
                    "function build()\n"
                    "    reluva.write('reluva-script.txt', loud and 'loud' or 'quiet')\n"
                    "end\n");
    screen.answer = modFolder.string();
    CHECK(screen.click("Add Mod Folder..."));
    screen.frame();
    const RegisteredModObservation *changed = modNamed(reread(), "Changed");
    CHECK(changed != nullptr);
    if (!changed)
        return;
    const std::string changedId = changed->record.id;

    // A mod from a package, put where the game has such files.
    screen.answer = test::writeZip(tmp / "in" / "package.zip", game.package).string();
    CHECK(screen.click("Add Mod Package..."));
    screen.frame();
    if (game.place)
        CHECK(game.place(screen));
    const RegisteredModObservation *packaged = modWith(reread(), game.packaged);
    CHECK(packaged != nullptr);
    if (!packaged)
        return;
    const std::string packagedId = packaged->record.id;
    const std::string packagedName = nameOf(*packaged);
    std::printf("  the package's mod: %s\n", packagedName.c_str());

    // The changes of a patched copy of the game, kept as a mod: the same
    // file as the folder mod's, changed otherwise, and one the game hasn't.
    const stdfs::path patched = tmp / "patched";
    test::writeFile(patched / game.changed, bytesOf(original) + "\r\npatched outside Reluva\r\n");
    test::writeFile(patched / "reluva-patched.txt", "added by the patch\r\n");
    screen.answer = patched.string();
    CHECK(screen.click("Keep a Patched Copy's Changes..."));
    screen.frame();
    CHECK(screen.click("Keep as a Mod"));
    const RegisteredModObservation *captured = modNamed(reread(), "patched (captured)");
    CHECK(captured && stdfs::exists(captured->record.folder / "reluva-patched.txt"));
    if (!captured)
        return;
    const std::string capturedId = captured->record.id;
    ContentProvenance provenance;
    CHECK(test::succeeded(manager.provenance(capturedId, provenance)) && provenance.capture);

    // All three enabled, then the file the folder mod and the copy both
    // have taken from the folder mod.
    for (const char *name : {"Changed", "patched (captured)"})
        CHECK(screen.click(screen.inRow(name, "##on")));
    CHECK(screen.click(screen.inRow(packagedName, "##on")));
    const auto enabled = [&] { return reread().findProfile(profile)->choices.enabledMods; };
    CHECK(enabled().size() == 3);
    const ui::Item *conflicts =
        screen.findIf([](const ui::Item &item) { return item.label.starts_with("Conflicts ("); });
    CHECK(screen.click(conflicts));
    const ui::Item *from = screen.byId({std::string("###mods"), text::toLower(game.changed), std::string("##from")});
    if (!from)
        from = screen.byId({"###mods", game.changed, "##from"});
    CHECK(screen.choose(from, "Changed"));
    const auto choices = reread().findProfile(profile)->choices.resourceChoices;
    CHECK(choices.size() == 1 && choices.begin()->second == changedId);

    // The script's setting, for this profile.
    CHECK(screen.click("Changed"));
    CHECK(screen.click(
        screen.findIf([](const ui::Item &item) { return item.label == "Settings..." && item.x0 < 1000; })));
    CHECK(screen.click("Louder"));
    CHECK(screen.click("Save"));
    const auto file = contentScriptDataPath(data / "games" / target / "profiles" / profile, changedId);
    ContentScriptData settings;
    CHECK(test::succeeded(loadContentScriptData(file, 1 << 20, settings)) && settings.settings["loud"] == "1");

    // Shared, and taken back as a profile of its own: the same mods, the
    // same choice.
    const stdfs::path shared = tmp / "shared" / "walkthrough.reluva-profile";
    stdfs::create_directories(shared.parent_path());
    screen.answer = shared.string();
    CHECK(screen.click("Export..."));
    CHECK(stdfs::exists(shared));
    screen.answer = shared.string();
    CHECK(screen.click("Import..."));
    screen.frame();
    CHECK(screen.find("Import"));
    CHECK(screen.click(screen.findIf([](const ui::Item &item) { return item.label == "Import"; })));
    const std::vector<std::string> mods = enabled();
    std::optional<StoredContentProfile> imported;
    for (const ContentProfileInventoryEntry &entry : reread().profiles())
        if (entry.profile.profileId != profile)
            imported = *manager.findProfile(entry.profile.profileId);
    CHECK(manager.profiles().size() == 2 && imported);
    CHECK(imported && imported->choices.enabledMods == mods);
    CHECK(imported && imported->choices.resourceChoices == choices);
    CHECK(screen.choose(screen.byId({"###mods", "##profile"}), "Walkthrough"));
    CHECK(reread().selection().profile.profileId == profile);

    // Started: the script's code agreed to, the three mods and the choice
    // handed over.
    screen.frame();
    CHECK(start(screen, "Start"));
    if (screen.find("Start Anyway"))
        CHECK(screen.click("Start Anyway"));
    CHECK(!screen.started && screen.find("Run Their Code"));
    CHECK(screen.click("Run Their Code"));
    const std::shared_ptr<const ContentSession> session = screen.started ? screen.started->content : nullptr;
    CHECK(session != nullptr);
    if (session) {
        CHECK(session->scope().profileId == profile);
        std::vector<std::string> mounted;
        for (const ModInfo &mod : session->plan().mountedMods())
            mounted.push_back(mod.id);
        for (const std::string &id : {changedId, packagedId, capturedId})
            CHECK(std::find(mounted.begin(), mounted.end(), id) != mounted.end());
        CHECK(session->plan().resourceChoices() == choices);
        CHECK(session->approvedScripts().size() == 1 &&
              session->approvedScripts()[0].level == ContentScriptLevel::kSettings);
    }

    // And in safe mode: the game as it is, the profile left selected.
    CHECK(start(screen, "Start in Safe Mode"));
    CHECK(screen.started && !screen.started->content);
    CHECK(reread().selection().profile.profileId == profile);
}

void testNfs3(const stdfs::path &tmp) {
    Walkthrough game{"RELUVA_NFS3", "nfs", "readme.txt", {}, {}, {}};
    if (const char *folder = std::getenv(game.variable); folder && *folder) {
        // A car's folder as one comes, put in place of the game's first car.
        const auto cars = inInstall(folder, "gamedata/carmodel");
        std::string first;
        std::error_code error;
        for (stdfs::directory_iterator it(cars, error), end; !error && it != end; it.increment(error))
            if (it->is_directory() && (first.empty() || it->path().filename().string() < first))
                first = it->path().filename().string();
        game.package = {{"Viper/car.viv", bytesOf(inInstall(cars, first) / "car.viv")}};
        game.packaged = "GameData/CarModel/" + first + "/car.viv";
        game.place = [first](Screen &screen) {
            return screen.choose(screen.after(screen.findUsable("##slot")), first) && screen.click("Add");
        };
    }
    walk(tmp, game);
}

void testMm2(const stdfs::path &tmp) {
    // A tuning file in the archives' own folders, which needs no question.
    walk(tmp, {"RELUVA_MM2",
               "age",
               "badvideo.txt",
               {{"Faster Taxi/tune/reluva-taxi.txt", "faster\r\n"}},
               "tune/reluva-taxi.txt",
               {}});
}

void testClue(const stdfs::path &tmp) {
    Walkthrough game{"RELUVA_CLUE", "clue", "readme.txt", {}, "Data/Classic/UI/small.res", {}};
    if (const char *folder = std::getenv(game.variable); folder && *folder)
        game.package = {{"Fonts/Data/Classic/UI/small.res", bytesOf(inInstall(folder, "Data/Classic/UI/small.res"))}};
    walk(tmp, game);
}

// Elite Force with its patch or expansion installed over it: the layers
// kept apart, and the release a profile plays chosen. They are kept apart
// in the game's own folder, so in a copy of it, as one Reluva imported.
void testEliteForce(const stdfs::path &tmp) {
    const char *folder = std::getenv("RELUVA_STVEF");
    if (!folder || !*folder || !findEngine("idtech3")) {
        std::printf("  skipped: RELUVA_STVEF isn't set, or the engine isn't built\n");
        return;
    }
    const stdfs::path library = tmp / "library";
    const stdfs::path install = library / "stvef";
    stdfs::create_directories(library);
    stdfs::copy(folder, install, stdfs::copy_options::recursive);
    std::string target;
    auto shown = addGame(tmp, install, library, target);
    Screen &screen = *shown;
    CHECK(screen.click("Mods..."));
    const stdfs::path data = tmp / "data";
    const ContentStorageRoots roots{data, data, data, data};
    const stdfs::path main = data / "reluva.ini";
    ContentManager manager;
    CHECK(test::succeeded(manager.open(roots, main, target, screen.config.get(target, "gameid"), install)));
    const auto reread = [&]() -> ContentManager & {
        CHECK(test::succeeded(manager.refresh()));
        return manager;
    };

    // Kept apart, it plays as it did: with them.
    if (!screen.find("Keep Them as Releases")) {
        std::printf("  no patch or expansion in the folder: nothing to keep apart\n");
        return;
    }
    CHECK(screen.click("Keep Them as Releases"));
    screen.frame();
    const std::vector<std::string> layers = reread().targetOfficial();
    CHECK(!layers.empty());
    std::printf("  kept as releases:");
    for (const std::string &layer : layers)
        std::printf(" %s", layer.c_str());
    std::printf("\n");
    // The box's choices: the release as added, and with the layers.
    std::string withLayers;
    for (const std::string &layer : layers)
        withLayers += (withLayers.empty() ? "(" : ", ") + layer;
    withLayers += ")";
    const auto choose = [&](const std::string &ending) {
        return screen.click(screen.byId({std::string("###mods"), std::string("Release")})) &&
               screen.click(screen.findIf([&](const ui::Item &item) { return item.label.ends_with(ending); }));
    };

    // Without a profile, the game as it was added.
    CHECK(choose(" (as added)"));
    CHECK(reread().targetOfficial().empty());

    // A profile that plays it patched.
    CHECK(screen.click("New..."));
    screen.type("Patched");
    CHECK(screen.click("OK"));
    const ContentSelection selection = reread().selection();
    CHECK(selection.state == ContentSelectionState::kSelected);
    const std::string patched = selection.profile.profileId;
    CHECK(choose(" " + withLayers));
    CHECK(reread().findProfile(patched)->choices.officialContent == layers);

    // Started with it.
    screen.frame();
    CHECK(start(screen, "Start"));
    const std::shared_ptr<const ContentSession> session = screen.started ? screen.started->content : nullptr;
    CHECK(session != nullptr);
    if (session) {
        std::vector<std::string> mounted;
        for (const OfficialContent &layer : session->plan().officialContent())
            mounted.push_back(layer.id);
        CHECK(mounted == layers);
    }
}

// The files of a folder, by name, size and time: what an add-on kept
// apart leaves as it was.
std::vector<std::string> listing(const stdfs::path &folder) {
    std::vector<std::string> out;
    std::error_code error;
    for (stdfs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        std::error_code e;
        if (!it->is_regular_file(e))
            continue;
        out.push_back(stdfs::relative(it->path(), folder).generic_string() + " " + std::to_string(it->file_size(e)) +
                      " " + std::to_string(it->last_write_time(e).time_since_epoch().count()));
    }
    std::sort(out.begin(), out.end());
    return out;
}

/** One game's add-on, from the variables naming the game's folder and the add-on's. */
struct AddOnCase {
    const char *game;
    const char *addOn;
    const char *engine;
    /** Add Expansion..., or Apply Patch.... */
    bool expansion;
    /** The layers the game plays afterwards. */
    std::vector<std::string> layers;
    /** A file the last layer has. */
    std::string file;
};

// Apply Patch... or Add Expansion... while the content system keeps the
// game's mods (P9.2): kept as official layers, the game's folder as it
// was, and played without a profile; the button then shows it installed.
void addOnKept(const stdfs::path &tmp, const AddOnCase &c) {
    const char *folder = std::getenv(c.game);
    const char *addOn = std::getenv(c.addOn);
    if (!folder || !*folder || !addOn || !*addOn || !findEngine(c.engine)) {
        std::printf("  skipped: %s or %s isn't set, or the engine isn't built\n", c.game, c.addOn);
        return;
    }
    // The folder itself, only read: what wrote to it would show in it.
    const stdfs::path library = tmp / "library";
    const stdfs::path install = folder;
    stdfs::create_directories(library);
    const std::vector<std::string> before = listing(install);
    std::string target;
    auto shown = addGame(tmp, install, library, target);
    Screen &screen = *shown;
    const char *button = c.expansion ? "Add Expansion..." : "Apply Patch...";
    const ui::Item *offered = screen.find(button);
    CHECK(offered && !offered->disabled);
    screen.answer = addOn;
    CHECK(screen.click(button));
    screen.frame();
    CHECK(screen.click(screen.findIf([](const ui::Item &item) { return item.label == "Apply"; })));
    for (int i = 0; i < 6000 && screen.launcher->status().find("Kept as") == std::string::npos; ++i) {
        screen.frame();
        if (screen.launcher->status().find("can't") != std::string::npos ||
            screen.launcher->status().find("isn't") != std::string::npos)
            break;
    }
    std::printf("  %s\n", screen.launcher->status().c_str());
    CHECK(screen.launcher->status().rfind("Kept as an official release", 0) == 0);
    CHECK(listing(install) == before);

    const stdfs::path data = tmp / "data";
    ContentManager manager;
    CHECK(test::succeeded(manager.open({data, data, data, data}, data / "reluva.ini", target,
                                       screen.config.get(target, "gameid"), install)));
    CHECK(manager.targetOfficial() == c.layers);
    CHECK(stdfs::exists(officialLayerFiles(manager.officialStore(), c.layers.back()) / c.file));
    screen.frame();
    const ui::Item *done = screen.find(button);
    CHECK(done && done->disabled);

    // Started without a profile, with the layers.
    CHECK(start(screen, "Start"));
    CHECK(screen.started && !screen.started->content);
    std::vector<std::string> played;
    if (screen.started)
        for (const OfficialContent &layer : screen.started->official)
            played.push_back(layer.id);
    CHECK(played == c.layers);
}

void testCluePatch(const stdfs::path &tmp) {
    addOnKept(tmp, {"RELUVA_CLUE", "RELUVA_CLUE_PATCH", "clue", false, {"patch-2.2"}, "Clue.exe"});
}

void testNfs3Patch(const stdfs::path &tmp) {
    addOnKept(tmp, {"RELUVA_NFS3", "RELUVA_NFS3_PATCH", "nfs", false, {"patch-voodoo3"}, "voodoo2a.dll"});
}

// The Expansion Pack over 1.0: its CD's copy of patch 1.2's paks under it.
void testEliteForceExpansion(const stdfs::path &tmp) {
    addOnKept(tmp, {"RELUVA_STVEF_1_0",
                    "RELUVA_STVEF_EXPANSION",
                    "idtech3",
                    true,
                    {"patch-1.2", "expansion-pack"},
                    "baseEF/pak3.pk3"});
}

// Move Game... takes the game to another library, a copy checked against
// its release (so only a real one moves): the content system still knows
// it there, by its ID, with its profile chosen. The install isn't Reluva's
// here, so the original is kept.
void testClueMoved(const stdfs::path &tmp) {
    const char *folder = std::getenv("RELUVA_CLUE");
    if (!folder || !*folder || !findEngine("clue")) {
        std::printf("  skipped: RELUVA_CLUE isn't set, or the engine isn't built\n");
        return;
    }
    const stdfs::path install = stdfs::absolute(folder);
    std::string target;
    auto shown = addGame(tmp, install, tmp / "library", target);
    Screen &screen = *shown;
    CHECK(screen.click("Mods..."));
    CHECK(screen.click("New..."));
    screen.type("Walkthrough");
    CHECK(screen.click("OK"));
    screen.escape();
    const std::string id = screen.config.get(target, "content.target_id");
    CHECK(!id.empty());
    const stdfs::path second = tmp / "library2";
    stdfs::create_directories(second);
    screen.config.set(Config::kGlobalSection, "library_folders", library::encodeCollections({second.string()}));
    screen.launcher->setLibraryDir(tmp / "library");
    CHECK(test::clickAction(screen, "More..."));
    CHECK(screen.click("Move Game..."));
    screen.frame();
    CHECK(screen.choose(screen.byId({"Move Game", "Destination"}), second.string()));
    CHECK(screen.click("Move"));
    for (int i = 0; i < 6000 && !screen.find("Maintenance Result"); ++i) {
        SDL_Delay(10);
        screen.frame();
    }
    const stdfs::path moved = second / install.filename();
    CHECK(maintenance::sameFolder(screen.config.get(target, "path"), moved));
    CHECK(stdfs::exists(install) && screen.config.get(target, "content.target_id") == id);
    const stdfs::path data = tmp / "data";
    ContentManager manager;
    CHECK(test::succeeded(manager.open({data, data, data, data}, data / "reluva.ini", target,
                                       screen.config.get(target, "gameid"), moved)));
    CHECK(manager.selection().state == ContentSelectionState::kSelected &&
          manager.selection().profile.name == "Walkthrough");
    stdfs::remove_all(moved);
}

} // namespace

static const reluva::test::Suite kSuite("gui.gamedata.launcher",
                                        {
                                            {"nfs3", testNfs3},
                                            {"mm2", testMm2},
                                            {"clue", testClue},
                                            {"elite force", testEliteForce},
                                            {"clue patch kept apart", testCluePatch},
                                            {"nfs3 patch kept apart", testNfs3Patch},
                                            {"elite force expansion kept apart", testEliteForceExpansion},
                                            {"clue moved", testClueMoved},
                                        });

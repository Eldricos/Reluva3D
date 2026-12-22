// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the launcher's mod packages and what a mod's details offer:
// the package's layout, its signer, the player's note, its script's
// settings, a patched copy's changes kept, and identical files shared;
// each clicked as a player would (tests/gui/screen.h), with the content
// system's own files read after.

#include "common/content_script.h"
#include "common/content_signature.h"
#include "engines/registry.h"
#include "tests/gui/screen.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using test::ContentFixture;
using test::openMods;
using test::Screen;
using test::writeZip;

// The mods named `name`, as the content system has them now.
std::vector<RegisteredModObservation> modsNamed(ContentFixture &fixture, const std::string &name) {
    CHECK(test::succeeded(fixture.manager.refresh()));
    std::vector<RegisteredModObservation> out;
    for (const RegisteredModObservation &mod : fixture.manager.mods())
        if (mod.metadataUsable ? mod.observed.name == name : mod.record.folder.filename() == name)
            out.push_back(mod);
    return out;
}

std::string text(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Add Mod Package... with the package `zip`.
bool addPackage(Screen &screen, const std::filesystem::path &zip) {
    screen.answer = zip.string();
    const bool clicked = screen.click("Add Mod Package...");
    screen.frame();
    return clicked && !screen.asked.empty() && screen.asked.back() == LauncherDialog::kOpenFile;
}

// A package laid out for Reluva, by its reluva.mod.ini, goes in as it is.
void testPackage(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(addPackage(*screen, writeZip(tmp / "in" / "car.zip",
                                       {{"Car/reluva.mod.ini", "[mod]\nschema=1\nname=Car\n"}, {"Car/asset", "car"}})));
    const auto car = modsNamed(fixture, "Car");
    CHECK(car.size() == 1 && text(car.front().record.folder / "asset") == "car");
    CHECK(screen->find("Car") != nullptr);

    // Cancelled, nothing more.
    CHECK(screen->click("Add Mod Package..."));
    CHECK(modsNamed(fixture, "Car").size() == 1);
}

// Need for Speed III, with one car of its own, for packages whose files
// have to be told where they go.
void addDiablo(const ContentFixture &fixture) {
    test::writeFile(fixture.game / "GameData" / "CarModel" / "Diablo" / "car.viv", "diablo");
}

// A car's folder: a new car by its own folder's name, or the player's
// name, or in place of one of the game's.
void testSlots(const std::filesystem::path &tmp) {
    if (!findEngine("nfs"))
        return;
    ContentFixture fixture(tmp, "nfs", "nfs3", "Need for Speed III");
    addDiablo(fixture);
    auto screen = openMods(fixture);
    const auto car = writeZip(tmp / "in" / "viper.zip", {{"Viper/car.viv", "viper"}});

    CHECK(addPackage(*screen, car));
    CHECK(screen->find("A car from Viper (1 file)") != nullptr);
    CHECK(screen->click("Cancel"));
    CHECK(test::succeeded(fixture.manager.refresh()) && fixture.manager.mods().size() == 5);

    CHECK(addPackage(*screen, car));
    CHECK(screen->click("Add"));
    CHECK(test::succeeded(fixture.manager.refresh()) && fixture.manager.mods().size() == 6);
    const auto folderOf = [&](const std::string &file) {
        for (const RegisteredModObservation &mod : fixture.manager.mods())
            if (std::filesystem::exists(mod.record.folder / file))
                return mod.record.folder;
        return std::filesystem::path();
    };
    CHECK(text(folderOf("GameData/CarModel/Viper/car.viv") / "GameData/CarModel/Viper/car.viv") == "viper");

    // Named by the player.
    CHECK(addPackage(*screen, writeZip(tmp / "in" / "second.zip", {{"Second/car.viv", "second"}})));
    CHECK(screen->click(screen->findUsable("##slot")));
    screen->type("Fast");
    CHECK(screen->click("Add"));
    CHECK(test::succeeded(fixture.manager.refresh()));
    CHECK(text(folderOf("GameData/CarModel/SecondFast/car.viv") / "GameData/CarModel/SecondFast/car.viv") == "second" ||
          text(folderOf("GameData/CarModel/Fast/car.viv") / "GameData/CarModel/Fast/car.viv") == "second");

    // In place of the game's Diablo.
    CHECK(addPackage(*screen, writeZip(tmp / "in" / "third.zip", {{"Third/car.viv", "third"}})));
    CHECK(screen->choose(screen->after(screen->findUsable("##slot")), "Diablo"));
    CHECK(screen->click("Add"));
    CHECK(test::succeeded(fixture.manager.refresh()));
    CHECK(text(folderOf("GameData/CarModel/Diablo/car.viv") / "GameData/CarModel/Diablo/car.viv") == "third");
}

// More than one way to lay it out: the player picks one.
void testAlternatives(const std::filesystem::path &tmp) {
    if (!findEngine("nfs"))
        return;
    ContentFixture fixture(tmp, "nfs", "nfs3", "Need for Speed III");
    addDiablo(fixture);
    auto screen = openMods(fixture);
    CHECK(addPackage(
        *screen, writeZip(tmp / "in" / "options.zip", {{"Option A/GameData/x", "a"}, {"Option B/GameData/x", "b"}})));
    CHECK(screen->click("Option B (1 file)"));
    CHECK(screen->click("Add"));
    CHECK(test::succeeded(fixture.manager.refresh()));
    bool found = false;
    for (const RegisteredModObservation &mod : fixture.manager.mods())
        found = found || text(mod.record.folder / "GameData" / "x") == "b";
    CHECK(found);
}

// A package with a program in it is refused, and says why.
void testManual(const std::filesystem::path &tmp) {
    if (!findEngine("nfs"))
        return;
    ContentFixture fixture(tmp, "nfs", "nfs3", "Need for Speed III");
    addDiablo(fixture);
    auto screen = openMods(fixture);
    CHECK(addPackage(*screen, writeZip(tmp / "in" / "setup.zip", {{"GameData/x", "x"}, {"setup.exe", "MZ"}})));
    CHECK(screen->find("This package can't be added as it is") != nullptr);
    CHECK(screen->click("OK"));
    CHECK(test::succeeded(fixture.manager.refresh()));
    CHECK(fixture.manager.mods().size() == 5);
}

// A package's signer: a new key is told, and accepted in its details.
void testSigner(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    std::string keyA;
    std::string publicA;
    std::string keyB;
    std::string publicB;
    CHECK(test::succeeded(makeContentSigningKey(keyA, publicA)));
    CHECK(test::succeeded(makeContentSigningKey(keyB, publicB)));
    const auto signedCar = [&](const std::string &name, const std::string &key, const std::string &version) {
        const auto zip =
            writeZip(tmp / "in" / name, {{"Car/reluva.mod.ini", "[mod]\nschema=1\nname=Car\nversion=" + version + "\n"},
                                         {"Car/asset", version}});
        std::string signature;
        CHECK(test::succeeded(signContentFile(zip, key, "for a test", signature)));
        test::writeFile(std::filesystem::path(zip) += ".minisig", signature);
        return zip;
    };
    auto screen = openMods(fixture);
    CHECK(addPackage(*screen, signedCar("car1.zip", keyA, "1")));
    CHECK(!screen->find("Check this mod's signer"));
    CHECK(addPackage(*screen, signedCar("car2.zip", keyB, "2")));
    CHECK(screen->click("OK"));

    const auto changed = [&] {
        for (const RegisteredModObservation &mod : modsNamed(fixture, "Car")) {
            ContentProvenance provenance;
            CHECK(test::succeeded(fixture.manager.provenance(mod.record.id, provenance)));
            if (!provenance.packages.empty() && provenance.packages.back().signerChanged)
                return mod.record.id;
        }
        return std::string();
    };
    const std::string id = changed();
    CHECK(!id.empty());
    // Both copies are named Car: the list shows them in the content system's order.
    size_t row = 0;
    for (const RegisteredModObservation &mod : modsNamed(fixture, "Car")) {
        if (mod.record.id == id)
            break;
        ++row;
    }
    std::vector<const ui::Item *> rows;
    for (const ui::Item &item : screen->items)
        if (ui::shownLabel(item.label) == "Car")
            rows.push_back(&item);
    CHECK(rows.size() == 2 && row < rows.size());
    if (row >= rows.size())
        return;
    CHECK(screen->click(rows[row]));
    CHECK(screen->click("Where It Came From"));
    CHECK(screen->click("Accept New Signer"));
    CHECK(changed().empty());
}

// The player's note on where a mod came from.
void testNote(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    CHECK(screen->click("Alpha"));
    CHECK(screen->click("Where It Came From"));
    CHECK(screen->click(screen->findUsable("##note")));
    screen->type("From a friend");
    CHECK(screen->click("Save Note"));
    ContentProvenance provenance;
    CHECK(test::succeeded(fixture.manager.provenance(fixture.alpha, provenance)));
    CHECK(provenance.note == "From a friend");
}

// A script's settings for the selected profile, kept where its starts
// read them.
void testScriptSettings(const std::filesystem::path &tmp) {
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    test::writeFile(fixture.mods / "scripted" / "reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\n");
    test::writeFile(fixture.mods / "scripted" / std::string(kContentScriptName),
                    "-- reluva-script 1\n-- level settings\n"
                    "local fast = reluva.option{id = \"fast\", label = \"Faster cars\", kind = \"toggle\", "
                    "default = false}\n");
    std::string id;
    CHECK(test::succeeded(fixture.manager.addModFolder(fixture.mods / "scripted", id)));
    auto screen = openMods(fixture);
    CHECK(screen->click("Scripted"));
    // The script's, in the mod's details; the game's own is Game Settings....
    const auto settingsButtons = [&] {
        return std::count_if(screen->items.begin(), screen->items.end(),
                             [](const ui::Item &item) { return item.label == "Settings..."; });
    };
    CHECK(settingsButtons() == 1);
    CHECK(screen->find("Game Settings..."));
    const auto file = contentScriptDataPath(fixture.data / "games" / fixture.target / "profiles" / fixture.profile, id);
    const auto saved = [&] {
        ContentScriptData data;
        CHECK(test::succeeded(loadContentScriptData(file, 1 << 20, data)));
        return data.settings["fast"];
    };

    CHECK(screen->click("Settings..."));
    CHECK(screen->click("Faster cars"));
    CHECK(screen->click("Cancel"));
    CHECK(saved() != "1");
    CHECK(screen->click("Settings..."));
    CHECK(screen->click("Faster cars"));
    CHECK(screen->click("Save"));
    CHECK(saved() == "1");

    // Without a profile, there are no settings to keep.
    CHECK(screen->choose(screen->byId({"###mods", "##profile"}), "Vanilla (No Mods)"));
    CHECK(test::succeeded(fixture.manager.refresh()) &&
          fixture.manager.selection().state != ContentSelectionState::kSelected);
    CHECK(screen->find("Remove from List"));
    CHECK(settingsButtons() == 0);
}

// A copy of an imported game patched outside Reluva: what differs is
// kept as a mod, and the copy is left as it was.
void testCapture(const std::filesystem::path &tmp) {
    // The game's engine says which files are its own.
    if (!findEngine("idtech3"))
        return;
    ContentFixture fixture(tmp);
    test::writeFile(tmp / "patched" / "asset", "patched");
    test::writeFile(tmp / "patched" / "only-base", "base");
    test::writeFile(tmp / "patched" / "extra", "new");

    // Only a game Reluva imported has its own files to compare with.
    {
        auto plain = openMods(fixture);
        const ui::Item *button = plain->find("Keep a Patched Copy's Changes...");
        CHECK(button && button->disabled);
    }
    auto screen = openMods(fixture, tmp);
    screen->answer = (tmp / "patched").string();
    CHECK(screen->click("Keep a Patched Copy's Changes..."));
    screen->frame();
    CHECK(screen->click("Cancel"));
    CHECK(modsNamed(fixture, "patched (captured)").empty());

    screen->answer = (tmp / "patched").string();
    CHECK(screen->click("Keep a Patched Copy's Changes..."));
    screen->frame();
    CHECK(screen->click("Keep as a Mod"));
    const auto kept = modsNamed(fixture, "patched (captured)");
    CHECK(kept.size() == 1);
    if (kept.empty())
        return;
    CHECK(text(kept[0].record.folder / "asset") == "patched" && text(kept[0].record.folder / "extra") == "new");
    CHECK(!std::filesystem::exists(kept[0].record.folder / "only-base"));
    ContentProvenance provenance;
    CHECK(test::succeeded(fixture.manager.provenance(kept[0].record.id, provenance)) && provenance.capture);
    CHECK(text(tmp / "patched" / "asset") == "patched");
}

// Share Identical Files runs away from the window, and says what it did.
void testShare(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    auto screen = openMods(fixture);
    const std::string same(64 * 1024, 's');
    CHECK(addPackage(*screen, writeZip(tmp / "in" / "one.zip",
                                       {{"One/reluva.mod.ini", "[mod]\nschema=1\nname=One\n"}, {"One/big", same}})));
    CHECK(addPackage(*screen, writeZip(tmp / "in" / "two.zip",
                                       {{"Two/reluva.mod.ini", "[mod]\nschema=1\nname=Two\n"}, {"Two/big", same}})));
    const std::string before = screen->launcher->status();
    CHECK(screen->click("Share Identical Files"));
    for (int i = 0; i < 600 && !screen->find("Share Identical Files"); ++i) {
        SDL_Delay(10);
        screen->frame();
    }
    screen->frame();
    const std::string &after = screen->launcher->status();
    CHECK(after != before);
    CHECK(after.starts_with("No files shared") || after.find("share their disk space") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.packages", {
                                                                 {"package", testPackage},
                                                                 {"slots", testSlots},
                                                                 {"alternatives", testAlternatives},
                                                                 {"manual", testManual},
                                                                 {"signer", testSigner},
                                                                 {"note", testNote},
                                                                 {"script settings", testScriptSettings},
                                                                 {"capture", testCapture},
                                                                 {"share", testShare},
                                                             });

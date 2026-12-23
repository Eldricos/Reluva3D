// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Loco's unit tests: importing the game from its CD, in each of its
// setup's languages, from an install, or from both.

#include "engines/registry.h"

#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace reluva;

namespace {

void write(const std::filesystem::path &file, const std::string &text = "not the game's") {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// The game's files, as the CD and an install both have them.
void writeGame(const std::filesystem::path &dir) {
    write(dir / "Exe" / "Loco.exe");
    write(dir / "Exe" / "LEGO LOCO.scr");
    write(dir / "art-res" / "resource.RFH");
    write(dir / "art-res" / "resource.RFD");
    write(dir / "art-res" / "EE.INI");
    write(dir / "art-res" / "SAVEGAME" / "MOONBASE.SAV");
    write(dir / "Video" / "LocoIntr.avi");
    write(dir / "LICENSE.TXT");
    write(dir / "EULA.doc");
}

// The CD: the game's files, its setup's and DirectX's, and a layout its
// setup doesn't copy.
void writeCd(const std::filesystem::path &dir) {
    writeGame(dir);
    write(dir / "Exe" / "LEGO.INI", "//LEGO ini file\r\n\r\n[DIRECTORIES]\r\nRes=d:\\loco\\art-res\r\n");
    write(dir / "art-res" / "SAVEGAME" / "BUSYTOWN.SAV");
    write(dir / "SETUP.EXE");
    write(dir / "data1.cab");
    write(dir / "setupdir" / "0009" / "_setup.dll");
    write(dir / "DIRECTX" / "DXSETUP.EXE");
    write(dir / "ws2setup.exe");
}

// An install: the game's files, its LEGO.INI saying its language, and the
// player's own layout.
void writeInstall(const std::filesystem::path &dir) {
    writeGame(dir);
    write(dir / "Exe" / "LEGO.INI",
          "[DIRECTORIES]\r\nRes=C:\\Program Files\\LEGO\\art-res\r\n[Locale]\r\nLanguage=GERMAN\r\n");
    write(dir / "art-res" / "SAVEGAME" / "MINE.SAV");
    write(dir / "Uninst.isu");
}

bool plans(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

// From the CD, one plan for each of the setup's nine languages, English
// first: the files the setup copies, not the setup, DirectX or the layout
// it leaves; LEGO.INI saying the language, as the setup writes it.
void testFromCd(const std::filesystem::path &tmp) {
    writeCd(tmp / "cd");
    const MetaEngine *engine = findEngine("legoloco");
    CHECK(engine != nullptr);
    const std::vector<ImportPlan> found = engine->planImport(tmp / "cd");
    CHECK(found.size() == 9);
    if (found.size() != 9)
        return;
    CHECK(found[0].game.language == "en" && found[4].game.language == "de");
    CHECK(importLanguageChoices(found).size() == 9);
    for (const ImportPlan &plan : found) {
        CHECK(plan.game.engineId == "legoloco" && plan.game.gameId == "legoloco" && plan.incomplete.empty());
        CHECK(plans(plan, "Exe/Loco.exe") && plans(plan, "art-res/resource.RFD") && plans(plan, "Video/LocoIntr.avi"));
        CHECK(plans(plan, "art-res/SAVEGAME/MOONBASE.SAV") && plans(plan, "LICENSE.TXT"));
        CHECK(!plans(plan, "art-res/SAVEGAME/BUSYTOWN.SAV") && !plans(plan, "SETUP.EXE") && !plans(plan, "data1.cab") &&
              !plans(plan, "setupdir/0009/_setup.dll") && !plans(plan, "DIRECTX/DXSETUP.EXE") &&
              !plans(plan, "ws2setup.exe"));
        CHECK(std::count_if(plan.files.begin(), plan.files.end(),
                            [](const ImportPlan::File &f) { return f.to == "Exe/LEGO.INI"; }) == 1);
        CHECK(plan.addPatchLabel.empty() && !plan.addFolderLabel.empty());
    }

    // Imported in German: the CD's LEGO.INI, and the setup's [Locale].
    CHECK(!runImport(found[4], tmp / "game", nullptr));
    CHECK(read(tmp / "game" / "Exe" / "LEGO.INI") ==
          "//LEGO ini file\r\n\r\n[DIRECTORIES]\r\nRes=d:\\loco\\art-res\r\n[Locale]\r\nLanguage=GERMAN\r\n");
    CHECK(std::filesystem::exists(tmp / "game" / "art-res" / "resource.RFH"));
}

// From an install, the folder whole, the player's layout with it, in the
// language it was installed in.
void testFromInstall(const std::filesystem::path &tmp) {
    writeInstall(tmp / "install");
    const MetaEngine *engine = findEngine("legoloco");
    const std::vector<ImportPlan> found = engine->planImport(tmp / "install");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    const ImportPlan &plan = found[0];
    CHECK(plan.game.language == "de" && plan.incomplete.empty());
    CHECK(plans(plan, "art-res/SAVEGAME/MINE.SAV") && plans(plan, "Uninst.isu") && plans(plan, "Exe/LEGO.INI"));
    CHECK(!runImport(plan, tmp / "game", nullptr));
    CHECK(read(tmp / "game" / "Exe" / "LEGO.INI").find("Language=GERMAN") != std::string::npos);
}

// Both: the CD's plan takes what only the install has (the player's own),
// and not the files it has already; a folder that isn't the game, nothing.
void testBoth(const std::filesystem::path &tmp) {
    writeCd(tmp / "cd");
    writeInstall(tmp / "install");
    write(tmp / "other" / "readme.txt");
    const MetaEngine *engine = findEngine("legoloco");
    std::vector<ImportPlan> found = engine->planImport(tmp / "cd");
    if (found.empty()) {
        CHECK(false);
        return;
    }
    ImportPlan &plan = found[0];
    const size_t before = plan.files.size();
    std::string message;
    CHECK(engine->addToImport(plan, tmp / "install", message));
    CHECK(plans(plan, "art-res/SAVEGAME/MINE.SAV") && plans(plan, "Uninst.isu"));
    CHECK(plan.files.size() == before + 2);
    CHECK(!engine->addToImport(plan, tmp / "install", message) && !message.empty());
    CHECK(!engine->addToImport(plan, tmp / "other", message) && !message.empty());
    CHECK(engine->planImport(tmp / "other").empty());

    // The install's plan takes nothing the CD's setup doesn't copy.
    std::vector<ImportPlan> installed = engine->planImport(tmp / "install");
    CHECK(!installed.empty() && !engine->addToImport(installed[0], tmp / "cd", message));
}

} // namespace

static const reluva::test::Suite
    kSuite("legoloco.unit.import",
           {
               {"from the CD", [](const std::filesystem::path &tmp) { testFromCd(tmp); }},
               {"from an install", [](const std::filesystem::path &tmp) { testFromInstall(tmp); }},
               {"both", [](const std::filesystem::path &tmp) { testBoth(tmp); }},
           });

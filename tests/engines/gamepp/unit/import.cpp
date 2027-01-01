// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Importing Force Commander from its CDs, their copies or images, and from
// an install, all made up.
//
//   reluva-tests gamepp.unit.import

#include "engines/gamepp/game_files.h"
#include "engines/registry.h"

#include "tests/engines/gamepp/install.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdio>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

const MetaEngine &engine() {
    return *findEngine("gamepp");
}

// The 18 cut scenes, of which the first CD has four.
std::vector<test::MadeUpFile> movies(bool all) {
    std::vector<std::string> names = {"cutscene01a", "faraway", "open_tm", "ronin"};
    if (all) {
        names.push_back("cutscene01b");
        for (int i = 2; i <= 14; ++i) {
            char name[16];
            std::snprintf(name, sizeof(name), "cutscene%02d", i);
            names.push_back(name);
        }
    }
    std::vector<test::MadeUpFile> files;
    for (const std::string &name : names)
        files.push_back({"Resource/Movies/" + name + ".znm", "movie"});
    return files;
}

std::vector<test::MadeUpFile> firstCd() {
    std::vector<test::MadeUpFile> files = test::firstCdInstalled();
    for (const auto &more : {test::firstCdSetup(), movies(false)})
        files.insert(files.end(), more.begin(), more.end());
    return files;
}

// Its setup files, at the start, are its own.
std::vector<test::MadeUpFile> secondCd() {
    std::vector<test::MadeUpFile> files = {{"Autorun.exe", "setup"},
                                           {"DIRECTX/dsetup.dll", "setup"},
                                           {"Install/Scrn_03.bmp", "setup"},
                                           {"Resource/Music/1202 - MasterScreen.imu", "music"},
                                           test::speechArchive()};
    const std::vector<test::MadeUpFile> more = movies(true);
    files.insert(files.end(), more.begin(), more.end());
    return files;
}

void writeImage(const stdfs::path &file, const std::vector<test::MadeUpFile> &files) {
    std::vector<test::IsoEntry> entries;
    for (const auto &[path, data] : files)
        entries.push_back({path, {data.begin(), data.end()}});
    stdfs::create_directories(file.parent_path());
    CHECK(writeFile(file, test::makeIsoImage(entries, "FOCOM")));
}

ImportPlan planOf(const stdfs::path &source) {
    std::vector<ImportPlan> plans = engine().planImport(source);
    CHECK(plans.size() == 1);
    return plans.empty() ? ImportPlan{} : std::move(plans.front());
}

// The whole game: every file setup installs and all the cut scenes, none
// of setup's own files, and nothing more to add.
void checkWhole(const ImportPlan &plan, const stdfs::path &to) {
    CHECK(plan.game.engineId == "gamepp" && plan.game.gameId == "forcecommander");
    CHECK(plan.game.description.find("unknown release") != std::string::npos);
    CHECK(plan.incomplete.empty() && plan.notes.empty() && plan.addFolderLabel.empty());
    CHECK(plan.files.size() == test::firstCdInstalled().size() + 1 + 18);
    CHECK(!runImport(plan, to, nullptr));
    CHECK(engine().detect(to).size() == 1);
    CHECK(!engine().verifyGameFiles("forcecommander", to));
    CHECK(engine().missingContent("forcecommander", to).empty());
    for (const char *setup : {"DIRECTX", "AUTORUN.INF", "Autorun.exe", "Install/SETUP.EXE", "Install/Scrn_03.bmp"})
        CHECK(!stdfs::exists(to / setup));
}

// From copies of the CDs, in either order: each waits for the other.
void testCds(const stdfs::path &tmp) {
    test::writeMadeUp(tmp / "1", firstCd());
    test::writeMadeUp(tmp / "2", secondCd());
    std::string message;

    ImportPlan plan = planOf(tmp / "1");
    CHECK(plan.incomplete.find("second CD") != std::string::npos && plan.addFolderLabel == "Add Other Disc...");
    CHECK(plan.game.description == "Star Wars: Force Commander");
    CHECK(!engine().addToImport(plan, tmp / "1", message) && message.find("already") != std::string::npos);
    CHECK(!engine().addToImport(plan, tmp, message) && message.find("none of") != std::string::npos);
    CHECK(engine().addToImport(plan, tmp / "2", message));
    checkWhole(plan, tmp / "first");

    plan = planOf(tmp / "2");
    CHECK(plan.incomplete.find("first CD") != std::string::npos && plan.notes.empty());
    CHECK(engine().addToImport(plan, tmp / "1", message));
    checkWhole(plan, tmp / "second");

    CHECK(engine().planImport(tmp).empty());
}

// From images: both in one folder are taken at once; one by itself, or
// named itself, waits for the other.
void testImages(const stdfs::path &tmp) {
    writeImage(tmp / "both" / "Disc 1.iso", firstCd());
    writeImage(tmp / "both" / "Disc 2.iso", secondCd());
    writeImage(tmp / "both" / "Another.iso", {{"README.TXT", "another disc"}});
    checkWhole(planOf(tmp / "both"), tmp / "imported");

    ImportPlan plan = planOf(tmp / "both" / "Disc 2.iso");
    CHECK(plan.incomplete.find("first CD") != std::string::npos);
    std::string message;
    CHECK(engine().addToImport(plan, tmp / "both" / "Disc 1.iso", message));
    checkWhole(plan, tmp / "added");
    CHECK(engine().planImport(tmp / "both" / "Another.iso").empty());
}

// An install plays without its cut scenes, so it can be imported alone;
// the second CD adds them. The player's own files come too.
void testInstall(const stdfs::path &tmp) {
    test::makeForceCommander(tmp / "install");
    test::writeMadeUp(tmp / "install", {{"Resource/GameFiles/save01.sav", "saved"}});
    CHECK(engine().missingContent("forcecommander", tmp / "install").find("Resource/Movies") != std::string::npos);
    CHECK(engine().missingContent("another", tmp / "install").empty());

    ImportPlan plan = planOf(tmp / "install");
    CHECK(plan.incomplete.empty() && plan.addFolderLabel == "Add Other Disc...");
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("cut scenes") != std::string::npos);
    CHECK(plan.files.size() == test::firstCdInstalled().size() + 2);

    writeImage(tmp / "cd" / "Disc 2.iso", secondCd());
    std::string message;
    CHECK(engine().addToImport(plan, tmp / "cd", message));
    CHECK(plan.notes.empty() && plan.files.size() == test::firstCdInstalled().size() + 2 + 18);

    // One without its music as well, as a minimum install.
    stdfs::remove_all(tmp / "install" / "Resource" / "Music");
    const std::string missing = engine().missingContent("forcecommander", tmp / "install");
    CHECK(missing.find("music and cut scenes") != std::string::npos);
    CHECK(missing.find("Resource/Music and Resource/Movies") != std::string::npos);
}

void testUpdate(const stdfs::path &tmp) {
    test::makeForceCommander(tmp / "install");
    const stdfs::path update = tmp / "FocomUpdate1_1.exe";
    CHECK(writeFile(update, test::makeUpdate(test::updateFiles())));
    std::string message;
    ImportPlan plan = planOf(tmp / "install");
    CHECK(plan.addPatchLabel == "Add 1.1 Update...");
    CHECK(engine().addToImport(plan, update, message) && plan.addPatchLabel.empty() && plan.incomplete.empty());
    CHECK(plan.files.size() == test::firstCdInstalled().size() + 1 + 2);
    CHECK(!runImport(plan, tmp / "updated", nullptr) && !engine().verifyGameFiles("forcecommander", tmp / "updated"));
    gamepp::GameFiles before;
    gamepp::GameFiles after;
    CHECK(!before.open(tmp / "install") && !after.open(tmp / "updated") && before.number() != after.number());
    const auto read = [](const gamepp::GameFiles &files, const char *name) {
        std::vector<uint8_t> out;
        return files.main().read(name, out) ? "none" : std::string(out.begin(), out.end());
    };
    CHECK(read(before, "Fonts/info.pro") == "made up" && read(before, "New/a.txt") == "none");
    CHECK(read(after, "Fonts/info.pro") == "updated" && read(after, "New/a.txt") == "new");
    std::vector<uint8_t> text;
    CHECK(readFile(tmp / "updated" / "Update1_1.txt", text) && std::string(text.begin(), text.end()) == "English");

    // For a game in the library already, its files alone.
    ImportPlan alone;
    alone.game = plan.game;
    alone.game.language = "de";
    CHECK(engine().addToImport(alone, update, message) && alone.files.size() == 3 && alone.incomplete.empty());

    // Others' programs, one cut short, and one without the game's files.
    for (const std::vector<uint8_t> &bad :
         {std::vector<uint8_t>(200, 'x'), test::makeUpdate({{"Common\\a.txt", "another"}})}) {
        CHECK(writeFile(update, bad));
        CHECK(!engine().addToImport(alone, update, message) && message == "isn't Force Commander's 1.1 update");
    }
    std::vector<uint8_t> cut = test::makeUpdate(test::updateFiles());
    cut.resize(cut.size() - 1);
    CHECK(writeFile(update, cut) && !engine().addToImport(alone, update, message));
    CHECK(message == "the cabinet is damaged or cut short" && alone.files.size() == 3);
}

} // namespace

static const reluva::test::Suite
    kSuite("gamepp.unit.import",
           {{"CDs", testCds}, {"images", testImages}, {"install", testInstall}, {"update", testUpdate}});

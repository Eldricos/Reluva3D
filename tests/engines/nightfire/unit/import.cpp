// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire's unit tests: importing the game from the
// folder it was installed to and CD 2, what an install lacking CD 2's
// movies says, and its readme, on made-up files.

#include "common/fs.h"
#include "engines/nightfire/import.h"
#include "engines/registry.h"

#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::nightfire;

namespace {

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << "not the game's";
}

// The files detection keys on, the launcher, a DLL and a front-end movie,
// the copy protection's, the installer's and EA's files the import leaves
// out, and the readme it keeps; with the mission movies too unless `cd2`
// says the install left them on CD 2. `bond` is how its game folder is spelt.
void makeInstall(const std::filesystem::path &dir, bool cd2, const std::string &bond = "bond") {
    for (const char *name :
         {"engine.dll", "Bond.exe", "GUI.dll", "Secdrv.sys", "DrvMgt.dll", "00000000.016", "00000000.256", "UNWISE.EXE",
          "INSTALL.LOG", "EA Support/readme.txt", "EA Support/go_ez.exe", "EA Support/en-us_eahelp.hlp"})
        touch(dir / name);
    for (const char *name : {"dlls/game.dll", "cl_dlls/client.dll", "assets.007", "movies/EA_logo.avi"})
        touch(dir / bond / name);
    if (!cd2)
        for (const std::string &movie : missionMovies())
            touch(dir / bond / "movies" / movie);
}

// A copy of CD 2's files: the movies in the install's own path, and at its
// top SafeDisc's marks, autorun.inf and its icon.
void makeCd2(const std::filesystem::path &dir) {
    for (const char *name : {"00000001.TMP", "00000002.TMP", "autorun.inf", "bond.ico"})
        touch(dir / name);
    for (const std::string &movie : missionMovies())
        touch(dir / "Nightfire/bond/movies" / movie);
}

// CD 2's image with three of its movies and its top files: by 8.3 names
// in capitals, and in its Joliet tree by their long ones, as a disc has them.
std::vector<uint8_t> cd2Image() {
    return test::makeIsoImage({{"00000001.TMP", {9}, "00000001.TMP"},
                               {"AUTORUN.INF", {8}, "autorun.inf"},
                               {"NIGHTF~1/BOND/MOVIES/M1_INTRO.AVI", {1, 2, 3}, "Nightfire/bond/movies/m1_intro.avi"},
                               {"NIGHTF~1/BOND/MOVIES/M6_GLA~1.AVI", {4}, "Nightfire/bond/movies/m6_glasselevator.avi"},
                               {"NIGHTF~1/BOND/MOVIES/M9_OUTRO.AVI", {5, 6}, "Nightfire/bond/movies/m9_outro.avi"}},
                              "TESTCD2", false, test::IsoNames::kJoliet);
}

const ImportPlan::File *fileOf(const ImportPlan &plan, const std::string &to) {
    const auto found =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return found == plan.files.end() ? nullptr : &*found;
}

bool noted(const ImportPlan &plan, const std::string &part) {
    return std::any_of(plan.notes.begin(), plan.notes.end(),
                       [&](const std::string &note) { return note.find(part) != std::string::npos; });
}

const MetaEngine &engine() {
    static const MetaEngine *const kEngine = findEngine("nightfire");
    return *kEngine;
}

// A whole install: copied but for SafeDisc's, Wise's and EA's files, the
// readme kept; once imported, found again with nothing missing.
void testFromInstall(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install", false);
    const std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.engineId == "nightfire" && plan.game.gameId == "nightfire" &&
          plan.game.description == "James Bond 007: Nightfire (unknown release)");
    CHECK(plan.incomplete.empty() && plan.notes.size() == 1 && noted(plan, "everything the game has"));
    CHECK(plan.addFolderLabel == "Add CD 2 or Installed Game..." && plan.addPatchLabel.empty());
    // The four key files, Bond.exe, GUI.dll, the readme and 36 movies.
    CHECK(plan.files.size() == 7 + 36);
    for (const char *kept : {"engine.dll", "Bond.exe", "bond/assets.007", "EA Support/readme.txt",
                             "bond/movies/EA_logo.avi", "bond/movies/m9_outro.avi"})
        CHECK(fileOf(plan, kept));
    for (const char *left : {"Secdrv.sys", "DrvMgt.dll", "00000000.016", "00000000.256", "UNWISE.EXE", "INSTALL.LOG",
                             "EA Support/go_ez.exe", "EA Support/en-us_eahelp.hlp"})
        CHECK(!fileOf(plan, left));
    CHECK(!runImport(plan, tmp / "game", {}));
    CHECK(engine().detect(tmp / "game").size() == 1 && engine().missingContent("nightfire", tmp / "game").empty());
    CHECK(!fs::findFile(tmp / "game", "INSTALL.LOG") && !fs::findFile(tmp / "game", "Secdrv.sys"));
}

// An install without the mission movies, then a copy of CD 2's files: the
// movies only, into the install's bond/movies.
void testWithCd2(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install", true);
    makeCd2(tmp / "cd2");
    CHECK(engine().missingContent("nightfire", tmp / "install").find("Its mission movies are on the game's CD 2") == 0);
    std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.incomplete.empty() && plan.notes.size() == 1 && noted(plan, "The mission movies aren't here"));
    std::string message;
    CHECK(engine().addToImport(plan, tmp / "cd2", message));
    CHECK(plan.files.size() == 7 + 36 && plan.incomplete.empty() && noted(plan, "everything the game has"));
    CHECK(fileOf(plan, "bond/movies/m1_intro.avi") && fileOf(plan, "bond/movies/m6_glasselevator.avi"));
    for (const char *left : {"00000001.TMP", "00000002.TMP", "autorun.inf", "bond.ico"})
        CHECK(!fileOf(plan, left));
    CHECK(!engine().addToImport(plan, tmp / "cd2", message) && message == "its files are being copied already");
    CHECK(!runImport(plan, tmp / "game", {}));
    CHECK(engine().missingContent("nightfire", tmp / "game").empty());
}

// CD 2's image, beside the install or as the file itself: its movies
// taken off it by their long names, into the install's own spelling of
// bond/movies.
void testWithCd2Image(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install", true, "Bond");
    test::writeFile(tmp / "image/cd2.iso", cd2Image());
    std::vector<ImportPlan> plans = engine().planImport(tmp);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan::File *movie = fileOf(plans[0], "Bond/movies/m1_intro.avi");
    CHECK(movie && movie->disc && movie->size == 3 && plans[0].files.size() == 7 + 1 + 3);
    CHECK(fileOf(plans[0], "Bond/movies/m6_glasselevator.avi"));
    CHECK(!fileOf(plans[0], "autorun.inf") && !fileOf(plans[0], "00000001.TMP"));
    CHECK(noted(plans[0], "32 of the 35 mission movies aren't here"));
    CHECK(!runImport(plans[0], tmp / "game", {}));
    std::ifstream in(tmp / "game/Bond/movies/m1_intro.avi", std::ios::binary);
    std::vector<char> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    CHECK(bytes == std::vector<char>({1, 2, 3}));
    CHECK(engine().missingContent("nightfire", tmp / "game").find("32 of its 35 mission movies are") == 0);

    // The image itself, added to the install's plan.
    plans = engine().planImport(tmp / "install");
    std::string message;
    CHECK(plans.size() == 1 && engine().addToImport(plans[0], tmp / "image/cd2.iso", message));
    CHECK(plans.size() == 1 && fileOf(plans[0], "Bond/movies/m9_outro.avi"));
}

// Beside the install's folder named Nightfire, which has a Nightfire/bond/movies
// of its own, CD 2's image is still found.
void testBesideInstall(const std::filesystem::path &tmp) {
    makeInstall(tmp / "Nightfire", true);
    test::writeFile(tmp / "cd2/cd2.iso", cd2Image());
    const std::vector<ImportPlan> plans = engine().planImport(tmp);
    CHECK(plans.size() == 1 && fileOf(plans[0], "bond/movies/m6_glasselevator.avi"));
}

// CD 2 alone: its movies, and a plan that waits for the install.
void testWithoutInstall(const std::filesystem::path &tmp) {
    makeCd2(tmp / "cd2");
    std::vector<ImportPlan> plans = engine().planImport(tmp / "cd2");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.incomplete == "Add the installed game's folder (the one with Bond.exe) to import it.");
    CHECK(plan.notes.size() == 1 && noted(plan, "install it with its own setup"));
    CHECK(plan.files.size() == 35 && fileOf(plan, "bond/movies/m1_intro.avi"));
    CHECK(plan.game.description == "James Bond 007: Nightfire" && plan.game.language == "en");
    makeInstall(tmp / "install", true);
    std::string message;
    CHECK(engine().addToImport(plan, tmp / "install", message));
    CHECK(plan.incomplete.empty() && plan.files.size() == 7 + 36);
    CHECK(plan.game.description == "James Bond 007: Nightfire (unknown release)");
}

// The notes claim no more than the plan holds: a plan with the game's
// engine.dll but nothing of its bond folder, as when that folder can't be
// read, says so rather than asking for the install.
void testNotesClaimNoMore(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install", true);
    makeCd2(tmp / "cd2");
    std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    std::erase_if(plans[0].files, [](const ImportPlan::File &f) { return f.to.starts_with("bond/"); });
    std::string message;
    CHECK(engine().addToImport(plans[0], tmp / "cd2", message) && plans[0].notes.size() == 1);
    CHECK(noted(plans[0], "The game's bond folder couldn't be read") &&
          !noted(plans[0], "The installed game isn't here"));
    CHECK(plans[0].incomplete == "The game's bond folder, which holds most of it, couldn't be read.");
}

// Another game's folder isn't either part, and nothing is planned from it.
void testUnrelated(const std::filesystem::path &tmp) {
    for (const char *name : {"engine.dll", "trek.exe", "movies/intro.avi", "bond/movies/m1_intro.avi"})
        touch(tmp / "other" / name);
    CHECK(engine().planImport(tmp / "other").empty());
    makeInstall(tmp / "install", true);
    std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    std::string message;
    CHECK(plans.size() == 1 && !engine().addToImport(plans[0], tmp / "other", message) &&
          message == "not James Bond 007: Nightfire's CD 2, nor the folder it was installed to");
    CHECK(!engine().addToImport(plans[0], tmp / "install", message) && message == "its files are being copied already");
}

// CD 2's image as an .mds and .mdf pair isn't read yet, though this .mdf
// would read as an .iso: neither its folder nor the file is taken.
void testMdsImage(const std::filesystem::path &tmp) {
    touch(tmp / "alcohol/cd2.mds");
    test::writeFile(tmp / "alcohol/cd2.mdf", cd2Image());
    CHECK(engine().planImport(tmp / "alcohol").empty());
    makeInstall(tmp / "install", true);
    std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    std::string message;
    CHECK(plans.size() == 1 && !engine().addToImport(plans[0], tmp / "alcohol", message));
    CHECK(plans.size() == 1 && !engine().addToImport(plans[0], tmp / "alcohol/cd2.mdf", message));
}

// Every mission movie there, then one gone, said of one, then all of them.
void testMissingContent(const std::filesystem::path &tmp) {
    makeInstall(tmp, false);
    CHECK(engine().missingContent("nightfire", tmp).empty());
    CHECK(engine().missingContent("other", tmp).empty());
    std::filesystem::remove(tmp / "bond/movies/m5_intro.avi");
    const std::string one = engine().missingContent("nightfire", tmp);
    CHECK(one.find("1 of its 35 mission movies is on the game's CD 2, and Reluva doesn't find it in") == 0);
    const std::vector<ImportPlan> plans = engine().planImport(tmp);
    CHECK(plans.size() == 1 && noted(plans[0], "1 of the 35 mission movies isn't here. Add CD 2 too"));
    std::filesystem::remove_all(tmp / "bond/movies");
    const std::string missing = engine().missingContent("nightfire", tmp);
    CHECK(missing.find("Its mission movies are") == 0 && missing.find("Nightfire/bond/movies") != std::string::npos);
}

// A path that isn't there is no part, though the install sits beside it,
// or would hold it: nothing is planned, and CD 2's plan gets nothing.
void testMissingPath(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install", true);
    makeCd2(tmp / "cd2");
    CHECK(engine().planImport(tmp / "missing").empty() && engine().planImport(tmp / "install/missing").empty());
    std::vector<ImportPlan> plans = engine().planImport(tmp / "cd2");
    std::string message;
    CHECK(plans.size() == 1 && !engine().addToImport(plans[0], tmp / "missing", message));
    CHECK(plans.size() == 1 && plans[0].files.size() == 35);
}

// The readme, where the setup puts it and where the import keeps it.
void testDocuments(const std::filesystem::path &tmp) {
    const std::vector<GameDocument> documents = engine().documents("nightfire");
    CHECK(documents.size() == 1);
    if (documents.size() != 1)
        return;
    CHECK(documents[0].file == "EA Support/readme.txt" && documents[0].label == "Readme" &&
          documents[0].reader.empty());
    makeInstall(tmp / "install", false);
    CHECK(fs::findFile(tmp / "install", documents[0].file));
    const std::vector<ImportPlan> plans = engine().planImport(tmp / "install");
    CHECK(plans.size() == 1 && !runImport(plans[0], tmp / "game", {}));
    CHECK(fs::findFile(tmp / "game", documents[0].file));
}

void testLeftovers() {
    CHECK(skippedByImport("SECDRV.SYS") && skippedByImport("drvmgt.dll") && skippedByImport("00000000.256"));
    CHECK(skippedByImport("Install.log") && skippedByImport("UNWISE.EXE"));
    CHECK(skippedByImport("EA Support/Direct X EULA.txt") && skippedByImport("ea support/go_ez.exe"));
    CHECK(!skippedByImport("EA Support/readme.txt") && !skippedByImport("EA SUPPORT/README.TXT"));
    CHECK(!skippedByImport("Bond.exe") && !skippedByImport("bond/assets.007") && !skippedByImport("msvcrt.dll"));
}

} // namespace

static const reluva::test::Suite kSuite("nightfire.unit.import",
                                        {
                                            {"from an install", testFromInstall},
                                            {"with CD 2", testWithCd2},
                                            {"with CD 2's image", testWithCd2Image},
                                            {"beside an install named Nightfire", testBesideInstall},
                                            {"without the install", testWithoutInstall},
                                            {"notes claiming no more than the plan has", testNotesClaimNoMore},
                                            {"unrelated folders", testUnrelated},
                                            {"mds and mdf", testMdsImage},
                                            {"missing content", testMissingContent},
                                            {"a path that isn't there", testMissingPath},
                                            {"documents", testDocuments},
                                            {"leftovers", [](const std::filesystem::path &) { testLeftovers(); }},
                                        });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech's unit tests: recognising its games, and importing Wheel of
// Fortune 2003 from a CD laid out as the English one is, built here.

#include "engines/registry.h"

#include "tests/support/installshield_writer.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("artech");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("artech");
    CHECK(engine && engine->detect(tmp).empty());
}

// The files' names without the English release's contents: an unknown
// release, not refused.
void testUnknownRelease(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("artech");
    if (!engine)
        return test::fail("artech isn't registered");
    test::writeFile(tmp / "WHEEL3.EXE", test::toBytes("MZ"));
    test::writeFile(tmp / "data" / "WHEEL.DAT", test::toBytes("Artech"));
    CHECK(engine->detect(tmp).empty());
    test::writeFile(tmp / "data" / "MENUS.DAT", test::toBytes("Artech"));
    const auto found = engine->detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == "wof2003" &&
          found[0].description == "Wheel of Fortune 2003 (unknown release)");
}

// A CD as the English one is laid out: an InstallShield 6 cabinet with the
// program packed in its second volume and the rest loose beside it, one
// movie the setup lists missing.
void writeCd(const std::filesystem::path &cd) {
    using test::CabinetFile;
    using test::toBytes;
    std::vector<CabinetFile> files(9);
    files[0] = {"", "setup.inx", toBytes("setup's script"), false};
    files[0].loose = true;
    files[1] = {"", "Wheel3.exe", toBytes("MZ the program"), true, 2};
    files[2] = {"", "INF1.exe", toBytes("MZ registration"), true, 2};
    files[3] = {"", "Regular.bin", toBytes("puzzles"), false, 2};
    files[4] = {"Video", "GameOpen.avi", toBytes("RIFF"), false, 2};
    files[5] = {"Video", "Gone.avi", toBytes("RIFF"), false, 2};
    files[6] = {"Data", "wheel.dat", toBytes("Artech wheel"), false, 2};
    files[7] = {"Data", "menus.dat", toBytes("Artech menus"), false, 2};
    files[8] = {"", "ReadMe.txt", toBytes("Read me"), false, 2};
    for (size_t i : {3, 4, 5, 6, 7, 8})
        files[i].loose = true;
    test::writeCabinet({cd, cd}, files,
                       {{"<Support>Script", 0, 0},
                        {"Program Executable Files", 1, 2},
                        {"Questions", 3, 3},
                        {"Videos", 4, 5},
                        {"Data Files", 6, 7},
                        {"Help Files", 8, 8}},
                       0x0100600c);
    std::filesystem::remove(cd / "Video" / "Gone.avi");
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

void testImport(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("artech");
    if (!engine)
        return test::fail("artech isn't registered");
    writeCd(tmp / "cd");
    CHECK(engine->detect(tmp / "cd").empty());
    const auto plans = engine->planImport(tmp / "cd");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "wof2003" && plan.game.description == "Wheel of Fortune 2003 (unknown release)");
    std::vector<std::string> to;
    for (const ImportPlan::File &f : plan.files)
        to.push_back(f.to);
    CHECK((to == std::vector<std::string>{"Wheel3.exe", "Regular.bin", "Video/GameOpen.avi", "Data/wheel.dat",
                                          "Data/menus.dat", "ReadMe.txt"}));
    CHECK(plan.files[0].cabinetFile && !plan.files[1].cabinetFile);
    // Without one of its movies a game can't be finished: it waits for a whole copy.
    CHECK(plan.incomplete.find("Video/Gone.avi") != std::string::npos);

    CHECK(!runImport(plan, tmp / "game", {}));
    const auto found = engine->detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "wof2003");
    CHECK(!std::filesystem::exists(tmp / "game" / "INF1.exe"));

    // As installed, without the movies: the plan waits for the CD, which
    // adds them, the install's own files kept.
    std::filesystem::remove_all(tmp / "game" / "Video");
    CHECK(!engine->missingParts("wof2003", tmp / "game", {}).empty());
    auto installed = engine->planImport(tmp / "game");
    CHECK(installed.size() == 1);
    if (installed.size() == 1) {
        ImportPlan &fromInstall = installed[0];
        CHECK(fromInstall.game.gameId == "wof2003" && !fromInstall.incomplete.empty());
        CHECK(fromInstall.addFolderLabel == "Add CD..." && fromInstall.files.size() == 5);
        std::string message;
        CHECK(!engine->addToImport(fromInstall, tmp / "other", message) && !message.empty());
        CHECK(engine->addToImport(fromInstall, tmp / "cd", message));
        CHECK(planned(fromInstall, "Video/GameOpen.avi") && fromInstall.files.size() == 6);
        CHECK(std::none_of(fromInstall.files.begin(), fromInstall.files.end(),
                           [](const ImportPlan::File &f) { return f.cabinetFile.has_value(); }));
        CHECK(fromInstall.incomplete.find("Video/Gone.avi") != std::string::npos);
        CHECK(!engine->addToImport(fromInstall, tmp / "cd", message));
    }
    // With every movie the CD lists, nothing holds the import back.
    test::writeFile(tmp / "cd" / "Video" / "Gone.avi", test::toBytes("RIFF"));
    const auto whole = engine->planImport(tmp / "cd");
    CHECK(whole.size() == 1 && whole[0].incomplete.empty() && whole[0].files.size() == 7);

    // Without its data archives the CD isn't one to import from.
    std::filesystem::remove(tmp / "cd" / "Data" / "wheel.dat");
    const auto incomplete = engine->planImport(tmp / "cd");
    CHECK(incomplete.size() == 1 && incomplete[0].files.empty() && !incomplete[0].notes.empty());

    // Another game's cabinet isn't this one.
    test::writeCabinet({tmp / "other"}, {{"", "game.exe", test::toBytes("MZ")}}, {{"Program Executable Files", 0, 0}});
    CHECK(engine->planImport(tmp / "other").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("artech.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"import", [](const std::filesystem::path &tmp) { testImport(tmp); }},
           });

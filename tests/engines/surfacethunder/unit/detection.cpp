// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder's unit tests: recognising the game, and
// importing it from a CD (its InstallShield 5 cabinet and RESOURCE folder)
// or an install, made up in the tests.

#include "engines/registry.h"

#include "tests/support/installshield_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

using namespace reluva;

namespace {

const MetaEngine *engine() {
    return findEngine("surfacethunder");
}

void touch(const std::filesystem::path &file, const std::string &text = "not the game's") {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

bool has(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

void testRegistered() {
    CHECK(engine() != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    CHECK(engine() && engine()->detect(tmp).empty());
}

// A release not in the table is still found by its files' names, in any
// case, as an unknown release; the program alone isn't the game.
void testUnknownRelease(const std::filesystem::path &tmp) {
    touch(tmp / "alone" / "Battleship2.exe");
    CHECK(engine()->detect(tmp / "alone").empty());
    touch(tmp / "game" / "BATTLESHIP2.EXE");
    touch(tmp / "game" / "data.MGF");
    const std::vector<DetectedGame> found = engine()->detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "surfacethunder" &&
          found[0].description == "Battleship: Surface Thunder (unknown release)");
}

// The CD: the cabinet's files at the top, its RESOURCE archives in
// Resource/, and nothing else on it.
void testCd(const std::filesystem::path &tmp) {
    const std::filesystem::path cd = tmp / "cd";
    std::vector<test::CabinetFile> files(3);
    files[0] = {"", "Battleship2.exe", test::toBytes("the program")};
    files[1] = {"", "Data.mgf", test::toBytes("the menus")};
    files[2] = {"SavedGame", "", {}};
    test::writeCabinet5(cd, files, {{"Program Executable Files", 0, 2}});
    touch(cd / "RESOURCE" / "MOVIES.MGF");
    touch(cd / "RESOURCE" / "MUSIC.MGF");
    touch(cd / "SETUP.EXE");

    const std::vector<ImportPlan> plans = engine()->planImport(cd);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.files.size() == 4 && has(plan, "Battleship2.exe") && has(plan, "Data.mgf") &&
          has(plan, "Resource/MOVIES.MGF") && has(plan, "Resource/MUSIC.MGF") && !has(plan, "SETUP.EXE"));
    CHECK(plan.notes.size() == 1 && plan.notes[0].find("everything") != std::string::npos);
    CHECK(!runImport(plan, tmp / "out", [](uint64_t, uint64_t) { return true; }));
    std::ifstream in(tmp / "out" / "Battleship2.exe", std::ios::binary);
    const std::string program((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(program == "the program");
}

// An install beside a copy of the CD: the install's files, and the CD's
// RESOURCE archives; an install alone says the CD is wanted, and adding
// it brings them.
void testInstallAndCd(const std::filesystem::path &tmp) {
    touch(tmp / "Install" / "Battleship2.exe", "installed");
    touch(tmp / "Install" / "Data.mgf");
    touch(tmp / "Disc" / "RESOURCE" / "MOVIES.MGF");
    test::writeCabinet5(tmp / "Disc", {{"", "Battleship2.exe", test::toBytes("from the cabinet")}},
                        {{"Program Executable Files", 0, 0}});

    std::vector<ImportPlan> plans = engine()->planImport(tmp);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const auto exe = std::find_if(plans[0].files.begin(), plans[0].files.end(),
                                  [](const ImportPlan::File &f) { return f.to == "Battleship2.exe"; });
    CHECK(exe != plans[0].files.end() && !exe->cabinetFile && has(plans[0], "Resource/MOVIES.MGF"));
    CHECK(plans[0].notes.size() == 1 && plans[0].notes[0].find("MUSIC.MGF") != std::string::npos);

    plans = engine()->planImport(tmp / "Install");
    CHECK(plans.size() == 1 && plans[0].notes.size() == 1 && plans[0].notes[0].find("RESOURCE") != std::string::npos);
    if (plans.size() != 1)
        return;
    std::string message;
    CHECK(engine()->addToImport(plans[0], tmp / "Disc", message) && has(plans[0], "Resource/MOVIES.MGF"));
    CHECK(!engine()->addToImport(plans[0], tmp / "Disc", message));
    CHECK(!engine()->addToImport(plans[0], tmp / "nothing", message));
}

} // namespace

static const reluva::test::Suite
    kSuite("surfacethunder.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"cd", [](const std::filesystem::path &tmp) { testCd(tmp); }},
               {"install and cd", [](const std::filesystem::path &tmp) { testInstallAndCd(tmp); }},
           });

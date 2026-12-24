// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell's unit tests: importing The Crystal Key from its two CDs or an
// install, and what it does without them.

#include "engines/ishell/detection.h"
#include "engines/registry.h"

#include "tests/support/iso_writer.h"
#include "tests/support/setup_factory_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>

using namespace reluva;
using namespace reluva::ishell;

namespace {

const char *const kProgram = "The Crystal Key v11.exe";

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

std::vector<uint8_t> installer() {
    return test::makeSetupFactory({{"", kProgram, {1, 2, 3}}, {"\\Scripts", "DefaultCursors.k", {4, 5}}});
}

void writeFirstCd(const std::filesystem::path &dir) {
    touch(dir / "disk1cd");
    touch(dir / "Applic.run");
    touch(dir / "Content/MEDIADB.DBB");
    touch(dir / "Content/Media/gate.txt");
    touch(dir / "Content/Media/102_Jung/jung.scene");
    touch(dir / "QuickTimeInstaller/QuickTime403/QuickTimeInstaller.exe");
    test::writeFile(dir / "Setup.exe", installer());
}

void writeSecondCd(const std::filesystem::path &dir) {
    touch(dir / "disk2cd");
    touch(dir / "Content/Media/ship.txt");
    touch(dir / "Content/Media/102_jung/j1.mov");
}

const ImportPlan::File *fileOf(const ImportPlan &plan, const std::string &to) {
    const auto found =
        std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
    return found == plan.files.end() ? nullptr : &*found;
}

// Both CDs copied side by side: all it needs, the program out of the installer.
void testFromCds(const std::filesystem::path &tmp) {
    writeFirstCd(tmp / "one");
    writeSecondCd(tmp / "two");
    const std::vector<ImportPlan> plans = findEngine("ishell")->planImport(tmp);
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "crystalkey" && plan.incomplete.empty() && plan.addFolderLabel.empty());
    CHECK(plan.files.size() == 8);
    CHECK(fileOf(plan, kProgram) && fileOf(plan, kProgram)->contents && fileOf(plan, "Scripts/DefaultCursors.k"));
    // One folder, though the CDs spell it differently.
    CHECK(fileOf(plan, "Content/Media/102_Jung/jung.scene") && fileOf(plan, "Content/Media/102_Jung/j1.mov"));
    CHECK(!fileOf(plan, "Setup.exe") && !fileOf(plan, "disk1cd"));
    CHECK(!runImport(plan, tmp / "game", nullptr));
    const auto found = findEngine("ishell")->detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].description.find("unknown release") != std::string::npos);
    CHECK(findEngine("ishell")->missingParts("crystalkey", tmp / "game", {}).empty());
}

// The first CD's image, then the second's added.
void testFromImages(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "one");
    std::filesystem::create_directories(tmp / "two");
    test::writeFile(
        tmp / "one/disc.iso",
        test::makeIsoImage({{"CONTENT/MEDIADB.DBB", {1}}, {"CONTENT/MEDIA/GATE.TXT", {2}}, {"SETUP.EXE", installer()}},
                           "KEY1"));
    test::writeFile(tmp / "two/disc.iso", test::makeIsoImage({{"CONTENT/MEDIA/SHIP.TXT", {3}}}, "KEY2"));
    const MetaEngine *engine = findEngine("ishell");
    std::vector<ImportPlan> plans = engine->planImport(tmp / "one");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.incomplete.find("CD 2") != std::string::npos && !plan.addFolderLabel.empty());
    std::string message;
    CHECK(!engine->addToImport(plan, tmp / "nothing", message) && !message.empty());
    CHECK(engine->addToImport(plan, tmp / "two", message) && plan.incomplete.empty());
    CHECK(fileOf(plan, "CONTENT/MEDIA/SHIP.TXT") && fileOf(plan, kProgram));
    CHECK(!engine->addToImport(plan, tmp / "two", message));
    // The other way round.
    plans = engine->planImport(tmp / "two");
    CHECK(plans.size() == 1 && plans[0].incomplete.find("CD 1") != std::string::npos);
}

// An install has the program, and little of the rest: not played as it is.
void testFromInstall(const std::filesystem::path &tmp) {
    touch(tmp / kProgram);
    touch(tmp / "Content/MEDIADB.DBB");
    touch(tmp / "irunin.dat");
    const MetaEngine *engine = findEngine("ishell");
    CHECK(engine->missingParts("crystalkey", tmp, {}).find("both") != std::string::npos);
    const std::vector<ImportPlan> plans = engine->planImport(tmp);
    CHECK(plans.size() == 1 && plans[0].files.size() == 2 && !plans[0].incomplete.empty());
    touch(tmp / "Content/Media/gate.txt");
    CHECK(engine->missingParts("crystalkey", tmp, {}).find("CD 2") != std::string::npos);
}

void testNoGame(const std::filesystem::path &tmp) {
    touch(tmp / "Content/other.txt");
    CHECK(findEngine("ishell")->planImport(tmp).empty());
}

void testLeftovers() {
    CHECK(skippedByImport("QuickTimeInstaller/QuickTime403/QuickTimeInstaller.exe"));
    CHECK(skippedByImport("SETUP.EXE") && skippedByImport("irunin.ini") && skippedByImport("disk2cd"));
    CHECK(skippedByImport("Plugins/Icon[013]") && skippedByImport("Icon\r"));
    CHECK(!skippedByImport("Applic.run") && !skippedByImport("Content/Media/icon.pct"));
}

} // namespace

static const reluva::test::Suite kSuite("ishell.unit.import",
                                        {
                                            {"from the CDs", testFromCds},
                                            {"from images", testFromImages},
                                            {"from an install", testFromInstall},
                                            {"no game", testNoGame},
                                            {"leftovers", [](const std::filesystem::path &) { testLeftovers(); }},
                                        });

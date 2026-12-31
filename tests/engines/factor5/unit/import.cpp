// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5's unit tests: importing Rogue Squadron 3D from a copy or an
// image of its CD, or from an install.
//
//   reluva-tests factor5.unit.import

#include "engines/factor5/detection.h"
#include "engines/factor5/import.h"

#include "tests/engines/factor5/fixtures.h"
#include "tests/support/test.h"

#include <iterator>
#include <map>
#include <set>

using namespace reluva;
using namespace reluva::factor5;
using namespace reluva::factor5::testing;

namespace {

namespace stdfs = std::filesystem;

// What an import of the CD holds, and the file on the CD each is.
const std::vector<std::pair<std::string, std::string>> kImported = {
    {"Rogue Squadron.EXE", "ROGUE/ROGUE SQUADRON.EXE"},
    {"IFORCE2.DLL", "ROGUE/IFORCE2.DLL"},
    {"BUNDLE.000", "ROGUE/BUNDLE.000"},
    {"BUNDLE.001", "ROGUE/BUNDLE.001"},
    {"BUNDLE.002", "ROGUE/BUNDLE.002"},
    {"BUNDLE.003", "ROGUE/BUNDLE.003"},
    {"DATA/OUT/DATA.HDR", "ROGUE/DATA/OUT/DATA.HDR"},
    {"DATA/OUT/DATA.DAT", "ROGUE/DATA/OUT/DATA.DAT"},
    {"ROGUE/DATA/BUNDLE.000", "ROGUE/DATA/BUNDLE.000"},
    {"ROGUE/DATA/BUNDLE.001", "ROGUE/DATA/BUNDLE.001"},
    {"ROGUE.EXE", "ROGUE.EXE"},
    {"README.TXT", "INSTALL/README.TXT"},
    {"License.txt", "INSTALL/LICENSE.TXT"},
    {"ROGUE.DOC", "INSTALL/ROGUE.DOC"},
};

std::vector<uint8_t> bytesOf(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Imports from the CD at `source`, and checks what's made.
void checkImport(const stdfs::path &source, const stdfs::path &install) {
    std::vector<ImportPlan> plans = planImport(source);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "rogue");
    CHECK(plan.incomplete.empty() && plan.addFolderLabel.empty() && plan.addPatchLabel.empty());
    std::string message;
    CHECK(!addToImport(plan, source, message) && message == "the CD's files are being copied already");

    std::set<std::string> names;
    for (const ImportPlan::File &f : plan.files)
        names.insert(f.to);
    CHECK(names.size() == kImported.size() && plan.files.size() == kImported.size());
    CHECK(!runImport(plan, install, nullptr));
    std::map<std::string, std::vector<uint8_t>> onCd;
    for (const test::IsoEntry &f : cdFiles())
        onCd[f.path] = f.data;
    for (const auto &[to, from] : kImported)
        if (bytesOf(install / to) != onCd.at(from))
            test::fail(to + " isn't the CD's " + from);
    CHECK(detectGames(install).size() == 1);
    CHECK(findCdData(install, {}) == install / "ROGUE" / "DATA");
}

void testCopy(const stdfs::path &tmp) {
    writeFiles(tmp / "disc", cdFiles());
    checkImport(tmp / "disc", tmp / "imported");
}

// Some systems show a CD's names with their versions.
void testVersions(const stdfs::path &tmp) {
    auto files = cdFiles();
    for (test::IsoEntry &f : files)
        f.path += ";1";
    writeFiles(tmp / "disc", files);
    checkImport(tmp / "disc", tmp / "imported");
    writeFiles(tmp / "games" / "rogue", installFiles());
    writeFiles(tmp / "games" / "disc", files);
    const auto plans = planImport(tmp / "games" / "rogue");
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].files.size() == installFiles().size() + 2);
}

// The image chosen itself, or the folder it's in, with other things there.
void testImage(const stdfs::path &tmp) {
    writeImage(tmp / "discs" / "b.iso", cdFiles());
    writeImage(tmp / "discs" / "a.iso", {entry("OTHER/GAME.EXE")});
    writeFiles(tmp / "discs" / "Install", installFiles());
    checkImport(tmp / "discs" / "b.iso", tmp / "image");
    checkImport(tmp / "discs", tmp / "folder");
}

// An install without the CD's files, as Discs Needed hands it over: copied
// with what the player has saved, and the CD's files added.
void testInstall(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "games" / "rogue";
    auto files = installFiles();
    files.push_back(entry("PlayerProfiles/WEDGE.PLR"));
    writeFiles(install, files);
    auto plans = planImport(install);
    CHECK(plans.size() == 1 && plans[0].files.size() == files.size());
    if (plans.empty())
        return;
    CHECK(!plans[0].incomplete.empty() && plans[0].addFolderLabel == "Add Disc...");

    std::string message;
    CHECK(!addToImport(plans[0], tmp / "nothing", message));
    CHECK(message == "not Rogue Squadron 3D's CD, nor a copy of it or its image");
    CHECK(!addToImport(plans[0], install, message));
    writeImage(tmp / "disc.iso", cdFiles());
    CHECK(addToImport(plans[0], tmp / "disc.iso", message));
    CHECK(plans[0].incomplete.empty() && plans[0].addFolderLabel.empty());
    CHECK(plans[0].files.size() == files.size() + 2);
    CHECK(!runImport(plans[0], tmp / "imported", nullptr));
    CHECK(findCdData(tmp / "imported", {}) == tmp / "imported" / "ROGUE" / "DATA");
    CHECK(stdfs::exists(tmp / "imported" / "PlayerProfiles" / "WEDGE.PLR"));

    // The CD's copy beside the install is found by itself, and so is its image among the install's files.
    writeFiles(tmp / "games" / "disc", cdFiles());
    plans = planImport(install);
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].files.size() == files.size() + 2);
    stdfs::remove_all(tmp / "games" / "disc");
    writeImage(install / "disc.iso", cdFiles());
    plans = planImport(install);
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].files.size() == files.size() + 3);
}

// A copy of the CD's ROGUE folder has everything, in its own places.
void testRogueFolder(const stdfs::path &tmp) {
    writeFiles(tmp / "cd", cdFiles());
    const auto plans = planImport(tmp / "cd" / "ROGUE");
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].files.size() == 10);
}

void testNotTheGame(const stdfs::path &tmp) {
    CHECK(planImport(tmp / "nothing").empty());
    writeFiles(tmp / "other", {entry("ROGUE.EXE"), entry("DATA/GAME.DAT")});
    CHECK(planImport(tmp / "other").empty());
    // The two bundles without the game.
    writeFiles(tmp / "half", {bundle("ROGUE/DATA/BUNDLE.000"), bundle("ROGUE/DATA/BUNDLE.001")});
    CHECK(planImport(tmp / "half").empty());
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.import", {
                                                                   {"a copy of the CD", testCopy},
                                                                   {"names with versions", testVersions},
                                                                   {"an image of the CD", testImage},
                                                                   {"an install", testInstall},
                                                                   {"the CD's ROGUE folder", testRogueFolder},
                                                                   {"not the game", testNotTheGame},
                                                               });

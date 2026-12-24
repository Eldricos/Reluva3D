// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: importing X-Wing Alliance from copies or images of
// its CDs.
//
//   reluva-tests xwing.unit.import

#include "engines/xwing/detection.h"
#include "engines/xwing/import.h"

#include "tests/engines/xwing/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <iterator>
#include <set>

using namespace reluva;
using namespace reluva::xwing;
using namespace reluva::xwing::testing;

namespace {

namespace stdfs = std::filesystem;

// What an import of both CDs holds, and the file on the CD each is.
const std::vector<std::pair<std::string, std::string>> kImported = {
    {"XWINGALLIANCE.EXE", "ALLIANCE/XWINGALLIANCE.EXE"},
    {"TGSMUSH.DLL", "ALLIANCE/TGSMUSH.DLL"},
    {"DISK1.ID", "ALLIANCE/DISK1.ID"},
    {"MOVIES/POD.SNM", "ALLIANCE/MOVIES/POD.SNM"},
    {"MUSIC/FULL/A.IMC", "ALLIANCE/MUSIC/FULL/A.IMC"},
    {"FLIGHTMODELS/XWING.OPT", "FLIGHTMODELS/XWING.OPT"},
    {"MISSIONS/MISSION.LST", "MISSIONS/MISSION.LST"},
    {"RESDATA/PLANET.DAT", "RESDATA/PLANET.DAT"},
    {"README.TXT", "INSTALL/README.TXT"},
    {"cd1/DISK1.ID", "DISK1.ID"},
    {"cd1/MOVIES/LOGOFINAL.SNM", "MOVIES/LOGOFINAL.SNM"},
    {"cd1/MOVIES/PROLOGUE.SNM", "MOVIES/PROLOGUE.SNM"},
    {"cd1/WAVE/FRONTEND/N000001.WAV", "WAVE/FRONTEND/N000001.WAV"},
    {"cd2/DISK2.ID", "DISK2.ID"},
    {"cd2/MOVIES/LOGOFINAL.SNM", "MOVIES/LOGOFINAL.SNM"},
    {"cd2/MOVIES/BATTLE1.SNM", "MOVIES/BATTLE1.SNM"},
    {"cd2/WAVE/FRONTEND/N000001.WAV", "WAVE/FRONTEND/N000001.WAV"},
};

// Imports from CD 1 and CD 2 as given, and checks what's made.
void checkImport(const stdfs::path &cd1, const stdfs::path &cd2, const stdfs::path &install) {
    std::vector<ImportPlan> plans = planImport(cd1);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.game.gameId == "xwa" && plan.notes.empty());
    CHECK(plan.incomplete.find("CD 2") != std::string::npos);

    std::string message;
    CHECK(!addToImport(plan, cd1, message) && message == "CD 1 is being copied already");
    CHECK(addToImport(plan, cd2, message));
    CHECK(plan.incomplete.empty());
    CHECK(!addToImport(plan, cd2, message) && message == "CD 2 is being copied already");

    std::set<std::string> names;
    for (const ImportPlan::File &f : plan.files)
        names.insert(f.to);
    CHECK(names.size() == kImported.size() && plan.files.size() == kImported.size());
    CHECK(!runImport(plan, install, nullptr));
    for (const auto &[to, onCd] : kImported) {
        std::ifstream in(install / to, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(in), {}) != onCd)
            test::fail(to + " isn't " + onCd);
    }
    CHECK(detectGames(install).size() == 1);
    CHECK(missingDiscs(findCds(install, {})).empty());
}

void testCopies(const stdfs::path &tmp) {
    writeFiles(tmp / "Disc 1", cdFiles(1));
    writeFiles(tmp / "Disc 2", cdFiles(2));
    checkImport(tmp / "Disc 1", tmp / "Disc 2", tmp / "imported");
}

// A folder with both images gives both CDs at once.
void testImagesFolder(const stdfs::path &tmp) {
    writeImage(tmp / "a.iso", cdFiles(2), "XWA_DISK_2");
    writeImage(tmp / "b.iso", cdFiles(1), "XWA__DISK_1");
    const auto plans = planImport(tmp);
    CHECK(plans.size() == 1 && plans[0].files.size() == kImported.size());
    CHECK(plans.size() == 1 && plans[0].incomplete.empty() && plans[0].addFolderLabel.empty());

    // CD 1 from elsewhere: the folder adds its CD 2.
    writeFiles(tmp / "Disc 1", cdFiles(1));
    auto fromCopy = planImport(tmp / "Disc 1");
    std::string message;
    CHECK(fromCopy.size() == 1 && addToImport(fromCopy[0], tmp, message) && fromCopy[0].incomplete.empty());
}

// Both images in one folder: each is chosen by its own name.
void testImages(const stdfs::path &tmp) {
    writeImage(tmp / "discs" / "a.iso", cdFiles(1), "XWA__DISK_1");
    writeImage(tmp / "discs" / "b.iso", cdFiles(2), "XWA_DISK_2");
    checkImport(tmp / "discs" / "a.iso", tmp / "discs" / "b.iso", tmp / "imported");
}

// An install without its CDs, as Discs Needed hands it over: copied, each
// CD added in turn.
void testInstall(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "games" / "xwa";
    writeFiles(install, {entry("XWINGALLIANCE.EXE"), entry("TGSMUSH.DLL"), entry("MOVIES/POD.SNM")});
    auto plans = planImport(install);
    CHECK(plans.size() == 1 && plans[0].files.size() == 3);
    if (plans.empty())
        return;
    CHECK(plans[0].incomplete.find("CD 1 for the prologue and CD 2") != std::string::npos);
    writeFiles(tmp / "a", cdFiles(1));
    writeFiles(tmp / "b", cdFiles(2));
    std::string message;
    CHECK(addToImport(plans[0], tmp / "b", message));
    CHECK(plans[0].incomplete.find("CD 1") != std::string::npos &&
          plans[0].incomplete.find("CD 2") == std::string::npos);
    CHECK(addToImport(plans[0], tmp / "a", message) && plans[0].incomplete.empty());

    // One beside the install is found by itself.
    writeFiles(tmp / "games" / "disc", cdFiles(1));
    plans = planImport(install);
    CHECK(plans.size() == 1 && plans[0].incomplete.find("CD 1") == std::string::npos);
}

void testNotCd1(const stdfs::path &tmp) {
    writeFiles(tmp / "Disc 2", cdFiles(2));
    CHECK(planImport(tmp / "Disc 2").empty());
    CHECK(planImport(tmp / "nothing").empty());

    // A copy without the ships says so.
    auto files = cdFiles(1);
    files.erase(std::remove_if(files.begin(), files.end(),
                               [](const test::IsoEntry &f) { return f.path == "FLIGHTMODELS/XWING.OPT"; }),
                files.end());
    writeFiles(tmp / "Disc 1", files);
    auto plans = planImport(tmp / "Disc 1");
    CHECK(plans.size() == 1 && plans[0].notes.size() == 1 &&
          plans[0].notes[0].find("FLIGHTMODELS") != std::string::npos);
    std::string message;
    CHECK(!plans.empty() && !addToImport(plans[0], tmp / "nothing", message));
    CHECK(message == "not one of X-Wing Alliance's CDs, nor a copy of one");
}

} // namespace

static const reluva::test::Suite kSuite("xwing.unit.import", {
                                                                 {"copies of the CDs", testCopies},
                                                                 {"images of the CDs", testImages},
                                                                 {"a folder of images", testImagesFolder},
                                                                 {"an install", testInstall},
                                                                 {"not CD 1", testNotCd1},
                                                             });

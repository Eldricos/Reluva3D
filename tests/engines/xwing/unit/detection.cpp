// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing's unit tests: recognising an install, and telling its CDs apart
// and finding them.
//
//   reluva-tests xwing.unit.detection

#include "engines/registry.h"
#include "engines/xwing/detection.h"

#include "tests/engines/xwing/bytes.h"
#include "tests/engines/xwing/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;
using namespace reluva::xwing;
using namespace reluva::xwing::testing;

namespace {

namespace stdfs = std::filesystem;

void makeInstall(const stdfs::path &dir) {
    writeFiles(dir, {entry("XwingAlliance.exe"), entry("tgsmush.dll"), entry("DISK1.ID")});
}

void testInstall(const stdfs::path &tmp) {
    stdfs::create_directories(tmp / "empty");
    CHECK(xwing::detectGames(tmp / "empty").empty());
    makeInstall(tmp / "install");
    const auto found = xwing::detectGames(tmp / "install");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    CHECK(found[0].engineId == "xwing" && found[0].gameId == "xwa");
    CHECK(found[0].description == "Star Wars: X-Wing Alliance (unknown release)");
    const MetaEngine *engine = findEngine("xwing");
    CHECK(engine && engine->titleInfo("xwa", tmp / "install").version.empty());
}

void testVerify(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "install";
    makeInstall(install);
    const auto text = [](const std::string &path, const std::string &contents) {
        return test::IsoEntry{path, std::vector<uint8_t>(contents.begin(), contents.end())};
    };
    // A picture of one pixel, and a sound of none.
    const Bytes picture =
        Bytes().u32({1, 0, 0, 0, 1, 1, 0, 0, 0}).u32({1, 1, 0, 1, 0, 0, 1, 1, 0}).zeros(0x800).u8({1});
    const Bytes sound = Bytes().text("RIFF").u32({4}).text("WAVE");
    writeFiles(install, {text("FLIGHTMODELS/SPACECRAFT0.LST", "FlightModels\\ModStrikeCruiser.opt\r\n"),
                         text("FLIGHTMODELS/EQUIPMENT0.LST", ""),
                         text("RESDATA.TXT", ""),
                         text("MISSIONS/MISSION.LST", "//\r\n!A!B\r\n0\r\n"),
                         text("MELEE/MISSION.LST", ""),
                         {"FRONTRES/A.CBM", picture.data},
                         {"FRONTRES/B.CBM", picture.data},
                         {"cd1/WAVE/C.WAV", sound.data}});
    test::checkVerifyGameFiles("xwing", "xwa", install, "TGSMUSH.DLL", "FRONTRES/A.CBM", "FRONTRES/B.CBM");
    // What a list names, and a file cut short on a CD's copy.
    writeFiles(install, {text("MISSIONS/MISSION.LST", "0\r\n* 1B0M1FW.tie\r\n"), //
                         text("RESDATA.TXT", "Resdata\\Planet.dat\r\n"),
                         {"cd1/WAVE/C.WAV", cut(sound, 11)}});
    writeFiles(install / "cd1", cdFiles(1));
    const Error err = findEngine("xwing")->verifyGameFiles("xwa", install);
    for (const char *problem : {"MISSIONS/1B0M1FW.tie is missing", "Resdata/Planet.dat is missing",
                                "cd1/WAVE/C.WAV: not a sound", "cd1/MOVIES/PROLOGUE.SNM: not a movie"})
        CHECK(err.message.find(problem) != std::string::npos);
    CHECK(err.message.find("ModStrikeCruiser") == std::string::npos);
}

// An install's own DISK1.ID doesn't make it CD 1.
void testCdNumber(const stdfs::path &tmp) {
    writeFiles(tmp / "a", cdFiles(1));
    writeFiles(tmp / "b", cdFiles(2));
    makeInstall(tmp / "install");
    CHECK(cdNumber(folderLookup(tmp / "a")) == 1);
    CHECK(cdNumber(folderLookup(tmp / "b")) == 2);
    CHECK(cdNumber(folderLookup(tmp / "install")) == 0);
    CHECK(cdNumber(folderLookup(tmp / "nothing")) == 0);
}

void testFindCds(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "games" / "xwa";
    makeInstall(install);
    CHECK(missingDiscs(findCds(install, {})).find("Copies of CD 1 and CD 2") != std::string::npos);

    // Beside the install, then in it, which comes first.
    writeFiles(tmp / "games" / "Disc 1", cdFiles(1));
    auto cds = findCds(install, {});
    CHECK(stdfs::equivalent(cds[0], tmp / "games" / "Disc 1") && cds[1].empty());
    CHECK(missingDiscs(cds).find("A copy of CD 2 isn't") != std::string::npos);
    writeFiles(install / "cd1", cdFiles(1));
    writeFiles(install / "cd2", cdFiles(2));
    cds = findCds(install, {});
    CHECK(cds[0] == install / "cd1" && cds[1] == install / "cd2");
    CHECK(missingDiscs(cds).empty());

    // A setting comes before either; one naming something else leaves the CD out.
    cds = findCds(install, {{"cd1path", (tmp / "games" / "Disc 1").string()}, {"cd2path", "cd1"}});
    CHECK(cds[0] == tmp / "games" / "Disc 1" && cds[1].empty());

    const MetaEngine *engine = findEngine("xwing");
    CHECK(engine && engine->missingParts("xwa", install, {}).empty());
    CHECK(engine && !engine->missingParts("xwa", install, {{"cd2path", "cd1"}}).empty());
}

} // namespace

static const reluva::test::Suite kSuite("xwing.unit.detection", {
                                                                    {"install", testInstall},
                                                                    {"verify game files", testVerify},
                                                                    {"CD numbers", testCdNumber},
                                                                    {"finding the CDs", testFindCds},
                                                                });

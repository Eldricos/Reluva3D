// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5's unit tests: recognising an install, checking its files, and
// finding the CD's.
//
//   reluva-tests factor5.unit.detection

#include "engines/factor5/detection.h"
#include "engines/factor5/verify.h"
#include "engines/registry.h"

#include "tests/engines/factor5/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;
using namespace reluva::factor5;
using namespace reluva::factor5::testing;

namespace {

namespace stdfs = std::filesystem;

void testInstall(const stdfs::path &tmp) {
    stdfs::create_directories(tmp / "empty");
    CHECK(factor5::detectGames(tmp / "empty").empty());
    writeFiles(tmp / "install", installFiles());
    const auto found = factor5::detectGames(tmp / "install");
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    CHECK(found[0].engineId == "factor5" && found[0].gameId == "rogue");
    CHECK(found[0].description == "Star Wars: Rogue Squadron 3D (unknown release)");
    const MetaEngine *engine = findEngine("factor5");
    CHECK(engine && engine->titleInfo("rogue", tmp / "install").version.empty());

    // The CD isn't a folder to run from, though its ROGUE folder is.
    writeFiles(tmp / "cd", cdFiles());
    CHECK(factor5::detectGames(tmp / "cd").empty());
    CHECK(factor5::detectCd(folderLookup(tmp / "cd")).size() == 1);
    CHECK(factor5::detectGames(tmp / "cd" / "ROGUE").size() == 1);
}

void testVerify(const stdfs::path &tmp) {
    writeFiles(tmp / "install", installFiles());
    test::checkVerifyGameFiles("factor5", "rogue", tmp / "install", "BUNDLE.003", "BUNDLE.001", "BUNDLE.000");
}

// A file a byte short or long doesn't have the size it gives itself.
void testDamage(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "install";
    const auto problem = [&] { return verifyFiles(install, dataChecks(install)).message; };
    auto files = installFiles();
    files.push_back(bundle("ROGUE/DATA/BUNDLE.001"));
    writeFiles(install, files);
    CHECK(problem().empty());
    for (const char *name : {"BUNDLE.002", "ROGUE/DATA/BUNDLE.001", "DATA/OUT/DATA.DAT", "DATA/OUT/DATA.HDR"}) {
        const auto size = stdfs::file_size(install / name);
        stdfs::resize_file(install / name, size - 1);
        CHECK(problem().find(std::string(name) + ": is cut short or damaged") != std::string::npos);
        stdfs::resize_file(install / name, size + 1);
        CHECK(problem().find(std::string(name) + ": is cut short or damaged") != std::string::npos);
        writeFiles(install, files);
    }
    // A list of sections that fits itself, but not the data.
    stdfs::resize_file(install / "DATA/OUT/DATA.HDR", 32);
    CHECK(problem().find("DATA/OUT/DATA.DAT: is cut short or damaged") != std::string::npos);
    stdfs::resize_file(install / "DATA/OUT/DATA.HDR", 0);
    CHECK(problem().find("DATA/OUT/DATA.HDR: is cut short or damaged") != std::string::npos);
}

void testFindCdData(const stdfs::path &tmp) {
    const stdfs::path install = tmp / "games" / "rogue";
    writeFiles(install, installFiles());
    const MetaEngine *engine = findEngine("factor5");
    if (!engine)
        return test::fail("factor5 isn't registered");
    CHECK(findCdData(install, {}).empty() && !engine->missingParts("rogue", install, {}).empty());
    // One of the two isn't enough.
    writeFiles(install, {bundle("ROGUE/DATA/BUNDLE.000")});
    CHECK(findCdData(install, {}).empty());
    stdfs::remove_all(install / "ROGUE");

    // Beside the install, in a folder in it, then in the install itself: the last found comes first.
    const std::vector<test::IsoEntry> kept = {bundle("ROGUE/DATA/BUNDLE.000"), bundle("ROGUE/DATA/BUNDLE.001")};
    for (const stdfs::path &cd : {tmp / "games" / "disc", install / "disc", install}) {
        writeFiles(cd, kept);
        const stdfs::path found = findCdData(install, {});
        CHECK(!found.empty() && stdfs::equivalent(found, cd / "ROGUE" / "DATA"));
        CHECK(engine->missingParts("rogue", install, {}).empty());
    }

    // A setting comes before any; one naming something else finds nothing.
    const stdfs::path set = findCdData(install, {{"cdpath", (tmp / "games" / "disc").string()}});
    CHECK(!set.empty() && stdfs::equivalent(set, tmp / "games" / "disc" / "ROGUE" / "DATA"));
    CHECK(!findCdData(install, {{"cdpath", "disc"}}).empty());
    CHECK(findCdData(install, {{"cdpath", "nothing"}}).empty());
    CHECK(!engine->missingParts("rogue", install, {{"cdpath", "nothing"}}).empty());

    // A copy of the CD's ROGUE folder has them in its own DATA.
    writeFiles(tmp / "cd", cdFiles());
    const stdfs::path copy = findCdData(tmp / "cd" / "ROGUE", {});
    CHECK(!copy.empty() && stdfs::equivalent(copy, tmp / "cd" / "ROGUE" / "DATA"));
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.detection", {
                                                                      {"install", testInstall},
                                                                      {"verify game files", testVerify},
                                                                      {"damaged data", testDamage},
                                                                      {"finding the CD's files", testFindCdData},
                                                                  });

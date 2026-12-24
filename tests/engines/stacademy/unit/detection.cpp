// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Starfleet Academy's unit tests: recognising the game, the CDs it needs,
// and Verify Game Files.
//
//   reluva-tests stacademy.unit.detection

#include "engines/registry.h"

#include "tests/engines/stacademy/fixtures.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <set>

using namespace reluva;
namespace made = reluva::stacademy::test;

namespace {

namespace stdfs = std::filesystem;

void testEmptyFolder(const stdfs::path &tmp) {
    const MetaEngine *engine = findEngine("stacademy");
    CHECK(engine && engine->detect(tmp).empty());
}

// A release not in the table is found by its files' names, in any case.
void testUnknownRelease(const stdfs::path &tmp) {
    made::write(tmp, {{"SFA.EXE", "a"}, {"Data.dat", "b"}, {"MUSIC.DAT", "c"}});
    const std::vector<DetectedGame> found = stacademy::detectGame("stacademy", tmp);
    CHECK(found.size() == 1 && found[0].gameId == "stacademy");
    CHECK(found.size() == 1 && found[0].description == "Star Trek: Starfleet Academy (unknown release)");
    CHECK(!stacademy::isKnownRelease(tmp));
}

// CD 1 has the game under the installer's names: it's imported, not run from.
void testDiscRoot(const stdfs::path &tmp) {
    made::write(tmp, made::discFiles(1));
    CHECK(stacademy::detectGame("stacademy", tmp).empty());
}

// The CDs are told apart by their folders, so none can be on two.
void testDiscFolders(const stdfs::path &) {
    std::set<std::string> seen;
    for (int disc = 1; disc <= stacademy::kDiscCount; ++disc)
        for (const stacademy::DiscFolder &folder : stacademy::discFolders(disc))
            CHECK(seen.insert(folder.path).second);
}

void testMissingParts(const stdfs::path &tmp) {
    made::write(tmp, made::installFiles());
    CHECK(stacademy::missingParts(tmp).find("CDs 1, 2, 3, 4 and 5 aren't") != std::string::npos);
    made::writeWholeGame(tmp);
    CHECK(stacademy::missingParts(tmp).empty());
    stdfs::remove_all(tmp / "cd3" / "SOUNDS" / "M14");
    CHECK(stacademy::missingParts(tmp).find("CD 3 isn't") != std::string::npos);
    // CD 2's files under another's folder aren't CD 4.
    stdfs::remove_all(tmp / "cd4");
    made::write(tmp / "cd4", made::discFiles(2));
    CHECK(stacademy::missingParts(tmp).find("CDs 3 and 4 aren't") != std::string::npos);
}

void testVerify(const stdfs::path &tmp) {
    made::writeWholeGame(tmp);
    reluva::test::checkVerifyGameFiles("stacademy", "stacademy", tmp, "music.dat", "cd2/MOVIES/M05/ONE.MVE",
                                       "cd2/MOVIES/M06");
}

void testVerifyFolder(const stdfs::path &tmp) {
    made::writeWholeGame(tmp);
    stdfs::remove_all(tmp / "cd5" / "SOUNDS" / "M29");
    stdfs::remove_all(tmp / "movies");
    const Error err = stacademy::verifyGameFiles(tmp);
    CHECK(err);
    CHECK(err.message.find("cd5/SOUNDS/M29 is missing") != std::string::npos);
    CHECK(err.message.find("movies/grs is missing") != std::string::npos);
    CHECK(err.message.find("M28") == std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.unit.detection", {
                                                                        {"empty folder", testEmptyFolder},
                                                                        {"unknown release", testUnknownRelease},
                                                                        {"CD root", testDiscRoot},
                                                                        {"CD folders", testDiscFolders},
                                                                        {"discs needed", testMissingParts},
                                                                        {"verify", testVerify},
                                                                        {"verify folders", testVerifyFolder},
                                                                    });

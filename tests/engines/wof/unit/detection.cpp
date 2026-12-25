// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune in the launcher: finding it and checking its files.

#include "engines/registry.h"
#include "tests/engines/wof/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("wof");
}

void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    test::makeWof(tmp / "game");
    const auto found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "wof" && found[0].platform == "dos");
    CHECK(found.size() == 1 && found[0].description == "Wheel of Fortune (unknown release)");
    // The language is known only for a release that's listed, and the name even without the files.
    CHECK(engine().titleInfo("wof", tmp / "game").language.empty());
    CHECK(engine().titleInfo("wof", tmp / "none").name == "Wheel of Fortune");
    CHECK(engine().titleInfo("other", tmp / "game").name.empty());
    // The champions, and what isn't the game's, make no difference.
    for (const char *name : {"CLIST.DAT", "START.BAT"})
        std::ofstream(tmp / "game" / name) << "x";
    CHECK(engine().detect(tmp / "game").size() == 1);
}

// MENU.EXE and the like are common names: it takes all six files.
void testEveryFileNeeded(const std::filesystem::path &tmp) {
    for (const char *name : {"MENU.EXE", "WHEELS.DAT", "VALUES.DAT", "GIRL.DAT", "CHAMPS.DAT", "ANSWERS.DAT"}) {
        test::makeWof(tmp / name);
        std::filesystem::remove(tmp / name / name);
        CHECK(engine().detect(tmp / name).empty());
    }
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeWof(tmp / "game");
    test::checkVerifyGameFiles("wof", "wof", tmp / "game", "GIRL.DAT", "MENU.EXE", "WHEELS.DAT");
    // A puzzle file has to hold as many puzzles as it says.
    test::makeWof(tmp / "puzzles");
    std::filesystem::resize_file(tmp / "puzzles" / "ANSWERS.DAT", 200 + 7 * 52);
    const Error cut = engine().verifyGameFiles("wof", tmp / "puzzles");
    CHECK(cut && cut.message.find("ANSWERS.DAT") != std::string::npos);
    std::filesystem::resize_file(tmp / "puzzles" / "ANSWERS.DAT", 1);
    CHECK(engine().verifyGameFiles("wof", tmp / "puzzles"));
    // As many, but one with a letter the board can't show.
    test::Bytes puzzles = test::wofPuzzles();
    puzzles[300] ^= 0x80;
    test::writeBytes(tmp / "puzzles" / "ANSWERS.DAT", puzzles);
    const Error damaged = engine().verifyGameFiles("wof", tmp / "puzzles");
    CHECK(damaged && damaged.message.find("damaged puzzle") != std::string::npos);
}

// The game runs from any folder, so there's nothing to import.
void testNoImport(const std::filesystem::path &tmp) {
    test::makeWof(tmp / "game");
    CHECK(engine().planImport(tmp / "game").empty());
}

} // namespace

static const test::Suite kSuite("wof.unit.detection", {{"detection", testDetection},
                                                       {"every file needed", testEveryFileNeeded},
                                                       {"verify game files", testVerify},
                                                       {"no import", testNoImport}});

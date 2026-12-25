// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Family Feud in the launcher: finding it and checking its files.

#include "engines/registry.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("familyfeud");
}

void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    for (const bool played : {false, true}) {
        const std::filesystem::path dir = tmp / (played ? "played" : "new");
        test::makeFamilyFeud(dir, played);
        const auto found = engine().detect(dir);
        CHECK(found.size() == 1 && found[0].gameId == "familyfeud" && found[0].platform == "dos");
        CHECK(found.size() == 1 && found[0].description == "Family Feud (unknown release)");
    }
    // Its language is known only for a release that's listed.
    const GameTitleInfo title = engine().titleInfo("familyfeud", tmp / "new");
    CHECK(title.name == "Family Feud" && title.version.empty() && title.language.empty());
}

// Many DOS disks have a menu.exe: on its own it isn't the game.
void testOtherMenu(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "menu.exe", std::ios::binary) << "MZ made up";
    CHECK(engine().detect(tmp).empty());
}

// DOS keeps names in capitals; copying them off a disk may not.
void testCapitals(const std::filesystem::path &tmp) {
    for (const char *name : {"MENU.EXE", "LOGO.CUT", "BOARD.CUT", "MONO.ESI", "QS1.FF", "FQ1.FF"})
        std::ofstream(tmp / name, std::ios::binary) << "MZ made up";
    CHECK(engine().detect(tmp).size() == 1);
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeFamilyFeud(tmp / "game");
    test::checkVerifyGameFiles("familyfeud", "familyfeud", tmp / "game", "qs46.ff", "menu.exe", "qs45.ff");
    test::makeFamilyFeud(tmp / "other");
    test::checkVerifyGameFiles("familyfeud", "familyfeud", tmp / "other", "fq30.ff", "menu.exe", "logo.cut");
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.detection", {{"detection", testDetection},
                                                              {"another menu.exe", testOtherMenu},
                                                              {"names in capitals", testCapitals},
                                                              {"verify game files", testVerify}});

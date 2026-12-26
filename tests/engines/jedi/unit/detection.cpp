// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dark Forces in the launcher: finding it and checking its files.

#include "engines/registry.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("jedi");
}

// The scene players add to the opening is neither asked for nor minded.
void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    for (const bool film : {false, true}) {
        const std::filesystem::path dir = tmp / (film ? "added" : "plain");
        test::makeDarkForces(dir, film);
        const auto found = engine().detect(dir);
        CHECK(found.size() == 1 && found[0].gameId == "darkforces" && found[0].platform == "dos");
        CHECK(found.size() == 1 && found[0].description == "Star Wars: Dark Forces (unknown release)");
        CHECK(!engine().verifyGameFiles("darkforces", dir));
    }
}

// A made-up program has no known version, and only a known release has a language.
void testTitle(const std::filesystem::path &tmp) {
    test::makeDarkForces(tmp);
    const GameTitleInfo title = engine().titleInfo("darkforces", tmp);
    CHECK(title.name == "Star Wars: Dark Forces" && title.version.empty() && title.language.empty());
    CHECK(engine().titleInfo("another", tmp).name.empty());
}

// The demo's program is DF.EXE, beside archives named as the game's.
void testNotTheGame(const std::filesystem::path &tmp) {
    test::makeDarkForces(tmp);
    std::filesystem::rename(tmp / "DARK.EXE", tmp / "DF.EXE");
    CHECK(engine().detect(tmp).empty());
    CHECK(engine().planImport(tmp).empty());
}

/** The game as its installer's Standard install leaves it: the program, the sounds and what the menus need. */
void makeStandard(const std::filesystem::path &dir) {
    test::makeDarkForces(dir);
    for (const char *name : {"DARK.GOB", "TEXTURES.GOB", "SPRITES.GOB"})
        std::filesystem::remove(dir / name);
    for (const std::string name : test::kDarkForcesFilms)
        if (name != "AGENTMNU" && name != "DFBRIEF" && name != "MENU" && name != "STANDARD")
            std::filesystem::remove(dir / "LFD" / (name + ".LFD"));
}

bool needsParts(const std::filesystem::path &dir) {
    return !engine().missingParts("darkforces", dir, {}).empty();
}
bool lacksContent(const std::filesystem::path &dir) {
    return !engine().missingContent("darkforces", dir).empty();
}

// Without its levels it's known, for the launcher to ask for the CD; without its cut scenes it can be played.
void testStandardInstall(const std::filesystem::path &tmp) {
    test::makeDarkForces(tmp / "full");
    CHECK(!needsParts(tmp / "full") && !lacksContent(tmp / "full"));
    makeStandard(tmp / "standard");
    CHECK(engine().detect(tmp / "standard").size() == 1);
    CHECK(needsParts(tmp / "standard") && !lacksContent(tmp / "standard"));
    std::filesystem::remove(tmp / "full" / "LFD" / "JABBA1.LFD");
    CHECK(!needsParts(tmp / "full") && lacksContent(tmp / "full"));
    std::filesystem::remove(tmp / "full" / "LFD" / "MENU.LFD");
    CHECK(needsParts(tmp / "full"));
}

bool isCopied(const ImportPlan &plan, const std::string &name) {
    return std::ranges::count(plan.files, name, &ImportPlan::File::to) == 1;
}

// The CD has the whole game in its DARK folder; an install made from it joins it.
void testImport(const std::filesystem::path &tmp) {
    const std::filesystem::path cd = tmp / "cd";
    test::makeDarkForces(cd / "DARK");
    test::writeBytes(cd / "CD.ID", test::bytesOf("Dark Forces Version 1"));
    const std::vector<ImportPlan> whole = engine().planImport(cd);
    CHECK(whole.size() == 1 && whole[0].incomplete.empty() && whole[0].files.size() == 50);
    CHECK(whole.size() == 1 && isCopied(whole[0], "DARK.GOB") && isCopied(whole[0], "LFD/LOGO.LFD"));

    makeStandard(tmp / "standard");
    test::writeBytes(tmp / "standard" / "DARKPILO.CFG", test::bytesOf("agents"));
    std::vector<ImportPlan> plans = engine().planImport(tmp / "standard");
    CHECK(plans.size() == 1 && !plans[0].incomplete.empty());
    std::string message;
    std::filesystem::create_directories(tmp / "empty");
    CHECK(!engine().addToImport(plans[0], tmp / "empty", message) && !message.empty());
    CHECK(engine().addToImport(plans[0], cd, message));
    CHECK(plans[0].incomplete.empty() && plans[0].files.size() == 51 && isCopied(plans[0], "DARKPILO.CFG"));
    CHECK(plans[0].game.description == "Star Wars: Dark Forces (unknown release)");
    CHECK(!engine().addToImport(plans[0], cd, message));
}

// DOS keeps names in capitals; copying them off a disk may not.
void testSmallLetters(const std::filesystem::path &tmp) {
    for (const char *name : {"dark.gob", "sounds.gob", "sprites.gob", "textures.gob"})
        test::writeBytes(tmp / name, test::makeGob({}));
    test::writeBytes(tmp / "dark.exe", test::bytesOf("MZ made up"));
    CHECK(engine().detect(tmp).size() == 1);
}

void testVerify(const std::filesystem::path &tmp) {
    for (const auto &[missing, damaged, whole] : {std::tuple{"LFD/MENU.LFD", "SOUNDS.GOB", "DARK.GOB"},
                                                  std::tuple{"LOCAL.MSG", "LFD/LOGO.LFD", "LFD/SWLOGO.LFD"}}) {
        const std::filesystem::path dir = tmp / std::filesystem::path(missing).stem();
        test::makeDarkForces(dir);
        test::checkVerifyGameFiles("jedi", "darkforces", dir, missing, damaged, whole);
    }
}

// An archive that starts as it should and is cut short is told as well.
void testCutShort(const std::filesystem::path &tmp) {
    test::makeDarkForces(tmp);
    for (const auto &[name, whole] : {std::pair{"DARK.GOB", test::makeGob({{"A.TXT", test::bytesOf("a")}})},
                                      std::pair{"LFD/LOGO.LFD", test::makeLfd({{"a.DELT", test::bytesOf("a")}})},
                                      std::pair{"LOCAL.MSG", test::bytesOf("MSG 1.0\nMSGS 1\n0 0: \"A\"\nEND")}}) {
        test::writeBytes(tmp / name, whole);
        CHECK(!engine().verifyGameFiles("darkforces", tmp));
        test::writeBytes(tmp / name, test::Bytes(whole.begin(), whole.end() - 1));
        const Error err = engine().verifyGameFiles("darkforces", tmp);
        CHECK(err && err.message.find(std::string(name) + ": ") != std::string::npos);
        test::writeBytes(tmp / name, whole);
    }
}

} // namespace

static const test::Suite kSuite("jedi.unit.detection", {{"detection", testDetection},
                                                        {"title", testTitle},
                                                        {"not the game", testNotTheGame},
                                                        {"standard install", testStandardInstall},
                                                        {"import", testImport},
                                                        {"names in small letters", testSmallLetters},
                                                        {"verify game files", testVerify},
                                                        {"verify archives cut short", testCutShort}});

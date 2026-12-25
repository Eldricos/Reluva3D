// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dark Forces in the launcher: finding it and checking its files.

#include "engines/registry.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <string>
#include <tuple>
#include <utility>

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

// The demo's program is DF.EXE, beside archives named as the game's; and the
// CD's Standard install has the program without the levels.
void testNotTheGame(const std::filesystem::path &tmp) {
    test::makeDarkForces(tmp / "demo");
    std::filesystem::rename(tmp / "demo" / "DARK.EXE", tmp / "demo" / "DF.EXE");
    CHECK(engine().detect(tmp / "demo").empty());
    test::makeDarkForces(tmp / "standard");
    std::filesystem::remove(tmp / "standard" / "DARK.GOB");
    CHECK(engine().detect(tmp / "standard").empty());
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
                                                        {"names in small letters", testSmallLetters},
                                                        {"verify game files", testVerify},
                                                        {"verify archives cut short", testCutShort}});

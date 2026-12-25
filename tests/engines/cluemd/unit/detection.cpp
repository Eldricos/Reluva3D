// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective in the launcher: finding it, telling it from Clue:
// Murder at Boddy Mansion, and checking its files.

#include "engines/registry.h"
#include "tests/engines/cluemd/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("cluemd");
}

void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    test::makeCluemd(tmp / "game");
    const auto found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "cluemd" && found[0].platform == "dos");
    CHECK(found.size() == 1 && found[0].description == "Clue: Master Detective (unknown release)");
    // Its language is known only for a release that's listed.
    const GameTitleInfo title = engine().titleInfo("cluemd", tmp / "game");
    CHECK(title.name == "Clue: Master Detective" && title.version.empty() && title.language.empty());

    // In lower case, as some systems copy a floppy's names.
    std::filesystem::create_directories(tmp / "lower");
    for (const auto &entry : std::filesystem::directory_iterator(tmp / "game")) {
        std::string name = entry.path().filename().string();
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        std::filesystem::copy_file(entry.path(), tmp / "lower" / name);
    }
    CHECK(engine().detect(tmp / "lower").size() == 1 && !engine().verifyGameFiles("cluemd", tmp / "lower"));

    // The program that only asks for the graphics isn't the game.
    std::filesystem::remove(tmp / "game" / "EGACLUE.EXE");
    CHECK(engine().detect(tmp / "game").empty());
}

// Both games have a CLUE.EXE, and no other engine may take this one's folder.
void testOtherGames(const std::filesystem::path &tmp) {
    test::makeCluemd(tmp / "1989");
    for (const MetaEngine *other : allEngines())
        if (std::string(other->id()) != "cluemd" &&
            (!other->detect(tmp / "1989").empty() || !other->planImport(tmp / "1989").empty()))
            test::fail(std::string(other->id()) + " takes Clue: Master Detective's folder");

    const std::vector<uint8_t> bytes = {'M', 'Z'};
    test::writeFile(tmp / "1998" / "Clue.exe", bytes);
    test::writeFile(tmp / "1998" / "Data" / "Classic" / "clue.lvl", bytes);
    CHECK(engine().detect(tmp / "1998").empty());
    if (const MetaEngine *clue = findEngine("clue"))
        CHECK(clue->detect(tmp / "1998").size() == 1);
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeCluemd(tmp / "game");
    test::checkVerifyGameFiles("cluemd", "cluemd", tmp / "game", "CHARSET", "CARDS.EGA", "SPRITES.EGA");
    test::makeCluemd(tmp / "other");
    test::checkVerifyGameFiles("cluemd", "cluemd", tmp / "other", "TITLE.EGA", "EGACLUE.EXE", "BOARD.EGA");

    test::makeCluemd(tmp / "cga");
    test::checkVerifyGameFiles("cluemd", "cluemd", tmp / "cga", "TITLE.CGA", "CGACLUE.EXE", "CARDS.CGA");

    // The screens and the text are read to their end, whatever the release.
    test::makeCluemd(tmp / "damaged");
    std::filesystem::resize_file(tmp / "damaged" / "DEAD.EGA", 500);
    test::CluemdProgram program = test::cluemdProgram();
    program.file[program.boardAt + 3] = 200; // a way to nowhere
    test::writeFile(tmp / "damaged" / "EGACLUE.EXE", program.file);
    const std::string says = engine().verifyGameFiles("cluemd", tmp / "damaged").message;
    CHECK(says.find("DEAD.EGA: it ends at line 125 of 200") != std::string::npos);
    CHECK(says.find("EGACLUE.EXE: Its board isn't found") != std::string::npos);
    CHECK(says.find("ALIVE.EGA") == std::string::npos);

    // A program shorter than its header says, as a bad floppy's copy is.
    test::makeCluemd(tmp / "short");
    std::filesystem::resize_file(tmp / "short" / "EGACLUE.EXE", 1000);
    const Error err = engine().verifyGameFiles("cluemd", tmp / "short");
    CHECK(err && err.message.find("EGACLUE.EXE: The program is cut short") != std::string::npos);
    CHECK(bool(engine().verifyGameFiles("clue", tmp / "game")));
}

} // namespace

static const test::Suite kSuite("cluemd.unit.detection", {{"detection", testDetection},
                                                          {"other games", testOtherGames},
                                                          {"verify game files", testVerify}});

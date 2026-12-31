// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimFarm in the launcher: finding it, importing it and checking its files.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/simfarm/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("simfarm");
}

void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty() && engine().planImport(tmp).empty());
    test::writeFiles(tmp / "game", test::simfarmFiles());
    const auto found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "simfarm" && found[0].platform == "windows");
    // Its version and language are known only for a release that's listed.
    const GameTitleInfo title = engine().titleInfo("simfarm", tmp / "game");
    CHECK(title.name == "SimFarm" && title.version.empty() && title.language.empty());
    // The archive without its index isn't the game.
    std::filesystem::remove(tmp / "game" / "MEGADATA.IDX");
    CHECK(engine().detect(tmp / "game").empty());
}

// Imports from `source`, and checks that the copy is whole, with `extra`
// more files than an install and none of the CD's own.
void checkImport(const std::filesystem::path &source, const std::filesystem::path &copy, size_t extra, bool cd) {
    const auto plans = engine().planImport(source);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    const ImportPlan &plan = plans[0];
    CHECK(plan.game.engineId == "simfarm" && plan.game.gameId == "simfarm" && plan.incomplete.empty());
    CHECK(plan.files.size() == test::simfarmFiles().size() + extra);
    CHECK(plan.notes.size() == (cd ? 2 : 1));
    CHECK(!runImport(plan, copy, nullptr));
    CHECK(engine().detect(copy).size() == 1 && !engine().verifyGameFiles("simfarm", copy));
}

// An install with a player's own crop and saved game, and what an
// uninstaller and the player left beside them.
void testImportInstall(const std::filesystem::path &tmp) {
    test::writeFiles(tmp / "game", test::simfarmFiles());
    test::writeFiles(tmp / "game", {{"MYFARM.SFM", {1}}, {"CROPS/KIWI.CRP", {2}}, {"DeIsL1.isu", {3}}, {"A.TXT", {4}}});
    checkImport(tmp / "game", tmp / "copy", 2, false);
    CHECK(std::filesystem::exists(tmp / "copy" / "MYFARM.SFM") &&
          std::filesystem::exists(tmp / "copy" / "CROPS" / "KIWI.CRP"));
}

// The CD as a drive or a copy, its own folder for the game, and an image of it.
void testImportCd(const std::filesystem::path &tmp) {
    std::vector<test::IsoEntry> cd = test::simfarmFiles("SIMFARM/");
    for (const test::IsoEntry &extra : test::simfarmCdExtras())
        cd.push_back(extra);
    test::writeFiles(tmp / "cd", cd);
    checkImport(tmp / "cd", tmp / "from-cd", 0, true);
    checkImport(tmp / "cd" / "SIMFARM", tmp / "from-folder", 0, true);

    test::writeFile(tmp / "image" / "simfarm.bin", test::makeIsoImage(cd, "SIMFARM", true));
    test::writeFile(tmp / "image" / "simfarm.cue", test::toBytes("FILE \"simfarm.bin\" BINARY\n  TRACK 01 MODE1/2352\n"
                                                                 "    INDEX 01 00:00:00\n"));
    checkImport(tmp / "image", tmp / "from-image", 0, true);
    CHECK(engine().detect(tmp / "image").empty()); // to import, not to run from
    // Another game's disc.
    test::writeFile(tmp / "other" / "disc.iso", test::makeIsoImage({{"OTHER/GAME.EXE", {1}}}, "OTHER"));
    CHECK(engine().planImport(tmp / "other").empty());
}

void testVerify(const std::filesystem::path &tmp) {
    const auto damaged = [&](const char *folder, const char *missing, const char *spoilt) {
        test::writeFiles(tmp / folder, test::simfarmFiles());
        test::checkVerifyGameFiles("simfarm", "simfarm", tmp / folder, missing, spoilt, "SOUND/WIND.WAV");
    };
    damaged("a", "SCEN3.SSM", "MEGADATA.IDX");
    damaged("b", "SCHEDUAL.HIS", "WSIMFARM.EXE");
    damaged("c", "CROPS/WHEAT.CRP", "CROPS/CORN.CRP");
    damaged("d", "SOUND/COW1.WAV", "SOUND/PIG.WAV");
    damaged("e", "SOUND/ALIEN.MID", "SOUND/RODEO.MID");

    // An archive cut short no longer ends where its index says.
    test::writeFiles(tmp / "cut", test::simfarmFiles());
    test::writeFile(tmp / "cut" / "MEGADATA.EEA", {1, 2, 3});
    const Error error = engine().verifyGameFiles("simfarm", tmp / "cut");
    CHECK(error && error.message.find("MEGADATA.IDX: doesn't match MEGADATA.EEA") != std::string::npos);
    // A program and a sound shorter than they say they are.
    test::writeFiles(tmp / "short", test::simfarmFiles());
    std::filesystem::resize_file(tmp / "short" / "WSIMFARM.EXE",
                                 std::filesystem::file_size(tmp / "short" / "WSIMFARM.EXE") - 1);
    std::filesystem::resize_file(tmp / "short" / "SOUND" / "PIG.WAV", 45);
    const std::string message = engine().verifyGameFiles("simfarm", tmp / "short").message;
    CHECK(message.find("WSIMFARM.EXE: is cut short") != std::string::npos);
    CHECK(message.find("PIG.WAV: is cut short") != std::string::npos);
}

// Starting it says why it doesn't.
void testNotPlayable() {
    HeadlessSystem system;
    const Error error = engine().create(system, {})->run();
    CHECK(error && error.message.starts_with("The game can't be played yet"));
}

} // namespace

static const test::Suite kSuite("simfarm.unit.detection",
                                {{"detection", testDetection},
                                 {"import an install", testImportInstall},
                                 {"import a CD", testImportCd},
                                 {"verify game files", testVerify},
                                 {"not playable yet", [](const std::filesystem::path &) { testNotPlayable(); }}});

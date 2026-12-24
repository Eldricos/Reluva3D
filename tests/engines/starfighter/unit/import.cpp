// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: importing the game from its CD, an
// image of it, or an install.

#include "engines/registry.h"

#include "tests/engines/starfighter/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <iterator>

using namespace reluva;

namespace {

// Imports the one game `source` has to `dest`, which must then hold the
// made-up game's files, and no others.
void checkImport(const std::filesystem::path &source, const std::filesystem::path &dest) {
    const MetaEngine *engine = findEngine("starfighter");
    CHECK(engine != nullptr);
    const std::vector<ImportPlan> plans = engine->planImport(source);
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.gameId == "starfighter" && plans[0].incomplete.empty());
    CHECK(plans[0].addPatchLabel.empty() && plans[0].addFolderLabel.empty());
    const auto files = test::starfighterFiles();
    CHECK(plans[0].files.size() == files.size());
    CHECK(!runImport(plans[0], dest, {}));
    for (const auto &[name, data] : files) {
        std::ifstream in(dest / name, std::ios::binary);
        CHECK(std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()) == data);
    }
    CHECK(engine->detect(dest).size() == 1);
}

// The CD's top, its GAMEDATA folder, or a folder holding a copy of it.
void testCd(const std::filesystem::path &tmp) {
    test::writeStarfighterCd(tmp / "games" / "cd");
    checkImport(tmp / "games" / "cd", tmp / "a");
    checkImport(tmp / "games" / "cd" / "GAMEDATA", tmp / "b");
    checkImport(tmp / "games", tmp / "c");
}

// The image itself, or the folder it's in.
void testImage(const std::filesystem::path &tmp) {
    test::writeStarfighterImage(tmp / "image" / "disc.cue");
    checkImport(tmp / "image" / "disc.cue", tmp / "a");
    checkImport(tmp / "image", tmp / "b");
}

void testInstall(const std::filesystem::path &tmp) {
    test::writeStarfighterInstall(tmp / "installed" / "Star Wars Starfighter");
    checkImport(tmp / "installed" / "Star Wars Starfighter", tmp / "a");
    checkImport(tmp / "installed", tmp / "b");
}

// With both there, the CD is imported: an install may have been altered.
void testCdFirst(const std::filesystem::path &tmp) {
    test::writeStarfighterInstall(tmp / "both" / "install");
    test::writeFile(tmp / "both" / "install" / "Game" / "Europa.exe", test::toBytes("changed"));
    test::writeStarfighterImage(tmp / "both" / "disc.cue");
    checkImport(tmp / "both", tmp / "a");
}

// A copy of the CD without its loose program, or without the cabinet's
// volume, waits for the rest.
void testIncomplete(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starfighter");
    test::writeStarfighterCd(tmp / "cd");
    std::filesystem::remove(tmp / "cd" / "GAMEDATA" / "GAME" / "EUROPA.EXE");
    std::vector<ImportPlan> plans = engine->planImport(tmp / "cd");
    CHECK(plans.size() == 1 && plans[0].incomplete.starts_with("1 of the game's files"));
    std::filesystem::remove(tmp / "cd" / "GAMEDATA" / "data1.cab");
    plans = engine->planImport(tmp / "cd");
    CHECK(plans.size() == 1 && plans[0].incomplete.starts_with("8 of the game's files") && plans[0].files.empty());
}

// Nothing there, or another game's cabinet.
void testNothing(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starfighter");
    std::filesystem::create_directories(tmp / "empty");
    CHECK(engine->planImport(tmp / "empty").empty() && engine->planImport(tmp / "missing").empty());
    test::writeCabinet({tmp / "other" / "GAMEDATA"}, {{"Game", "Other.exe", test::toBytes("another")}},
                       {{"Game Files", 0, 0}}, 0x0100600c);
    CHECK(engine->planImport(tmp / "other").empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("starfighter.unit.import", {
                                          {"CD", [](const std::filesystem::path &tmp) { testCd(tmp); }},
                                          {"image", [](const std::filesystem::path &tmp) { testImage(tmp); }},
                                          {"install", [](const std::filesystem::path &tmp) { testInstall(tmp); }},
                                          {"CD first", [](const std::filesystem::path &tmp) { testCdFirst(tmp); }},
                                          {"incomplete", [](const std::filesystem::path &tmp) { testIncomplete(tmp); }},
                                          {"nothing", [](const std::filesystem::path &tmp) { testNothing(tmp); }},
                                      });

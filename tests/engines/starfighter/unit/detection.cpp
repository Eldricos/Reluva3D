// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter's unit tests: recognising the game in a folder.

#include "engines/registry.h"

#include "tests/engines/starfighter/install.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starfighter");
    CHECK(engine && engine->detect(tmp).empty());
}

// A release not in the table is found by its files' names, and has no
// version to show.
void testUnknownRelease(const std::filesystem::path &tmp) {
    test::writeStarfighterInstall(tmp);
    const MetaEngine *engine = findEngine("starfighter");
    CHECK(engine != nullptr);
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == "starfighter");
    CHECK(found[0].description == "Star Wars: Starfighter (unknown release)");
    const GameTitleInfo title = engine->titleInfo("starfighter", tmp);
    CHECK(title.name == "Star Wars: Starfighter" && title.version.empty());
    // The folder with the program in it isn't the install's.
    CHECK(engine->detect(tmp / "Game").empty());
    std::filesystem::remove(tmp / "Game" / "resource.pak");
    CHECK(engine->detect(tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("starfighter.unit.detection",
           {
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
           });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess's unit tests: detection, and what the launcher is told of the
// game. Add a file (and its topic, in the engine's CMakeLists.txt) for each
// part of the engine as it grows.

#include "engines/registry.h"

#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("legochess");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("legochess");
    CHECK(engine && engine->detect(tmp).empty());
}

// The game by its files' names, as an unknown release, with its archives or
// without: then the launcher is told they're needed.
void testUnknownRelease(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("legochess");
    test::writeFile(tmp / "LEGO CHESS.EXE", {1});
    CHECK(engine->detect(tmp).empty());
    test::writeFile(tmp / "text.txt", {1});
    const std::vector<DetectedGame> games = engine->detect(tmp);
    CHECK(games.size() == 1 && games[0].gameId == "legochess" && games[0].language.empty());
    CHECK(engine->missingParts("legochess", tmp, {}).find("pirates.res, tutorial.res and western.res") !=
          std::string::npos);
    test::writeFile(tmp / "PIRATES.RES", {1});
    test::writeFile(tmp / "western.res", {1});
    CHECK(engine->missingParts("legochess", tmp, {}).find("without tutorial.res. It's") != std::string::npos);
    test::writeFile(tmp / "tutorial.res", {1});
    CHECK(engine->missingParts("legochess", tmp, {}).empty());

    const GameTitleInfo title = engine->titleInfo("legochess", tmp);
    CHECK(title.name == "LEGO Chess" && title.version.empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("legochess.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
           });

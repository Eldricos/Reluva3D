// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's unit tests: recognising a game's folder.

#include "engines/lithtech/detection.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace reluva;

namespace {

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("lithtech");
    CHECK(engine && engine->detect(tmp).empty());
}

// Another release's files are the game still, and said to be unknown.
void testUnknownRelease(const std::filesystem::path &tmp) {
    for (const char *file : {"mj2.exe", "LITHTECH.EXE", "GAME.REZ", "WORLDS.REZ"})
        std::ofstream(tmp / file) << "not the game's";
    const MetaEngine *engine = findEngine("lithtech");
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == "mj2" &&
          found[0].description.find("unknown release") != std::string::npos);
    CHECK(engine->titleInfo("mj2", tmp).version.empty());
}

// Other LithTech games have the same program and archives' names.
void testOtherGame(const std::filesystem::path &tmp) {
    for (const char *file : {"Lithtech.exe", "Game.rez", "Worlds.rez"})
        std::ofstream(tmp / file) << "another game's";
    CHECK(findEngine("lithtech")->detect(tmp).empty());
}

// Every release is told by the start and size of each file named.
void testTable() {
    for (const GameVariant &v : lithtech::variants())
        CHECK(!v.files.empty() && std::all_of(v.files.begin(), v.files.end(),
                                              [](const FileSignature &f) { return f.md5.size() == 32 && f.size > 0; }));
}

} // namespace

static const reluva::test::Suite
    kSuite("lithtech.unit.detection",
           {
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"another game", [](const std::filesystem::path &tmp) { testOtherGame(tmp); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
           });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: recognising a game's folder.

#include "engines/phoenixvr/detection.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("phoenixvr");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("phoenixvr");
    CHECK(engine && engine->detect(tmp).empty());
}

// A Phoenix VR folder not in the table is found, as a release not supported.
void testUnknownRelease(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "GAME.EXE") << "not the game's";
    std::ofstream(tmp / "script.lst") << "not the game's";
    const std::vector<DetectedGame> found = findEngine("phoenixvr")->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == "shmummy" &&
          found[0].description.find("unknown release") != std::string::npos);
}

// Every release is told by its program and its first script.
void testTable() {
    for (const GameVariant &v : phoenixvr::variants())
        CHECK(v.files.size() == 2 && !v.files[0].md5.empty() && v.files[0].size > 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("phoenixvr.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
           });

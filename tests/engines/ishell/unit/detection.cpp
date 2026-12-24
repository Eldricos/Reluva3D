// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell's unit tests: recognising a game's folder.

#include "engines/ishell/detection.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <filesystem>
#include <fstream>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("ishell");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("ishell");
    CHECK(engine && engine->detect(tmp).empty());
}

// Another release's files are the game still, and said to be unknown.
void testUnknownRelease(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "content");
    std::ofstream(tmp / "THE CRYSTAL KEY V11.EXE") << "not the game's";
    std::ofstream(tmp / "content/mediadb.dbb") << "not the game's";
    const std::vector<DetectedGame> found = findEngine("ishell")->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == "crystalkey" &&
          found[0].description.find("unknown release") != std::string::npos);
}

// Every release is told by its program and its documents.
void testTable() {
    for (const GameVariant &v : ishell::variants())
        CHECK(v.files.size() == 2 && !v.files[0].md5.empty() && !v.files[1].md5.empty() && v.files[1].size > 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("ishell.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
           });

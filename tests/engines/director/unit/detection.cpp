// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: recognising a game's folder.

#include "engines/director/detection.h"
#include "engines/registry.h"

#include "tests/engines/director/install.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("director");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("director");
    CHECK(engine && engine->detect(tmp).empty());
}

// Another release's files are the game still, and said to be unknown.
void testUnknownRelease(const std::filesystem::path &tmp) {
    director::test::writeCd(tmp);
    const std::vector<DetectedGame> found = findEngine("director")->detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == director::kBattlegammonId &&
          found[0].description == "Battlegammon (unknown release)");
    CHECK(findEngine("director")->titleInfo(director::kBattlegammonId, tmp).name == "Battlegammon");
}

// Every release is told by its movie and its rules' library.
void testTable() {
    for (const GameVariant &v : director::variants())
        CHECK(v.files.size() == 2 && !v.files[0].md5.empty() && !v.files[1].md5.empty() && v.files[0].size > 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("director.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
           });

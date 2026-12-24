// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft's unit tests: recognising the game's folder.

#include "engines/registry.h"

#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("starcraft");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starcraft");
    CHECK(engine && engine->detect(tmp).empty());
}

// Other versions of the game's files are the game still, and said to be unknown; without one of them it isn't.
void testUnknownRelease(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("starcraft");
    if (!engine)
        return test::fail("starcraft isn't registered");
    std::ofstream(tmp / "STARCRAFT.EXE") << "not the game's";
    std::ofstream(tmp / "Storm.dll") << "not the game's";
    CHECK(engine->detect(tmp).empty());
    std::ofstream(tmp / "stardat.mpq") << "not the game's";
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1 && found[0].gameId == "starcraft" &&
          found[0].description.find("unknown release") != std::string::npos);
    const GameTitleInfo title = engine->titleInfo("starcraft", tmp);
    CHECK(title.name == "StarCraft" && title.version.empty() && title.expansion.empty());
    CHECK(engine->addons("starcraft", tmp).expansion == AddonStatus::kUnsupported);

    std::ofstream(tmp / "BROODAT.MPQ") << "not the game's";
    const std::vector<DetectedGame> expanded = engine->detect(tmp);
    CHECK(expanded.size() == 1 && expanded[0].gameId == "starcraft" &&
          expanded[0].description == "StarCraft: Brood War (unknown release)");
    CHECK(engine->titleInfo("starcraft", tmp).expansion == "Brood War");
    CHECK(engine->addons("starcraft", tmp).expansion == AddonStatus::kInstalled);
}

} // namespace

static const reluva::test::Suite
    kSuite("starcraft.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
           });

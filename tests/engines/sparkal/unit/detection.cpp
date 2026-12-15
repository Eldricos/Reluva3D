// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: detection. Add a file (and its topic, in the
// engine's CMakeLists.txt) for each part of the engine as it grows.

#include "engines/registry.h"
#include "engines/sparkal/detection.h"

#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("sparkal");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("sparkal");
    CHECK(engine && engine->detect(tmp).empty());
}

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "not the game's";
}

// The program and the CD's models, as an import leaves them, but not the
// release's own: the game as an unknown release. The program alone, an
// install without the CD, isn't the game.
void testByNames(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("sparkal");
    touch(tmp / "STREETS.EXE");
    CHECK(engine && engine->detect(tmp).empty());
    touch(tmp / "GEO" / "sim3d1.max");
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == sparkal::kStreetsId &&
          found[0].description.find("unknown release") != std::string::npos);
}

} // namespace

static const reluva::test::Suite
    kSuite("sparkal.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"by names", [](const std::filesystem::path &tmp) { testByNames(tmp); }},
           });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: detection. Add a file (and its topic, in the
// engine's CMakeLists.txt) for each part of the engine as it grows.

#include "common/stream.h"
#include "engines/registry.h"
#include "engines/sparkal/detection.h"

#include "tests/engines/sparkal/support.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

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

// The program alone, not the release's own: the game as an unknown
// release, but an install without its CD's data, which the launcher won't
// add (Discs Needed) until the models and movie are beside it.
void testByNames(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("sparkal");
    if (!engine)
        return;
    touch(tmp / "STREETS.EXE");
    const std::vector<DetectedGame> found = engine->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == sparkal::kStreetsId &&
          found[0].description.find("unknown release") != std::string::npos);
    CHECK(engine->missingParts(sparkal::kStreetsId, tmp, {}).find("CD") != std::string::npos);
    for (const char *name : {"GEO/sim3d1.max", "GEO/SIM3D2.MAX", "GEO/Sim3d3.max"})
        touch(tmp / name);
    CHECK(!engine->missingParts(sparkal::kStreetsId, tmp, {}).empty());
    touch(tmp / "SMK" / "INTRO.SMK");
    CHECK(engine->missingParts(sparkal::kStreetsId, tmp, {}).empty());
}

// A made-up install, not a release Reluva knows: the files the game can't
// start without, its models whole. Then one missing, and a model damaged.
void testVerify(const std::filesystem::path &tmp) {
    touch(tmp / "Streets.exe");
    touch(tmp / "SMACKW32.DLL");
    touch(tmp / "smk" / "intro.smk");
    for (const char *name : {"SIM3D1.MAX", "SIM3D2.MAX", "SIM3D3.MAX"}) {
        std::filesystem::create_directories(tmp / "geo");
        CHECK(writeFile(tmp / "geo" / name, sparkal::testdata::modelFile("sim3dt", sparkal::testdata::models())));
    }
    test::checkVerifyGameFiles("sparkal", sparkal::kStreetsId, tmp, "SMACKW32.DLL", "geo/SIM3D2.MAX", "geo/SIM3D1.MAX");
}

} // namespace

static const reluva::test::Suite
    kSuite("sparkal.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"by names", [](const std::filesystem::path &tmp) { testByNames(tmp); }},
               {"verify game files", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
           });

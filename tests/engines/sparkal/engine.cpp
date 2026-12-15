// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/sparkal/data/engine-record.txt.
//
//   reluva-tests sparkal.engine [--update]
//
// So far it imports a CD of its own and recognises what's imported: add
// steps as the engine learns to read and run its games (see
// tests/engines/idtech3/engine.cpp), then --update and review the record.

#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void touch(const std::filesystem::path &file) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << file.filename().string();
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path cd = tmp / "cd";
    for (const char *name : {"SETUP.EXE", "exe/Streets.exe", "exe/SMACKW32.DLL", "GEO/SIM3D1.MAX", "GEO/SIM3D2.MAX",
                             "GEO/SIM3D3.MAX", "SMK/intro.smk", "Cities/Tutorial.sc2", "SOUND/RADIO/jazz.wav"})
        touch(cd / name);
    test::Record rec;
    const MetaEngine *engine = findEngine("sparkal");
    if (!engine)
        return test::fail("sparkal isn't registered");
    rec.add("detect.cd", static_cast<int64_t>(engine->detect(cd).size()));
    const std::vector<ImportPlan> plans = engine->planImport(cd);
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.empty())
        return test::fail("the CD isn't offered for importing");
    rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    rec.add("import.bytes", static_cast<int64_t>(plans[0].totalBytes()));
    rec.add("import.game", plans[0].game.description);
    const std::filesystem::path dir = tmp / "game";
    if (Error e = runImport(plans[0], dir, [](uint64_t, uint64_t) { return true; }))
        return test::fail("import: " + e.message);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/sparkal/data/engine-record.txt", "sparkal.engine",
              "tests/engines/sparkal/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

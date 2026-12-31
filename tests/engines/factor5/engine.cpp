// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5 as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/factor5/data/engine-record.txt.
//
//   reluva-tests factor5.engine [--update]
//
// So far: Rogue Squadron 3D imported from a made-up CD, recognised, and its
// files checked.

#include "engines/registry.h"

#include "tests/engines/factor5/fixtures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    using namespace factor5::testing;
    const std::filesystem::path dir = tmp / "install";
    writeImage(tmp / "disc.iso", cdFiles());
    test::Record rec;
    const MetaEngine *engine = findEngine("factor5");
    if (!engine)
        return test::fail("factor5 isn't registered");
    const auto plans = engine->planImport(tmp / "disc.iso");
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.size() != 1)
        return test::fail("the made-up CD isn't taken for the game");
    rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    CHECK(!runImport(plans[0], dir, nullptr));
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    for (const DetectedGame &game : found)
        rec.add("detect." + game.gameId, game.description);
    rec.add("discs.missing", engine->missingParts("rogue", dir, {}));
    rec.add("verify", engine->verifyGameFiles("rogue", dir).message);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/factor5/data/engine-record.txt", "factor5.engine",
              "tests/engines/factor5/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("factor5.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/windows/data/engine-record.txt.
//
//   reluva-tests windows.engine [--update]
//
// The install isn't taken for a game, and a game started from it is
// refused, saying why, before anything is run.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("windows");
    if (!engine)
        return test::fail("windows isn't registered");
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    GameTarget target;
    target.engineId = "windows";
    target.gameId = "flightunlimiteddemo";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    const Error result = engine->create(system, target)->run();
    rec.add("run.refused", result.message.find("aren't the release Reluva knows") != std::string::npos);
    rec.add("run.frames", system.frames());
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/windows/data/engine-record.txt", "windows.engine",
              "tests/engines/windows/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("windows.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

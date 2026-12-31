// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/lithtech/data/engine-record.txt.
//
//   reluva-tests lithtech.engine [--update]
//
// So far the game is only recognised: the install has the names of
// Mysterious Journey II's files, and running it says it can't be played.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    for (const char *file : {"MJ2.exe", "Lithtech.exe", "Game.rez", "Worlds.rez"})
        std::ofstream(dir / file) << "not the game's";
    test::Record rec;
    const MetaEngine *engine = findEngine("lithtech");
    if (!engine)
        return test::fail("lithtech isn't registered");
    const std::vector<DetectedGame> found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (!found.empty()) {
        rec.add("detect.game", found[0].gameId + ", " + found[0].description);
        HeadlessSystem sys;
        const GameTarget target{"mj2", "lithtech", found[0].gameId, found[0].description, dir, tmp / "saves", {}};
        const Error err = engine->create(sys, target)->run();
        rec.add("run.result", err ? "error: " + err.message : std::string("ok"));
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/lithtech/data/engine-record.txt", "lithtech.engine",
              "tests/engines/lithtech/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("lithtech.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game++ as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/gamepp/data/engine-record.txt.
//
//   reluva-tests gamepp.engine [--update]
//
// The engine can't play a game yet, so what's recorded is that it finds
// one and says so.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/engines/gamepp/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("gamepp");
    if (!engine)
        return test::fail("gamepp isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeForceCommander(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up install isn't recognised");

    GameTarget target;
    target.engineId = "gamepp";
    target.gameId = found[0].gameId;
    target.description = found[0].description;
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    rec.add("run.ended", static_cast<int64_t>(!e));
    CHECK(e.message.find(target.description + " can't be played yet") != std::string::npos);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/gamepp/data/engine-record.txt", "gamepp.engine",
              "tests/engines/gamepp/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

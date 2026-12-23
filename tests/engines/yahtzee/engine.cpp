// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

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
    const MetaEngine *engine = findEngine("yahtzee");
    if (!engine)
        return test::fail("yahtzee isn't registered");
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.description = "Ultimate Yahtzee";
    target.engineId = "yahtzee";
    target.gameId = "yahtzee";
    target.path = dir;
    HeadlessSystem system;
    const Error result = engine->create(system, target)->run();
    CHECK(result);
    rec.add("launch.error", result.message);
    rec.add("screen.width", system.width());
    rec.add("screen.height", system.height());
    rec.add("screen.frames", system.frames());

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/yahtzee/data/engine-record.txt", "yahtzee.engine",
              "tests/engines/yahtzee/engine.cpp");
}

} // namespace

static const reluva::test::Suite
    kSuite("yahtzee.engine",
           {
               {"reject missing retail data", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
           });

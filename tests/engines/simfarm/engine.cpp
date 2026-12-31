// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimFarm as a whole, without the game's files: an install made up here,
// found, imported, checked and started. What happens goes in a record
// (tests/support/record.h), compared with
// tests/engines/simfarm/data/engine-record.txt.
//
//   reluva-tests simfarm.engine [--update]
//
// Reluva can't play the game yet, so starting it only says so.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/simfarm/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("simfarm");
    if (!engine)
        return test::fail("simfarm isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::writeFiles(dir, test::simfarmFiles());
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    const std::vector<ImportPlan> plans = engine->planImport(dir);
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.empty())
        return test::fail("nothing to import");
    rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    rec.add("import.bytes", static_cast<int64_t>(plans[0].totalBytes()));
    GameTarget target;
    target.gameId = plans[0].game.gameId;
    target.description = plans[0].game.description;
    target.path = tmp / "imported";
    target.savePath = tmp / "saves";
    rec.add("import.done", static_cast<int64_t>(!runImport(plans[0], target.path, nullptr)));
    rec.add("verify.whole", static_cast<int64_t>(!engine->verifyGameFiles(target.gameId, target.path)));

    HeadlessSystem system;
    rec.add("run.played", static_cast<int64_t>(!engine->create(system, target)->run()));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/simfarm/data/engine-record.txt", "simfarm.engine",
              "tests/engines/simfarm/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("simfarm.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

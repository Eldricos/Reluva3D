// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter as a whole, without the game's files: the basic
// engine test. A made-up CD's image is imported, recognised, verified and
// started (its program isn't one, so that fails), and what happens is compared with
// tests/engines/starfighter/data/engine-record.txt.
//
//   reluva-tests starfighter.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/engines/starfighter/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("starfighter");
    if (!engine)
        return test::fail("starfighter isn't registered");
    test::writeStarfighterImage(tmp / "disc" / "sftr.cue");
    const std::vector<ImportPlan> plans = engine->planImport(tmp / "disc");
    if (plans.size() != 1)
        return test::fail("the made-up CD isn't recognised");
    rec.add("import.files", int64_t(plans[0].files.size()));
    rec.add("import.bytes", int64_t(plans[0].totalBytes()));
    const std::filesystem::path install = tmp / "install";
    if (const Error err = runImport(plans[0], install, {}))
        return test::fail(err.message);
    rec.add("detect.games", int64_t(engine->detect(install).size()));
    const auto run = [&](const std::filesystem::path &dir) {
        HeadlessSystem system;
        GameTarget target;
        target.engineId = target.gameId = "starfighter";
        target.description = "Star Wars: Starfighter";
        target.path = dir;
        target.savePath = tmp / "saves";
        std::string message = engine->create(system, target)->run().message;
        if (const size_t at = message.find(tmp.string()); at != std::string::npos)
            message = message.substr(0, at) + "<tmp>";
        return message;
    };
    rec.add("run.empty", run(tmp / "empty"));
    rec.add("run.install", run(install));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/starfighter/data/engine-record.txt", "starfighter.engine",
              "tests/engines/starfighter/engine.cpp");
    test::checkVerifyGameFiles("starfighter", "starfighter", install, "Game/LECCore.dll", "Game/english.pak",
                               "Game/resource.pak");
}

} // namespace

static const reluva::test::Suite kSuite("starfighter.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

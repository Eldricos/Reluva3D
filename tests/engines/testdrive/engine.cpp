// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive as a whole, without the game's files: an install made up
// here. What happens goes in a record (tests/support/record.h), compared
// with tests/engines/testdrive/data/engine-record.txt.
//
//   reluva-tests testdrive.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("testdrive");
    if (!engine)
        return test::fail("testdrive isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeTestDrive(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.gameId = "testdrive";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    rec.add("run", engine->create(system, target)->run().message);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/testdrive/data/engine-record.txt", "testdrive.engine",
              "tests/engines/testdrive/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("testdrive.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

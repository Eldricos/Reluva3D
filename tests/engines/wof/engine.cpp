// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune as a whole, without the game's files: a folder made up
// here is found and checked, and starting it says it can't be played yet.
// What happens goes in a record (tests/support/record.h), compared with
// tests/engines/wof/data/engine-record.txt.
//
//   reluva-tests wof.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/wof/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("wof");
    if (!engine)
        return test::fail("wof isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeWof(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    rec.add("verify.whole", static_cast<int64_t>(!engine->verifyGameFiles("wof", dir)));

    GameTarget target;
    target.gameId = "wof";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    rec.add("run.refused", static_cast<int64_t>(static_cast<bool>(e)));
    CHECK(!e.message.empty() && !std::filesystem::exists(target.savePath));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/wof/data/engine-record.txt", "wof.engine",
              "tests/engines/wof/engine.cpp");
}

} // namespace

static const test::Suite kSuite("wof.engine", {{"play through", engineTest}});

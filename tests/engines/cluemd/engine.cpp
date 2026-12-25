// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective as a whole, without the game's files: an install
// made up here is found and started. What happens goes in a record
// (tests/support/record.h), compared with
// tests/engines/cluemd/data/engine-record.txt.
//
//   reluva-tests cluemd.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/cluemd/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("cluemd");
    if (!engine)
        return test::fail("cluemd isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeCluemd(dir);
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));

    GameTarget target;
    target.gameId = "cluemd";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    rec.add("run.says", engine->create(system, target)->run().message);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/cluemd/data/engine-record.txt", "cluemd.engine",
              "tests/engines/cluemd/engine.cpp");
}

} // namespace

static const test::Suite kSuite("cluemd.engine", {{"play through", engineTest}});

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dark Forces as a whole, without the game's files: a folder made up here.
// What happens goes in a record (tests/support/record.h), compared with
// tests/engines/jedi/data/engine-record.txt.
//
//   reluva-tests jedi.engine [--update]
//
// The game can't be played yet, so for now it's found and says so.

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("jedi");
    if (!engine)
        return test::fail("jedi isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeDarkForces(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up folder isn't recognised");

    GameTarget target;
    target.gameId = found[0].gameId;
    target.path = dir;
    HeadlessSystem system;
    const Error err = engine->create(system, target)->run();
    CHECK(err && err.message.find("can't be played yet") != std::string::npos);
    rec.add("run.frames", static_cast<int64_t>(system.frames()));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/jedi/data/engine-record.txt", "jedi.engine",
              "tests/engines/jedi/engine.cpp");
}

} // namespace

static const test::Suite kSuite("jedi.engine", {{"play through", engineTest}});

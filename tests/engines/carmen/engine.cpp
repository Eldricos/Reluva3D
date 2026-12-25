// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego as a whole, without the game's files. What happens goes in
// a record (tests/support/record.h), compared with
// tests/engines/carmen/data/engine-record.txt. So far that's only what the
// launcher is told of the game, which can't be played yet.
//
//   reluva-tests carmen.engine [--update]

#include "common/headless_system.h"
#include "engines/registry.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("carmen");
    if (!engine)
        return test::fail("carmen isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    const carmen::Release release = test::makeCarmen(dir);
    rec.add("detect.games", static_cast<int64_t>(carmen::detectIn({release}, dir).size()));

    // A release it doesn't know doesn't start, and says so.
    GameTarget target;
    target.gameId = carmen::kGameId;
    target.path = dir;
    HeadlessSystem system;
    const Error e = engine->create(system, target)->run();
    CHECK(e && e.message.find("Verify Game Files") != std::string::npos);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/carmen/data/engine-record.txt", "carmen.engine",
              "tests/engines/carmen/engine.cpp");
}

} // namespace

static const test::Suite kSuite("carmen.engine", {{"play through", engineTest}});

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
// So far it recognises the install, imports it and verifies the copy: add
// steps as the engine learns to run its games.

#include "engines/registry.h"

#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::makeInstall(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("lithtech");
    if (!engine)
        return test::fail("lithtech isn't registered");
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    const auto plans = engine->planImport(dir);
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (!plans.empty()) {
        const Error err = runImport(plans[0], tmp / "imported", nullptr);
        CHECK(!err);
        rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    }
    test::checkVerifyGameFiles("lithtech", "mgm2", tmp / "imported", "cshell.dll", "MINIGOLF.REZ", "client.exe");
    test::checkVerifyGameFiles("lithtech", "mgm2", dir, "Game/CRes.dll");
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/lithtech/data/engine-record.txt", "lithtech.engine",
              "tests/engines/lithtech/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("lithtech.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

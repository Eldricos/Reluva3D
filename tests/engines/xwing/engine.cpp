// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/xwing/data/engine-record.txt.
//
//   reluva-tests xwing.engine [--update]
//
// So far: X-Wing Alliance imported from made-up CDs, recognised, its CDs
// found, and started, as far as a program that isn't one goes.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/engines/xwing/fixtures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    using namespace xwing::testing;
    const std::filesystem::path dir = tmp / "install";
    writeImage(tmp / "discs" / "1.iso", cdFiles(1), "XWA__DISK_1");
    writeImage(tmp / "discs" / "2.iso", cdFiles(2), "XWA_DISK_2");
    test::Record rec;
    const MetaEngine *engine = findEngine("xwing");
    if (!engine)
        return test::fail("xwing isn't registered");
    const auto plans = engine->planImport(tmp / "discs");
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.size() != 1)
        return test::fail("the made-up CDs aren't taken for the game");
    rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    CHECK(!runImport(plans[0], dir, nullptr));
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    for (const DetectedGame &game : found)
        rec.add("detect." + game.gameId, game.description);
    rec.add("discs.missing", engine->missingParts("xwa", dir, {}));

    // Played, the game is the install's program, here one byte: an error
    // saying so, with the window set up. Without CD 2 it isn't started.
    for (const char *what : {"play.empty_program", "play.without_cd2"}) {
        HeadlessSystem sys;
        const GameTarget target{"xwa", "xwing", "xwa", "X-Wing Alliance", dir, tmp / "saves", {}, {}};
        const Error err = engine->create(sys, target)->run();
        rec.add(what, err ? err.message : std::string("(none)"));
        rec.add(std::string(what) + ".window", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
        std::filesystem::remove_all(dir / "cd2");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/xwing/data/engine-record.txt", "xwing.engine",
              "tests/engines/xwing/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("xwing.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

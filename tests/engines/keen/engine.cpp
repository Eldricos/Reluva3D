// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/keen/data/engine-record.txt.
//
//   reluva-tests keen.engine [--update]
//
// So far a game is found, imported and its files checked; running one says
// that it can't be played. Add steps as the engine learns to read and run
// its games (see tests/engines/idtech3/engine.cpp), then --update and review
// the record.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/engines/keen/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("keen");
    if (!engine)
        return test::fail("keen isn't registered");
    keen::test::makeCd(tmp / "cd");
    for (const ImportPlan &plan : engine->planImport(tmp / "cd")) {
        const std::string &id = plan.game.gameId;
        rec.add(id + ".import.files", static_cast<int64_t>(plan.files.size()));
        GameTarget target;
        target.gameId = id;
        target.path = tmp / id;
        CHECK(!runImport(plan, target.path, [](uint64_t, uint64_t) { return true; }));
        for (const DetectedGame &game : engine->detect(target.path))
            rec.add(id + ".detect", game.description);
        rec.add(id + ".verify", engine->verifyGameFiles(id, target.path) ? "fails" : "passes");
        HeadlessSystem system;
        rec.add(id + ".run", engine->create(system, target)->run().message);
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/keen/data/engine-record.txt", "keen.engine",
              "tests/engines/keen/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("keen.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

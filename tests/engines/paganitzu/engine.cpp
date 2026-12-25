// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu as a whole, without any game's files: the basic engine test,
// run by ctest and CI. It makes a small install of each part of its own,
// takes the engine through what playing does, and writes what happens into
// a record (counts, checksums: tests/support/record.h), compared with
// tests/engines/paganitzu/data/engine-record.txt.
//
//   reluva-tests paganitzu.engine [--update]
//
// Starting a part only says why it can't be played yet: add steps as the
// engine learns to read and run its games (see
// tests/engines/idtech3/engine.cpp), then --update and review the record.

#include "common/headless_system.h"
#include "engines/registry.h"

#include "tests/engines/paganitzu/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("paganitzu");
    if (!engine)
        return test::fail("paganitzu isn't registered");
    for (const std::string id : {"paganitzu1", "paganitzu2", "paganitzu3"}) {
        const std::filesystem::path dir = tmp / id;
        test::makePaganitzu(dir, id);
        const std::vector<DetectedGame> found = engine->detect(dir);
        rec.add(id + ".games", static_cast<int64_t>(found.size()));
        if (found.size() != 1)
            return test::fail(id + " isn't recognised alone");
        rec.add(id + ".description", found[0].description);
        rec.add(id + ".verify", engine->verifyGameFiles(id, dir) ? "damaged" : "whole");

        HeadlessSystem system;
        GameTarget target;
        target.engineId = found[0].engineId;
        target.gameId = found[0].gameId;
        target.path = dir;
        target.savePath = tmp / "saves";
        const Error err = engine->create(system, target)->run();
        rec.add(id + ".run", err ? err.message : "ended");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/paganitzu/data/engine-record.txt", "paganitzu.engine",
              "tests/engines/paganitzu/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("paganitzu.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

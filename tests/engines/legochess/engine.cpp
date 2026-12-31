// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/legochess/data/engine-record.txt.
//
//   reluva-tests legochess.engine [--update]
//
// So far it checks only that the install is taken for the game, and what's
// said to be missing: add steps as the engine learns to read and run it (see
// tests/engines/idtech3/engine.cpp), then --update and review the record.

#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::writeFile(dir / "Lego Chess.exe", test::toBytes("a program"));
    test::writeFile(dir / "Text.txt", test::toBytes("its words"));
    test::Record rec;
    const MetaEngine *engine = findEngine("legochess");
    if (!engine)
        return test::fail("legochess isn't registered");
    const std::vector<DetectedGame> games = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(games.size()));
    if (!games.empty())
        rec.add("detect.release", games[0].description);
    rec.add("missing.parts", engine->missingParts("legochess", dir, {}));
    rec.add("missing.content", engine->missingContent("legochess", dir));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/legochess/data/engine-record.txt", "legochess.engine",
              "tests/engines/legochess/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("legochess.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

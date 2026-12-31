// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games as a whole, without any game's files: the basic
// engine test, run by ctest and CI. It makes a small install of its own,
// takes the engine through what playing does, and writes what happens into
// a record (counts, checksums: tests/support/record.h), compared with
// tests/engines/hasbroclassic/data/engine-record.txt.
//
//   reluva-tests hasbroclassic.engine [--update]
//
// So far the game is imported, recognised and verified: add steps as the
// engine learns to run it (see tests/engines/idtech3/engine.cpp), then
// --update and review the record.

#include "engines/registry.h"

#include "tests/engines/hasbroclassic/classiccard_fixture.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("hasbroclassic");
    if (!engine)
        return test::fail("hasbroclassic isn't registered");
    test::writeClassicCardCd(tmp / "disc");
    const auto plans = engine->planImport(tmp / "disc");
    if (plans.size() != 1)
        return test::fail("hasbroclassic doesn't import the made-up CD");
    rec.add("import.files", static_cast<int64_t>(plans[0].files.size()));
    CHECK(!runImport(plans[0], tmp / "game", {}));
    const auto found = engine->detect(tmp / "game");
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (!found.empty())
        rec.add("detect.first", found[0].gameId + ": " + found[0].description);
    rec.add("missing", engine->missingContent("classiccard", tmp / "game"));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/hasbroclassic/data/engine-record.txt", "hasbroclassic.engine",
              "tests/engines/hasbroclassic/engine.cpp");

    test::writeClassicCardInstall(tmp / "install", true);
    test::checkVerifyGameFiles("hasbroclassic", "classiccard", tmp / "install", "Menu/ClassicCard.mnu",
                               "Sounds/classic.ds", "ClassicCard.exe");
}

} // namespace

static const reluva::test::Suite kSuite("hasbroclassic.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

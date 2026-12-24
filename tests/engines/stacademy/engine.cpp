// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Starfleet Academy as a whole, without the game's files: the
// basic engine test, run by ctest and CI. It imports made-up CDs and
// writes what happens into a record (tests/support/record.h), compared
// with tests/engines/stacademy/data/engine-record.txt.
//
//   reluva-tests stacademy.engine [--update]
//
// The program's running is tested by unit/host.cpp and, with the game's
// files, by gamedata.cmake.

#include "engines/registry.h"

#include "tests/engines/stacademy/fixtures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;
namespace made = reluva::stacademy::test;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("stacademy");
    if (!engine)
        return test::fail("stacademy isn't registered");
    for (int disc = 1; disc <= stacademy::kDiscCount; ++disc)
        made::write(tmp / "discs" / std::to_string(disc), made::discFiles(disc));
    test::Record rec;
    const std::vector<ImportPlan> plans = engine->planImport(tmp / "discs");
    rec.add("import.plans", int64_t(plans.size()));
    if (!plans.empty()) {
        rec.add("import.files", int64_t(plans[0].files.size()));
        rec.add("import.bytes", int64_t(plans[0].totalBytes()));
        CHECK(!runImport(plans[0], tmp / "game", nullptr));
    }
    rec.add("detect.games", int64_t(engine->detect(tmp / "game").size()));
    rec.add("verify.passes", int64_t(engine->verifyGameFiles("stacademy", tmp / "game") ? 0 : 1));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/stacademy/data/engine-record.txt", "stacademy.engine",
              "tests/engines/stacademy/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.engine", {{"import", engineTest}});

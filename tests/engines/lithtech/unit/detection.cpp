// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech's unit tests: recognising Mini Golf Master 2.

#include "engines/registry.h"

#include "tests/engines/lithtech/made_up_game.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("lithtech");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("lithtech");
    CHECK(engine && engine->detect(tmp).empty());
}

// Found by the install's folder and by the one its programs are in, as an
// unknown release: made-up files aren't the English one's.
void testInstall(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("lithtech");
    if (!engine)
        return;
    test::makeInstall(tmp);
    for (const auto &dir : {tmp, tmp / "Game"}) {
        const auto found = engine->detect(dir);
        CHECK(found.size() == 1 && found[0].gameId == "mgm2" &&
              found[0].description == "Mini Golf Master 2 (unknown release)");
    }
    // Another LithTech game has the same programs, but not the archive.
    std::filesystem::remove(tmp / "Game" / "MINIGOLF.REZ");
    CHECK(engine->detect(tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("lithtech.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"install", testInstall},
           });

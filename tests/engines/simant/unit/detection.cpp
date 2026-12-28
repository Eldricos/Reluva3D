// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt in the launcher: finding it, importing it and checking its files.

#include "engines/registry.h"
#include "tests/engines/simant/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("simant");
}

void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty() && engine().planImport(tmp).empty());
    test::makeSimant(tmp / "game");
    const auto found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "simant" && found[0].platform == "windows");
    // Its version and language are known only for a release that's listed.
    const GameTitleInfo title = engine().titleInfo("simant", tmp / "game");
    CHECK(title.name == "SimAnt" && title.version.empty() && title.language.empty());
}

void testImport(const std::filesystem::path &tmp) {
    test::makeSimant(tmp / "game");
    for (const char *name : {"ANTS.ANT", "OTHER.TXT", "SETUP.EXE"})
        std::ofstream(tmp / "game" / name) << "x";
    const auto plans = engine().planImport(tmp / "game");
    CHECK(plans.size() == 1);
    CHECK(!runImport(plans.at(0), tmp / "copy", [](uint64_t, uint64_t) { return true; }));
    CHECK(engine().detect(tmp / "copy").size() == 1 && !engine().verifyGameFiles("simant", tmp / "copy"));
    CHECK(std::filesystem::exists(tmp / "copy" / "ANTS.ANT"));
    CHECK(!std::filesystem::exists(tmp / "copy" / "OTHER.TXT") && !std::filesystem::exists(tmp / "copy" / "SETUP.EXE"));
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeSimant(tmp / "game");
    test::checkVerifyGameFiles("simant", "simant", tmp / "game", "WINGANT.DAT", "SOUND/ATTACK.MID", "SOUND/BLACKQ.MID");
    test::makeSimant(tmp / "other");
    test::checkVerifyGameFiles("simant", "simant", tmp / "other", "FONT3", "SIMANTW.EXE");
}

} // namespace

static const test::Suite kSuite("simant.unit.detection", {{"detection", testDetection},
                                                          {"import", testImport},
                                                          {"verify game files", testVerify}});

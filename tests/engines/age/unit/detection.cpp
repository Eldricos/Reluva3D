// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Angel Game Engine's unit tests: finding the game.
// Every file is built in the test.

#include "engines/registry.h"
#include "tests/engines/age/support.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::age;
using namespace reluva::age::test_support;

namespace {

void testDetection(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    test::writeFile(tmp / "MM2CORE.AR", buildAr({}));
    CHECK(detectFromTable("age", detectionTable(), tmp).empty()); // not the retail file
    CHECK(detectFromTable("age", fallbackTable(), tmp).empty());  // no program
    test::writeFile(tmp / "MIDTOWN2.EXE", toBytes("MZ"));
    const auto found = detectFromTable("age", fallbackTable(), tmp);
    CHECK(found.size() == 1 && found[0].gameId == "mm2");
    CHECK(findGame("mm2") && !findGame("mm1"));
}

// Imported from the CD picked at its top: its GAME folder, copied whole,
// and not the rest of the CD.
void testImport(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    const MetaEngine *engine = findEngine("age");
    if (!engine)
        return test::fail("age isn't registered");
    test::writeFile(tmp / "cd" / "GAME" / "MM2CORE.AR", buildAr({}));
    test::writeFile(tmp / "cd" / "GAME" / "MIDTOWN2.EXE", toBytes("MZ"));
    test::writeFile(tmp / "cd" / "GAME" / "MM2HELP.HLP", toBytes("help"));
    test::writeFile(tmp / "cd" / "SETUP.EXE", toBytes("MZ"));
    const std::vector<ImportPlan> plans = engine->planImport(tmp / "cd");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.gameId == "mm2" && plans[0].files.size() == 3 && plans[0].incomplete.empty());
    CHECK(std::none_of(plans[0].files.begin(), plans[0].files.end(),
                       [](const ImportPlan::File &f) { return f.to.find("SETUP") != std::string::npos; }));
    CHECK(!runImport(plans[0], tmp / "game", nullptr));
    CHECK(engine->detect(tmp / "game").size() == 1);
    // An install the same way; a folder that's neither isn't offered.
    CHECK(engine->planImport(tmp / "cd" / "GAME").size() == 1);
    CHECK(engine->planImport(tmp / "missing").empty());
}

} // namespace

static const reluva::test::Suite kSuite("age.unit.detection",
                                        {
                                            {"detection", [](const std::filesystem::path &tmp) { testDetection(tmp); }},
                                            {"import", [](const std::filesystem::path &tmp) { testImport(tmp); }},
                                        });

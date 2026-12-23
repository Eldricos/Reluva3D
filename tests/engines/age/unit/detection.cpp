// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Angel Game Engine's unit tests: finding the game.
// Every file is built in the test.

#include "common/fs.h"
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
// with the manual and readme from the CD's top, and not the rest of it.
void testImport(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    const MetaEngine *engine = findEngine("age");
    if (!engine)
        return test::fail("age isn't registered");
    test::writeFile(tmp / "cd" / "GAME" / "MM2CORE.AR", buildAr({}));
    test::writeFile(tmp / "cd" / "GAME" / "MIDTOWN2.EXE", toBytes("MZ"));
    test::writeFile(tmp / "cd" / "GAME" / "MM2HELP.HLP", toBytes("help"));
    test::writeFile(tmp / "cd" / "SETUP.EXE", toBytes("MZ"));
    test::writeFile(tmp / "cd" / "BOOKLET.PDF", toBytes("%PDF"));
    test::writeFile(tmp / "cd" / "README.RTF", toBytes("{\\rtf1}"));
    const std::vector<ImportPlan> plans = engine->planImport(tmp / "cd");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].game.gameId == "mm2" && plans[0].files.size() == 5 && plans[0].incomplete.empty());
    CHECK(std::none_of(plans[0].files.begin(), plans[0].files.end(),
                       [](const ImportPlan::File &f) { return f.to.find("SETUP") != std::string::npos; }));
    CHECK(!runImport(plans[0], tmp / "game", nullptr));
    CHECK(engine->detect(tmp / "game").size() == 1);
    // Named as the install names them, so the launcher's documents find them.
    CHECK(fs::findFile(tmp / "game", "Booklet.pdf") && fs::findFile(tmp / "game", "Readme.rtf"));
    // An install the same way; a folder that's neither isn't offered.
    CHECK(engine->planImport(tmp / "cd" / "GAME").size() == 1);
    CHECK(engine->planImport(tmp / "missing").empty());
}

// A minimum install, without mm2audex.ar, plays with less and says so;
// the window title has the version only for the release it's known for.
void testMissingContent(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    const MetaEngine *engine = findEngine("age");
    if (!engine)
        return test::fail("age isn't registered");
    CHECK(engine->missingContent("mm2", tmp).empty()); // no game here
    test::writeFile(tmp / "mm2core.ar", buildAr({}));
    test::writeFile(tmp / "Midtown2.exe", toBytes("MZ"));
    const std::string missing = engine->missingContent("mm2", tmp);
    CHECK(missing.find("mm2audex.ar") != std::string::npos && missing.find("Import Game") != std::string::npos);
    test::writeFile(tmp / "MM2AUDEX.AR", buildAr({}));
    CHECK(engine->missingContent("mm2", tmp).empty());
    const GameTitleInfo title = engine->titleInfo("mm2", tmp);
    CHECK(title.name == "Midtown Madness 2" && title.version.empty()); // an unknown release
    CHECK(engine->titleInfo("mm2", tmp / "gone").name == "Midtown Madness 2");
}

// The opening movie can be left out, as the game's No Movie shortcut does.
void testOptions(const std::filesystem::path &) {
    const MetaEngine *engine = findEngine("age");
    if (!engine)
        return test::fail("age isn't registered");
    const auto options = engine->engineOptions();
    CHECK(options.size() == 1 && options[0].key == "opening_movie" && options[0].defaultOn &&
          options[0].choices.empty() && !options[0].text);
}

} // namespace

static const reluva::test::Suite kSuite("age.unit.detection",
                                        {
                                            {"detection", [](const std::filesystem::path &tmp) { testDetection(tmp); }},
                                            {"import", [](const std::filesystem::path &tmp) { testImport(tmp); }},
                                            {"missing content", testMissingContent},
                                            {"options", testOptions},
                                        });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's unit tests: finding projects, and what the launcher is told of them.

#include "engines/registry.h"
#include "engines/strata/project.h"
#include "engines/strata/starter/demo.h"

#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

const MetaEngine *strataEngine() {
    return findEngine("strata");
}

void testRegistered() {
    CHECK(strataEngine() != nullptr);
    CHECK(strataEngine() && strataEngine()->runsSeveralGames());
}

// A folder with no strata.ini isn't a game.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    CHECK(engine && engine->detect(tmp).empty());
}

// The demo project is found, by its own title.
void testStarterProject(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    CHECK(!strata::writeStarterProject(tmp / "demo", false));
    const auto found = engine->detect(tmp / "demo");
    CHECK(found.size() == 1);
    if (found.size() != 1)
        return;
    CHECK(found[0].engineId == "strata");
    CHECK(found[0].gameId == "project");
    CHECK(found[0].description == "Outpost Strata");
    CHECK(engine->titleInfo("project", tmp / "demo").name == "Outpost Strata");
    CHECK(!engine->verifyGameFiles("project", tmp / "demo"));
    strata::Project p;
    CHECK(!strata::Project::load(tmp / "demo", p));
    CHECK(p.maps().size() == 3);
    CHECK(p.episodes.size() == 1 && p.episodes[0].start == "map01");

    CHECK(!strata::writeStarterProject(tmp / "empty", true));
    CHECK(engine->detect(tmp / "empty").size() == 1);
    CHECK(!engine->verifyGameFiles("project", tmp / "empty"));
}

// A broken map, or an episode starting at a map that isn't there, fails Verify Game Files.
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    CHECK(engine->verifyGameFiles("project", tmp));
    CHECK(!strata::writeStarterProject(tmp / "game", true));
    {
        std::ofstream bad(tmp / "game" / "maps" / "broken.smap");
        bad << "strata-map 1\nwall 0 1\n";
    }
    const Error e = engine->verifyGameFiles("project", tmp / "game");
    CHECK(e && e.message.find("line 2") != std::string::npos);
    std::filesystem::remove(tmp / "game" / "maps" / "broken.smap");
    std::filesystem::remove(tmp / "game" / "maps" / "map01.smap");
    CHECK(engine->verifyGameFiles("project", tmp / "game"));
}

// A strata.ini without its [game] isn't a project.
void testNotAProject(const std::filesystem::path &tmp) {
    {
        std::ofstream ini(tmp / "strata.ini");
        ini << "[something]\ntitle=Not one\n";
    }
    CHECK(strataEngine() && strataEngine()->detect(tmp).empty());
    CHECK(strataEngine() && strataEngine()->titleInfo("project", tmp).name == "Strata Game");
}

// What the launcher offers: every control, a reason for each thing it doesn't.
void testLauncherHooks(const std::filesystem::path &) {
    const MetaEngine *engine = strataEngine();
    if (!engine)
        return test::fail("no strata");
    const auto caps = engine->gameplayCapabilities("project");
    CHECK(caps.resume && caps.actionBindings);
    CHECK(caps.nativeControls == NativeControls::kLauncherOnly);
    CHECK(caps.joystickEventMode == JoystickEventMode::kRaw);
    CHECK(!caps.pauseRestriction.empty() && !caps.fpsRestriction.empty());
    const auto actions = engine->inputActions("project");
    CHECK(actions.size() > 20);
    for (const auto &a : actions)
        CHECK(!a.id.empty() && !a.label.empty() && !a.defaultBindings.empty());
    CHECK(!engine->options("project", {}).empty());
    CHECK(engine->iconCandidates("project") == std::vector<std::string>{"icon.png"});
}

} // namespace

static const reluva::test::Suite
    kSuite("strata.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"starter project", [](const std::filesystem::path &tmp) { testStarterProject(tmp); }},
               {"verify", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
               {"not a project", [](const std::filesystem::path &tmp) { testNotAProject(tmp); }},
               {"launcher hooks", [](const std::filesystem::path &tmp) { testLauncherHooks(tmp); }},
           });

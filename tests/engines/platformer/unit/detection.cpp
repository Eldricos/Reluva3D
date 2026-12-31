// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: finding a game of the engine's, as the launcher
// does, and what it tells the launcher about it.

#include "common/settings.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/editor_built.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/sample/sample_game.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::platformer;

namespace {

const MetaEngine &engine() {
    return *findEngine("platformer");
}

void testRegistered() {
    CHECK(findEngine("platformer") != nullptr);
    CHECK(engine().runsSeveralGames());
}

// A folder without a game.ini of the engine's isn't a game; nor is one whose game.ini is another's.
void testNotAGame(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    CHECK(engine().verifyGameFiles("platformer", tmp));
    writeText(tmp / "game.ini", "[game]\nengine=other\ntitle=Not Ours\n");
    CHECK(engine().detect(tmp).empty());
    CHECK(engine().titleInfo("platformer", tmp).name == "Platformer Game");
}

// The game's title is its own, from game.ini; its first level has to be there to play it.
void testFound(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp, "Hop Hills", true));
    const auto games = engine().detect(tmp);
    CHECK(games.size() == 1);
    CHECK(games[0].gameId == "platformer" && games[0].description == "Hop Hills");
    CHECK(engine().titleInfo("platformer", tmp).name == "Hop Hills");
    CHECK(!engine().verifyGameFiles("platformer", tmp));
    // Found in any case, as a copy from another system might have it.
    std::filesystem::rename(tmp / "game.ini", tmp / "GAME.INI");
    CHECK(engine().detect(tmp).size() == 1);
    std::filesystem::remove(tmp / "levels" / "level1.lvl");
    CHECK(engine().verifyGameFiles("platformer", tmp));
    // A new game won't go over one there already.
    CHECK(writeNewGame(tmp, "Again", true));
}

// Saved games the launcher can resume: only those whose level is still in the game, each with where it is, its
// difficulty and its score.
void testSavedGames(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    CHECK(!writeNewGame(dir, "Saves", true));
    GameTarget target;
    target.path = dir;
    target.savePath = tmp / "saves";
    CHECK(engine().savedGames(target).empty());
    Progress p;
    p.name = "Before the cave";
    p.level = "level1.lvl";
    p.place = "Cave Mouth";
    p.skill = 2;
    p.score = 1200;
    p.saved = 1700000000;
    std::filesystem::create_directories(saveFile(target.savePath, 2).parent_path());
    CHECK(!writeText(saveFile(target.savePath, 2), writeProgress(p)));
    p.level = "gone.lvl";
    CHECK(!writeText(saveFile(target.savePath, 3), writeProgress(p)));
    CHECK(!writeText(saveFile(target.savePath, 4), "not a saved game"));
    // One saved before saves named their place, and with no name: by its level's file.
    CHECK(!writeText(saveFile(target.savePath, 5), "[saved game]\nlevel=level1.lvl\nscore=50\n"));
    const auto saves = engine().savedGames(target);
    CHECK(saves.size() == 2);
    CHECK(saves.size() == 2 && saves[0].id == "slot2" && saves[0].modified == 1700000000);
    CHECK(saves.size() == 2 && saves[0].label == "Before the cave: Cave Mouth, Hard, score 1200");
    CHECK(saves.size() == 2 && saves[1].label == "Saved Game: level1.lvl, Normal, score 50");
}

void testCapabilities() {
    const GameplayCapabilities caps = engine().gameplayCapabilities("platformer");
    CHECK(caps.resume && caps.actionBindings && caps.manualPause);
    CHECK(caps.nativeControls == NativeControls::kLauncherOnly);
    // Two at one computer, the second with their own keys and controller.
    CHECK(caps.localPlayers == 2);
    const auto actions = engine().inputActions("platformer");
    CHECK(actions.size() > 10);
    CHECK(std::ranges::count_if(actions, [](const input::Action &a) { return a.context == "player_2"; }) == 10);
    // Start In, but in a build without the editor (engine.cpp's "no editor built").
    const auto options = engine().options("platformer", {});
    CHECK(kEditorBuilt ? options.size() == 1 && options[0].key == "start_in" : options.empty());
    // The music's instruments, as every engine that plays MIDI has them.
    const auto engineOptions = engine().engineOptions();
    CHECK(engineOptions.size() == 2 && engineOptions[0].key == settings::kMidiInstruments);
    CHECK(!engineOptions.empty() && engineOptions[0].text && engineOptions[0].fileTypes == "sf2;dls");
    // The picture's shape, the genre's 320 x 200 first, for every game of the engine.
    CHECK(engineOptions.size() == 2 && engineOptions[1].key == kScreenShapeSetting);
    CHECK(engineOptions.size() == 2 && engineOptions[1].choices.size() == 2 &&
          engineOptions[1].choices[1].first == kWideScreenShape);
}

// A game whose game.ini says editor=0 offers no Start In: the launcher has no way into its editor.
void testNoEditorOption(const std::filesystem::path &tmp) {
    CHECK(!writeNewGame(tmp, "Shut", true));
    const auto open = engine().options("platformer", tmp);
    CHECK(kEditorBuilt ? open.size() == 1 && open[0].key == "start_in" : open.empty());
    std::string text;
    CHECK(readText(tmp / kProjectFile, text));
    Project project;
    CHECK(!parseProject(text, project));
    project.editor = false;
    CHECK(!writeText(tmp / kProjectFile, writeProject(project)));
    CHECK(engine().options("platformer", tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"not a game", [](const std::filesystem::path &tmp) { testNotAGame(tmp); }},
               {"found", [](const std::filesystem::path &tmp) { testFound(tmp); }},
               {"saved games", [](const std::filesystem::path &tmp) { testSavedGames(tmp); }},
               {"capabilities", [](const std::filesystem::path &) { testCapabilities(); }},
               {"no editor option", [](const std::filesystem::path &tmp) { testNoEditorOption(tmp); }},
           });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the game says of its progress, and its achievements earned by it.
//
//   reluva-tests stharbinger.unit.progress

#include "engines/achievement_sets.h"
#include "engines/registry.h"
#include "engines/stharbinger/game/arcade.h"
#include "engines/stharbinger/game/game.h"
#include "engines/stharbinger/game/progress.h"
#include "tests/common/data/smacker_videos.h"
#include "tests/engines/stharbinger/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stharbinger;
using namespace reluva::stharbinger::testing;

namespace {

void testStory(const std::filesystem::path &) {
    Progress progress;
    std::map<std::string, int32_t> variables;
    auto fact = [&](const std::string &name) {
        return progress.fact(name, [&](const std::string &variable) { return variables[variable]; });
    };
    for (const std::string &name : Progress::facts())
        CHECK(fact(name).value_or(0) == 0);
    CHECK(!fact("fight.damage") && !fact("fight.difficulty") && !fact("no.such-fact"));

    variables = {{"puz01", 3}, {"kdpuz1", 2}, {"skclarlog", 1}, {"sktriscan", 1}, {"skbeam", 1}, {"transpuz", 2}};
    CHECK(fact("puzzle.runabout") == 0 && fact("puzzle.cipher") == 0 && fact("story.kira-safe") == 0);
    CHECK(fact("logs.leads") == 2 && fact("puzzle.transporter") == 2);
    variables = {{"puz01", 4}, {"kdpuz1", 3}, {"skbeam", 2}, {"dronedead", 2}};
    CHECK(fact("puzzle.runabout") == 1 && fact("puzzle.cipher") == 1 && fact("story.kira-safe") == 1 &&
          fact("citadel.drone-hit") == 1);
    variables["kdpuz1"] = 5; // later talks with Dax
    CHECK(fact("puzzle.cipher") == 0);
    variables["kdpuz1"] = 3;
    variables["kddaxsolv"] = 1;
    CHECK(fact("puzzle.cipher") == 2);
}

void testFights(const std::filesystem::path &) {
    Progress progress;
    auto fact = [&](const std::string &name) { return progress.fact(name, [](const std::string &) { return 0; }); };
    progress.fightStarted(0x19, 0);
    progress.fightDamaged(60);
    progress.fightDamaged(40);
    CHECK(fact("fight.harbinger") == kFightNotOver && fact("fight.damage") == 60);
    progress.fightEnded(kArcadeSurvived);
    CHECK(fact("fight.harbinger") == kFightSurvived && fact("fight.harbinger-2") == kFightNotOver);
    // The second part goes on from the first: its worst damage, and its easier difficulty.
    progress.fightStarted(0x1F, 2);
    progress.fightDamaged(20);
    progress.fightEnded(kArcadeWon);
    CHECK(fact("fight.harbinger-2") == kFightWon && fact("fight.damage") == 60 && fact("fight.difficulty") == 0);
    // Another fight doesn't.
    progress.fightStarted(0x06, 2);
    CHECK(fact("fight.damage") == 0 && fact("fight.difficulty") == 2);
    progress.fightDamaged(130);
    progress.fightEnded(kArcadeDoorIntact);
    CHECK(fact("fight.citadel") == kFightLost && fact("fight.damage") == 100);
    // Fought again, it isn't over again; without its video, it wasn't fought.
    progress.fightStarted(0x06, 2);
    CHECK(fact("fight.citadel") == kFightNotOver);
    progress.fightEnded(kArcadeMissing);
    CHECK(fact("fight.citadel") == kFightNotOver);
    progress.epilogueStarted();
    CHECK(fact("story.epilogue") == 1);
    progress.clear();
    CHECK(fact("story.epilogue") == 0 && fact("fight.harbinger") == kFightNotOver && !fact("fight.damage"));
}

// One scene, its hotspots in a row 20 apart: the runabout repaired, both
// parts of the simulation (with nothing to shoot), the drones' attack with
// one that kills, and the epilogue, whose video is missing.
void makeGame(const std::filesystem::path &dir) {
    ScriptBuilder s0;
    s0.cmd(kCmdScene, {sym(0)});
    for (uint16_t i = 0; i < 4; i++)
        s0.cmd(kCmdHotspot, {sym(i), num(uint16_t(20 * i)), num(0), num(10), num(10), sym(i + 1), sym(kCursorTouch)});
    s0.cmd(kCmdHotOn, {sym(0), sym(1), sym(2), sym(3)})
        .cmd(kCmdReturn)
        .cmd(kCmdLabel, {sym(1)})
        .cmd(kCmdLet, {num(4), var(0)})
        .cmd(kCmdReturn)
        .cmd(kCmdLabel, {sym(2)})
        .cmd(kCmdActionSeq, {num(0x04), var(1)})
        .cmd(kCmdActionSeq, {num(0x1A), var(1)})
        .cmd(kCmdReturn)
        .cmd(kCmdLabel, {sym(3)})
        .cmd(kCmdActionSeq, {num(0x05), var(1)})
        .cmd(kCmdReturn)
        .cmd(kCmdLabel, {sym(4)})
        .cmd(kCmdActionSeq, {num(0x17), var(1)})
        .cmd(kCmdReturn);
    writeArchive(dir, "CC", {s0.build()});
    writeArchive(dir, "CV", {nameList({"puz01", "ret"}, "OPENING.CCG")});
    writeArchive(dir, "CH", {nameList({"fix", "simulation", "attack", "epilogue"}, "OPENING.CCG")});
    putFile(dir / "DS9.LCC", bytes("OPENING\r\n"));
    putFile(dir / "DS9.LVM", bytes(std::string("\x02\x00", 2) + std::string("puz01\0ret\0", 10)));
    putFile(dir / "DS9.LDM", {0, 0});
    const std::vector<uint8_t> video(kSmackerLong, kSmackerLong + sizeof kSmackerLong);
    for (const char *name : {"HOLO", "CITA", "ADR2"})
        putFile(dir / "DS9" / "MOVIES" / (std::string(name) + ".SMK"), video);
    putFile(dir / "DS9" / "SPRITES" / "ADR2" / "A.RLE", makeSprite(0, 9, 40, 2, 0, 0, 40, 10, 10));
}

// The game's own set, judged as it's played: the ids earned, in order.
class Player {
public:
    Player(const std::filesystem::path &game, const std::filesystem::path &folder)
        : _platform(_system, nullptr, folder) {
        achievements::AchievementSet set;
        if (Error err = builtInAchievements("stharbinger", "ds9harbinger", set))
            test::fail(err.message);
        CHECK(!_store.load(folder / "achievements.ini"));
        _session = std::make_unique<achievements::Session>(
            "stharbinger/ds9harbinger", std::move(set), achievements::Play::kFair, _store,
            [this](const achievements::Event &event) { earned.push_back(event.achievement->id); }, [] { return 1; });
        Options options = optionsFor(game);
        options.achievements = _session.get();
        _engine = std::make_unique<Harbinger>(&_platform, options);
        _engine->initResources();
        _game = std::make_unique<Game>(_engine.get());
        _game->start(0);
        _game->runSteps(1);
    }

    /** Clicks hotspot `i`, and plays on until nothing goes on. */
    void click(int i) {
        _game->click(20 * i + 5, 5);
        for (int step = 0; step < 2000 && (step < 2 || _game->isScriptRunning()); step++)
            _game->runSteps(1);
        CHECK(!_game->isScriptRunning());
    }
    Game &game() { return *_game; }

    std::vector<std::string> earned;

private:
    NullSystem _system;
    Platform _platform;
    achievements::UnlockStore _store;
    std::unique_ptr<achievements::Session> _session;
    std::unique_ptr<Harbinger> _engine;
    std::unique_ptr<Game> _game;
};

void testEarning(const std::filesystem::path &tmp) {
    using Ids = std::vector<std::string>;
    makeGame(tmp / "game");
    Player player(tmp / "game", tmp / "saves");
    player.game().runSteps(50);
    CHECK(player.earned.empty());
    player.click(0);
    CHECK(player.earned == Ids{"cool-running"});
    player.click(1);
    CHECK((player.earned == Ids{"cool-running", "dress-rehearsal", "first-take"}));
    player.click(2);
    CHECK(player.game().getVariable("ret") == kArcadeKilled && player.earned.size() == 3);

    // Saved with the runabout repaired: loading that earns nothing.
    player.game().rightClick(300, 300);
    player.game().pressMenuButton(1);
    player.game().typeSaveName("Repaired");
    player.game().pressMenuButton(4);
    player.click(3);
    CHECK((player.earned == Ids{"cool-running", "dress-rehearsal", "first-take", "peace-at-last"}));

    // Without the autosaves the fights made.
    std::filesystem::create_directories(tmp / "again" / "savegame");
    std::filesystem::copy_file(tmp / "saves" / "savegame" / "00000000.ds9",
                               tmp / "again" / "savegame" / "00000000.ds9");
    Player another(tmp / "game", tmp / "again");
    another.game().rightClick(300, 300);
    another.game().pressMenuButton(2);
    another.game().answerMenu(true);
    another.game().runSteps(5);
    CHECK(!another.game().isMenuActive() && another.game().getVariable("puz01") == 4);
    another.click(0);
    CHECK(another.earned.empty());
    // A new game's own repair does.
    another.game().rightClick(300, 300);
    another.game().pressMenuButton(0);
    another.game().answerMenu(true);
    another.game().runSteps(5);
    CHECK(!another.game().isMenuActive() && another.game().getVariable("puz01") == 0 && another.earned.empty());
    another.click(0);
    CHECK(another.earned == Ids{"cool-running"});
}

const test::Suite kSuite("stharbinger.unit.progress",
                         {{"story", testStory}, {"fights", testFights}, {"earning", testEarning}});

} // namespace

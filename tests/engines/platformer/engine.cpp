// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer as a whole: the basic engine test, run by ctest and CI. It
// makes the sample game in a folder of its own (sample/sample_game.h),
// finds it as the launcher does, and plays it through the engine with a
// script of key presses: the title, a new game, the world map walked to a
// level's entrance, the level played a little, the game saved from the
// menu, the editor opened from the menu, a tile drawn and saved, and the
// game left. Then the saved game is gone on with, as the launcher's Resume
// does. What happens goes into a record (checksums of screens at given
// times, the titles, the saved games), compared with
// tests/engines/platformer/data/engine-record.txt.
//
// Its other cases try the front end on small games made for each, at
// frame rates they choose: a saved map spot that's no longer there, a
// next level or map that can't be read, what blinks, presses shorter
// than a tick, Try Again after a checkpoint, a level or map gone while
// it's played, and Enter on a name not yet typed.
//
//   reluva-tests platformer.engine [--update]

#include "common/headless_system.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/sample/sample_game.h"
#include "engines/registry.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
using test::Hash;

namespace {

// The headless System with a player: events at given times, and the
// screens shown at given times kept as checksums.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    std::vector<uint64_t> shotTimes;
    std::vector<std::string> shots;
    std::vector<std::string> titles;
    int textInputs = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        while (_shot < shotTimes.size() && getMillis() >= shotTimes[_shot]) {
            shots.push_back(Hash().bytes(s.pixels).hex());
            ++_shot;
        }
    }
    void setWindowTitle(const std::string &t) override {
        if (titles.empty() || titles.back() != t)
            titles.push_back(t);
    }
    void setTextInput(bool on) override { textInputs += on ? 1 : 0; }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        return false;
    }

private:
    size_t _shot = 0;
    size_t _next = 0;
};

// The PlayingSystem on a clock of its own, moved on by the test a frame at a time.
class ClockSystem : public PlayingSystem {
public:
    uint64_t millis = 0;
    bool typing = false; // text input on, for a name

    uint64_t getMillis() const override { return millis; }
    void delayMillis(uint32_t) override {}
    void setTextInput(bool on) override {
        PlayingSystem::setTextInput(on);
        typing = on;
    }
};

// A script of the player's presses, from a time on.
class Script {
public:
    explicit Script(PlayingSystem &sys) : _sys(sys) {}
    Script &wait(uint64_t ms) {
        _at += ms;
        return *this;
    }
    Script &down(uint32_t key, uint16_t mods = 0) { return add(EventType::kKeyDown, key, mods); }
    Script &up(uint32_t key, uint16_t mods = 0) { return add(EventType::kKeyUp, key, mods); }
    // Pressed and let go a tenth of a second later, then a little while to see what it did.
    Script &press(uint32_t key, uint64_t after = 300, uint16_t mods = 0) {
        down(key, mods);
        wait(100);
        up(key, mods);
        return wait(after);
    }
    Script &hold(uint32_t key, uint64_t ms) {
        down(key);
        wait(ms);
        return up(key);
    }
    Script &type(const std::string &text) {
        Event ev;
        ev.type = EventType::kTextInput;
        std::strncpy(ev.text, text.c_str(), sizeof(ev.text) - 1);
        _sys.inputs.push_back({_at, ev});
        return wait(50);
    }
    Script &mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft) {
        Event ev;
        ev.type = type;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.button = button;
        _sys.inputs.push_back({_at, ev});
        return wait(30);
    }
    Script &click(int x, int y) {
        mouse(EventType::kMouseMove, x, y);
        mouse(EventType::kMouseDown, x, y);
        return mouse(EventType::kMouseUp, x, y);
    }
    Script &shot() {
        _sys.shotTimes.push_back(_at);
        return wait(50);
    }
    Script &quit() { return add(EventType::kQuit, 0); }
    // The time the script has got to.
    uint64_t at() const { return _at; }

private:
    Script &add(EventType type, uint32_t key, uint16_t mods = 0) {
        Event ev;
        ev.type = type;
        ev.key = key;
        ev.mods = mods;
        _sys.inputs.push_back({_at, ev});
        return *this;
    }
    PlayingSystem &_sys;
    uint64_t _at = 0;
};

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("platformer");
    if (!engine)
        return test::fail("platformer isn't registered");

    // An empty folder isn't a game; the sample is.
    std::filesystem::create_directories(tmp / "empty");
    rec.add("empty.games", static_cast<int64_t>(engine->detect(tmp / "empty").size()));
    rec.add("empty.verified", engine->verifyGameFiles("platformer", tmp / "empty") ? "no" : "yes");
    const std::filesystem::path dir = tmp / "sky";
    if (const Error e = writeNewGame(dir, "Skyseed Valley", false))
        return test::fail(e.message);
    const auto games = engine->detect(dir);
    rec.add("sample.games", static_cast<int64_t>(games.size()));
    if (games.size() != 1)
        return rec.check(RELUVA_SOURCE_DIR "/tests/engines/platformer/data/engine-record.txt", "platformer.engine",
                         "tests/engines/platformer/engine.cpp");
    rec.add("sample.game", games[0].gameId + " \"" + games[0].description + "\"");
    rec.add("sample.verified", engine->verifyGameFiles("platformer", dir) ? "no" : "yes");
    rec.add("sample.title", engine->titleInfo("platformer", dir).name);

    GameTarget target;
    target.target = "sky";
    target.engineId = "platformer";
    target.gameId = "platformer";
    target.path = dir;
    target.savePath = tmp / "saves";

    {
        PlayingSystem sys;
        Script s(sys);
        s.wait(500).shot();                                   // the title
        s.press(key::kReturn).shot();                         // the main menu
        s.press(key::kReturn).press(key::kReturn);            // New Game, Normal
        s.wait(400).shot();                                   // the world map
        s.hold(key::kRight, 1280).hold(key::kUp, 850).shot(); // to the meadow's entrance
        s.press(key::kLCtrl, 200);                            // in at its entrance
        s.wait(2000).shot();                                  // the meadow
        s.hold(key::kRight, 1500).shot();
        s.press(key::kLCtrl, 800).shot();                                            // a jump
        s.press(key::kReturn).shot().press(key::kReturn);                            // the status window
        s.press(key::kEscape).shot();                                                // the menu
        s.press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn); // Save Game
        s.press(key::kReturn).type("Meadow test").press(key::kReturn).shot();        // slot 1, named
        s.press(key::kReturn);
        s.wait(300).quit();
        std::unique_ptr<Engine> game = engine->create(sys, target);
        const Error result = game->run();
        rec.add("play.result", result ? "failed: " + result.message : "ok");
        rec.add("play.titles", static_cast<int64_t>(sys.titles.size()));
        for (size_t i = 0; i < sys.shots.size(); ++i)
            rec.add("play.shot" + std::to_string(i), sys.shots[i]);
        rec.add("play.text_inputs", sys.textInputs);
    }

    const auto saves = engine->savedGames(target);
    rec.add("saves.count", static_cast<int64_t>(saves.size()));
    for (const SavedGameInfo &save : saves)
        rec.add("saves." + save.id, save.label);

    // Resume: straight into the saved game, from its level's start.
    if (!saves.empty()) {
        PlayingSystem sys;
        Script s(sys);
        s.wait(2000).shot().quit();
        GameTarget resume = target;
        resume.resumeSave = saves.front().id;
        const Error result = engine->create(sys, resume)->run();
        rec.add("resume.result", result ? "failed: " + result.message : "ok");
        for (size_t i = 0; i < sys.shots.size(); ++i)
            rec.add("resume.shot" + std::to_string(i), sys.shots[i]);
    }
    {
        PlayingSystem sys;
        GameTarget resume = target;
        resume.resumeSave = "slot5";
        const Error result = engine->create(sys, resume)->run();
        rec.add("resume.missing", result ? "failed" : "ok");
    }

    // The editor, started from the launcher's option: a tile drawn, saved, and the editor left.
    {
        PlayingSystem sys;
        Script s(sys);
        s.wait(300).shot();
        s.click(100, 100).shot();                     // a grass tile drawn
        s.press('3').click(180, 200).shot();          // the objects: a start placed
        s.click(395, 10).shot();                      // the level's settings
        s.click(431, 10).shot();                      // the game's
        s.click(465, 10).shot();                      // its levels
        s.click(498, 10).shot();                      // checked
        s.press('s', 300, keymod::kCtrl).shot();      // saved
        s.press(key::kF1).shot().press(key::kEscape); // the keys
        s.press(key::kF1 + 4, 1500).shot();           // the level tried
        s.press(key::kEscape).press(key::kEscape).press(key::kEscape).wait(300).quit();
        GameTarget edit = target;
        edit.settings["start_in"] = "editor";
        const Error result = engine->create(sys, edit)->run();
        rec.add("editor.result", result ? "failed: " + result.message : "ok");
        for (size_t i = 0; i < sys.shots.size(); ++i)
            rec.add("editor.shot" + std::to_string(i), sys.shots[i]);
        for (const std::string &title : sys.titles)
            rec.add("editor.title", title);
        Level level;
        rec.add("editor.saved", loadLevel(dir / "levels" / "world.lvl", level) ? "unreadable" : "readable");
    }
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/platformer/data/engine-record.txt", "platformer.engine",
              "tests/engines/platformer/engine.cpp");
}

// The front end's own cases. Their clock starts a second in: the game takes
// a clock of 0 as not started, so a first frame at 0 would lose the next
// frame's time, by as much as that frame is long.
constexpr uint64_t kClockStart = 1000;

// A Game on a ClockSystem, stepped at a frame rate of its own, and the script of its presses.
struct Clocked {
    ClockSystem sys;
    Script script{sys};
    Game game;
    int fps;
    uint64_t frames = 0;

    Clocked(const GameTarget &target, int framesPerSecond) : game(sys, target, nullptr), fps(framesPerSecond) {
        script.wait(kClockStart);
        if (const Error e = game.open())
            test::fail(e.message);
    }
    // When the next frame is, in milliseconds.
    uint64_t next() const { return kClockStart + frames * 1000 / uint64_t(fps); }
    // One frame; false once the game has stopped.
    bool stepFrame() {
        sys.millis = next();
        ++frames;
        return game.step();
    }
    // Every frame up to `ms` on the clock.
    void runTo(uint64_t ms) {
        while (next() <= ms && stepFrame()) {}
    }
    // To the end of the script.
    void runScript() { runTo(script.at()); }
    // Title, main menu, New Game, Normal: into the game's first level, by the end of its card.
    void newGame() { script.press(key::kReturn).press(key::kReturn).press(key::kReturn).wait(1800); }
};

// A level 40 x 15 with a grass floor whose top is row 12, the player's start at column 2.
Level flatLevel(const std::string &name) {
    Level level;
    level.create(40, 15);
    level.name = name;
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back({"start", 2, 11, 1, 1, {}});
    return level;
}

// A world map 30 x 20 of open ground, the player's start at (3, 3).
Level openMap() {
    Level map;
    map.kind = LevelKind::kMap;
    map.name = "Map";
    map.create(30, 20);
    map.objects.push_back({"start", 3, 3, 1, 1, {}});
    return map;
}

// The test's own game in tmp/game, starting at the first level given; its saves in tmp/saves.
GameTarget writeGame(const std::filesystem::path &tmp, const std::vector<std::pair<std::string, Level>> &levels) {
    GameTarget target;
    target.target = "test";
    target.engineId = "platformer";
    target.gameId = "platformer";
    target.path = tmp / "game";
    target.savePath = tmp / "saves";
    std::filesystem::create_directories(target.path / kLevelsFolder);
    Project project;
    project.title = "Test Game";
    project.start = levels.front().first;
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    for (const auto &[file, level] : levels)
        CHECK(!saveLevel(target.path / kLevelsFolder / file, level));
    return target;
}

void writeSave(const GameTarget &target, int slot, const Progress &progress) {
    std::filesystem::create_directories(saveFile(target.savePath, slot).parent_path());
    CHECK(!writeText(saveFile(target.savePath, slot), writeProgress(progress)));
}

std::string joined(const std::vector<std::string> &lines) {
    std::string text;
    for (const std::string &line : lines)
        text += (text.empty() ? "" : " ") + line;
    return text;
}

// A spot saved on the map is gone on with only while it's in the map and out of its walls; else the map's start.
void testSavedMapSpot(const std::filesystem::path &tmp) {
    GameTarget target = writeGame(tmp, {{"map.lvl", openMap()}});
    Progress saved;
    saved.map = "map.lvl";
    saved.mapX = 25 * kTileSize + kTileSize / 2; // the middle of tile (25, 15), in pixels
    saved.mapY = 16 * kTileSize;
    writeSave(target, 1, saved);
    target.resumeSave = "slot1";

    // Where the saved game puts the player, whether that's the map's start, and how far right half a second takes them.
    struct Loaded {
        int x = 0;
        int y = 0;
        bool atStart = false;
        int walked = 0;
    };
    const auto load = [&](const Level &map) {
        CHECK(!saveLevel(target.path / kLevelsFolder / "map.lvl", map));
        Clocked c(target, 60);
        Loaded l;
        c.runTo(kClockStart + 100);
        if (!c.game.world())
            return l;
        const Player &p = c.game.world()->player();
        l.x = p.x;
        l.y = p.y;
        int startX = 0;
        int startY = 0;
        c.game.world()->startPosition(startX, startY);
        l.atStart = p.x == startX && p.y == startY;
        c.script.wait(200).hold(key::kRight, 500);
        c.runScript();
        l.walked = c.game.world() ? c.game.world()->player().x - l.x : 0;
        return l;
    };

    const Loaded asSaved = load(openMap());
    CHECK(asSaved.x == saved.mapX * kUnit && asSaved.y == saved.mapY * kUnit);
    CHECK(asSaved.walked > kTileUnits);

    Level smaller = openMap();
    smaller.resize(20, 12);
    const Loaded outside = load(smaller);
    CHECK(outside.atStart);
    CHECK(outside.walked > kTileUnits);

    Level walled = openMap();
    walled.setTile(kFrontPlane, 25, 15, tile::kStone);
    const Loaded inWall = load(walled);
    CHECK(inWall.atStart);
    CHECK(inWall.walked > kTileUnits);
}

// Finishing a level whose next level, or whose map, can't be read says which and goes back to the title: no win.
void testUnreadableNext(const std::filesystem::path &tmp) {
    // The exit at the start, and points there to make a high score of a win.
    Level one = flatLevel("One");
    one.next = "missing.lvl";
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    one.objects.push_back({"points", 2, 11, 1, 1, {{"value", "100"}}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Progress saved;
    saved.map = "gone.lvl";
    saved.level = "one.lvl";
    writeSave(target, 1, saved);

    for (const bool fromSave : {false, true}) {
        GameTarget playing = target;
        if (fromSave)
            playing.resumeSave = "slot1";
        Clocked c(playing, 60);
        if (fromSave)
            c.script.wait(1800);
        else
            c.newGame();
        c.script.press(key::kUp, 1500); // in at the exit
        c.runScript();
        const std::string said = joined(c.game.lines());
        CHECK(said == (fromSave ? "The map gone.lvl can't be read." : "The level missing.lvl can't be read."));
        CHECK(!c.game.world());
        c.script.press(key::kReturn);
        c.runScript();
        CHECK(c.sys.textInputs == 0); // no high score to name

        // The title, as a game just started shows it at the same time.
        Clocked title(target, 60);
        title.runTo(c.sys.millis);
        CHECK(Hash().bytes(c.game.screen().pixels).hex() == Hash().bytes(title.game.screen().pixels).hex());
    }
}

// What blinks keeps time by the clock: the title's Press a Key, the menu's cursor and the name's caret are the
// same at 30 frames a second as at 240.
void testBlinkTiming(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    constexpr int kShots = 20; // of each screen, every 100 ms: a frame's time at either rate
    std::vector<std::string> shots[2];
    const int rates[2] = {30, 240};
    for (int i = 0; i < 2; ++i) {
        Clocked c(target, rates[i]);
        Script &s = c.script;
        const auto shoot = [&] {
            for (int n = 0; n < kShots; ++n)
                s.shot().wait(50);
        };
        shoot(); // the title
        s.press(key::kReturn);
        shoot(); // the main menu
        c.newGame();
        s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
        s.press(key::kReturn); // Save Game, slot 1
        shoot();               // the name
        c.runScript();
        shots[i] = c.sys.shots;
    }
    CHECK(shots[0].size() == size_t(3 * kShots));
    CHECK(shots[0] == shots[1]);
    // Each screen blinks.
    for (size_t screen = 0; screen < 3 && shots[0].size() == size_t(3 * kShots); ++screen) {
        const auto from = shots[0].begin() + std::ptrdiff_t(screen * kShots);
        CHECK(std::set<std::string>(from, from + kShots).size() == 2);
    }
}

// A press let go within the frame it came in, or before the next tick, still reaches the game: a jump jumps and
// Escape opens the menu.
void testShortTap(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    for (const int fps : {30, 240}) {
        Clocked c(target, fps);
        c.newGame();
        c.runScript();
        if (!c.game.world())
            return test::fail("the game's level didn't start");
        const int floor = c.game.world()->player().y;
        // The highest the player gets from now to the script's end, as the least y.
        const auto highest = [&] {
            int top = std::numeric_limits<int>::max();
            while (c.next() <= c.script.at() && c.stepFrame())
                top = std::min(top, c.game.world() ? c.game.world()->player().y : top);
            return top;
        };
        // Each from 4 ms after a tick: down and up together; down, and up 8 ms later, before the next tick.
        c.script.wait(4).down(key::kLCtrl).up(key::kLCtrl).wait(1000);
        CHECK(highest() < floor - 8 * kUnit);
        c.script.down(key::kLCtrl).wait(8).up(key::kLCtrl).wait(992);
        CHECK(highest() < floor - 8 * kUnit);

        c.script.down(key::kEscape).up(key::kEscape).wait(100);
        c.runScript();
        const uint64_t ticks = c.game.world() ? c.game.world()->ticks() : 0;
        c.script.wait(300);
        c.runScript();
        CHECK(c.game.world() && c.game.world()->ticks() == ticks); // in the menu
    }
}

// Dying after a checkpoint, Try Again goes back to it, the level as it was then, a life fewer each time; the last
// life lost ends the game.
void testTryAgain(const std::filesystem::path &tmp) {
    // Points before the checkpoint and after it, then spikes.
    Level one = flatLevel("One");
    one.objects.push_back({"points", 4, 11, 1, 1, {{"value", "100"}}});
    one.objects.push_back({"checkpoint", 6, 10, 1, 2, {}});
    one.objects.push_back({"points", 9, 11, 1, 1, {{"value", "200"}}});
    for (int x = 12; x < 14; ++x)
        one.setTile(kFrontPlane, x, 11, tile::kSpikes);
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    c.runScript();
    if (!c.game.world())
        return test::fail("the game's level didn't start");
    const int lives = c.game.progress().lives;
    for (int life = 1; life < lives; ++life) {
        s.hold(key::kRight, 2500).wait(2500); // into the spikes, and the death menu
        c.runScript();
        CHECK(!c.game.world() || c.game.world()->outcome() == Outcome::kDied);
        CHECK(c.game.progress().lives == lives - life);
        s.press(key::kReturn, 500); // Try Again
        c.runScript();
        const World *world = c.game.world();
        if (!world)
            return test::fail("Try Again left the level");
        CHECK(world->outcome() == Outcome::kPlaying && world->player().state != PlayerState::kDead);
        CHECK(world->player().x == 6 * kTileUnits + kTileUnits / 2);
        CHECK(world->carried().score == 100);
        CHECK(world->carried().lives == lives - life);
        const auto points = std::count_if(world->actors().begin(), world->actors().end(),
                                          [](const Actor &a) { return a.alive && a.type == ActorType::kItem; });
        CHECK(points == 1);
    }
    // The level not finished, its points don't count: no high score.
    s.hold(key::kRight, 2500).wait(2500);
    c.runScript();
    CHECK(!c.game.world());
    CHECK(c.game.progress().lives == 0);
    CHECK(!c.sys.typing);
    CHECK(joined(c.game.lines()) == "Game Over");
}

// A level or map gone while it's played: Try Again and Back to the Map say it can't be read, and go back to the map
// or the title, not to a game over; New Game in a game whose first level is gone leaves the old game too.
void testUnreadableAgain(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    for (int x = 12; x < 14; ++x)
        one.setTile(kFrontPlane, x, 11, tile::kSpikes);
    const std::filesystem::path levels = tmp / "game" / kLevelsFolder;
    // Into one.lvl, from a new game or from a save on map.lvl, and into the spikes; then the file named is taken.
    const auto dieIn = [&](bool withMap, const std::string &gone) {
        GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"map.lvl", openMap()}});
        if (withMap) {
            Progress saved;
            saved.map = "map.lvl";
            saved.level = "one.lvl";
            saved.lives = 3;
            writeSave(target, 1, saved);
            target.resumeSave = "slot1";
        }
        auto c = std::make_unique<Clocked>(target, 60);
        if (withMap)
            c->script.wait(1800);
        else
            c->newGame();
        c->script.hold(key::kRight, 2500).wait(2500);
        c->runScript();
        CHECK(c->game.world() && c->game.world()->outcome() == Outcome::kDied);
        std::filesystem::remove(levels / gone);
        return c;
    };

    // Try Again, with no map to go back to.
    auto c = dieIn(false, "one.lvl");
    c->script.press(key::kReturn, 500);
    c->runScript();
    CHECK(joined(c->game.lines()) == "The level one.lvl can't be read.");
    CHECK(!c->game.world());
    CHECK(!c->sys.typing);

    // Try Again, with a map: back on it.
    c = dieIn(true, "one.lvl");
    c->script.press(key::kReturn, 500);
    c->runScript();
    CHECK(joined(c->game.lines()) == "The level one.lvl can't be read.");
    CHECK(c->game.world() && c->game.world()->file() == "map.lvl");

    // Back to the Map, the map gone.
    c = dieIn(true, "map.lvl");
    c->script.press(key::kDown).press(key::kReturn, 500);
    c->runScript();
    CHECK(joined(c->game.lines()) == "The map map.lvl can't be read.");
    CHECK(!c->game.world());

    // New Game from the menu in a game, its first level gone.
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    Clocked fresh(target, 60);
    fresh.newGame();
    fresh.runScript();
    CHECK(fresh.game.world() != nullptr);
    std::filesystem::remove(levels / "one.lvl");
    fresh.script.press(key::kEscape).press(key::kDown).press(key::kReturn).press(key::kReturn, 500);
    fresh.runScript();
    CHECK(joined(fresh.game.lines()) == "This game's first level, one.lvl, can't be read.");
    CHECK(!fresh.game.world());
    fresh.script.press(key::kReturn, 500);
    fresh.runScript();
    CHECK(!fresh.game.world());
}

// Enter on no name does nothing, and isn't kept to end the name at the first letter typed: a high score's and a
// saved game's.
void testEmptyName(const std::filesystem::path &tmp) {
    // Won at its exit, at the start, with points there for a high score.
    Level one = flatLevel("One");
    one.final = true;
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    one.objects.push_back({"points", 2, 11, 1, 1, {{"value", "100"}}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.press(key::kUp, 1500).press(key::kReturn); // in at the exit, past the ending
    s.press(key::kReturn).type("A");
    c.runScript();
    CHECK(c.sys.typing);
    s.type("l").press(key::kReturn);
    c.runScript();
    CHECK(!c.sys.typing);
    std::string text;
    const std::vector<HighScore> scores =
        readText(target.savePath / "scores.txt", text) ? parseHighScores(text) : std::vector<HighScore>{};
    CHECK(!scores.empty() && scores[0].name == "Al");

    // The level's name offered, rubbed out.
    s.press(key::kReturn); // the main menu
    c.newGame();
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).press(key::kBackspace).press(key::kReturn).type("B");
    c.runScript();
    CHECK(c.sys.typing);
    s.type("e").press(key::kReturn);
    c.runScript();
    Progress p;
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, p) && p.name == "Be");
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.engine",
           {
               {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
               {"saved map spot", [](const std::filesystem::path &tmp) { testSavedMapSpot(tmp); }},
               {"unreadable next level", [](const std::filesystem::path &tmp) { testUnreadableNext(tmp); }},
               {"blink timing", [](const std::filesystem::path &tmp) { testBlinkTiming(tmp); }},
               {"short tap", [](const std::filesystem::path &tmp) { testShortTap(tmp); }},
               {"try again", [](const std::filesystem::path &tmp) { testTryAgain(tmp); }},
               {"unreadable again", [](const std::filesystem::path &tmp) { testUnreadableAgain(tmp); }},
               {"empty name", [](const std::filesystem::path &tmp) { testEmptyName(tmp); }},
           });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer as a whole: the basic engine test, run by ctest and CI. It
// makes the sample game in a folder of its own (sample/sample_game.h),
// finds it as the launcher does, and plays it through the engine with a
// script of key presses: the title, a new game, the world map walked to a
// level's entrance, the level played a little, the game saved from the
// menu, and the game left. Then the saved game is gone on with, as the
// launcher's Resume does; and, in a build with the editor, the editor
// started from the launcher's option: a tile drawn, a region selected,
// copied and pasted, the level saved, and the editor left. What happens goes
// into a record (checksums of screens at given times, the titles, the
// saved games), compared with tests/engines/platformer/data/engine-record.txt.
//
// Its other cases try the front end on small games made for each, at
// frame rates they choose; docs/engines/platformer/TESTING.md lists them.
//
//   reluva-tests platformer.engine [--update]

#include "common/cheats.h"
#include "common/developer.h"
#include "common/headless_system.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/story.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/formats/times.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/frontend/editor_built.h"
#include "engines/platformer/frontend/game.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "engines/platformer/sample/sample_game.h"
#include "engines/registry.h"
#include "graphics/font.h"
#include "image/image.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "engines/platformer/editor/editor.h"
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>
#include <map>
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
    // A gamepad, when connected: the buttons held when read, and those pressed since presses were last taken.
    bool pad = false;
    uint32_t padHeld = 0;
    uint32_t padTaps = 0;

    bool readGamepad(GamepadState &out) override {
        out = GamepadState{};
        out.buttons = padHeld;
        return pad;
    }
    uint32_t takeGamepadPresses(int index) override {
        const uint32_t taps = index == 0 ? padTaps : 0;
        padTaps = 0;
        return taps;
    }

    uint64_t getMillis() const override { return millis; }
    void delayMillis(uint32_t) override {}
    void setTextInput(bool on) override {
        PlayingSystem::setTextInput(on);
        typing = on;
    }
};

// The PlayingSystem with sound, for what a player is told of the music's instruments.
class SoundingSystem : public PlayingSystem {
public:
    std::string told;

    Error startAudio(AudioCallback) override { return Error::success(); }
    void showError(const std::string &, const std::string &text) override { told = text; }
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

    // The shots of the main menu, which has no Level Editor in a build without the editor.
    std::vector<std::string> menuShots;
    {
        PlayingSystem sys;
        Script s(sys);
        // A key pressed, then the main menu it brings shot.
        const auto menuShot = [&](uint32_t pressed) {
            s.press(pressed);
            menuShots.push_back("play.shot" + std::to_string(sys.shotTimes.size()));
            s.shot();
        };
        s.wait(500).shot();                                   // the title
        menuShot(key::kReturn);                               // the main menu
        s.press(key::kReturn).press(key::kReturn);            // New Game, One Player
        s.press(key::kReturn);                                // Normal
        s.wait(400).shot();                                   // the world map
        s.hold(key::kRight, 1280).hold(key::kUp, 850).shot(); // to the meadow's entrance
        s.press(key::kLCtrl, 200);                            // in at its entrance
        s.wait(2000).shot();                                  // the meadow
        s.hold(key::kRight, 1500).shot();
        s.press(key::kLCtrl, 800).shot();                                            // a jump
        s.press(key::kReturn).shot().press(key::kReturn);                            // the status window
        menuShot(key::kEscape);                                                      // the menu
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

#if RELUVA_PLATFORMER_EDITOR
    // The editor, started from the launcher's option: a tile drawn, a region copied and pasted, saved, and the
    // editor left.
    {
        PlayingSystem sys;
        Script s(sys);
        s.wait(300).shot();
        s.click(100, 100).shot();            // a grass tile drawn
        s.press('3').click(180, 200).shot(); // the objects: a start placed
        s.press('s')                         // a region selected, copied and pasted, its start left out
            .mouse(EventType::kMouseMove, 60, 80)
            .mouse(EventType::kMouseDown, 60, 80)
            .mouse(EventType::kMouseMove, 200, 230)
            .mouse(EventType::kMouseUp, 200, 230)
            .press('c', 300, keymod::kCtrl)
            .mouse(EventType::kMouseMove, 300, 100)
            .press('v', 300, keymod::kCtrl)
            .shot();
        s.click(416, 10).shot();                      // the level's settings
        s.click(448, 10).shot();                      // the game's
        s.click(477, 10).shot();                      // its levels
        s.click(509, 10).shot();                      // checked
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
#else
    // The record is the whole build's: this one can't make its editor's half, nor its menus' Level Editor.
    menuShots.emplace_back("editor.");
    rec.omit(menuShots);
#endif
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
    // Title, main menu, New Game, One Player, Normal: into the game's first level, by the end of its card.
    void newGame() {
        script.press(key::kReturn).press(key::kReturn).press(key::kReturn).press(key::kReturn).wait(1800);
    }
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
        c.script.press(key::kUp, 1500).press(key::kReturn); // in at the exit, past its end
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

// A gamepad's button pressed and let go between two frames jumps once, as a key's does, where the System tells of
// it; one it can't tell of isn't seen. Held, it jumps as before.
void testPadTap(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    Clocked c(target, 30);
    c.newGame();
    c.runScript();
    if (!c.game.world())
        return test::fail("the game's level didn't start");
    c.sys.pad = true;
    const int floor = c.game.world()->player().y;
    const auto highest = [&](uint64_t ms) {
        int top = std::numeric_limits<int>::max();
        const uint64_t until = c.next() + ms;
        while (c.next() <= until && c.stepFrame())
            top = std::min(top, c.game.world() ? c.game.world()->player().y : top);
        return top;
    };
    CHECK(highest(500) == floor);
    c.sys.padTaps = 1u << kPadSouth;
    CHECK(highest(1000) < floor - 8 * kUnit);
    CHECK(c.game.world() && c.game.world()->player().y == floor);
    // Once only: nothing more without another press.
    CHECK(highest(1000) == floor);
    // Down and up between frames, untold: not seen.
    c.sys.padHeld = 0;
    CHECK(highest(1000) == floor);
    // Held across frames: a jump, as it always was.
    c.sys.padHeld = 1u << kPadSouth;
    CHECK(highest(300) < floor - 8 * kUnit);
    c.sys.padHeld = 0;
    highest(1000);
    // A tap of Start between frames opens the menu, as Escape's does.
    c.sys.padTaps = 1u << kPadStart;
    highest(100);
    const uint64_t ticks = c.game.world() ? c.game.world()->ticks() : 0;
    highest(300);
    CHECK(c.game.world() && c.game.world()->ticks() == ticks);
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
    fresh.script.press(key::kEscape).press(key::kDown).press(key::kReturn).press(key::kReturn).press(key::kReturn, 500);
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
    s.press(key::kUp, 1500).press(key::kReturn).press(key::kReturn); // in at the exit, past its end and the ending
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

// A name not typed is the language's word for a player, its letters counted, not its bytes, in the table.
void testScoreName(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.final = true;
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    one.objects.push_back({"points", 2, 11, 1, 1, {{"value", "100"}}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    std::filesystem::create_directories(target.path / kLangFolder);
    CHECK(!writeText(target.path / kLangFolder / "lv.txt", "[words]\nname.player = Spēlētājs\n"));
    std::filesystem::create_directories(target.savePath);
    CHECK(!writeText(target.savePath / "settings.ini", "[preferences]\nlanguage=lv\n"));
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.press(key::kUp, 1500).press(key::kReturn).press(key::kReturn); // in at the exit, past its end and the ending
    s.press(key::kReturn).press(key::kEscape);
    c.runScript();
    const std::vector<std::string> table = c.game.scoresText();
    CHECK(!table.empty() && table[0] == "> Spēlētājs" + std::string(7, ' ') + "       100  0");
}

bool has(const std::vector<std::string> &lines, const std::string &text) {
    return std::ranges::find(lines, text) != lines.end();
}

// The main menu's Controls lists every action with what it's bound to now, the launcher's bindings or else the
// defaults, and goes back to the menu; Story is in the menu only for a game with a story.txt.
void testControlsPage(const std::filesystem::path &tmp) {
    GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    target.settings["binding.play.jump"] = "key:J;pad:GamepadFaceDown";
    target.settings["binding.play.shoot"] = "";
    Clocked c(target, 60);
    c.script.press(key::kReturn); // the main menu
    c.runScript();
    const std::vector<std::string> menu = c.game.menuText();
    CHECK(has(menu, "Controls") && !has(menu, "Story"));
    c.script.press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn); // Load, Options, Controls
    c.runScript();
    const std::vector<std::string> &page = c.game.lines();
    CHECK(has(page, "Playing") && has(page, "In the Menus"));
    CHECK(has(page, " Jump            J, Pad A"));
    CHECK(has(page, " Shoot           Not Bound"));
    CHECK(has(page, " Pogo Stick      Left Alt, X, Pad B"));
    CHECK(has(page, " Look Up and Use Up Arrow, D-Pad Up, Stick Up"));
    const auto walk = std::ranges::find(page, " Walk Left       Left Arrow, D-Pad Left,");
    CHECK(walk != page.end() && walk + 1 != page.end() && walk[1] == "                 Stick Left");
    for (const std::string &line : page)
        CHECK(line.size() <= 48);
    c.script.press(key::kEscape);
    c.runScript();
    CHECK(!c.game.menuText().empty() && c.game.menuText()[0] == "Main Menu");

    // In a game, the same menu has it; and the page has the second player's.
    CHECK(has(page, "Player 2, in a Two-Player Game"));
    c.script.press(key::kReturn).press(key::kReturn).press(key::kReturn).wait(1800); // New Game, One Player, Normal
    c.script.press(key::kEscape);
    c.runScript();
    CHECK(has(c.game.menuText(), "Controls"));

    CHECK(!writeText(target.path / "story.txt", "Once upon a time."));
    Clocked story(target, 60);
    story.script.press(key::kReturn);
    story.runScript();
    CHECK(has(story.game.menuText(), "Story"));
}

// Options' Sound and Music go by quarters with Left and Right, and round with Enter; they set the sounds' volumes and
// are kept in settings.ini, as Key Symbols is.
void testVolumeOptions(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    Clocked c(target, 60);
    Script &s = c.script;
    s.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn); // Options
    c.runScript();
    std::vector<std::string> menu = c.game.menuText();
    CHECK(has(menu, "Sound: 100%") && has(menu, "Music: 100%") && has(menu, "Game Speed: 100%"));
    CHECK(has(menu, "Lives Never Run Out: Off") && has(menu, "Key Symbols: On"));
    s.press(key::kLeft);
    c.runScript();
    CHECK(has(c.game.menuText(), "Sound: 75%"));
    for (int i = 0; i < 5; ++i)
        s.press(key::kLeft);
    s.press(key::kRight);
    s.press(key::kDown).press(key::kReturn); // Music, round from 100% to Off
    c.runScript();
    menu = c.game.menuText();
    CHECK(has(menu, "Sound: 25%") && has(menu, "Music: Off"));
    CHECK(c.game.sounds().soundVolume() == 25 && c.game.sounds().musicVolume() == 0);
    Preferences saved;
    loadPreferences(target.savePath, saved);
    CHECK(saved.soundVolume == 25 && saved.musicVolume == 0);
    s.press(key::kDown).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    c.runScript();
    CHECK(has(c.game.menuText(), "Key Symbols: Off"));
    loadPreferences(target.savePath, saved);
    CHECK(!saved.keySymbols);

    // Read again as the game starts.
    Clocked again(target, 60);
    CHECK(again.game.preferences().soundVolume == 25 && again.game.sounds().musicVolume() == 0);
}

// Options' Weather and Dark, the last of them, goes round On, Off and Reduced with Enter, kept in settings.ini. A dark
// level is drawn black far from the player On, half as bright as Off Reduced, and Off as a level that isn't dark; its
// play the same each way.
void testEffectsOptions(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.sky = {85, 170, 255};
    one.effects.dark = 100;
    one.effects.light = 40;
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    {
        Clocked c(target, 60);
        Script &s = c.script;
        s.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn); // Options
        c.runScript();
        CHECK(has(c.game.menuText(), "Weather and Dark: On"));
        for (int i = 0; i < 9; ++i)
            s.press(key::kDown);
        s.press(key::kReturn);
        c.runScript();
        CHECK(has(c.game.menuText(), "Weather and Dark: Off"));
        s.press(key::kReturn);
        c.runScript();
        CHECK(has(c.game.menuText(), "Weather and Dark: Reduced"));
        Preferences saved;
        loadPreferences(target.savePath, saved);
        CHECK(saved.effects == Effects::kReduced);
    }
    int sky[3] = {};
    int x[3] = {};
    for (const Effects e : {Effects::kOff, Effects::kReduced, Effects::kOn}) {
        Preferences prefs;
        prefs.effects = e;
        savePreferences(target.savePath, prefs);
        Clocked c(target, 60);
        c.newGame();
        c.script.hold(key::kRight, 500);
        c.runScript();
        const Surface &screen = c.game.screen();
        sky[int(e)] = screen.pixels[size_t(40 * screen.pitch + (screen.w - 10) * 4)];
        x[int(e)] = c.game.world() ? c.game.world()->player().x : -1;
    }
    CHECK(sky[int(Effects::kOff)] == 85 && sky[int(Effects::kReduced)] == 85 * 128 / 256 &&
          sky[int(Effects::kOn)] == 0);
    CHECK(x[0] > 0 && x[0] == x[1] && x[1] == x[2]);
}

// The game speed slows the ticks a second, and nothing else: with right held, the player goes the same way tick by
// tick, whatever the speed.
void testGameSpeed(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    std::vector<int> walked[3];
    uint64_t ticks[3] = {};
    for (int i = 0; i < 3; ++i) {
        Preferences prefs;
        prefs.speed = kGameSpeeds[i];
        savePreferences(target.savePath, prefs);
        // At most a tick a frame, so that each is seen.
        Clocked c(target, 240);
        c.newGame();
        c.runScript();
        // Past the level's card, which takes longer the slower the game.
        while (c.stepFrame() && (!c.game.world() || c.game.world()->ticks() == 0)) {}
        if (!c.game.world())
            return test::fail("the game's level didn't start");
        const uint64_t from = c.game.world()->ticks();
        const int startX = c.game.world()->player().x;
        c.script.wait(c.sys.millis - c.script.at()).hold(key::kRight, 1000);
        uint64_t last = from;
        while (c.next() <= c.script.at() && c.stepFrame()) {
            for (; c.game.world() && last < c.game.world()->ticks(); ++last)
                if (c.game.world()->player().x != startX || !walked[i].empty())
                    walked[i].push_back(c.game.world()->player().x);
        }
        ticks[i] = c.game.world() ? c.game.world()->ticks() - from : 0;
    }
    // A second's ticks, give or take one for where the presses fall between them.
    CHECK(ticks[0] >= 41 && ticks[0] <= 43);
    CHECK(ticks[1] >= 50 && ticks[1] <= 52);
    CHECK(ticks[2] >= 59 && ticks[2] <= 61);
    CHECK(walked[0].size() > 30);
    for (int i = 1; i < 3; ++i)
        CHECK(
            std::equal(walked[0].begin(), walked[0].end(), walked[i].begin(), walked[i].end()) ||
            (walked[i].size() > walked[0].size() && std::equal(walked[0].begin(), walked[0].end(), walked[i].begin())));
}

// With Lives Never Run Out, the last life is never lost, and a game it kept going is won without a high score,
// as the screen says.
void testEndlessLives(const std::filesystem::path &tmp) {
    // Won at its exit, at the start, with points there; spikes to the right.
    Level one = flatLevel("One");
    one.final = true;
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    one.objects.push_back({"points", 2, 11, 1, 1, {{"value", "100"}}});
    for (int x = 12; x < 14; ++x)
        one.setTile(kFrontPlane, x, 11, tile::kSpikes);
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Preferences prefs;
    prefs.endlessLives = true;
    savePreferences(target.savePath, prefs);
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    c.runScript();
    const int lives = c.game.progress().lives;
    for (int life = 0; life < lives + 1; ++life) {
        s.hold(key::kRight, 2500).wait(2500); // into the spikes, and the death menu
        c.runScript();
        CHECK(!c.game.menuText().empty() && c.game.menuText()[1] == "Try Again");
        CHECK(c.game.progress().lives == std::max(1, lives - 1 - life));
        CHECK(c.game.progress().assisted == (life >= lives - 1));
        s.press(key::kReturn, 2000); // Try Again, and the level's card
    }
    s.press(key::kUp, 1500).press(key::kReturn).press(key::kReturn); // in at the exit, past its end and the ending
    c.runScript();
    CHECK(!c.sys.typing);
    CHECK(joined(c.game.lines()) == "Well done! Lives Never Run Out kept this game going, so its score of 100 isn't "
                                    "put in the high scores.");
    std::string text;
    CHECK(!readText(target.savePath / "scores.txt", text) || parseHighScores(text).empty());
    // Nor a best time, the level finished after it kept the game going.
    CHECK(!readText(target.savePath / "times.txt", text) || !parseBestTimes(text).best(kNormal, "one.lvl"));
}

// The Load and Save menus show each slot's name and date, and where it is, its difficulty and its score; saving over
// a slot used, and loading over a game being played, ask first.
void testSaveSlots(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    Clocked c(target, 60);
    Script &s = c.script;
    const auto toSave = [&] {
        s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    };
    c.newGame();
    toSave();
    s.press(key::kReturn).type("First").press(key::kReturn).press(key::kReturn); // slot 1, empty: named at once
    toSave();
    c.runScript();
    std::string text;
    Progress saved;
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, saved));
    CHECK(saved.name == "First" && saved.place == "One");
    char date[32] = {};
    const auto when = std::time_t(saved.saved);
    std::strftime(date, sizeof date, "%Y-%m-%d %H:%M", std::localtime(&when));
    std::vector<std::string> menu = c.game.menuText();
    CHECK(menu.size() == 7 && menu[0] == "Save Game");
    CHECK(menu.size() == 7 && menu[1] == "First  " + std::string(date) + "  One, Normal, score 0");
    CHECK(menu.size() == 7 && menu[2] == "Empty");

    // Over it: asked, No goes back, Yes names it.
    s.press(key::kReturn);
    c.runScript();
    menu = c.game.menuText();
    CHECK(menu.size() == 3 && menu[0] == "Save Over This Saved Game?" && menu[1] == "No");
    s.press(key::kReturn);
    c.runScript();
    CHECK(!c.game.menuText().empty() && c.game.menuText()[0] == "Save Game");
    s.press(key::kReturn).press(key::kDown).press(key::kReturn);
    c.runScript();
    CHECK(c.sys.typing);
    s.type("Second").press(key::kReturn).press(key::kReturn);
    c.runScript();
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, saved) && saved.name == "Second");

    // Loading in a game asks; from the title it doesn't.
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kReturn).press(key::kReturn);
    c.runScript();
    CHECK(!c.game.menuText().empty() && c.game.menuText()[0] == "Load It and End This Game?");
    s.press(key::kDown).press(key::kReturn, 2000);
    c.runScript();
    CHECK(c.game.world() && c.game.menuText().empty());
    Clocked title(target, 60);
    title.script.press(key::kReturn).press(key::kDown).press(key::kReturn).press(key::kReturn, 2000);
    title.runScript();
    CHECK(title.game.world() && title.game.world()->file() == "one.lvl");

    // A place too long for the panel gives way, so that the difficulty and the score show within it.
    const GameTarget far = writeGame(tmp / "far", {{"one.lvl", flatLevel("The Long and Winding Caves of Doom")}});
    Clocked caves(far, 60);
    caves.newGame();
    caves.script.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    caves.script.press(key::kReturn).type("Caves").press(key::kReturn).press(key::kReturn);
    caves.script.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    caves.runScript();
    menu = caves.game.menuText();
    const std::string detail = "The Long and Winding Cave..., Normal, score 0";
    CHECK(menu.size() == 7 && menu[1].ends_with("  " + detail));
    // The widest panel leaves 4 pixels each side, and the line starts 30 in and ends 10 short of its edge.
    CHECK(canvas::textWidth(detail) <= caves.game.screen().w - 8 - 40);
    CHECK(canvas::textWidth(detail + "x") > caves.game.screen().w - 8 - 40);
}

// A game saved in a level goes on from where it was: the player, what was taken, the clock, and the checkpoint
// touched, which the next life lost goes back to. A save without the level's state, or one of a level changed since,
// goes on from the level's start.
void testSaveInLevel(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.objects.push_back({"points", 4, 11, 1, 1, {{"value", "100"}}});
    one.objects.push_back({"checkpoint", 6, 10, 1, 2, {}});
    one.objects.push_back({"points", 9, 11, 1, 1, {{"value", "200"}}});
    for (int x = 16; x < 18; ++x)
        one.setTile(kFrontPlane, x, 11, tile::kSpikes);
    GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.hold(key::kRight, 1700).wait(300);
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Mid").press(key::kReturn); // "Game saved.", the level waiting behind it
    c.runScript();
    const World *played = c.game.world();
    if (!played)
        return test::fail("the game's level didn't start");
    CHECK(played->player().x > 10 * kTileUnits && played->player().x < 15 * kTileUnits);
    CHECK(played->carried().score == 300);
    const std::vector<std::string> state = played->saveState();
    std::string text;
    Progress saved;
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, saved));
    CHECK(saved.levelState == state && !saved.checkpointState.empty());
    CHECK(saved.score == 0); // the level's start, as the state is the level's own

    target.resumeSave = "slot1";
    Clocked r(target, 60);
    r.runTo(kClockStart + 200);
    const World *loaded = r.game.world();
    if (!loaded)
        return test::fail("the saved game didn't go on");
    CHECK(loaded->saveState() == state);
    CHECK(r.game.lines().empty() || joined(r.game.lines()).find("changed") == std::string::npos);
    CHECK(r.game.progress().levelState.empty());
    // On into the spikes, and Try Again: back at the checkpoint, its points kept.
    r.script.wait(1600).hold(key::kRight, 2500).wait(2500); // after the card
    r.runScript();
    CHECK(r.game.world() && r.game.world()->outcome() == Outcome::kDied);
    r.script.press(key::kReturn, 500);
    r.runScript();
    CHECK(r.game.world() && r.game.world()->player().x == 6 * kTileUnits + kTileUnits / 2);
    CHECK(r.game.world() && r.game.world()->carried().score == 100);

    // Without the state, as an older save is: the level's start.
    Progress old = saved;
    old.levelState.clear();
    old.checkpointState.clear();
    writeSave(target, 2, old);
    target.resumeSave = "slot2";
    Clocked o(target, 60);
    o.runTo(kClockStart + 200);
    int x = 0;
    int y = 0;
    CHECK(o.game.world() && (o.game.world()->startPosition(x, y), o.game.world()->player().x == x));
    CHECK(o.game.world() && o.game.world()->carried().score == 0);

    // The level changed since: its start, and the player told why.
    one.setTile(kFrontPlane, 30, 5, tile::kGrass);
    CHECK(!saveLevel(target.path / kLevelsFolder / "one.lvl", one));
    target.resumeSave = "slot1";
    Clocked changed(target, 60);
    changed.runTo(kClockStart + 200);
    CHECK(changed.game.world() && changed.game.world()->player().x == x);
    CHECK(joined(changed.game.lines()).find("changed since the game was saved") != std::string::npos);
}

// A picture of one colour, as a game's PNG.
std::vector<uint8_t> flatPicture(int w, int h, Color c) {
    image::Image img;
    img.w = w;
    img.h = h;
    for (int i = 0; i < w * h; ++i)
        img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, 255});
    return image::encodePng(img);
}

// The colour of the screen's pixel at (x, y).
Color pixelAt(const Surface &s, int x, int y) {
    const uint8_t *p = s.pixels.data() + (size_t(y) * size_t(s.w) + size_t(x)) * 4;
    return {p[0], p[1], p[2]};
}

// A story with pictures shows a page at a time: above the text, beside it (the text wrapped narrower) and behind it;
// Enter and Right turn the pages, Left turns back, and Enter on the last leaves. An ending's last page goes on to
// the high scores.
void testStoryPictures(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.final = true;
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    CHECK(writeFile(target.path / "top.png", flatPicture(100, 60, {255, 0, 0})));
    CHECK(writeFile(target.path / "side.png", flatPicture(80, 120, {0, 255, 0})));
    CHECK(writeFile(target.path / "back.png", flatPicture(400, 300, {0, 0, 255})));
    CHECK(!writeText(target.path / "story.txt",
                     "[picture top.png]\nThe first page.\n[picture side.png left]\nThe second page, beside its "
                     "picture, is wrapped to the room left by it.\n[picture back.png full]\nThe third.\n"));
    CHECK(!writeText(target.path / "ending.txt", "You won.\n[page]\nThe very end.\n"));
    Clocked c(target, 60);
    Script &s = c.script;
    s.press(key::kReturn);
    for (int i = 0; i < 4; ++i)
        s.press(key::kDown);
    s.press(key::kReturn);
    c.runScript();
    const Surface &screen = c.game.screen();
    CHECK((c.game.lines() == std::vector<std::string>{"The first page."}));
    CHECK((pixelAt(screen, screen.w / 2, 30) == Color{255, 0, 0}));
    s.press(key::kReturn);
    c.runScript();
    CHECK(c.game.lines().size() > 2);
    for (const std::string &line : c.game.lines())
        CHECK(int(line.size()) * font::kAdvance + 28 <= screen.w - 80 - 4);
    CHECK((pixelAt(screen, 40, screen.h / 2) == Color{0, 255, 0}));
    CHECK((pixelAt(screen, screen.w - 40, screen.h / 2) != Color{0, 255, 0}));
    s.press(key::kRight);
    c.runScript();
    CHECK((c.game.lines() == std::vector<std::string>{"The third."}));
    CHECK((pixelAt(screen, 2, 2) == Color{0, 0, 255}));
    s.press(key::kLeft);
    c.runScript();
    CHECK(c.game.lines().size() > 2 && c.game.menuText().empty());
    s.press(key::kRight).press(key::kReturn);
    c.runScript();
    CHECK(!c.game.menuText().empty() && c.game.menuText()[0] == "Main Menu");

    // The ending, in two pages without pictures; after it, the game is won.
    s.press(key::kEscape).press(key::kEscape).press(key::kReturn).press(key::kReturn).press(key::kReturn);
    s.press(key::kReturn).wait(1800);
    s.press(key::kUp, 3000);
    c.runScript();
    CHECK((c.game.lines() == std::vector<std::string>{"You won."}));
    s.press(key::kReturn);
    c.runScript();
    CHECK((c.game.lines() == std::vector<std::string>{"The very end."}));
    s.press(key::kReturn).press(key::kReturn);
    c.runScript();
    CHECK(!c.game.world() && !c.game.menuText().empty() && c.game.menuText()[0] == "Main Menu");

    // Check names a picture that isn't there, and a line it can't follow.
    CHECK(!writeText(target.path / "ending.txt", "[picture gone.png]\n[picture x.png sideways]\nEnd.\n"));
    Art art;
    art.load(target.path);
    const std::vector<std::string> problems = mediaProblems(target.path, art);
    CHECK((problems == std::vector<std::string>{
                           "ending.txt: line 2: a picture is [picture <file>.png], then above, left, right or full",
                           "ending.txt: line 1: the picture gone.png isn't in the game's folder"}));
}

// The editor's Texts panel shows a story's pages as the game does, pixel for pixel: a picture above the text, one
// beside it with the text wrapped narrower, and the ending, plain text, with a title.png behind.
void testTextsPreview(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.final = true;
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    CHECK(writeFile(target.path / "top.png", flatPicture(100, 60, {255, 0, 0})));
    CHECK(writeFile(target.path / "side.png", flatPicture(80, 120, {0, 255, 0})));
    CHECK(writeFile(target.path / "title.png", flatPicture(320, 100, {0, 85, 0})));
    CHECK(!writeText(target.path / "story.txt",
                     "[picture top.png]\nThe first page.\n[picture side.png left]\nThe second page, beside its "
                     "picture, is wrapped to the room left by it.\n"));
    Clocked c(target, 60);
    Script &s = c.script;
    s.press(key::kReturn);
    for (int i = 0; i < 4; ++i)
        s.press(key::kDown);
    s.press(key::kReturn);
    c.runScript();
    CHECK((c.game.lines() == std::vector<std::string>{"The first page."}));

#if RELUVA_PLATFORMER_EDITOR
    editing::QueueSystem sys;
    Editor editor(sys, target, nullptr);
    CHECK(!editor.open());
    CHECK(editor.editText(Editor::GameText::kStory));
    CHECK(editor.step());
    CHECK(editor.previewPage() == 0 && editor.textPreview().pixels == c.game.screen().pixels);
    s.press(key::kRight);
    c.runScript();
    sys.key(key::kDown);
    sys.key(key::kDown);
    CHECK(editor.step());
    CHECK(editor.previewPage() == 1 && c.game.lines().size() > 2);
    CHECK(editor.textPreview().pixels == c.game.screen().pixels);
    // The ending's own words, as the game has them for a game without ending.txt.
    CHECK(editor.editText(Editor::GameText::kEnding));
    CHECK(editor.step());
    Surface ending;
    ending.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
    Project project;
    CHECK(!loadProject(target.path, project));
    Art art;
    art.load(target.path);
    drawTitleScreen(ending, art, target.path, project);
    drawTextScreen(ending, art, "The End", {}, 0,
                   wrapWords("Well done: you have finished " + project.title + "!", kTextColumns), 0);
    CHECK(editor.textPreview().pixels == ending.pixels);
    // So too for an ending of blank lines alone: the game has nothing of it to show.
    CHECK(!writeText(target.path / "ending.txt", "\n  \n"));
    CHECK(endingText("\n  \n", project.title) == "Well done: you have finished " + project.title + "!");
    editing::QueueSystem blankSys;
    Editor blank(blankSys, target, nullptr);
    CHECK(!blank.open());
    CHECK(blank.editText(Editor::GameText::kEnding));
    CHECK(blank.step());
    CHECK(blank.textPreview().pixels == ending.pixels);
#endif
}

// A page's motion plays a tick at a time, drawn as drawTextScreen draws it at the game's tick: its sound at its tick
// and its music from its tick. A key brings it to its end, the text typed whole and nothing more played, and the next
// turns the page; a page with [turn] turns by itself; leaving, the title's music is back. The editor's preview plays
// the page the same at the same tick, and holds its end as the game shows it skipped.
void testStoryMotion(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    const std::string story = "[sprite hero player.stand 0 100]\n[move hero to 100 100 in 50]\n[sound goal]\n"
                              "[wait 20]\n[music story.mid]\n[type]\nHi there.\n"
                              "[page]\n[wait 10]\n[turn]\nSecond.\n"
                              "[page]\nThird.\n";
    CHECK(!writeText(target.path / "story.txt", story));
    Project project;
    CHECK(!loadProject(target.path, project));
    Art art;
    art.load(target.path);
    const std::vector<StoryPage> pages = parseStory(story);
    // The game's screen as the page's motion has it at a tick.
    const auto screenAt = [&](int page, int ticks) {
        Surface s;
        s.create(kScreenW, kScreenH, PixelFormat::kRGBA32);
        drawTitleScreen(s, art, target.path, project);
        drawTextScreen(s, art, "Story", pages, page, wrapWords(pages[size_t(page)].text, kTextColumns), 0, ticks);
        return s.pixels;
    };

    Clocked c(target, 60);
    Script &s = c.script;
    s.press(key::kReturn);
    for (int i = 0; i < 4; ++i)
        s.press(key::kDown);
    s.press(key::kReturn, 100);
    c.runScript();
    const int early = c.game.storyTicks();
    CHECK(early > 0 && early < 20);
    CHECK(c.game.screen().pixels == screenAt(0, early));
    CHECK(c.game.screen().pixels != screenAt(0, kMotionEnd));
    CHECK(c.game.sounds().played(Sfx::kGoal) == 1 && c.game.sounds().playing() == project.titleMusic);
    s.wait(300);
    c.runScript();
    const int later = c.game.storyTicks();
    CHECK(later > 20 && later < 50 && c.game.sounds().playing() == "story.mid");
    CHECK(c.game.screen().pixels == screenAt(0, later));
    // Skipped: at its end, as it would be, and still on the page.
    s.press(key::kReturn, 50);
    c.runScript();
    CHECK(c.game.storyTicks() == 50 && c.game.lines() == std::vector<std::string>{"Hi there."});
    CHECK(c.game.screen().pixels == screenAt(0, kMotionEnd));
    s.wait(500);
    c.runScript();
    CHECK(c.game.storyTicks() == 50 && c.game.sounds().played(Sfx::kGoal) == 1);
    // The next key turns it; the second page turns itself after ten ticks.
    s.press(key::kReturn, 50);
    c.runScript();
    CHECK((c.game.lines() == std::vector<std::string>{"Second."}));
    s.wait(300);
    c.runScript();
    CHECK((c.game.lines() == std::vector<std::string>{"Third."}) && c.game.menuText().empty());
    s.press(key::kReturn);
    c.runScript();
    CHECK(!c.game.menuText().empty() && c.game.sounds().playing() == project.titleMusic);

#if RELUVA_PLATFORMER_EDITOR
    // The editor's preview: a tick on the clock from the page first shown, then held at its end.
    editing::QueueSystem sys;
    Editor editor(sys, target, nullptr);
    CHECK(!editor.open());
    CHECK(editor.editText(Editor::GameText::kStory));
    CHECK(editor.step());
    CHECK(editor.textPreview().pixels == screenAt(0, 0));
    sys.delayMillis(492); // the step's own 8, then 30 ticks in all
    CHECK(editor.step());
    CHECK(editor.textPreview().pixels == screenAt(0, 30));
    editor.setMotionStill(true);
    CHECK(editor.step());
    CHECK(editor.textPreview().pixels == screenAt(0, kMotionEnd));
#endif
    // Check names a line of motion it can't follow, and music, a frame and a sound the game hasn't.
    CHECK(!writeText(target.path / "ending.txt", "[sprite a nothing.here 1 2]\n[sound boom]\n[move b to 1 1]\nEnd.\n"));
    CHECK((mediaProblems(target.path, art) ==
           std::vector<std::string>{
               "story.txt: line 5: the music story.mid isn't in the game's music folder",
               "ending.txt: line 3: no sprite b is on the page before it, so it's shown as text",
               "ending.txt: line 1: the sprite frame nothing.here isn't one the game has, so it isn't drawn",
               "ending.txt: line 2: the game has no sound boom"}));
}

// After twenty seconds on the title, a demo plays: the engine's own player in the first level, or the game's own
// demos in turn. A key goes back to the title, not on to the menu; a demo's end does too, and the next waits its
// twenty seconds. Each plays the same each time. With demo_wait=0 there's none.
void testTitleDemo(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.music = "none.mid";
    GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    {
        Clocked c(target, 60);
        c.runTo(kClockStart + 19500);
        CHECK(!c.game.demo());
        c.runTo(kClockStart + 20500);
        CHECK(c.game.demo() && c.game.demo()->file() == "one.lvl" && c.game.sounds().playing() == "none.mid");
        c.runTo(kClockStart + 22000);
        int x = 0;
        int y = 0;
        CHECK(c.game.demo() && (c.game.demo()->startPosition(x, y), c.game.demo()->player().x > x + 4 * kTileUnits));
        c.script.wait(kClockStart + 22100 - c.script.at()).press(key::kSpace);
        c.runScript();
        CHECK(!c.game.demo() && c.game.menuText().empty() && !c.game.world());
        CHECK(c.game.sounds().playing().empty()); // the title's music: none in this game
        c.script.press(key::kReturn);
        c.runScript();
        CHECK(!c.game.menuText().empty() && c.game.menuText()[0] == "Main Menu");
    }
    // The game's own demos, in turn, each back to the title at its end; the same screens each time.
    std::filesystem::create_directories(target.path / kDemosFolder);
    Demo walk;
    walk.level = "one.lvl";
    walk.ticks.assign(120, kPressRight);
    Demo jump = walk;
    jump.ticks.assign(60, DemoTick(kPressRight | kPressJump));
    CHECK(!writeText(target.path / kDemosFolder / "a-walk.txt", writeDemo(walk)));
    CHECK(!writeText(target.path / kDemosFolder / "b-jump.txt", writeDemo(jump)));
    CHECK(!writeText(target.path / kDemosFolder / "c-broken.txt", "[demo]\nlevel=gone.lvl\n[presses]\n9 R\n"));
    const auto watch = [&] {
        Clocked c(target, 60);
        std::vector<std::string> seen;
        for (const uint64_t at : {20500, 21900, 22500, 42500, 44000, 63500}) {
            c.runTo(kClockStart + at);
            const World *demo = c.game.demo();
            seen.push_back(demo ? text::format("%d,%d", demo->player().x, demo->player().y) : "title");
            seen.push_back(Hash().bytes(c.game.screen().pixels).hex());
        }
        return seen;
    };
    const std::vector<std::string> seen = watch();
    CHECK(seen == watch());
    // The walk, still walking, then its end; the jump, in the air, then its end; then the walk again, the broken one
    // passed over.
    CHECK((seen.size() == 12 && seen[0] != "title" && seen[2] != "title" && seen[4] == "title"));
    CHECK((seen.size() == 12 && seen[6] != "title" && !seen[6].ends_with(",3072") && seen[8] == "title"));
    CHECK((seen.size() == 12 && seen[10] != "title" && seen[10].ends_with(",3072")));

    // None at all.
    Project quiet;
    quiet.title = "Test Game";
    quiet.start = "one.lvl";
    quiet.demoWait = 0;
    CHECK(!writeText(target.path / kProjectFile, writeProject(quiet)));
    Clocked none(target, 60);
    none.runTo(kClockStart + 60000);
    CHECK(!none.game.demo());
}

// Instruments that can't be used are said to be, and the game still runs, its music on the FM synthesizer.
void testInstruments(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    for (const std::string file : {"", "none.sf2"}) {
        GameTarget playing = target;
        playing.settings[settings::kMidiInstruments] = file;
        SoundingSystem sys;
        Script(sys).wait(300).quit();
        CHECK(!findEngine("platformer")->create(sys, playing)->run());
        CHECK(file.empty() ? sys.told.empty() : sys.told.find(file) != std::string::npos);
    }
}

// Start In: Level Editor, kept from before game.ini said editor=0, starts the game at its title, not the editor.
void testNoEditor(const std::filesystem::path &tmp) {
    GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    target.settings["start_in"] = "editor";
    const auto titles = [&] {
        PlayingSystem sys;
        Script(sys).wait(300).quit();
        CHECK(!findEngine("platformer")->create(sys, target)->run());
        return sys.titles;
    };
    CHECK((titles() == std::vector<std::string>{kEditorBuilt ? "Test Game - Level Editor" : "Test Game"}));
    Project project;
    project.title = "Test Game";
    project.start = "one.lvl";
    project.editor = false;
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    CHECK((titles() == std::vector<std::string>{"Test Game"}));
}

#if !RELUVA_PLATFORMER_EDITOR
// A build without the editor has no way into it, though game.ini says editor=1: no Start In, no Level Editor in the
// main menu, and Start In: Level Editor, kept from a build with it, starts the game at its title.
void testNoEditorBuilt(const std::filesystem::path &tmp) {
    GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    std::string ini;
    CHECK(readText(target.path / kProjectFile, ini) && ini.find("\neditor=1\n") != std::string::npos);
    CHECK(findEngine("platformer")->options("platformer", target.path).empty());
    CHECK(findEngine("platformer")->options("platformer", {}).empty());
    {
        Clocked c(target, 60);
        c.script.press(key::kReturn); // the main menu
        c.runScript();
        const std::vector<std::string> menu = c.game.menuText();
        CHECK(!menu.empty() && menu[0] == "Main Menu" && has(menu, "High Scores") && !has(menu, "Level Editor"));
    }
    target.settings["start_in"] = "editor";
    PlayingSystem sys;
    Script(sys).wait(300).quit();
    CHECK(!findEngine("platformer")->create(sys, target)->run());
    CHECK((sys.titles == std::vector<std::string>{"Test Game"}));
}
#endif

// A new game's lives and shots are its difficulty's: game.ini's, and Easy's extra by default.
void testSkillLives(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    const auto started = [&](int ups) {
        Clocked c(target, 60);
        c.script.press(key::kReturn).press(key::kReturn).press(key::kReturn);
        for (int i = 0; i < ups; ++i)
            c.script.press(key::kUp);
        c.script.press(key::kReturn).wait(1800);
        c.runScript();
        return std::pair{c.game.progress().lives, c.game.progress().ammo};
    };
    CHECK(started(1) == std::pair(5, 10)); // Easy
    CHECK(started(0) == std::pair(3, 5));  // Normal
}

// A level with a par is tallied at its exit: the bonus shown and added, then on after a while, or a key.
void testTally(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.par = 60;
    one.next = "two.lvl";
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", flatLevel("Two")}});
    for (const bool skip : {false, true}) {
        Clocked c(target, 60);
        c.newGame();
        c.script.press(key::kUp, 1500); // in at the exit
        c.runScript();
        CHECK(c.game.world() && c.game.world()->file() == "one.lvl");
        const std::string said = joined(c.game.lines());
        CHECK(said.find("Level Done") == 0 && said.find("0:01 of 1:00  +590") != std::string::npos);
        CHECK(c.game.world() && c.game.world()->carried().score == 590);
        if (skip)
            c.script.press(key::kReturn, 300);
        else
            c.script.wait(5000);
        c.runScript();
        CHECK(c.game.world() && c.game.world()->file() == "two.lvl");
        CHECK(c.game.progress().score == 590);
    }
}

// A level's time is kept in times.txt as its best, replaced only when beaten, and shown at its end and in the status
// window; the clock stops while the status window is up. Options' Level Timer, off at first, shows it over the play.
void testBestTimes(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", flatLevel("Two")}});
    const auto kept = [&] {
        std::string text;
        return readText(target.savePath / "times.txt", text) ? parseBestTimes(text).best(kNormal, "one.lvl")
                                                             : std::nullopt;
    };
    uint64_t best = 0;
    for (const int wait : {1000, 0, 2000}) {
        Clocked c(target, 60);
        CHECK(!c.game.preferences().levelTimer);
        c.newGame();
        c.script.wait(uint64_t(wait));
        c.runScript();
        if (!c.game.world())
            return test::fail("the game's level didn't start");
        // No timer: the top right isn't its frame's grey.
        const Surface &screen = c.game.screen();
        CHECK(screen.pixels[size_t(2 * screen.pitch + (screen.w - 3) * 4)] != 170);
        if (wait == 2000) {
            const uint64_t ticks = c.game.world()->ticks();
            c.script.press(key::kReturn, 1000); // the status window, a second
            c.runScript();
            CHECK(c.game.world()->ticks() <= ticks + 7);
            const uint64_t shown = c.game.world()->ticks();
            c.script.wait(1000);
            c.runScript();
            CHECK(c.game.world()->ticks() == shown);
            c.script.press(key::kReturn);
        }
        c.script.press(key::kUp, 900); // in at the exit
        c.runScript();
        const uint64_t time = c.game.world() ? c.game.world()->ticks() : 0;
        const std::string said = joined(c.game.lines());
        CHECK(said.find("Time       " + timeText(time)) != std::string::npos);
        if (wait != 2000) {
            CHECK(said.find("Best       " + timeText(time) + "  New Best") != std::string::npos);
            CHECK(kept() == time);
            CHECK(best == 0 || time < best);
            best = time;
        } else {
            CHECK(time > best && said.find("Best       " + timeText(best) + " Score") != std::string::npos);
            CHECK(kept() == best);
        }
    }

    // Options' Level Timer on: a box at the top right, in a level.
    Preferences prefs;
    prefs.levelTimer = true;
    savePreferences(target.savePath, prefs);
    Clocked timed(target, 60);
    CHECK(timed.game.preferences().levelTimer);
    timed.newGame();
    timed.runScript();
    const Surface &screen = timed.game.screen();
    CHECK(screen.pixels[size_t(2 * screen.pitch + (screen.w - 3) * 4)] == 170);
}

// A level with nothing to tally still has its end marked: the same window, its score alone, for a shorter while,
// which a key ends once it has shown a moment.
void testLevelDone(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    one.objects.push_back({"points", 2, 11, 1, 1, {{"value", "200"}}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", flatLevel("Two")}});
    for (const bool skip : {false, true}) {
        Clocked c(target, 60);
        c.newGame();
        c.script.press(key::kUp, 900); // in at the exit, and its end shown
        c.runScript();
        // The first time is the best, kept in times.txt; the same again isn't a new one.
        CHECK(joined(c.game.lines()) == (skip ? "Level Done  Time       0:01.18 Best       0:01.18 Score      200"
                                              : "Level Done  Time       0:01.18 Best       0:01.18  New Best "
                                                "Score      200"));
        std::string times;
        CHECK(readText(target.savePath / "times.txt", times) &&
              parseBestTimes(times).best(kNormal, "one.lvl") == uint64_t(71));
        CHECK(c.game.world() && c.game.world()->file() == "one.lvl");
        if (skip) {
            c.script.press(key::kReturn, 200);
            c.runScript();
            CHECK(c.game.world() && c.game.world()->file() == "two.lvl");
            continue;
        }
        // Not yet by itself after a second; by two and a half.
        c.script.wait(1000);
        c.runScript();
        CHECK(c.game.world() && c.game.world()->file() == "one.lvl");
        c.script.wait(1500);
        c.runScript();
        CHECK(c.game.world() && c.game.world()->file() == "two.lvl" && c.game.progress().score == 200);
    }
    // A key as the end shows doesn't pass it unread.
    Clocked c(target, 60);
    c.newGame();
    c.script.press(key::kUp, 520).press(key::kReturn, 100);
    c.runScript();
    CHECK(c.game.world() && c.game.world()->file() == "one.lvl" && !c.game.lines().empty());
}

// New Game's Two Players: both in the level, each moved by their own keys, the second in other colours; saved
// in the level and loaded, both are back as they were; one down while the other plays on costs a life, both down
// loses the level, and with no lives left the game is over.
void testTwoPlayerGame(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.objects.push_back({"points", 6, 11, 1, 1, {{"value", "500"}}});
    for (int x = 14; x < 16; ++x)
        one.setTile(kFrontPlane, x, 11, tile::kSpikes);
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked c(target, 60);
    Script &s = c.script;
    s.press(key::kReturn).press(key::kReturn);
    c.runScript();
    const std::vector<std::string> asked = c.game.menuText();
    CHECK((asked == std::vector<std::string>{"How Many Players?", "One Player", "Two Players"}));
    s.press(key::kDown).press(key::kReturn).press(key::kReturn).wait(1800);
    c.runScript();
    const World *w = c.game.world();
    CHECK(w && w->players() == 2 && c.game.progress().players == 2);
    if (!w || w->players() != 2)
        return;
    const int start = w->player(0).x;
    s.hold('d', 900).wait(100);
    c.runScript();
    CHECK(w->player(0).x == start && w->player(1).x > start);
    CHECK(w->carried().score == 500);

    // Saved in the level, and gone on with.
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Two").press(key::kReturn).press(key::kReturn);
    c.runScript();
    std::string text;
    Progress saved;
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, saved));
    CHECK(saved.players == 2 && std::ranges::any_of(saved.levelState, [](const std::string &line) {
              return line.rfind("player2 ", 0) == 0;
          }));
    GameTarget resume = target;
    resume.resumeSave = "slot1";
    Clocked back(resume, 60);
    back.script.wait(1800);
    back.runScript();
    const World *b = back.game.world();
    CHECK(b && b->players() == 2 && b->player(1).x == w->player(1).x && b->player(0).x == w->player(0).x);
    if (!b || b->players() != 2)
        return;

    // The second into the spikes: a life gone, and the first plays on.
    back.script.hold('d', 2500).wait(2000);
    back.runScript();
    CHECK(b->player(1).out && b->carried().lives == 2 && b->outcome() == Outcome::kPlaying);
    // Then the first: the level is lost, a life for each.
    back.script.hold(key::kRight, 3000).wait(2000);
    back.runScript();
    CHECK(back.game.progress().lives == 1);
    CHECK(!back.game.menuText().empty() && back.game.menuText()[0] == "You didn't make it past One");
    // Again, and both down: with none left, the game is over.
    back.script.press(key::kReturn, 1800).hold('d', 3000).wait(2000).hold(key::kRight, 3500).wait(2000);
    back.runScript();
    CHECK(!back.game.world() && back.game.progress().lives == 0 && joined(back.game.lines()) == "Game Over");
}

// Going into a level fades through black, the same each time, and the screen is as it would be without once the
// fade is over; a key ends it at once. Screen Fades off, there's none.
void testFades(const std::filesystem::path &tmp) {
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    // The screen at a time after New Game's Normal, which goes into the level at 2.2 s; with a key at 2.25 s.
    const auto screen = [&](bool fades, uint64_t ms, bool key) {
        Preferences prefs;
        prefs.fades = fades;
        savePreferences(target.savePath, prefs);
        Clocked c(target, 60);
        c.script.press(key::kReturn).press(key::kReturn).press(key::kReturn).press(key::kReturn);
        if (key)
            c.script.wait(2250 - c.script.at()).press('z');
        c.runTo(ms);
        return Hash().bytes(c.game.screen().pixels).hex();
    };
    CHECK(screen(true, 2300, false) != screen(false, 2300, false));
    CHECK(screen(true, 2300, false) == screen(true, 2300, false));
    CHECK(screen(true, 2500, false) == screen(false, 2500, false));
    CHECK(screen(true, 2300, true) == screen(false, 2300, true));
    // Kept with the rest of Options.
    Preferences off;
    off.fades = false;
    savePreferences(target.savePath, off);
    Preferences read;
    loadPreferences(target.savePath, read);
    CHECK(read == off);
}

// An exit can lead somewhere of its own and mark a name done; one that goes back to a map can put the player at a
// spot on it. Standing on an entrance, the map shows its level's name.
void testExitWays(const std::filesystem::path &tmp) {
    // Without a map: on to the exit's level, not the level's next.
    Level one = flatLevel("One");
    one.next = "two.lvl";
    one.objects.push_back({"exit", 2, 10, 1, 2, {{"to", "three.lvl"}, {"mark", "quick-way"}}});
    {
        const GameTarget target = writeGame(
            tmp / "chain", {{"one.lvl", one}, {"two.lvl", flatLevel("Two")}, {"three.lvl", flatLevel("Three")}});
        Clocked c(target, 60);
        c.newGame();
        c.script.press(key::kUp, 1500).press(key::kReturn); // in at the exit, past its end
        c.runScript();
        CHECK(c.game.world() && c.game.world()->file() == "three.lvl");
        CHECK((c.game.progress().done == std::set<std::string>{"one.lvl", "quick-way"}));
    }

    // With one: back on the map at the spot named.
    Level map = openMap();
    map.objects.push_back({"entrance", 3, 3, 1, 1, {{"level", "one.lvl"}}});
    map.objects.push_back({"entrance", 20, 10, 1, 1, {{"level", "two.lvl"}, {"id", "far"}}});
    one.next.clear();
    one.objects.back().props = {{"arrive", "far"}};
    const GameTarget target =
        writeGame(tmp / "map", {{"map.lvl", map}, {"one.lvl", one}, {"two.lvl", flatLevel("Two")}});
    Clocked c(target, 60);
    c.newGame();
    c.runScript();
    const std::string onEntrance = Hash().bytes(c.game.screen().pixels).hex();
    c.script.press(key::kLCtrl).press(key::kReturn);    // in at the entrance, past the level's card
    c.script.press(key::kUp, 1500).press(key::kReturn); // in at the exit, past its end
    c.runScript();
    CHECK(c.game.world() && c.game.world()->isMap());
    CHECK(c.game.world() && c.game.world()->player().x == 20 * kTileUnits + kTileUnits / 2 &&
          c.game.world()->player().y == 11 * kTileUnits);

    // The name shown is the level's own.
    one.name = "Uno";
    const GameTarget renamed = writeGame(tmp / "renamed", {{"map.lvl", map}, {"one.lvl", one}});
    Clocked r(renamed, 60);
    r.newGame();
    r.runScript();
    CHECK(Hash().bytes(r.game.screen().pixels).hex() != onEntrance);
    // Off the entrance, there's none.
    Clocked off(renamed, 60);
    off.newGame();
    off.script.hold(key::kDown, 500).wait(300);
    off.runScript();
    Clocked offToo(target, 60);
    offToo.newGame();
    offToo.script.hold(key::kDown, 500).wait(300);
    offToo.runScript();
    CHECK(Hash().bytes(off.game.screen().pixels).hex() == Hash().bytes(offToo.game.screen().pixels).hex());
}

// Screen Shape's widescreen: the engine's picture as tall and wider, the level seen further to the right of a
// player at its left, the rest as on the genre's 320 x 200, which is what a game has by default.
void testWidescreen(const std::filesystem::path &tmp) {
    const GameTarget narrow = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    GameTarget wide = narrow;
    wide.settings[kScreenShapeSetting] = kWideScreenShape;
    CHECK(screenWidth(narrow) == kScreenW && screenWidth(wide) == kWideScreenW);
    for (const GameTarget &target : {narrow, wide}) {
        PlayingSystem sys;
        Script(sys).wait(300).quit();
        CHECK(!findEngine("platformer")->create(sys, target)->run());
        CHECK(sys.width() == screenWidth(target) && sys.height() == kScreenH);
    }
    Clocked a(narrow, 60);
    Clocked b(wide, 60);
    for (Clocked *c : {&a, &b}) {
        c->newGame();
        c->runScript();
    }
    const Surface &s = a.game.screen();
    const Surface &w = b.game.screen();
    CHECK(s.w == kScreenW && w.w == kWideScreenW && w.h == kScreenH);
    bool left = true;
    for (int y = 0; y < kScreenH; ++y)
        left = left && std::memcmp(s.row(y), w.row(y), size_t(s.w) * 4) == 0;
    CHECK(left);
    // The floor goes on past the narrow picture's edge.
    const uint8_t *floor = w.row(12 * kTileSize + 4) + size_t(kWideScreenW - 4) * 4;
    const uint8_t *sky = w.row(4) + size_t(kWideScreenW - 4) * 4;
    CHECK(std::memcmp(floor, sky, 3) != 0);
}

// A sign's message taller than the screen is shown a page at a time, a key for each, the level waiting till the last.
// A game that starts without swimming: a power-up gives it, its message shown and the status window saying so;
// kept once the level is done, in the next level, and in a game saved there and gone on with.
void testAbilities(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    one.objects.push_back({"ability", 4, 11, 1, 1, {{"ability", "swim"}, {"text", "Now you can swim."}}});
    one.objects.push_back({"exit", 7, 10, 1, 2, {}});
    Level two = flatLevel("Two");
    two.final = true;
    two.objects.push_back({"exit", 30, 10, 1, 2, {}});
    GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", two}});
    Project project;
    CHECK(!loadProject(target.path, project));
    project.abilities = kAbilityPogo | kAbilityShoot;
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    c.runScript();
    CHECK(c.game.world() && !c.game.world()->can(kAbilitySwim));
    CHECK(has(c.game.statusText(), "Abilities  pogo, shoot"));
    s.hold(key::kRight, 400);
    c.runScript();
    CHECK(joined(c.game.lines()) == "Now you can swim.");
    s.press(key::kReturn).hold(key::kRight, 700).press(key::kUp).wait(3000);
    c.runScript();
    const World *played = c.game.world();
    if (!played || played->file() != "two.lvl")
        return test::fail("the second level didn't start");
    CHECK(played->can(kAbilitySwim) && c.game.progress().abilities == kAbilitySwim);
    CHECK(has(c.game.statusText(), "Abilities  swim, pogo, shoot"));
    s.wait(2000).press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Swim").press(key::kReturn);
    c.runScript();
    std::string text;
    CHECK(readText(saveFile(target.savePath, 1), text) && text.find("\nabilities=swim\n") != std::string::npos);

    target.resumeSave = "slot1";
    Clocked r(target, 60);
    r.runTo(kClockStart + 200);
    CHECK(r.game.world() && r.game.world()->file() == "two.lvl" && r.game.world()->can(kAbilitySwim));
}

// A game with Bonus Words: the status window spells a level's word, a '_' for each letter not yet taken, and a level
// without one has no Letters line.
void testBonusWord(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.objects.push_back({"word", 1, 1, 1, 1, {{"id", "w"}, {"word", "sky"}}});
    one.objects.push_back({"letter", 4, 11, 1, 1, {{"word", "w"}, {"index", "1"}}});
    one.objects.push_back({"letter", 5, 11, 1, 1, {{"word", "w"}, {"index", "2"}}});
    one.objects.push_back({"letter", 10, 2, 1, 1, {{"word", "w"}, {"index", "3"}}});
    one.objects.push_back({"exit", 30, 10, 1, 2, {}});
    GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked plain(target, 60);
    plain.newGame();
    plain.runScript();
    CHECK(plain.game.world() && joined(plain.game.statusText()).find("Letters") == std::string::npos);

    Project project;
    CHECK(!loadProject(target.path, project));
    project.objects = kExtraLetter;
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    Clocked start(target, 60);
    start.newGame();
    start.runScript();
    CHECK(has(start.game.statusText(), "Letters    ___"));
    Clocked c(target, 60);
    c.newGame();
    c.script.hold(key::kRight, 1000).wait(300);
    c.runScript();
    CHECK(has(c.game.statusText(), "Letters    SK_"));
}

// A game whose levels can shake has Options' Screen Shake, on at first, kept in settings.ini only when it's off; one
// without hasn't it. A shake moves what's drawn, on, and nothing of the play; off, the picture is as without one.
void testScreenShake(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.objects.push_back({"shake", 1, 1, 1, 1, {{"id", "q"}, {"ticks", "600"}, {"strength", "6"}}});
    one.objects.push_back({"trigger", 2, 9, 2, 3, {{"target", "q"}}});
    one.objects.push_back({"exit", 30, 10, 1, 2, {}});
    GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    const auto options = [&] {
        Clocked c(target, 60);
        c.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn); // Options
        c.runScript();
        return c.game.menuText();
    };
    CHECK(joined(options()).find("Screen Shake") == std::string::npos);
    Project project;
    CHECK(!loadProject(target.path, project));
    project.objects = kExtraShake | kExtraTrigger;
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    CHECK(has(options(), "Screen Shake: On"));
    std::vector<uint8_t> screens[2];
    int x[2] = {};
    for (const bool shake : {true, false}) {
        Preferences prefs;
        prefs.shake = shake;
        savePreferences(target.savePath, prefs);
        std::string written;
        CHECK(readText(target.savePath / "settings.ini", written));
        CHECK((written.find("screen_shake=0") != std::string::npos) == !shake);
        Preferences back;
        loadPreferences(target.savePath, back);
        CHECK(back.shake == shake);
        Clocked c(target, 60);
        c.newGame();
        c.script.hold(key::kRight, 20).wait(9);
        c.runScript();
        CHECK(c.game.world() && c.game.world()->shake() == 6);
        screens[shake ? 0 : 1] = c.game.screen().pixels;
        x[shake ? 0 : 1] = c.game.world()->player().x;
    }
    CHECK(x[0] == x[1] && screens[0] != screens[1]);
}

// Options' Sound Effects, third, is the sound card's at first, and the PC speaker's with Right; kept in settings.ini
// only when it isn't the game's own choice, so that a game's settings are as they were. A game.ini's sound_effects
// chooses it at first, and with -only takes the item out of Options, the player's choice in settings.ini passed over.
void testSoundEffectsOption(const std::filesystem::path &tmp) {
    GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    const auto settings = [&] {
        std::string text;
        return readText(target.savePath / "settings.ini", text) ? text : std::string();
    };
    const auto setGame = [&](const char *value) {
        Project project;
        CHECK(!loadProject(target.path, project));
        CHECK(parseSoundEffects(value, project.speaker, project.soundChoice));
        CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    };
    {
        Clocked c(target, 60);
        Script &s = c.script;
        s.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn); // Options
        s.press(key::kDown).press(key::kDown).press(key::kLeft);                       // as it is
        c.runScript();
        std::vector<std::string> menu = c.game.menuText();
        CHECK(menu.size() > 3 && menu[3] == "Sound Effects: Sound Card" && !c.game.sounds().speaker());
        CHECK(settings().empty());
        s.press(key::kRight);
        c.runScript();
        CHECK(has(c.game.menuText(), "Sound Effects: PC Speaker") && c.game.sounds().speaker());
        CHECK(settings().find("sound_effects=speaker\n") != std::string::npos);
        s.press(key::kDown).press(key::kReturn).press(key::kUp).press(key::kLeft); // Score Box off, and Sound Card
        c.runScript();
        CHECK(has(c.game.menuText(), "Sound Effects: Sound Card") && !c.game.sounds().speaker());
        CHECK(settings().find("sound_effects") == std::string::npos &&
              settings().find("score_box=0") != std::string::npos);
        s.press(key::kReturn); // round to PC Speaker
        c.runScript();
        CHECK(c.game.sounds().speaker());
    }
    {
        Clocked again(target, 60);
        CHECK(again.game.sounds().speaker() && again.game.preferences().speaker == true);
    }
    // The game's own choice the speaker: the player's the same is left out, the card written.
    setGame("speaker");
    Preferences prefs;
    savePreferences(target.savePath, prefs);
    {
        Clocked c(target, 60);
        c.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn);
        c.runScript();
        CHECK(has(c.game.menuText(), "Sound Effects: PC Speaker") && c.game.sounds().speaker());
        c.script.press(key::kDown).press(key::kDown).press(key::kLeft);
        c.runScript();
        CHECK(!c.game.sounds().speaker() && settings().find("sound_effects=card\n") != std::string::npos);
        c.script.press(key::kRight);
        c.runScript();
        CHECK(c.game.sounds().speaker() && settings().find("sound_effects") == std::string::npos);
    }
    // Only the one: no item, whatever settings.ini says.
    for (const bool speaker : {true, false}) {
        setGame(speaker ? "speaker-only" : "card-only");
        prefs.speaker = !speaker;
        savePreferences(target.savePath, prefs);
        Clocked c(target, 60);
        c.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn);
        c.runScript();
        CHECK(joined(c.game.menuText()).find("Sound Effects") == std::string::npos);
        CHECK(c.game.sounds().speaker() == speaker);
    }
}

// A game with items: the Controls page has Use Item and Next Item, which a game without hasn't; a bomb picked up is
// in the status window, Use Item puts one down, and a game saved in the level keeps what's carried, by name.
void testItems(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.objects.push_back({"item", 4, 11, 1, 1, {{"item", "bomb"}}});
    one.objects.push_back({"exit", 30, 10, 1, 2, {}});
    GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked plain(target, 60);
    plain.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    plain.runScript();
    CHECK(has(plain.game.lines(), "Playing") && joined(plain.game.lines()).find("Use Item") == std::string::npos);

    Project project;
    CHECK(!loadProject(target.path, project));
    ItemType bomb;
    bomb.name = "bomb";
    bomb.label = "Bomb";
    bomb.fuse = 600;
    bomb.amount = 3;
    project.items = {bomb};
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    Clocked page(target, 60);
    page.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    page.runScript();
    CHECK(has(page.game.lines(), " Use Item        B, Right Ctrl, Left Shoulder"));
    CHECK(has(page.game.lines(), " Next Item       Tab, Pad Back"));

    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.hold(key::kRight, 400).wait(300);
    c.runScript();
    const World *played = c.game.world();
    if (!played)
        return test::fail("the game's level didn't start");
    CHECK(played->carried().items[0] == 3 && played->itemOf(0) && has(c.game.statusText(), "Bomb       3 of 9"));
    s.press(uint32_t('b'));
    c.runScript();
    CHECK(c.game.world()->carried().items[0] == 2);
    CHECK(std::ranges::any_of(c.game.world()->actors(),
                              [](const Actor &a) { return a.alive && a.type == ActorType::kBomb; }));
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Bombs").press(key::kReturn);
    c.runScript();
    std::string text;
    // Saved in the level, what's carried is the level's state's; and the bomb put down with it.
    Progress saved;
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, saved));
    CHECK(std::ranges::any_of(saved.levelState, [](const std::string &line) {
        return line.rfind("carried", 0) == 0 && line.find(" items=2,") != std::string::npos &&
               line.find(" item=0,") != std::string::npos;
    }));

    target.resumeSave = "slot1";
    Clocked r(target, 60);
    r.runTo(kClockStart + 200);
    CHECK(r.game.world() && r.game.world()->carried().items[0] == 2 && r.game.world()->itemOf(0));
}

// A map's wanderers in a game: one met plays its level, and is gone once the level is done; saved on the map, the
// other walks on from where it was when the game goes on.
void testMapWanderers(const std::filesystem::path &tmp) {
    Level map = openMap();
    map.objects.push_back({"wanderer", 6, 3, 1, 1, {{"level", "one.lvl"}, {"speed", "0"}}});
    map.objects.push_back({"wanderer", 20, 5, 1, 1, {{"dir", "down"}}});
    Level one = flatLevel("One");
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    GameTarget target = writeGame(tmp, {{"map.lvl", map}, {"one.lvl", one}});
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.wait(1600).hold(key::kRight, 700);
    c.runScript();
    CHECK(c.game.world() && c.game.world()->file() == "one.lvl");
    s.press(key::kReturn).press(key::kUp, 1500).press(key::kReturn).wait(1000);
    c.runScript();
    const World *back = c.game.world();
    if (!back || !back->isMap())
        return test::fail("not back on the map");
    CHECK(c.game.progress().done.count("one.lvl") && back->player().safeTicks > 0);
    int wanderers = 0;
    for (const Actor &a : back->actors())
        wanderers += a.type == ActorType::kWanderer ? 1 : 0;
    CHECK(wanderers == 1);
    s.wait(500).press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Walk").press(key::kReturn);
    c.runScript();
    const uint64_t ticks = c.game.world() ? c.game.world()->ticks() : 0;
    std::string text;
    CHECK(readText(saveFile(target.savePath, 1), text) && text.find("\n[map state]\n") != std::string::npos);

    target.resumeSave = "slot1";
    Clocked r(target, 60);
    r.runTo(kClockStart + 100);
    CHECK(r.game.world() && r.game.world()->isMap() && r.game.world()->ticks() >= ticks && ticks > 0);
}

void testLongSign(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    std::string text;
    for (int i = 1; i <= 20; ++i)
        text += "Line " + std::to_string(i) + (i < 20 ? "\n" : "");
    one.objects.push_back({"sign", 2, 11, 1, 1, {{"text", text}}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Clocked c(target, 60);
    c.newGame();
    c.script.press(key::kUp, 300);
    c.runScript();
    CHECK(c.game.lines().size() == 20 && c.game.lines().back() == "Line 20");
    CHECK(messagePages(c.game.lines().size()) == 2);
    CHECK(c.game.world() != nullptr);
    if (!c.game.world())
        return;
    const uint64_t ticks = c.game.world()->ticks();
    const std::vector<uint8_t> first = c.game.screen().pixels;
    c.script.press(key::kReturn, 300);
    c.runScript();
    CHECK(c.game.world()->ticks() == ticks);
    CHECK(c.game.screen().pixels != first);
    c.script.press(key::kReturn, 300);
    c.runScript();
    CHECK(c.game.world()->ticks() > ticks);
}

// A secret way out made of parts in a game: three drops taken, their collection shows its message and the exit it
// hid, and the level's end counts it among the secrets; saved part way, the game goes on with the collection as it was.
void testSecretWay(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    for (const int x : {4, 5, 20})
        one.objects.push_back({"drop", x, 11, 1, 1, {{"set", "drops"}}});
    one.objects.push_back(
        {"counter", 1, 1, 1, 1, {{"id", "drops"}, {"target", "way"}, {"text", "A way opens."}, {"secret", "on"}}});
    one.objects.push_back({"exit", 20, 10, 1, 2, {{"id", "way"}, {"hidden", "yes"}}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", flatLevel("Two")}});
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.hold(key::kRight, 4000);
    c.runScript();
    CHECK(joined(c.game.lines()) == "A way opens.");
    const World *played = c.game.world();
    CHECK(played && played->tally().secretsFound == 1);
    CHECK(joined(c.game.statusText()).find("Secrets    1 of 1") != std::string::npos);
    s.press(key::kReturn).press(key::kUp, 1500);
    c.runScript();
    const std::string said = joined(c.game.lines());
    CHECK(said.find("Level Done") == 0 && said.find("Secrets") != std::string::npos);
    CHECK(said.find("1 of 1") != std::string::npos);

    // Saved with two of the three taken, and gone on with: the third opens the way.
    Clocked part(target, 60);
    part.newGame();
    part.script.hold(key::kRight, 700).wait(300);
    part.script.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    part.script.press(key::kReturn).type("Two").press(key::kReturn);
    part.runScript();
    const World *before = part.game.world();
    if (!before)
        return test::fail("the level didn't start");
    const std::vector<std::string> state = before->saveState();
    GameTarget resumed = target;
    resumed.resumeSave = "slot1";
    Clocked r(resumed, 60);
    r.runTo(kClockStart + 200);
    CHECK(r.game.world() && r.game.world()->saveState() == state);
}

// A boss fought in a game: its pattern summons, and the fight saved is gone on with as it was, what it summoned
// among it.
void testBossFight(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.objects.push_back({"enemy", 30, 11, 1, 1, {{"kind", "boss"}, {"dir", "left"}}});
    GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Project project;
    CHECK(!loadProject(target.path, project));
    CHECK(!parseProject(writeProject(project) + "\n[enemy boss]\nspeed=0\nshots=10\nboss=on\nwidth=24\n"
                                                "height=24\nscale=2\npattern=summon imp, rest 120\nsummons=1\n"
                                                "\n[enemy imp]\nspeed=0\ntouch=safe\n",
                        project));
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.wait(2000);
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Boss").press(key::kReturn);
    c.runScript();
    const World *played = c.game.world();
    if (!played)
        return test::fail("the level didn't start");
    int summoned = 0;
    for (const Actor &a : played->actors())
        summoned += a.alive && a.type == ActorType::kEnemy && a.object < 0 ? 1 : 0;
    CHECK(summoned == 1);
    const std::vector<std::string> state = played->saveState();
    target.resumeSave = "slot1";
    Clocked r(target, 60);
    r.runTo(kClockStart + 200);
    CHECK(r.game.world() && r.game.world()->saveState() == state);
}

// A game's lang/xx.txt is offered as a language at Options' end, only where there is one; chosen, the menus, the status
// window and Level Done say the game's words in it, with English for what it leaves out, and it's kept in
// settings.ini. English isn't written there, so that a game's settings are as they were.
void testLanguage(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    one.objects.push_back({"exit", 2, 10, 1, 2, {}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", flatLevel("Two")}});
    {
        Clocked c(target, 60);
        c.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn); // Options
        c.script.press(key::kUp).press(key::kReturn); // round to its last, Weather and Dark, and on
        c.runScript();
        const std::vector<std::string> menu = c.game.menuText();
        CHECK(menu.size() == 11 && menu.back() == "Weather and Dark: Off");
        std::string settings;
        CHECK(readText(target.savePath / "settings.ini", settings) && settings.find("language") == std::string::npos);
    }

    std::filesystem::create_directories(target.path / kLangFolder);
    CHECK(!writeText(target.path / kLangFolder / "xx.txt", "[words]\n"
                                                           "language = Xx\n"
                                                           "menu.main = Xx Main\n"
                                                           "menu.new_game = Xx New\n"
                                                           "menu.options = Xx Options\n"
                                                           "options.item = {value} <- {name}\n"
                                                           "options.language = Xx Language\n"
                                                           "status.in = Xx in {level}\n"
                                                           "label.score = Xx Score\n"
                                                           "label.difficulty = Xx Long Difficulty Label\n"
                                                           "skill.normal = Xx Normal\n"
                                                           "tally.title = Xx Done\n"
                                                           "menu.quit = Xx {nothing}\n"));
    Clocked c(target, 60);
    c.script.press(key::kReturn).press(key::kDown).press(key::kDown).press(key::kReturn); // Options
    c.script.press(key::kUp);
    c.runScript();
    std::vector<std::string> menu = c.game.menuText();
    CHECK(menu.size() == 12 && menu.back() == "Language: English" && c.game.words().code() == "en");
    c.script.press(key::kRight);
    c.runScript();
    menu = c.game.menuText();
    CHECK(c.game.words().code() == "xx" && c.game.preferences().language == "xx");
    CHECK(menu.size() == 12 && menu[0] == "Xx Options" && menu[1] == "100% <- Sound" &&
          menu.back() == "Xx <- Xx Language");
    Preferences saved;
    loadPreferences(target.savePath, saved);
    CHECK(saved.language == "xx");
    // The menu under it is said again in it; a line with the wrong placeholders is English.
    c.script.press(key::kEscape);
    c.runScript();
    menu = c.game.menuText();
    CHECK(!menu.empty() && menu[0] == "Xx Main" && has(menu, "Xx New") && has(menu, "Load Game") && has(menu, "Quit"));

    // Read again as the game starts, and in play: the status window's labels as wide as its longest.
    Clocked again(target, 60);
    again.newGame();
    again.script.press(key::kReturn);
    again.runScript();
    const std::vector<std::string> status = again.game.statusText();
    CHECK(!status.empty() && status[0] == "Xx in One");
    CHECK(has(status, "Xx Score" + std::string(17, ' ') + "0"));
    CHECK(has(status, "Xx Long Difficulty Label Xx Normal"));
    CHECK(has(status, "Lives" + std::string(20, ' ') + "3"));
    again.script.press(key::kReturn).press(key::kUp, 900); // the status window left, and in at the exit
    again.runScript();
    const std::vector<std::string> &done = again.game.lines();
    CHECK(!done.empty() && done[0] == "Xx Done" && has(done, "Xx Score" + std::string(17, ' ') + "0"));

    // Back to English, and it's left out of settings.ini again.
    c.script.press(key::kReturn).press(key::kUp).press(key::kLeft); // Options again, from where the menu was
    c.runScript();
    std::string settings;
    CHECK(c.game.words().code() == "en" && readText(target.savePath / "settings.ini", settings) &&
          settings.find("language") == std::string::npos);
}

// A game of two episodes, the second's levels in levels/two/ and locked till the first is finished: New Game asks
// which, a locked one can't be started, a win finishes the episode and opens the next; saves, times and high scores
// are each episode's, and older ones, without a word of episodes, are the first's.
void testEpisodes(const std::filesystem::path &tmp) {
    // Each episode a level of one name, won at its exit by the start, with points there.
    const auto won = [](const std::string &name) {
        Level level = flatLevel(name);
        level.final = true;
        level.objects.push_back({"exit", 2, 10, 1, 2, {}});
        level.objects.push_back({"points", 2, 11, 1, 1, {{"value", "100"}}});
        return level;
    };
    GameTarget target = writeGame(tmp, {{"a.lvl", won("Meadow")}});
    std::filesystem::create_directories(target.path / kLevelsFolder / "two");
    CHECK(!saveLevel(target.path / kLevelsFolder / "two" / "a.lvl", won("Cliffs")));
    Project project;
    CHECK(!loadProject(target.path, project));
    Episode one;
    one.id = "one";
    one.title = "First Trip";
    one.blurb = "Over the meadow.";
    one.picture = "trip.png";
    Episode two;
    two.id = "two";
    two.title = "Second Trip";
    two.levels = "two";
    two.needs = "one";
    two.lives = 7;
    two.story = "cliffs.txt";
    project.episodes = {one, two};
    CHECK(writeFile(target.path / "trip.png", flatPicture(100, 60, {255, 0, 0})));
    CHECK(!writeText(target.path / "cliffs.txt", "Up the cliffs."));
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    // The high scores of before the game had episodes, the first's now.
    std::filesystem::create_directories(target.savePath);
    CHECK(!writeText(target.savePath / "scores.txt", writeHighScores({{"Old Hand", 900, 0}})));

    Clocked c(target, 60);
    Script &s = c.script;
    CHECK(c.game.episode() == 0);
    s.press(key::kReturn).press(key::kReturn); // the main menu, New Game
    c.runScript();
    std::vector<std::string> menu = c.game.menuText();
    CHECK(menu.size() == 3 && menu[0] == "Choose an Episode" && menu[1] == "First Trip  Over the meadow.");
    CHECK(menu.size() == 3 && menu[2] == "Second Trip  Locked  Finish First Trip first.");
    // The first's picture over the list; the second has none.
    CHECK((pixelAt(c.game.screen(), 160, 30) == Color{255, 0, 0}));
    // Locked, it's chosen but not picked.
    s.press(key::kDown).press(key::kReturn);
    c.runScript();
    menu = c.game.menuText();
    CHECK(!menu.empty() && menu[0] == "Choose an Episode");
    CHECK((pixelAt(c.game.screen(), 160, 30) != Color{255, 0, 0}));
    s.press(key::kUp).press(key::kReturn).press(key::kReturn).press(key::kReturn, 1800); // First, One Player, Normal
    c.runScript();
    CHECK(c.game.world() && c.game.world()->level().name == "Meadow" && c.game.episode() == 0);
    CHECK(c.game.progress().episode == "one" && c.game.progress().lives == 3);
    // Saved in it, with its episode; then won.
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    s.press(key::kReturn).type("Meadow").press(key::kReturn).press(key::kReturn);
    s.press(key::kUp, 1500).press(key::kReturn).press(key::kReturn); // in at the exit, past its end and the ending
    s.type("Ace").press(key::kReturn);
    c.runScript();
    std::string text;
    Progress saved;
    CHECK(readText(saveFile(target.savePath, 1), text) && !parseProgress(text, saved) && saved.episode == "one");
    CHECK(c.game.finishedEpisodes() == std::set<std::string>{"one"});
    CHECK(readText(target.savePath / kFinishedFile, text) && parseFinished(text) == std::set<std::string>{"one"});
    // Its high scores the old with the new, in a file of its own; scores.txt as it was.
    CHECK(readText(target.savePath / "scores-one.txt", text) && parseHighScores(text).size() == 2);
    CHECK(readText(target.savePath / "scores.txt", text) && parseHighScores(text).size() == 1);
    CHECK(readText(target.savePath / "times-one.txt", text) && parseBestTimes(text).best(kNormal, "a.lvl"));
    CHECK(!std::filesystem::exists(target.savePath / "times.txt"));
    // The scores window shows the episode's, and Right the other's.
    std::vector<std::string> scores = c.game.scoresText();
    CHECK(scores.size() == 10 && scores[0].find("Old Hand") != std::string::npos &&
          scores[1].find("Ace") != std::string::npos);
    CHECK(scores.back() == "(left and right: the other episodes)");
    s.press(key::kRight);
    c.runScript();
    scores = c.game.scoresText();
    CHECK(scores.size() == 10 && scores[0] == " .");

    // Played again: the second open now, the first marked finished; the second's lives its own, from its folder.
    Clocked again(target, 60);
    again.script.press(key::kReturn).press(key::kReturn);
    again.runScript();
    menu = again.game.menuText();
    CHECK(menu.size() == 3 && menu[1] == "First Trip  Finished  Over the meadow." && menu[2] == "Second Trip");
    again.script.press(key::kDown).press(key::kReturn).press(key::kReturn).press(key::kReturn, 1800);
    again.runScript();
    CHECK(again.game.world() && again.game.world()->level().name == "Cliffs" && again.game.episode() == 1);
    CHECK(again.game.progress().episode == "two" && again.game.progress().lives == 7);
    CHECK(again.game.bestTimes() == BestTimes());
    // Its own story, in the main menu.
    again.script.press(key::kEscape);
    for (int i = 0; i < 6; ++i)
        again.script.press(key::kDown);
    again.script.press(key::kReturn);
    again.runScript();
    CHECK(joined(again.game.lines()) == "Up the cliffs.");
    again.script.press(key::kEscape).press(key::kEscape);
    again.script.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    again.script.press(key::kDown).press(key::kReturn).type("Cliffs").press(key::kReturn).press(key::kReturn);
    again.script.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn);
    again.runScript();
    menu = again.game.menuText();
    CHECK(menu.size() == 7 && menu[1].ends_with("  First Trip, Meadow, Normal, score 0"));
    CHECK(menu.size() == 7 && menu[2].ends_with("  Second Trip, Cliffs, Normal, score 0"));

    // Each gone on with in its episode, from the launcher; one older, without an episode, in the first; one of an
    // episode the game hasn't, not at all.
    std::vector<SavedGameInfo> listed = findEngine("platformer")->savedGames(target);
    CHECK(listed.size() == 2 && listed[1].label == "Cliffs: Second Trip, Cliffs, Normal, score 0");
    for (const auto &[slot, episode] : {std::pair{"slot1", 0}, {"slot2", 1}}) {
        target.resumeSave = slot;
        Clocked resumed(target, 60);
        CHECK(resumed.game.episode() == episode && resumed.game.world() &&
              resumed.game.world()->level().name == (episode == 0 ? "Meadow" : "Cliffs"));
    }
    Progress older;
    older.level = "a.lvl";
    writeSave(target, 3, older);
    target.resumeSave = "slot3";
    Clocked old(target, 60);
    CHECK(old.game.episode() == 0 && old.game.progress().episode == "one" && old.game.world() &&
          old.game.world()->level().name == "Meadow");
    older.episode = "gone";
    writeSave(target, 4, older);
    target.resumeSave = "slot4";
    Game none(old.sys, target, nullptr);
    CHECK(none.open());
    CHECK(findEngine("platformer")->savedGames(target).size() == 3);
}

// The debug keys, Shift and F2 to F7, are developer mode's: out of it they do nothing; in it God Mode walks over
// spikes, No-Clip flies, the supplies are given, the collision boxes drawn, a level is gone to by the list of the
// game's, and one is skipped. A game played with them keeps out of the high scores.
void testDebugKeys(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    for (int x = 8; x < 10; ++x)
        one.setTile(kFrontPlane, x, 11, tile::kSpikes);
    Level two = flatLevel("Two");
    two.final = true;
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", two}, {"three.lvl", flatLevel("Three")}});
    Clocked c(target, 60);
    Script &s = c.script;
    const auto debug = [&](int f) { s.press(key::kF1 + uint32_t(f) - 1); };
    c.newGame();
    c.runScript();
    // Out of developer mode, as reluva has it unless the launcher's Developer Mode is on, and in a build without them.
    setDeveloperMode(false);
    for (int f = 2; f <= 6; ++f)
        debug(f);
    c.runScript();
    setDeveloperMode(true);
    CHECK(c.game.powers() == Powers{} && !c.game.collisionBoxes() && c.game.menuText().empty());
    CHECK(!c.game.progress().cheated && c.game.note().empty());
    if (!kDeveloperKeys)
        return;
    // Held with Shift, Ctrl or Alt, each a control's, the F key is no debug key.
    for (const uint16_t mod : {keymod::kShift, keymod::kCtrl, keymod::kAlt})
        s.press(key::kF1 + 1, 300, mod);
    c.runScript();
    CHECK(c.game.powers() == Powers{} && c.game.note().empty());

    debug(2);
    c.runScript();
    CHECK(c.game.powers().god && c.game.note() == "God Mode: On" && c.game.progress().cheated);
    s.hold(key::kRight, 2000).wait(500); // over the spikes
    c.runScript();
    CHECK(c.game.world() && c.game.world()->player().state == PlayerState::kGround && c.game.menuText().empty());
    CHECK(c.game.world() && c.game.world()->player().x > 10 * kTileUnits);
    debug(2);
    debug(3);
    c.runScript();
    CHECK(!c.game.powers().god && c.game.powers().noClip && c.game.note() == "No-Clip: On");
    const int y = c.game.world()->player().y;
    s.hold(key::kUp, 500);
    c.runScript();
    CHECK(c.game.world()->player().y < y - 3 * kTileUnits);
    debug(3);
    debug(4);
    debug(6);
    c.runScript();
    CHECK(c.game.powers() == Powers{} && c.game.collisionBoxes());
    CHECK(c.game.world()->carried().ammo == 99 && c.game.world()->carried().abilities == kAllAbilities);
    for (const int held : c.game.world()->keys())
        CHECK(held == 1);
    debug(6);

    // Go to a Level: the game's levels by name and file, the one played chosen.
    debug(5);
    c.runScript();
    CHECK((c.game.menuText() ==
           std::vector<std::string>{"Go to a Level", "One  one.lvl", "Three  three.lvl", "Two  two.lvl"}));
    s.press(key::kDown).press(key::kReturn).wait(1800);
    c.runScript();
    CHECK(c.game.world() && c.game.world()->file() == "three.lvl" && c.game.menuText().empty());
    debug(5);
    s.press(key::kDown).press(key::kReturn).wait(1800);
    c.runScript();
    CHECK(c.game.world() && c.game.world()->file() == "two.lvl");
    // Skipped, the last level wins the game, which keeps out of the high scores.
    debug(7);
    s.press(key::kReturn, 500);
    c.runScript();
    CHECK(!c.sys.typing);
    CHECK(joined(c.game.lines()) == "Well done! Cheats were used in this game, so its score of " +
                                        std::to_string(c.game.progress().score) + " isn't put in the high scores.");
    std::string text;
    CHECK(!readText(target.savePath / "scores.txt", text) || parseHighScores(text).empty());
    // A new game starts without the powers, and isn't marked.
    s.press(key::kReturn).press(key::kReturn).press(key::kReturn).press(key::kReturn).press(key::kReturn).wait(1800);
    c.runScript();
    CHECK(c.game.world() && c.game.powers() == Powers{} && !c.game.progress().cheated);
}

// No-Clip isn't turned off inside a wall, which would leave the player stuck there, but once out of it; the game isn't
// saved there; and a saved game that can't be loaded leaves the game being played its powers.
void testDebugKeysKept(const std::filesystem::path &tmp) {
    if (!kDeveloperKeys)
        return;
    Level one = flatLevel("One");
    for (int x = 4; x < 12; ++x)
        for (int y = 0; y < 12; ++y)
            one.setTile(kFrontPlane, x, y, tile::kStone);
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}});
    Progress gone;
    gone.level = "gone.lvl";
    writeSave(target, 1, gone);
    Clocked c(target, 60);
    Script &s = c.script;
    const auto debug = [&](int f) { s.press(key::kF1 + uint32_t(f) - 1); };
    c.newGame();
    debug(3);
    s.hold(key::kRight, 400);
    debug(3);
    c.runScript();
    CHECK(c.game.world() && c.game.world()->inWall(0));
    CHECK(c.game.powers().noClip && c.game.note() == "No-Clip stays on inside a wall");
    // Nor saved there, No-Clip not being saved: main menu, Save Game.
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kDown).press(key::kReturn).wait(300);
    c.runScript();
    CHECK(joined(c.game.lines()) == "The game can't be saved with a player inside a wall: they would be stuck there.");
    s.press(key::kReturn).press(key::kEscape).wait(300);
    c.runScript();
    CHECK(c.game.menuText().empty() && c.game.world()->inWall(0));
    for (int slot = 2; slot <= kSaveSlots; ++slot)
        CHECK(!std::filesystem::exists(saveFile(target.savePath, slot)));
    s.hold(key::kRight, 1000);
    debug(3);
    c.runScript();
    CHECK(!c.game.world()->inWall(0) && !c.game.powers().noClip && c.game.note() == "No-Clip: Off");

    // Main menu, Load, its first slot, Yes: the level it was saved in is gone.
    debug(2);
    s.press(key::kEscape).press(key::kDown).press(key::kDown).press(key::kReturn).press(key::kReturn);
    s.press(key::kDown).press(key::kReturn).wait(300);
    c.runScript();
    CHECK(joined(c.game.lines()) == "That saved game can't be loaded.");
    CHECK(c.game.powers().god && c.game.world() && c.game.world()->file() == "one.lvl");
}

// A menu too long for the screen, Go to a Level's in a game of many levels, marks what's hidden above it in the line
// under its title, and what's hidden below in a line under its items.
void testLongMenu(const std::filesystem::path &tmp) {
    if (!kDeveloperKeys)
        return;
    std::vector<std::pair<std::string, Level>> levels;
    for (int i = 1; i <= 20; ++i) {
        const std::string number = (i < 10 ? "0" : "") + std::to_string(i);
        levels.push_back({"l" + number + ".lvl", flatLevel("Level " + number)});
    }
    const GameTarget target = writeGame(tmp, levels);
    Clocked c(target, 60);
    Script &s = c.script;
    c.newGame();
    s.press(key::kF1 + 4).wait(100);
    c.runScript();
    CHECK(c.game.menuText().size() == 21);
    // The panel as tall as the screen allows, its first item's line two under the title's.
    const Surface &screen = c.game.screen();
    const int fit = (screen.h - 16) / font::kLineHeight - 2;
    const int top = (screen.h - ((fit + 2) * font::kLineHeight + 16)) / 2 + 9 + font::kLineHeight;
    const int bottom = top + fit * font::kLineHeight;
    // In the middle, where no item's mark of the one chosen is.
    const auto marked = [&](int line) {
        for (int y = line; y < line + font::kLineHeight; ++y)
            for (int x = screen.w / 2 - 4; x <= screen.w / 2 + 4; ++x)
                if (pixelAt(screen, x, y) == Color{255, 255, 85})
                    return true;
        return false;
    };
    CHECK(!marked(top) && marked(bottom));
    for (int i = 0; i < 10; ++i)
        s.press(key::kDown);
    s.wait(100);
    c.runScript();
    CHECK(marked(top) && marked(bottom));
    for (int i = 0; i < 9; ++i)
        s.press(key::kDown);
    s.wait(100);
    c.runScript();
    CHECK(marked(top) && !marked(bottom));
}

// The players' cheats, typed in a level: they work only built in, allowed by the launcher's Allow Cheats and by the
// game's cheats=, and a game played with one has no best time and no high score; a saved game remembers it.
void testCheats(const std::filesystem::path &tmp) {
    Level one = flatLevel("One");
    one.next = "two.lvl";
    Level two = flatLevel("Two");
    two.final = true;
    two.objects.push_back({"exit", 2, 10, 1, 2, {}});
    const GameTarget target = writeGame(tmp, {{"one.lvl", one}, {"two.lvl", two}});
    {
        Clocked c(target, 60);
        Script &s = c.script;
        const auto type = [&](const std::string &code) {
            for (const char letter : code)
                s.press(uint32_t(letter), 50);
        };
        c.newGame();
        c.runScript();
        const int lives = c.game.progress().lives;
        // Not with the launcher's Allow Cheats off, nor in a build without them.
        setCheatsAllowed(false);
        CHECK(!c.game.cheatsOn());
        type("lively");
        c.runScript();
        setCheatsAllowed(true);
        CHECK(c.game.cheatsOn() == kCheatsBuilt);
        CHECK(c.game.world()->carried().lives == lives && !c.game.progress().cheated && c.game.note().empty());
        if (!kCheatsBuilt)
            return;
        // Other letters before and between codes don't matter; a code's own letters must come together.
        type("qlively");
        c.runScript();
        CHECK(c.game.progress().lives == lives + 5 && c.game.world()->carried().lives == lives + 5);
        CHECK(c.game.progress().cheated && c.game.note() == "Cheat: 5 more lives");
        type("plenxty");
        c.runScript();
        CHECK(c.game.world()->carried().ammo == 5);
        type("plenty");
        c.runScript();
        CHECK(c.game.world()->carried().ammo == 99 && c.game.note() == "Cheat: full shots and a key of each colour");
        type("jumpover");
        s.wait(1800);
        c.runScript();
        CHECK(c.game.world() && c.game.world()->file() == "two.lvl" && c.game.progress().done.count("one.lvl") == 1);
        // In at the exit, past its end and the ending: no best time, no high score.
        s.press(key::kUp, 1500).press(key::kReturn).press(key::kReturn);
        c.runScript();
        CHECK(!c.sys.typing);
        CHECK(joined(c.game.lines()).rfind("Well done! Cheats were used in this game", 0) == 0);
        std::string text;
        CHECK(!readText(target.savePath / "scores.txt", text) || parseHighScores(text).empty());
        CHECK(!readText(target.savePath / "times.txt", text) || !parseBestTimes(text).best(kNormal, "two.lvl"));
    }
    // A saved game played with cheats is still marked once loaded, and kept out of the high scores.
    {
        Progress cheated;
        cheated.level = "two.lvl";
        cheated.cheated = true;
        writeSave(target, 1, cheated);
        GameTarget resumed = target;
        resumed.resumeSave = "slot1";
        Clocked c(resumed, 60);
        c.script.wait(1800).press(key::kUp, 1500).press(key::kReturn).press(key::kReturn);
        c.runScript();
        CHECK(c.game.progress().cheated && !c.sys.typing);
        CHECK(joined(c.game.lines()).rfind("Well done! Cheats were used in this game", 0) == 0);
    }
    // A game whose game.ini says cheats=0 takes none.
    Project project;
    project.title = "Test Game";
    project.start = "one.lvl";
    project.cheats = false;
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    Clocked c(target, 60);
    c.newGame();
    c.runScript();
    const int lives = c.game.progress().lives;
    CHECK(!c.game.cheatsOn());
    for (const char letter : std::string("lively"))
        c.script.press(uint32_t(letter), 50);
    c.runScript();
    CHECK(c.game.world()->carried().lives == lives && !c.game.progress().cheated);
}

// Typing a cheat uses no control: no letter of a cheat word is a playing control's by default, the second player's
// included, and in a game with weapons, typed in play, the weapon in hand stays.
void testCheatLetters(const std::filesystem::path &tmp) {
    for (const input::Action &action : controlActions())
        for (const std::string &binding : action.defaultBindings)
            if (binding.size() == 5 && binding.starts_with("key:") && std::isalpha(uint8_t(binding[4])))
                for (const char *word : {"plenty", "lively", "jumpover"})
                    CHECK(std::string_view(word).find(char(std::tolower(uint8_t(binding[4])))) ==
                          std::string_view::npos);
    if (!kCheatsBuilt)
        return;
    const GameTarget target = writeGame(tmp, {{"one.lvl", flatLevel("One")}});
    Project project;
    project.title = "Test Game";
    project.start = "one.lvl";
    Weapon fan;
    fan.name = "fan";
    project.weapons.push_back(fan);
    CHECK(!writeText(target.path / kProjectFile, writeProject(project)));
    Clocked c(target, 60);
    c.newGame();
    c.runScript();
    for (const char letter : std::string("plentylively"))
        c.script.press(uint32_t(letter), 50);
    c.runScript();
    CHECK(c.game.world() && c.game.world()->carried().weapons == 1 && c.game.note() == "Cheat: 5 more lives");
    CHECK(c.game.world()->carried().weapon[0] == -1);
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
               {"pad tap", [](const std::filesystem::path &tmp) { testPadTap(tmp); }},
               {"best times", [](const std::filesystem::path &tmp) { testBestTimes(tmp); }},
               {"try again", [](const std::filesystem::path &tmp) { testTryAgain(tmp); }},
               {"unreadable again", [](const std::filesystem::path &tmp) { testUnreadableAgain(tmp); }},
               {"empty name", [](const std::filesystem::path &tmp) { testEmptyName(tmp); }},
               {"score name", [](const std::filesystem::path &tmp) { testScoreName(tmp); }},
               {"music instruments", [](const std::filesystem::path &tmp) { testInstruments(tmp); }},
               {"no editor", [](const std::filesystem::path &tmp) { testNoEditor(tmp); }},
#if !RELUVA_PLATFORMER_EDITOR
               {"no editor built", [](const std::filesystem::path &tmp) { testNoEditorBuilt(tmp); }},
#endif
               {"controls page", [](const std::filesystem::path &tmp) { testControlsPage(tmp); }},
               {"volume options", [](const std::filesystem::path &tmp) { testVolumeOptions(tmp); }},
               {"game speed", [](const std::filesystem::path &tmp) { testGameSpeed(tmp); }},
               {"endless lives", [](const std::filesystem::path &tmp) { testEndlessLives(tmp); }},
               {"skill lives", [](const std::filesystem::path &tmp) { testSkillLives(tmp); }},
               {"tally", [](const std::filesystem::path &tmp) { testTally(tmp); }},
               {"save slots", [](const std::filesystem::path &tmp) { testSaveSlots(tmp); }},
               {"save in a level", [](const std::filesystem::path &tmp) { testSaveInLevel(tmp); }},
               {"story pictures", [](const std::filesystem::path &tmp) { testStoryPictures(tmp); }},
               {"story motion", [](const std::filesystem::path &tmp) { testStoryMotion(tmp); }},
               {"effects options", [](const std::filesystem::path &tmp) { testEffectsOptions(tmp); }},
               {"texts preview", [](const std::filesystem::path &tmp) { testTextsPreview(tmp); }},
               {"title demo", [](const std::filesystem::path &tmp) { testTitleDemo(tmp); }},
               {"widescreen", [](const std::filesystem::path &tmp) { testWidescreen(tmp); }},
               {"level done", [](const std::filesystem::path &tmp) { testLevelDone(tmp); }},
               {"fades", [](const std::filesystem::path &tmp) { testFades(tmp); }},
               {"two players", [](const std::filesystem::path &tmp) { testTwoPlayerGame(tmp); }},
               {"exit ways", [](const std::filesystem::path &tmp) { testExitWays(tmp); }},
               {"long sign", [](const std::filesystem::path &tmp) { testLongSign(tmp); }},
               {"abilities", [](const std::filesystem::path &tmp) { testAbilities(tmp); }},
               {"items", [](const std::filesystem::path &tmp) { testItems(tmp); }},
               {"bonus word", [](const std::filesystem::path &tmp) { testBonusWord(tmp); }},
               {"screen shake", [](const std::filesystem::path &tmp) { testScreenShake(tmp); }},
               {"sound effects option", [](const std::filesystem::path &tmp) { testSoundEffectsOption(tmp); }},
               {"map wanderers", [](const std::filesystem::path &tmp) { testMapWanderers(tmp); }},
               {"language", [](const std::filesystem::path &tmp) { testLanguage(tmp); }},
               {"secret way", [](const std::filesystem::path &tmp) { testSecretWay(tmp); }},
               {"boss fight", [](const std::filesystem::path &tmp) { testBossFight(tmp); }},
               {"episodes", [](const std::filesystem::path &tmp) { testEpisodes(tmp); }},
               {"debug keys", [](const std::filesystem::path &tmp) { testDebugKeys(tmp); }},
               {"debug keys kept", [](const std::filesystem::path &tmp) { testDebugKeysKept(tmp); }},
               {"long menu", [](const std::filesystem::path &tmp) { testLongMenu(tmp); }},
               {"cheats", [](const std::filesystem::path &tmp) { testCheats(tmp); }},
               {"cheat letters", [](const std::filesystem::path &tmp) { testCheatLetters(tmp); }},
           });

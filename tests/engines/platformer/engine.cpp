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
//   reluva-tests platformer.engine [--update]

#include "common/headless_system.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/sample/sample_game.h"
#include "engines/registry.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstring>
#include <filesystem>
#include <string>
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

} // namespace

static const reluva::test::Suite kSuite("platformer.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero menus: walks the menus without a window, by the game's
// own scripts, and plays the battles they lead to.

#include "common/fs.h"
#include "common/random.h"
#include "devtools/tool.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/game.h"
#include "engines/zero/tools/blind_player.h"
#include "engines/zero/tools/blind_renderer.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

constexpr float kFrame = 1.0f / 30;
constexpr int kLongestWait = 30 * 60; // frames
constexpr int kRate = 44100;
constexpr int kWander = 400;      // things done
constexpr size_t kTold = 8;       // of them, that led to an error
constexpr int kLongestPause = 30; // frames between them
constexpr int kAgainAfter = 60;   // frames
constexpr int kPlayed = 300;      // frames, of a battle that's left

// The menus, and what's been done to them from the command line.
class Walk {
public:
    Walk(swbf::Game &game, audio::Mixer &mixer) : _game(game), _mixer(mixer) {}

    // A step: "enter", "esc", "up" and so on; "x,y" a click there; "=text"
    // typed; "~screen" waits for one; "!code" runs a script; a number waits
    // so many seconds; "?" lists the texts shown; "*seed" does kWander things
    // by chance, to find the scripts' errors. "win", "lose" and "leave" do the
    // last key or click again and again until a battle begins, and go through
    // that to the menus after it. "win:enter/10,20" does those named, one after another.
    bool step(const std::string &step) {
        const std::string how = step.substr(0, step.find(':'));
        if (how == "win" || how == "lose" || how == "leave") {
            _again.clear();
            for (size_t at = how.size(); at < step.size();) {
                const size_t end = std::min(step.find('/', at + 1), step.size());
                _again.push_back(step.substr(at + 1, end - at - 1));
                at = end;
            }
            if (_again.empty())
                _again.push_back(_last);
            return fight(how);
        }
        if (step == "?") {
            list();
            return true;
        }
        if (step[0] == '~')
            return waitFor(step.substr(1));
        if (step[0] == '*') {
            wander(uint32_t(std::strtoul(step.c_str() + 1, nullptr, 10)));
            return true;
        }
        if (step[0] == '!') {
            _game.shell().host().runText(step.substr(1));
        } else if (step[0] == '=') {
            for (const char c : step.substr(1)) {
                Event event;
                event.type = EventType::kTextInput;
                event.text[0] = c;
                _game.shell().handle(event);
            }
        } else if (const size_t comma = step.find(','); comma != std::string::npos) {
            click(std::atoi(step.c_str()), std::atoi(step.c_str() + comma + 1));
            _last = step;
        } else if ((step[0] >= '0' && step[0] <= '9') || step[0] == '.') {
            for (int i = 0; i < int(std::atof(step.c_str()) / double(kFrame)); ++i)
                frame();
        } else if (const uint32_t key = keyNamed(step)) {
            press(key);
            _last = step;
        } else {
            std::fprintf(stderr, "there's no step %s\n", step.c_str());
            return false;
        }
        frame();
        frame();
        return true;
    }

    void frame() {
        _game.update(kFrame);
        _game.draw();
    }

    // What shows: the screen, and a popup or an error over it.
    std::string shown() const {
        const InterfaceScreens &screens = _game.shell().screens();
        return screens.screen() + (screens.popup().empty() ? "" : " + " + screens.popup()) +
               (screens.error().empty() ? "" : " + " + screens.error());
    }

    // The texts on the screen and where: "x,y text".
    void list() const {
        for (const Shown &text : texts())
            std::printf("  %d,%d %s\n", text.x, text.y, text.text.c_str());
    }

    // What went wrong in the scripts, those of the battles too.
    std::set<std::string> problems() const {
        std::set<std::string> out = _problems;
        out.insert(_game.shell().problems().begin(), _game.shell().problems().end());
        return out;
    }

private:
    struct Shown {
        int x = 0;
        int y = 0;
        std::string text;
    };

    std::vector<Shown> texts() const {
        std::vector<Shown> out;
        for (const InterfaceObject *top : _game.shell().screens().shown())
            listIn(*top, out);
        return out;
    }

    static void listIn(const InterfaceObject &object, std::vector<Shown> &out) {
        if (!object.visible)
            return;
        const auto *text = dynamic_cast<const InterfaceText *>(&object);
        if (text && !text->text.empty()) {
            const gfx::Mat4 place = placeOf(object, float(swbf::kShellWidth), float(swbf::kShellHeight));
            const InterfaceRect rect = object.displayRect();
            const gfx::Vec3 at =
                gfx::transformPoint(place, {(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2, 0});
            out.push_back({int(at[0]), int(at[1]), swbf::toUtf8(text->text)});
        }
        for (const auto &child : object.children)
            listIn(*child, out);
    }

    // Clicks what's shown and presses keys, saying what led to each error.
    void wander(uint32_t seed) {
        std::mt19937 generator(seed);
        std::deque<std::string> steps;
        auto known = _game.shell().problems();
        for (int i = 0; i < kWander && !_game.shell().isEntering() && !_game.shell().isLeaving(); ++i) {
            const std::vector<Shown> on = texts();
            std::string did = shown() + ": ";
            if (const uint32_t what = random::below(generator, 10); what < 7 && !on.empty()) {
                const Shown &text = on[random::below(generator, uint32_t(on.size()))];
                click(text.x, text.y);
                did += "click " + text.text;
            } else {
                static constexpr std::array kKeys{"enter", "esc", "up", "down", "left", "right", "space", "back"};
                const std::string name = kKeys[random::below(generator, uint32_t(kKeys.size()))];
                press(keyNamed(name));
                did += name;
            }
            steps.push_back(did);
            if (steps.size() > kTold)
                steps.pop_front();
            const int wait = random::between(generator, 1, kLongestPause);
            for (int j = 0; j < wait; ++j)
                frame();
            const auto &problems = _game.shell().problems();
            if (problems.size() == known.size())
                continue;
            for (const std::string &problem : problems)
                if (known.insert(problem).second)
                    std::printf("%s, after:\n", problem.c_str());
            for (const std::string &step : steps)
                std::printf("  %s\n", step.c_str());
        }
    }

    static uint32_t keyNamed(const std::string &name) {
        static const std::map<std::string, uint32_t> kNames{
            {"enter", key::kReturn}, {"esc", key::kEscape},  {"up", key::kUp},       {"down", key::kDown},
            {"left", key::kLeft},    {"right", key::kRight}, {"space", key::kSpace}, {"back", key::kBackspace}};
        const auto it = kNames.find(name);
        return it == kNames.end() ? 0 : it->second;
    }

    void press(uint32_t key) {
        Event event;
        event.type = EventType::kKeyDown;
        event.key = key;
        _game.shell().handle(event);
        frame();
        event.type = EventType::kKeyUp;
        _game.shell().handle(event);
    }

    void click(int x, int y) {
        // The scripts only look at what's under the mouse as it moves.
        Event event;
        event.type = EventType::kMouseMove;
        event.mouseY = y;
        for (const int at : {x + 1, x}) {
            event.mouseX = at;
            _game.shell().handle(event);
            frame();
        }
        event.type = EventType::kMouseDown;
        event.button = MouseButton::kLeft;
        _game.shell().handle(event);
        frame();
        event.type = EventType::kMouseUp;
        _game.shell().handle(event);
    }

    bool waitFor(const std::string &screen) {
        for (int i = 0; i < kLongestWait && _game.shell().screens().screen() != screen; ++i)
            frame();
        return _game.shell().screens().screen() == screen;
    }

    // Does the last thing done until a battle begins.
    bool enterBattle() {
        for (int i = 0; i < kLongestWait && !_game.battle(); ++i) {
            if (i % kAgainAfter == 0 && !_game.isLoading() && !_game.shell().isEntering())
                step(_again[size_t(i / kAgainAfter) % _again.size()]);
            frame();
            if (const Error err = _game.goOn()) {
                std::fprintf(stderr, "%s\n", err.message.c_str());
                return false;
            }
        }
        return _game.battle() != nullptr;
    }

    bool fight(const std::string &how) {
        int helped = 0;
        _game.setPrepare([&](swbf::BattleGame &battle, const swbf::Mission &mission) {
            std::printf("  %s as team %d", mission.map.c_str(), mission.side);
            helped = how == "lose" ? 3 - mission.side : mission.side;
            tools::helpTeam(battle, helped);
        });
        if (!enterBattle())
            return false;
        swbf::BattleGame &battle = *_game.battle();
        bool done = true;
        if (how == "leave") {
            for (int i = 0; i < kPlayed; ++i)
                battle.update(kFrame);
            _game.shell().host().runText("ScriptCB_QuitToShell()");
            battle.update(kFrame);
            std::printf(": left");
        } else {
            done = tools::playToEnd(battle, _mixer, helped).done;
            std::printf(": %s", !done ? "without an end" : battle.isWon() ? "won" : "lost");
        }
        for (const std::string &problem : _game.shell().problems())
            _problems.insert(problem);
        if (const Error err = _game.goOn()) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return false;
        }
        frame();
        std::printf("; %s\n", shown().c_str());
        return done;
    }

    swbf::Game &_game;
    audio::Mixer &_mixer;
    std::string _last = "enter";
    std::vector<std::string> _again; // done until a battle begins
    std::set<std::string> _problems;
};

int cmdMenus(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool zero menus <game folder> <save folder> [step ...]\n"
                             "a step: enter esc up down left right space back, x,y (a click), =text, seconds,\n"
                             "~screen (waits for it), !code (a script), ? (lists the texts shown),\n"
                             "win lose leave (the last key or click again until a battle, and through that),\n"
                             "win:step/step (those, in turn, until then),\n"
                             "*seed (many by chance, to find errors)\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    BlindRenderer renderer;
    audio::Mixer mixer(kRate);
    swbf::Game game(renderer, mixer, catalog, 1);
    if (!err)
        err = game.start(swbf::ShellState(*dir, argv[3]));
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    bool ok = true;
    Walk walk(game, mixer);
    walk.frame();
    for (int i = 4; i < argc && ok; ++i) {
        ok = walk.step(argv[i]);
        std::printf("%s: %s\n", argv[i], walk.shown().c_str());
        std::fflush(stdout);
    }
    for (const swbf::Mission &mission : game.shell().missions())
        if (game.shell().isEntering())
            std::printf("to play: %s\n", mission.map.c_str());
    const std::set<std::string> problems = walk.problems();
    for (const std::string &problem : problems)
        std::printf("problem: %s\n", problem.c_str());
    return ok && problems.empty() ? 0 : 1;
}

const Commands kCommands("zero", {{"menus", "<game folder> <save folder> [step ...]",
                                   "walk the menus without a window, by the game's own scripts", cmdMenus}});

} // namespace

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Jedi engine command for the game with its menus: does what
// it's told in it, with no window, and takes pictures.

#include "devtools/tool.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/front_end.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/pages/describe.h"
#include "engines/jedi/tools/shots.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::Event;
using reluva::EventType;
namespace jedi = reluva::jedi;
namespace key = reluva::key;

constexpr const char *kUsage =
    "usage: reluva-tool jedi menus <install> [--player <folder>] [--agent <name>:<mission>]\n"
    "                              [--shots <folder>] <action>...\n"
    "  --player: where the player's files are kept; without it there are none yet\n"
    "  --agent: one more agent, who has come as far as a mission\n"
    "  --shots: where the pictures go; without it only their checksums are told\n"
    "  actions, done one after another, and at the end the game is left:\n"
    "    key:<name>     a key: a letter, or enter, escape, space, tab, backspace, up, down,\n"
    "                   left, right, pageup, pagedown or f1\n"
    "    up:<name>      a key let go of, for the missions: until then it's held\n"
    "    turn:<steps>   the mouse, by its own steps to the right\n"
    "    type:<text>    typing\n"
    "    move:<x>,<y>   the mouse; press and release are its button\n"
    "    joystick       a button of the joystick\n"
    "    wait:<ms>      nothing for a while\n"
    "    shot:<name>    a picture\n";

constexpr uint64_t kActionMillis = 200;

std::optional<uint32_t> keyNamed(const std::string &name) {
    static constexpr std::pair<const char *, uint32_t> kNames[] = {
        {"enter", key::kReturn},  {"escape", key::kEscape},       {"space", key::kSpace}, {"tab", key::kTab},
        {"up", key::kUp},         {"backspace", key::kBackspace}, {"down", key::kDown},   {"left", key::kLeft},
        {"pageup", key::kPageUp}, {"pagedown", key::kPageDown},   {"right", key::kRight}, {"f1", key::kF1},
    };
    for (const auto &[known, code] : kNames)
        if (name == known)
            return code;
    return name.size() == 1 ? std::optional<uint32_t>(uint8_t(name[0])) : std::nullopt;
}

/** The player. */
class ScriptedSystem : public jedi::ShotSystem {
public:
    void takeShots(std::filesystem::path folder) { _shots = std::move(folder); }
    /** Adds an action; false if there is none like it. */
    bool add(const std::string &action) {
        const size_t colon = action.find(':');
        const std::string verb = action.substr(0, colon);
        const std::string what = colon == std::string::npos ? "" : action.substr(colon + 1);
        Event event;
        if (verb == "key" || verb == "up") {
            const std::optional<uint32_t> named = keyNamed(what);
            if (!named)
                return false;
            event.type = verb == "key" ? EventType::kKeyDown : EventType::kKeyUp;
            event.key = *named;
        } else if (verb == "turn") {
            event.type = EventType::kMouseMove;
            event.moveX = float(std::atof(what.c_str()));
        } else if (verb == "type" && what.size() < sizeof event.text) {
            event.type = EventType::kTextInput;
            std::memcpy(event.text, what.c_str(), what.size() + 1);
        } else if (verb == "move") {
            event.type = EventType::kMouseMove;
            if (std::sscanf(what.c_str(), "%d,%d", &_x, &_y) != 2)
                return false;
        } else if (verb == "press" || verb == "release") {
            event.type = verb == "press" ? EventType::kMouseDown : EventType::kMouseUp;
            event.button = reluva::MouseButton::kLeft;
        } else if (verb == "joystick") {
            event.type = EventType::kJoyButtonDown;
        } else if (verb != "wait" && verb != "shot") {
            return false;
        }
        event.mouseX = _x;
        event.mouseY = _y;
        _actions.push_back({_time, event, verb == "shot" ? what : std::string()});
        _time += verb == "wait" ? std::strtoull(what.c_str(), nullptr, 10) : kActionMillis;
        return true;
    }

    bool pollEvent(Event &event) override {
        while (!_actions.empty() && _actions.front().time <= getMillis()) {
            const Action action = std::move(_actions.front());
            _actions.pop_front();
            if (!action.shot.empty())
                shoot(action);
            event = action.event;
            if (event.type != EventType::kNone)
                return true;
        }
        if (!_actions.empty() || getMillis() < _time)
            return false;
        event = {};
        event.type = EventType::kQuit;
        return true;
    }

private:
    struct Action {
        uint64_t time;
        Event event;
        std::string shot;
    };

    void shoot(const Action &action) const {
        const reluva::image::Image shot = picture(action.event.mouseX, action.event.mouseY);
        jedi::Checksum sum;
        sum.add(shot.rgba);
        std::printf("%-12s %016" PRIx64 "\n", action.shot.c_str(), sum.value());
        if (!_shots.empty())
            write(_shots / (action.shot + ".png"), shot);
    }

    std::filesystem::path _shots;
    std::deque<Action> _actions;
    uint64_t _time = kActionMillis; // when the next one is
    int _x = 0;
    int _y = 0;
};

int cmdMenus(int argc, char **argv) {
    std::filesystem::path player;
    std::vector<std::pair<std::string, int>> agents;
    ScriptedSystem system;
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--player") && i + 1 < argc) {
            player = argv[++i];
        } else if (!std::strcmp(argv[i], "--shots") && i + 1 < argc) {
            system.takeShots(argv[++i]);
        } else if (!std::strcmp(argv[i], "--agent") && i + 1 < argc && std::strchr(argv[i + 1], ':')) {
            const std::string agent = argv[++i];
            const size_t colon = agent.rfind(':');
            agents.emplace_back(agent.substr(0, colon), std::atoi(agent.c_str() + colon + 1));
        } else if (!system.add(argv[i])) {
            std::fprintf(stderr, "no such action: %s\n", argv[i]);
            argc = 0;
        }
    }
    if (argc < 3) {
        std::fprintf(stderr, "%s", kUsage);
        return 2;
    }
    jedi::GameFiles files;
    Error err = files.open(argv[2]);
    jedi::CutScenes scenes(system, files, nullptr, {});
    if (!err)
        err = scenes.open();
    jedi::PlayerFiles kept(player.empty() ? player : argv[2], player);
    kept.read();
    for (const auto &[name, mission] : agents) {
        const auto place = std::ranges::find_if(kept.agents, &jedi::Agent::empty);
        if (place == kept.agents.end())
            break;
        place->start(name);
        place->setMission(mission);
        place->setReached(mission);
    }
    jedi::FrontEnd game(system, files, scenes, kept, nullptr);
    if (!err)
        err = game.open();
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    game.run();
    return 0;
}

const Commands kCommands("jedi",
                         {{"menus",
                           "<install> [--player <folder>] [--agent <name>:<mission>] [--shots <folder>] <action>...",
                           "do things in the menus, and take pictures of them", cmdMenus}});

} // namespace

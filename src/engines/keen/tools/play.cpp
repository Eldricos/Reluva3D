// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's `keen play`: plays a game from a script, without a window,
// and keeps pictures of what it shows.

#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/keen/tools/keys.h"
#include "engines/registry.h"
#include "image/image.h"

#include <array>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

/** Goes through a script as the game's time passes, and leaves the game at its end. */
class ScriptedSystem : public HeadlessSystem {
public:
    ScriptedSystem(std::istream &script, std::filesystem::path pictures) : _pictures(std::move(pictures)) {
        for (std::string line; std::getline(script, line);) {
            std::istringstream words(line.substr(0, line.find('#')));
            std::vector<std::string> command;
            for (std::string word; words >> word;)
                command.push_back(word);
            if (!command.empty())
                _script.push_back(std::move(command));
        }
    }

    void setPalette(const Color *colors, int start, int count) override {
        for (int i = 0; i < count; ++i)
            _palette[size_t(start + i)] = colors[i];
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = screen;
    }
    bool pollEvent(Event &event) override {
        while (_events.empty() && getMillis() >= _nextCommand && !_script.empty()) {
            const std::vector<std::string> command = _script.front();
            _script.pop_front();
            obey(command);
        }
        if (_events.empty() && _script.empty() && getMillis() >= _nextCommand) {
            event = {};
            event.type = EventType::kQuit;
            return !std::exchange(_quit, true);
        }
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    void showError(const std::string &title, const std::string &text) override {
        std::printf("%s: %s\n", title.c_str(), text.c_str());
    }

private:
    void key(const std::string &name, bool down) {
        Event event;
        event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        event.key = keen::keyNamed(name);
        _events.push_back(event);
    }
    void obey(const std::vector<std::string> &command) {
        constexpr int kTapMillis = 100;
        const std::string &name = command[0];
        if (name == "wait" && command.size() > 1) {
            _nextCommand = getMillis() + uint64_t(parseNumber(command[1].c_str()));
        } else if (name == "shot" && command.size() > 1) {
            shoot(command[1]);
        } else if (name == "tap") {
            // Each in turn.
            std::vector<std::vector<std::string>> parts;
            for (size_t i = 1; i < command.size(); ++i)
                for (const char *part : {"press", "wait", "release", "wait"})
                    parts.push_back({part, part[0] == 'w' ? std::to_string(kTapMillis) : command[i]});
            _script.insert(_script.begin(), parts.begin(), parts.end());
        } else {
            for (size_t i = 1; i < command.size(); ++i)
                key(command[i], name == "press");
        }
    }
    void shoot(const std::string &name) {
        image::Image picture;
        picture.w = _screen.w;
        picture.h = _screen.h;
        for (int y = 0; y < _screen.h; ++y) {
            for (int x = 0; x < _screen.w; ++x) {
                const Color color = _palette[_screen.row(y)[x]];
                picture.rgba.insert(picture.rgba.end(), {color.r, color.g, color.b, 255});
            }
        }
        writeFile(_pictures / (name + ".png"), image::encodePng(picture));
    }

    std::filesystem::path _pictures;
    std::deque<std::vector<std::string>> _script;
    std::deque<Event> _events;
    std::array<Color, 256> _palette = {};
    Surface _screen;
    uint64_t _nextCommand = 0;
    bool _quit = false;
};

int cmdPlay(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: reluva-tool keen play <game folder> <game id> <script> <folder> [resume]\n");
        return 2;
    }
    std::ifstream script(argv[4]);
    if (!script) {
        std::fprintf(stderr, "%s can't be read\n", argv[4]);
        return 1;
    }
    const std::filesystem::path folder = argv[5];
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    ScriptedSystem system(script, folder);
    GameTarget target;
    target.engineId = "keen";
    target.gameId = argv[3];
    target.path = argv[2];
    target.savePath = folder;
    target.resumeSave = argc > 6 ? argv[6] : "";
    const Error err = findEngine("keen")->create(system, target)->run();
    std::printf("%s\n", err ? err.message.c_str() : "left the game");
    return err ? 1 : 0;
}

const Commands kCommands("keen",
                         {{"play", "<game folder> <game id> <script> <folder> [resume]",
                           "play a game from a script (wait <ms>, tap, press and release <key>..., shot <name>), and "
                           "keep its pictures and saves in a folder",
                           cmdPlay}});

} // namespace

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's TerraGlyph command that plays the game as reluva does, on
// a System with no window, for a time, with keys and clicks at given
// moments (docs/engines/terraglyph/systems/running.md).

#include "common/events.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "image/image.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using namespace reluva;

// The headless System, its clock kept with the real one, as the game's own
// threads go on by themselves; events at given times, and a screen a
// second written as a TGA.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    std::filesystem::path shots;
    uint64_t quitAt = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (shots.empty() || getMillis() / 1000 == _lastShot)
            return;
        _lastShot = getMillis() / 1000;
        image::Image picture;
        picture.w = s.w;
        picture.h = s.h;
        picture.rgba = s.pixels;
        char name[32];
        std::snprintf(name, sizeof name, "%06llu.tga", static_cast<unsigned long long>(getMillis()));
        writeFile(shots / name, image::encodeTga(picture));
    }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        if (!_quit && getMillis() >= quitAt) {
            _quit = true;
            ev.type = EventType::kQuit;
            return true;
        }
        return false;
    }
    void delayMillis(uint32_t ms) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
        HeadlessSystem::delayMillis(ms);
    }

private:
    size_t _next = 0;
    uint64_t _lastShot = ~uint64_t(0);
    bool _quit = false;
};

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph play <game folder> [-for seconds] [-save folder] "
                             "[-shots folder] [-click seconds@x,y]... [-key seconds@key]...\n");
        return 2;
    }
    PlayingSystem sys;
    double seconds = 60;
    GameTarget target;
    target.engineId = "terraglyph";
    target.gameId = "phantom";
    target.description = "Scooby-Doo! Phantom of the Knight";
    target.path = argv[2];
    static const std::map<std::string, uint32_t> kNames = {
        {"space", key::kSpace}, {"return", key::kReturn}, {"escape", key::kEscape}};
    for (int a = 3; a + 1 < argc; ++a) {
        const std::string arg = argv[a];
        const char *value = argv[++a];
        if (arg == "-for") {
            seconds = std::atof(value);
        } else if (arg == "-save") {
            target.savePath = value;
        } else if (arg == "-shots") {
            sys.shots = value;
            std::error_code ec;
            std::filesystem::create_directories(sys.shots, ec);
        } else if (arg == "-click") {
            double at = 0;
            int x = 0;
            int y = 0;
            if (std::sscanf(value, "%lf@%d,%d", &at, &x, &y) != 3)
                continue;
            Event e;
            e.button = MouseButton::kLeft;
            e.mouseX = x;
            e.mouseY = y;
            const auto ms = uint64_t(at * 1000);
            e.type = EventType::kMouseMove;
            sys.inputs.push_back({ms, e});
            e.type = EventType::kMouseDown;
            e.clicks = 1;
            sys.inputs.push_back({ms, e});
            e.type = EventType::kMouseUp;
            e.clicks = 0;
            sys.inputs.push_back({ms + 100, e});
        } else if (arg == "-key") {
            double at = 0;
            char name[16] = {};
            if (std::sscanf(value, "%lf@%15s", &at, name) != 2)
                continue;
            const auto found = kNames.find(name);
            const uint32_t code = found != kNames.end() ? found->second : uint32_t(uint8_t(name[0]));
            Event e;
            e.key = code;
            e.type = EventType::kKeyDown;
            sys.inputs.push_back({uint64_t(at * 1000), e});
            e.type = EventType::kKeyUp;
            sys.inputs.push_back({uint64_t(at * 1000) + 100, e});
        }
    }
    std::stable_sort(sys.inputs.begin(), sys.inputs.end(),
                     [](const PlayingSystem::Input &a, const PlayingSystem::Input &b) { return a.at < b.at; });
    sys.quitAt = uint64_t(seconds * 1000);
    const MetaEngine *engine = findEngine("terraglyph");
    if (!engine)
        return 1;
    auto game = engine->create(sys, target);
    const Error e = game->run();
    std::printf("%d screens shown in %.1f s%s%s\n", sys.frames(), double(sys.getMillis()) / 1000, e ? ": " : "",
                e ? e.message.c_str() : "");
    return e ? 1 : 0;
}

const reluva::tool::Commands
    kCommands("terraglyph",
              {
                  {"play",
                   "<game folder> [-for seconds] [-save folder] [-shots folder] [-click seconds@x,y]... "
                   "[-key seconds@key]...",
                   "play the game as reluva does, with no window, for a time (60 s), with clicks and keys at given "
                   "moments, writing a screen a second",
                   cmdPlay},
              });

} // namespace

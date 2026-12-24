// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's command for running the game without a window: keys and
// clicks at given times, frames saved as pictures, a checksum of every
// frame shown. For seeing what the port does on a machine without a
// display, and for the game-files test.

#include "image/image.h"
#include "common/md5.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/log.h"
#include "engines/stgenerations/debug.h"
#include "engines/stgenerations/game/generations.h"
#include "engines/stgenerations/game/random.h"
#include "engines/stgenerations/pages/resource_viewer.h"
#include "engines/stgenerations/platform.h"
#include "engines/stgenerations/tools/progress.h"
#include "engines/stgenerations/tools/scripted_system.h"
#include "devtools/tool.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stgenerations;

uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape},    {"escape", key::kEscape}, {"space", key::kSpace},         {"return", key::kReturn},
        {"enter", key::kReturn},  {"tab", key::kTab},       {"backspace", key::kBackspace}, {"up", key::kUp},
        {"down", key::kDown},     {"left", key::kLeft},     {"right", key::kRight},         {"home", key::kHome},
        {"end", key::kEnd},       {"pageup", key::kPageUp}, {"pagedown", key::kPageDown},   {"lctrl", key::kLCtrl},
        {"lshift", key::kLShift}, {"kpplus", key::kKpPlus}, {"kpminus", key::kKpMinus},     {"kpenter", key::kKpEnter},
    };
    const std::string n = text::toLower(name);
    if (auto it = kNames.find(n); it != kNames.end())
        return it->second;
    if (n.size() >= 2 && n[0] == 'f' && std::atoi(n.c_str() + 1) >= 1)
        return key::kF1 + uint32_t(std::atoi(n.c_str() + 1) - 1);
    if (n.size() == 1)
        return uint32_t(uint8_t(n[0]));
    return key::kUnknown;
}

// "1500:x,y" -> 1500, x, y.
bool timeAndRest(const char *arg, uint64_t &at, std::string &rest) {
    const char *colon = std::strchr(arg, ':');
    if (!colon)
        return false;
    at = uint64_t(std::strtoull(arg, nullptr, 10));
    rest = colon + 1;
    return true;
}

// An event for one of the mission's script objects, as the game would send it.
struct Signal {
    uint64_t at;
    uint16_t object;
    uint16_t event;
    std::vector<int16_t> args;
};

void send(Generations &game, const Signal &signal) {
    Mission *mission = game.getMission();
    const int index = mission ? mission->getVM().findInstance(signal.object) : -1;
    if (index < 0) {
        std::printf("no object %x to signal\n", signal.object);
        return;
    }
    ScriptVM &vm = mission->getVM();
    vm.sendEvent(vm.getInstance(index), signal.event, signal.args);
}

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(
            stderr,
            "usage: reluva-tool stgenerations play <game folder> [--cd1 <dir>] [--cd2 <dir>] [--viewer]\n"
            "       [--story <section>] [--combat <n>] [--seed <n>] [--saves <dir>] [--until <ms>]\n"
            "       [--key <ms>:<name>] [--click <ms>:<x>,<y>] [--rclick <ms>:<x>,<y>] [--type <ms>:<text>]\n"
            "       [--signal <ms>:<object>,<event>[,<value>...]] [--progress]\n"
            "       [--shot <ms>:<file.png>] [--frames] [--debug <level>] [--channels resources,scripts,sound]\n");
        return 2;
    }
    Options options;
    options.gameDir = argv[2];
    options.description = "Star Trek: Generations";
    // Saves dated the same on every run, as the menu shows them.
    options.fixedSaveDate = "01/01 00:00";
    std::filesystem::path saves;
    uint64_t until = 60000;
    uint32_t seed = 1;
    bool listFrames = false;
    ScriptedSystem sys;
    bool viewer = false;
    std::map<uint64_t, std::string> shots;
    std::deque<Signal> signals;
    std::unique_ptr<ProgressReport> progress;
    std::unique_ptr<Generations> game;
    for (int i = 3; i < argc; i++) {
        const std::string a = argv[i];
        const char *v = i + 1 < argc ? argv[i + 1] : "";
        uint64_t at = 0;
        std::string rest;
        if (a == "--cd1")
            options.cd1 = v, ++i;
        else if (a == "--cd2")
            options.cd2 = v, ++i;
        else if (a == "--viewer")
            viewer = true;
        else if (a == "--story")
            options.story = v, ++i;
        else if (a == "--combat")
            options.combat = std::atoi(v), ++i;
        else if (a == "--seed")
            seed = uint32_t(std::strtoul(v, nullptr, 10)), ++i;
        else if (a == "--saves")
            saves = v, ++i;
        else if (a == "--until")
            until = std::strtoull(v, nullptr, 10), ++i;
        else if (a == "--frames")
            listFrames = true;
        else if (a == "--debug")
            log::setDebugLevel(std::atoi(v)), ++i;
        else if (a == "--channels") {
            for (const std::string &c : text::split(v, ','))
                enableDebugChannel(c);
            ++i;
        } else if (a == "--key" && timeAndRest(v, at, rest)) {
            const uint32_t k = keyNamed(rest);
            if (k == key::kUnknown) {
                std::fprintf(stderr, "unknown key %s\n", rest.c_str());
                return 2;
            }
            sys.key(at, k);
            ++i;
        } else if ((a == "--click" || a == "--rclick") && timeAndRest(v, at, rest)) {
            int x = 0;
            int y = 0;
            if (std::sscanf(rest.c_str(), "%d,%d", &x, &y) != 2)
                return 2;
            sys.click(at, x, y, a == "--click" ? MouseButton::kLeft : MouseButton::kRight);
            ++i;
        } else if (a == "--type" && timeAndRest(v, at, rest)) {
            sys.type(at, rest);
            ++i;
        } else if (a == "--signal" && timeAndRest(v, at, rest)) {
            const std::vector<std::string> parts = text::split(rest, ',');
            if (parts.size() < 2)
                return 2;
            Signal signal{
                at, uint16_t(std::strtoul(parts[0].c_str(), nullptr, 16)), uint16_t(std::atoi(parts[1].c_str())), {}};
            for (size_t n = 2; n < parts.size(); n++)
                signal.args.push_back(int16_t(std::atoi(parts[n].c_str())));
            signals.push_back(signal);
            ++i;
        } else if (a == "--progress") {
            progress = std::make_unique<ProgressReport>();
            options.achievements = &progress->session();
        } else if (a == "--shot" && timeAndRest(v, at, rest)) {
            shots[at] = rest;
            ++i;
        } else {
            std::fprintf(stderr, "unknown option %s\n", a.c_str());
            return 2;
        }
    }
    sys.quit(until);
    RandomSource::setFixedSeed(seed);

    // Each frame's checksum, and the pictures asked for, taken from the
    // frame on screen at their time.
    int frames = 0;
    std::string last;
    uint64_t lastAt = 0;
    sys.onFrame = [&](const Surface &rgba, uint64_t ms) {
        ++frames;
        Md5 md5;
        md5.update(rgba.pixels.data(), rgba.pixels.size());
        const std::string sum = md5.hexDigest();
        if (listFrames && sum != last)
            std::printf("%8llu ms  %s\n", static_cast<unsigned long long>(ms), sum.c_str());
        last = sum;
        lastAt = ms;
        while (!signals.empty() && signals.front().at <= ms) {
            send(*game, signals.front());
            signals.pop_front();
        }
        while (!shots.empty() && shots.begin()->first <= ms) {
            image::Image img;
            img.w = rgba.w, img.h = rgba.h;
            img.rgba = rgba.pixels;
            if (!writeFile(shots.begin()->second, image::encodePng(img)))
                std::fprintf(stderr, "can't write %s\n", shots.begin()->second.c_str());
            shots.erase(shots.begin());
        }
    };

    audio::Mixer mixer(sys.audioRate());
    sys.attachMixer(&mixer);
    Platform platform(sys, &mixer, saves);
    Error err;
    {
        game = viewer ? std::make_unique<ResourceViewer>(&platform, options)
                      : std::make_unique<Generations>(&platform, options);
        err = game->run();
        game.reset();
    }
    std::printf("%d frames shown, until %llu ms; the last %s\n", frames, static_cast<unsigned long long>(lastAt),
                last.c_str());
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    return 0;
}

const reluva::tool::Commands kCommands(
    "stgenerations",
    {
        {"play", "<game folder> [options]",
         "run the game without a window: keys and clicks at given times (--key 2000:esc, --click 3000:120,40), "
         "pictures of the screen (--shot 5000:title.png), each frame's checksum (--frames); --until <ms> ends it; "
         "--signal sends a mission's script object an event (--signal 9000:e004,4,1); --progress prints the "
         "achievements earned",
         cmdPlay},
    });

} // namespace

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's X-Wing command for playing the game as Reluva does, by the
// engine itself, with a window that's only kept as pictures and input from a
// script (docs/engines/xwing/games/xwa/systems/hosting.md).

#include "audio/sound.h"
#include "audio/wav.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/engine.h"
#include "engines/registry.h"
#include "engines/xwing/detection.h"
#include "engines/xwing/tools/script.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace reluva::tool;
namespace xwing = reluva::xwing;

// The window, the mouse, the keyboard and the loudspeakers, by the clock of
// this machine: the game runs by it.
class ScriptedSystem : public reluva::HeadlessSystem {
public:
    std::vector<xwing::TimedEvent> script;
    double seconds = 60;
    double pauseAt = 0; // paused then, as by Pause/Break, for `pauseFor` seconds
    double pauseFor = 0;
    double framesEvery = 0;
    std::filesystem::path framesFolder;
    bool controller = false;
    reluva::audio::Sound heard;

    double now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - _start).count(); }

    bool pollEvent(reluva::Event &event) override {
        listen();
        const double at = now();
        if (_handshake && pauseFor > 0 && at >= pauseAt)
            pause();
        if (_played < script.size() && at >= script[_played].at) {
            event = script[_played++].event;
            return true;
        }
        if (at < seconds)
            return false;
        event = {};
        event.type = reluva::EventType::kQuit;
        return true;
    }

    void updateScreen(const reluva::Surface &surface) override {
        HeadlessSystem::updateScreen(surface);
        const double at = now();
        if (framesEvery <= 0 || at < _nextSaved)
            return;
        reluva::image::Image img;
        img.w = surface.w;
        img.h = surface.h;
        for (int y = 0; y < surface.h; ++y)
            img.rgba.insert(img.rgba.end(), surface.row(y), surface.row(y) + size_t(surface.w) * 4);
        char name[32];
        std::snprintf(name, sizeof name, "%05.1f.png", at);
        reluva::writeFile(framesFolder / name, reluva::image::encodePng(img));
        std::printf("%s: %dx%d, %.1f frames a second%s\n", name, surface.w, surface.h,
                    double(frames() - _framesSaid) / std::max(0.001, at - _said),
                    _relative ? ", the mouse steers" : "");
        _framesSaid = frames();
        _said = at;
        _nextSaved = at + framesEvery;
    }

    void setPauseHandshake(const std::function<bool(bool)> &handshake) override { _handshake = handshake; }
    void setRelativeMouse(bool on) override { _relative = on; }

    bool readGamepad(int index, reluva::GamepadState &out) override {
        if (index != 0 || !controller)
            return false;
        out = {};
        out.name = "Test pad";
        return true;
    }

    reluva::Error startAudio(AudioCallback callback) override {
        heard.rate = audioRate();
        heard.channels = 2;
        _audio = std::move(callback);
        return reluva::Error::success();
    }
    void stopAudio() override { _audio = nullptr; }

private:
    void pause() {
        std::printf("%.1f s: %s\n", now(), _handshake(true) ? "paused" : "it didn't pause");
        std::this_thread::sleep_for(std::chrono::duration<double>(pauseFor));
        std::printf("%.1f s: %s\n", now(), _handshake(false) ? "going on" : "it didn't go on");
        pauseFor = 0;
    }

    void listen() {
        const size_t due = size_t(now() * audioRate()) * 2;
        const size_t had = heard.samples.size();
        if (!_audio || due <= had)
            return;
        heard.samples.resize(due);
        _audio(heard.samples.data() + had, int((due - had) / 2));
    }

    std::chrono::steady_clock::time_point _start = std::chrono::steady_clock::now();
    AudioCallback _audio;
    std::function<bool(bool)> _handshake;
    size_t _played = 0;
    double _nextSaved = 0;
    double _said = 0;
    int _framesSaid = 0;
    bool _relative = false;
};

// The game played by the engine for up to `seconds`.
int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool xwing play <install> [-seconds N] [-keys \"s:key,...\"] [-set "
                             "key=value] [-pad] [-pause at seconds] [-frames N folder] [-wav file] [-write folder]\n");
        return 2;
    }
    const std::filesystem::path install = argv[2];
    std::filesystem::path writable = std::filesystem::temp_directory_path() / "reluva-xwing-play";
    std::map<std::string, std::string> settings;
    std::string wav;
    ScriptedSystem sys;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        const bool value = i + 1 < argc;
        if (a == "-pad") {
            sys.controller = true;
        } else if (a == "-seconds" && value) {
            sys.seconds = std::atof(argv[++i]);
        } else if (a == "-wav" && value) {
            wav = argv[++i];
        } else if (a == "-write" && value) {
            writable = argv[++i];
        } else if (a == "-set" && value) {
            const std::string pair = argv[++i];
            const size_t equals = std::min(pair.find('='), pair.size());
            settings[pair.substr(0, equals)] = pair.substr(std::min(equals + 1, pair.size()));
        } else if (a == "-pause" && i + 2 < argc) {
            sys.pauseAt = std::atof(argv[++i]);
            sys.pauseFor = std::atof(argv[++i]);
        } else if (a == "-frames" && i + 2 < argc) {
            sys.framesEvery = std::atof(argv[++i]);
            sys.framesFolder = argv[++i];
            std::filesystem::create_directories(sys.framesFolder);
        } else if (a == "-keys" && value) {
            if (!xwing::parseScript(argv[++i], sys.script)) {
                std::fputs(xwing::kScriptHelp, stderr);
                return 2;
            }
        } else {
            std::fprintf(stderr, "%s: not known, or without its value\n", a.c_str());
            return 2;
        }
    }
    const reluva::MetaEngine *meta = reluva::findEngine("xwing");
    if (!meta) {
        std::fprintf(stderr, "the xwing engine isn't built in\n");
        return 1;
    }
    const reluva::GameTarget target{"xwa", "xwing", xwing::kXwa, xwing::kXwaTitle, install, writable, settings, {}};
    const reluva::Error err = meta->create(sys, target)->run();
    const double took = sys.now();
    if (!wav.empty()) {
        int peak = 0;
        for (int16_t v : sys.heard.samples)
            peak = std::max(peak, std::abs(int(v)));
        std::printf("sound: %.1f s, peak %d\n", double(sys.heard.samples.size()) / 2 / std::max(1, sys.heard.rate),
                    peak);
        if (!reluva::writeFile(wav, reluva::audio::encodePcmWav(sys.heard)))
            std::fprintf(stderr, "can't write %s\n", wav.c_str());
    }
    std::printf("%s after %.1f s; %d frames shown\n", err ? err.message.c_str() : "left", took, sys.frames());
    return err ? 1 : 0;
}

const Commands kCommands(
    "xwing",
    {
        {"play",
         "<install> [-seconds N] [-keys \"s:key,...\"] [-set key=value] [-pad] [-pause at seconds] [-frames N folder] "
         "[-wav file] [-write folder]",
         "play the game by the engine itself, from a script of input", cmdPlay},
    });

} // namespace

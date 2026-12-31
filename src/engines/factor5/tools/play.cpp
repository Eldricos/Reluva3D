// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Factor 5 command for playing Rogue Squadron 3D as Reluva
// does, its whole engine, with no window: input at set times, pictures and
// sound kept, paused and left as a player would
// (docs/engines/factor5/games/rogue/TESTING.md).

#include "audio/wav.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/tools/inputs.h"
#include "engines/registry.h"
#include "image/image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

struct Options {
    std::filesystem::path install;
    std::filesystem::path saves = std::filesystem::temp_directory_path() / "reluva-rogue-play";
    std::filesystem::path framesFolder;
    std::string wav;
    std::vector<factor5::TimedInput> inputs;
    std::map<std::string, std::string> settings;
    double seconds = 20;
    double framesEvery = 0;
    double pauseAt = 0;
    double pauseFor = 0;
};

// The player's machine, by the clock: a window that keeps its pictures, a
// sound device that keeps what's played, and a player who follows a script.
class ScriptedSystem : public HeadlessSystem {
public:
    explicit ScriptedSystem(const Options &options) : _options(options), _script(options.inputs) {
        _heard.rate = audioRate();
        _heard.channels = 2;
    }

    bool pollEvent(Event &event) override {
        const double now = seconds();
        listen(now);
        if (_options.pauseFor > 0 && now >= _options.pauseAt && !_paused)
            pause();
        for (const Event &ev : _script.due(now))
            _events.push_back(ev);
        if (now >= _options.seconds && !_left) {
            _left = true;
            Event quit;
            quit.type = EventType::kQuit;
            _events.push_back(quit);
        }
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }

    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        const double now = seconds();
        if (_options.framesEvery <= 0 || now < _nextSaved)
            return;
        _nextSaved = now + _options.framesEvery;
        image::Image picture;
        picture.w = screen.w;
        picture.h = screen.h;
        for (int y = 0; y < screen.h; ++y)
            picture.rgba.insert(picture.rgba.end(), screen.row(y), screen.row(y) + size_t(screen.w) * 4);
        char name[32];
        std::snprintf(name, sizeof name, "%05.1f.png", now);
        writeFile(_options.framesFolder / name, image::encodePng(picture));
    }

    bool readGamepad(int index, GamepadState &pad) override {
        if (index == 0) {
            pad = _script.pad();
            pad.forceFeedback = true;
        }
        return index == 0;
    }
    void setGamepadForce(const GamepadForce &force) override {
        _strongestPush = std::max(_strongestPush, std::abs(force.constant));
        _strongestVibration = std::max(_strongestVibration, force.vibration);
        _forced = force != GamepadForce{};
    }
    // What the controller was given, and whether it's been let go.
    void sayForces() const {
        std::printf("force feedback: push up to %.2f, vibration up to %.2f%s\n", double(_strongestPush),
                    double(_strongestVibration), _forced ? ", left on" : "");
    }
    void setRelativeMouse(bool on) override {
        std::printf("%.1f s: the mouse %s\n", seconds(), on ? "steers" : "is a pointer");
    }
    void setPauseHandshake(const std::function<bool(bool)> &handshake) override { _handshake = handshake; }
    uint64_t getMillis() const override { return uint64_t(seconds() * 1000); }
    void delayMillis(uint32_t ms) override { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
    Error startAudio(AudioCallback callback) override {
        _audio = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _audio = {}; }

    double seconds() const { return std::chrono::duration<double>(Clock::now() - _start).count(); }
    const audio::Sound &heard() const { return _heard; }

private:
    using Clock = std::chrono::steady_clock;

    void listen(double now) {
        const size_t had = _heard.samples.size();
        const size_t due = size_t(now * _heard.rate) * 2;
        if (!_audio || due <= had)
            return;
        _heard.samples.resize(due);
        _audio(_heard.samples.data() + had, int((due - had) / 2));
    }

    // As the window does while it's paused: nothing is polled or played.
    void pause() {
        _paused = true;
        const bool stopped = _handshake && _handshake(true);
        std::printf("%.1f s: %s\n", seconds(), stopped ? "paused" : "it wouldn't pause");
        const int before = frames();
        std::this_thread::sleep_for(std::chrono::duration<double>(_options.pauseFor));
        if (_handshake)
            _handshake(false);
        std::printf("%.1f s: going on, after %d frames\n", seconds(), before);
    }

    const Options &_options;
    factor5::InputScript _script;
    Clock::time_point _start = Clock::now();
    std::deque<Event> _events;
    std::function<bool(bool)> _handshake;
    AudioCallback _audio;
    audio::Sound _heard;
    double _nextSaved = 0;
    float _strongestPush = 0;
    float _strongestVibration = 0;
    bool _forced = false;
    bool _paused = false;
    bool _left = false;
};

bool parseOptions(int argc, char **argv, Options &out) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool factor5 play <install> [-seconds N] [-keys \"s:key,...\"] "
                             "[-frames N folder] [-pause at for] [-wav file] [-write folder] [-set name value]\n");
        return false;
    }
    out.install = argv[2];
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-seconds" && i + 1 < argc) {
            out.seconds = std::atof(argv[++i]);
        } else if (a == "-wav" && i + 1 < argc) {
            out.wav = argv[++i];
        } else if (a == "-write" && i + 1 < argc) {
            out.saves = argv[++i];
        } else if (a == "-frames" && i + 2 < argc) {
            out.framesEvery = std::atof(argv[++i]);
            out.framesFolder = argv[++i];
        } else if (a == "-pause" && i + 2 < argc) {
            out.pauseAt = std::atof(argv[++i]);
            out.pauseFor = std::atof(argv[++i]);
        } else if (a == "-set" && i + 2 < argc) {
            const std::string name = argv[++i];
            out.settings[name] = argv[++i];
        } else if (a == "-keys" && i + 1 < argc) {
            if (!factor5::parseInputs(argv[++i], out.inputs)) {
                std::fputs(factor5::kInputsHelp, stderr);
                return false;
            }
        } else {
            std::fprintf(stderr, "%s: not known, or without its value\n", a.c_str());
            return false;
        }
    }
    return true;
}

int cmdPlay(int argc, char **argv) {
    Options options;
    if (!parseOptions(argc, argv, options))
        return 2;
    const auto found = factor5::detectGames(options.install);
    if (found.empty()) {
        std::fprintf(stderr, "%s: no Rogue Squadron 3D there\n", options.install.generic_string().c_str());
        return 1;
    }
    if (options.framesEvery > 0)
        std::filesystem::create_directories(options.framesFolder);
    GameTarget target;
    target.engineId = "factor5";
    target.gameId = found[0].gameId;
    target.description = found[0].description;
    target.path = options.install;
    target.savePath = options.saves;
    target.settings = options.settings;
    ScriptedSystem system(options);
    const Error err = findEngine("factor5")->create(system, target)->run();
    std::printf("%s after %.1f s, %d frames shown\n", err ? err.message.c_str() : "left", system.seconds(),
                system.frames());
    system.sayForces();
    if (!options.wav.empty()) {
        int peak = 0;
        for (const int16_t v : system.heard().samples)
            peak = std::max(peak, std::abs(int(v)));
        std::printf("sound: %.1f s recorded, peak %d\n",
                    double(system.heard().samples.size()) / 2 / system.heard().rate, peak);
        if (!writeFile(options.wav, audio::encodePcmWav(system.heard())))
            std::fprintf(stderr, "can't write %s\n", options.wav.c_str());
    }
    return err ? 1 : 0;
}

const Commands kCommands("factor5",
                         {
                             {"play",
                              "<install> [-seconds N] [-keys \"s:key,...\"] [-frames N folder] [-pause at for] "
                              "[-wav file] [-write folder] [-set name value]",
                              "play Rogue Squadron 3D as Reluva does, with no window: input at set times", cmdPlay},
                         });

} // namespace

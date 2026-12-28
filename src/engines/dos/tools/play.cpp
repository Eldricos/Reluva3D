// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Plays a game from a script, with no window, on a machine of a fixed
// pace, so that a script always gives the same: what the engine test with
// the game's files runs (tests/engines/dos/gamedata.cmake).

#include "audio/sound.h"
#include "audio/wav.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/dos/fable/fable.h"
#include "emulation/dos/machine.h"
#include "engines/dos/host.h"
#include "engines/dos/machine_settings.h"
#include "image/image.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <map>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;

constexpr const char *kUsage =
    "usage: reluva-tool dos play <game folder> <save folder> <script> [--frames <folder>] [--set key=value]... [--resume]\n";
// The machine's pace: a fast Pentium's, near enough.
constexpr uint64_t kInstructionsPerSecond = 50000000;
// The host looks at the input once each slice of the machine's time.
constexpr uint64_t kSliceMs = 10;

struct Step {
    uint64_t at = 0;
    std::string command;
    std::vector<std::string> arguments;
};

bool parseKey(const std::string &name, uint32_t &key) {
    static const std::map<std::string, uint32_t> kNames = {
        {"Up", key::kUp},         {"Down", key::kDown},   {"Left", key::kLeft},     {"Right", key::kRight},
        {"Return", key::kReturn}, {"Space", key::kSpace}, {"Escape", key::kEscape}, {"Tab", key::kTab}};
    if (const auto known = kNames.find(name); known != kNames.end())
        key = known->second;
    else if (name.size() == 1)
        key = uint32_t(text::toLower(name)[0]);
    else if (name.size() > 1 && name[0] == 'F')
        key = key::kF1 + uint32_t(std::atoi(name.c_str() + 1)) - 1;
    else
        return false;
    return true;
}

/** The player and the screen; its clock the machine's, a slice for each look at the input. */
class ScriptedSystem : public HeadlessSystem {
public:
    ScriptedSystem(std::vector<Step> steps, std::filesystem::path frames)
        : _steps(steps.begin(), steps.end()), _frames(std::move(frames)) {}

    bool failed() const { return _failed; }
    /** The machine's sound, kept for the next `listen`. */
    void hear(std::span<const int16_t> samples) { _heard.insert(_heard.end(), samples.begin(), samples.end()); }

    Error initGraphics(int width, int height, PixelFormat format) override {
        _picture = {width, height, std::vector<uint8_t>(size_t(width) * size_t(height) * 4, 255)};
        return HeadlessSystem::initGraphics(width, height, format);
    }
    void setPalette(const Color *colors, int start, int count) override {
        std::copy_n(colors, count, _palette.begin() + start);
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        for (int y = 0; y < screen.h; ++y)
            for (int x = 0; x < screen.w; ++x) {
                uint8_t *p = &_picture.rgba[(size_t(y) * size_t(screen.w) + size_t(x)) * 4];
                const Color &c = _palette[screen.row(y)[x]];
                p[0] = c.r;
                p[1] = c.g;
                p[2] = c.b;
            }
    }

    uint64_t getMillis() const override { return _now; }

    bool pollEvent(Event &event) override {
        while (_events.empty() && !_steps.empty() && _steps.front().at <= _now) {
            const Step step = _steps.front();
            _steps.pop_front();
            take(step);
        }
        if (_events.empty()) {
            _now += kSliceMs;
            return false;
        }
        event = _events.front();
        _events.pop_front();
        return true;
    }

    bool confirmQuit(const std::string &text, bool, const std::string &) override {
        std::printf("asked: %s\n", text::split(text, '\n')[0].c_str());
        return true;
    }

private:
    void take(const Step &step) {
        const auto &a = step.arguments;
        Event e;
        e.mouseX = _mouse.first;
        e.mouseY = _mouse.second;
        uint32_t key = 0;
        if (step.command == "quit") {
            e.type = EventType::kQuit;
            _events.push_back(e);
        } else if (step.command == "shot" && a.size() == 1) {
            shot(a[0]);
        } else if (step.command == "listen" && a.size() == 1) {
            listen(a[0]);
        } else if ((step.command == "move" || step.command == "click") && (a.size() == 2 || a.size() == 3)) {
            const bool right = a.size() == 3 && a[2] == "right";
            _mouse = {std::atoi(a[0].c_str()), std::atoi(a[1].c_str())};
            e.type = EventType::kMouseMove;
            e.mouseX = _mouse.first;
            e.mouseY = _mouse.second;
            _events.push_back(e);
            if (step.command == "click") {
                button(e, true, right);
                // Held for a few of the game's frames, as a hand does.
                later({step.at + 100, "let", right ? std::vector<std::string>{"right"} : std::vector<std::string>{}});
            }
        } else if (step.command == "press" || step.command == "let") {
            button(e, step.command == "press", a.size() == 1 && a[0] == "right");
        } else if ((step.command == "key" || step.command == "down" || step.command == "up") && a.size() == 1 &&
                   parseKey(a[0], key)) {
            e.key = key;
            if (step.command != "up") {
                e.type = EventType::kKeyDown;
                _events.push_back(e);
            }
            if (step.command == "key")
                later({step.at + 100, "up", a});
            else if (step.command == "up") {
                e.type = EventType::kKeyUp;
                _events.push_back(e);
            }
        } else {
            std::fprintf(stderr, "Can't do \"%s\" at %llu\n", step.command.c_str(),
                         static_cast<unsigned long long>(step.at));
            _failed = true;
            _events.push_back({.type = EventType::kQuit});
        }
    }

    // A step the script didn't write, among the rest by its time.
    void later(Step step) {
        auto at = _steps.begin();
        while (at != _steps.end() && at->at <= step.at)
            ++at;
        _steps.insert(at, std::move(step));
    }

    void button(Event e, bool down, bool right) {
        e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        e.button = right ? MouseButton::kRight : MouseButton::kLeft;
        e.clicks = 1;
        _events.push_back(e);
    }

    void shot(const std::string &name) {
        std::printf("%llu %s: %08x\n", static_cast<unsigned long long>(_now), name.c_str(),
                    crc32(_picture.rgba.data(), _picture.rgba.size()));
        if (!_frames.empty() && !writeFile(_frames / (name + ".png"), image::encodePng(_picture)))
            std::fprintf(stderr, "Can't write %s.png\n", name.c_str());
    }

    // The sound since the last listen: its checksum, and how many of its
    // frames aren't silent, for a record that a change in either shows.
    void listen(const std::string &name) {
        size_t loud = 0;
        for (size_t i = 0; i + 1 < _heard.size(); i += 2)
            loud += std::abs(_heard[i]) > kSilence || std::abs(_heard[i + 1]) > kSilence;
        std::printf("%llu %s: %08x, %zu of %zu frames sound\n", static_cast<unsigned long long>(_now), name.c_str(),
                    crc32(reinterpret_cast<const uint8_t *>(_heard.data()), _heard.size() * 2), loud,
                    _heard.size() / 2);
        if (!_frames.empty()) {
            audio::Sound sound;
            sound.rate = dos::Machine::kSoundRate;
            sound.channels = 2;
            sound.samples = std::move(_heard);
            if (!writeFile(_frames / (name + ".wav"), audio::encodePcmWav(sound)))
                std::fprintf(stderr, "Can't write %s.wav\n", name.c_str());
        }
        _heard.clear();
    }

    // Quieter is silence, as the 8-bit samples' last bit's noise is *(guessed)*.
    static constexpr int kSilence = 256;

    std::deque<Step> _steps;
    std::filesystem::path _frames;
    std::vector<int16_t> _heard;
    std::deque<Event> _events;
    std::pair<int, int> _mouse;
    std::array<Color, 256> _palette{};
    image::Image _picture;
    uint64_t _now = 0;
    bool _failed = false;
};

int cmdPlay(int argc, char **argv) {
    std::ifstream script(argc > 4 ? argv[4] : "");
    if (!script) {
        std::fprintf(stderr, "%s", kUsage);
        return 2;
    }
    std::vector<Step> steps;
    for (std::string line; std::getline(script, line);) {
        std::istringstream words(line.substr(0, line.find('#')));
        Step step;
        if (!(words >> step.at >> step.command))
            continue;
        for (std::string word; words >> word;)
            step.arguments.push_back(word);
        steps.push_back(std::move(step));
    }
    std::filesystem::path frames;
    // The game's settings, as the launcher keeps them: the machine's.
    std::map<std::string, std::string> settings;
    bool resume = false;
    for (int i = 5; i < argc; i += 2) {
        const std::string option = argv[i];
        const std::string value = i + 1 < argc ? argv[i + 1] : "";
        if (option == "--resume") {
            resume = true;
            --i;
        } else if (option == "--frames" && !value.empty())
            frames = value;
        else if (option == "--set" && value.find('=') != std::string::npos)
            settings[value.substr(0, value.find('='))] = value.substr(value.find('=') + 1);
        else {
            std::fprintf(stderr, "%s", kUsage);
            return 2;
        }
    }
    const std::filesystem::path game = argv[2];
    if (dos::fable::detect(game).empty()) {
        std::fprintf(stderr, "%s isn't a DOS game Reluva knows\n", argv[2]);
        return 1;
    }
    dos::HostOptions options;
    if (const Error e = dos::machineSettings(settings, options)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    if (const Error e = dos::fable::hostOptions(game, argv[3], options)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    options.instructionsPerSecond = kInstructionsPerSecond;
    // The machine kept as Continue Game keeps it, beside the save folder's drive.
    options.machineFile = dos::machineFile(argv[3]);
    options.resume = resume;
    ScriptedSystem system(std::move(steps), std::move(frames));
    options.confirmQuit = [&](bool toLauncher) {
        return system.confirmQuit("Fable is still running.", toLauncher, {});
    };
    options.onSound = [&](std::span<const int16_t> samples) { system.hear(samples); };
    const Error error = dos::runGame(system, options);
    std::printf("%llu ended%s%s\n", static_cast<unsigned long long>(system.getMillis()), error ? ": " : "",
                error.message.c_str());
    return error || system.failed() ? 1 : 0;
}

const reluva::tool::Commands
    kCommands("dos",
              {{"play", "<game folder> <save folder> <script> [--frames <folder>] [--set key=value]... [--resume]",
                "play a game from a script (lines of a time in ms, then move or click "
                "<x> <y> [right], press or let [right], key, down or up <key>, shot <name>, listen <name>, quit); "
                "--resume starts from the machine kept on quitting, as Continue Game does",
                cmdPlay}});

} // namespace

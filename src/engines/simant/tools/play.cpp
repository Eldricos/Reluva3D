// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Plays the game from a script, with no window and its own clock, so that a
// script always gives the same: what the engine test with the game's files
// runs (tests/engines/simant/gamedata.cmake).

#include "common/zip.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;

constexpr const char *kUsage = "usage: reluva-tool simant play <game folder> <save folder> <script> "
                               "[--frames <folder>] [<setting>=<value>...]\n";

// The clock moves by a millisecond for each so many looks at it, besides the
// waits: a program that never waits (the game at Ultra) takes time too.
constexpr int kLooksInAMillisecond = 8;

struct Step {
    uint64_t at = 0;
    std::string command;
    std::vector<std::string> arguments;
};

// "Ctrl+S", "Home", "F4": the key as an event has it.
bool parseKey(const std::string &text, Event &event) {
    static const std::map<std::string, uint32_t> kNames = {
        {"Up", key::kUp},         {"Down", key::kDown},   {"Left", key::kLeft},
        {"Right", key::kRight},   {"Home", key::kHome},   {"Backspace", key::kBackspace},
        {"Return", key::kReturn}, {"Space", key::kSpace}, {"Escape", key::kEscape},
        {"Shift", key::kLShift},  {"Ctrl", key::kLCtrl},  {"Alt", key::kLAlt},
        {"Delete", key::kDelete}, {"Tab", key::kTab},     {"Insert", key::kInsert}};
    const std::vector<std::string> parts = text::split(text, '+');
    for (size_t i = 0; i + 1 < parts.size(); ++i)
        event.mods |= parts[i] == "Ctrl"    ? keymod::kCtrl
                      : parts[i] == "Shift" ? keymod::kShift
                      : parts[i] == "Alt"   ? keymod::kAlt
                                            : 0;
    const std::string &name = parts.back();
    if (const auto known = kNames.find(name); known != kNames.end())
        event.key = known->second;
    else if (name.size() == 1)
        event.key = uint32_t(text::toLower(name)[0]);
    else if (name.size() > 1 && name[0] == 'F')
        event.key = key::kF1 + uint32_t(std::atoi(name.c_str() + 1)) - 1;
    return event.key != key::kUnknown;
}

/** The player, the screen and the speakers. */
class ScriptedSystem : public HeadlessSystem {
public:
    ScriptedSystem(std::vector<Step> steps, std::filesystem::path frames)
        : _steps(steps.begin(), steps.end()), _frames(std::move(frames)) {}

    bool failed() const { return _failed; }
    void setTextInput(bool on) override { _textInput = on; }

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
                if (screen.format == PixelFormat::kRGBA32) {
                    std::copy_n(screen.row(y) + size_t(x) * 4, 3, p);
                    continue;
                }
                const Color &c = _palette[screen.row(y)[x]];
                p[0] = c.r;
                p[1] = c.g;
                p[2] = c.b;
            }
    }

    uint64_t getMillis() const override { return HeadlessSystem::getMillis() + _looks++ / kLooksInAMillisecond; }

    bool pollEvent(Event &event) override {
        while (_events.empty() && !_steps.empty() && _steps.front().at <= getMillis()) {
            const Step step = _steps.front();
            _steps.pop_front();
            take(step);
        }
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }

    Error startAudio(AudioCallback callback) override {
        _sound = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _sound = nullptr; }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        const auto wanted = getMillis() * uint64_t(audioRate()) / 1000;
        if (!_sound || wanted <= _played)
            return;
        std::vector<int16_t> samples(size_t(wanted - _played) * 2);
        _sound(samples.data(), int(wanted - _played));
        _played = wanted;
        for (const int16_t s : samples)
            _loudest = std::max(_loudest, std::abs(int(s)));
    }

    bool readGamepad(GamepadState &pad) override {
        if (_pad)
            pad = *_pad;
        return _pad.has_value();
    }

    bool confirmQuit(const std::string &text, bool, const std::string &) override {
        std::printf("asked: %s\n", text::split(text, '\n')[0].c_str());
        return true;
    }

private:
    void fail(const Step &step) {
        std::fprintf(stderr, "Can't do \"%s\" at %llu\n", step.command.c_str(),
                     static_cast<unsigned long long>(step.at));
        _failed = true;
        _events.push_back({.type = EventType::kQuit});
    }

    void take(const Step &step) {
        const auto &a = step.arguments;
        Event e;
        e.mouseX = _mouse.first;
        e.mouseY = _mouse.second;
        if (step.command == "quit") {
            e.type = EventType::kQuit;
            _events.push_back(e);
        } else if (step.command == "shot" && a.size() == 1) {
            shot(a[0]);
        } else if (step.command == "sound") {
            // Whether there was any since last asked: samples differ a little by machine.
            std::printf("%llu sound: %s\n", static_cast<unsigned long long>(step.at), _loudest > 100 ? "yes" : "no");
            _loudest = 0;
        } else if ((step.command == "move" || step.command == "click") && a.size() >= 2) {
            _mouse = {std::atoi(a[0].c_str()), std::atoi(a[1].c_str())};
            e.type = EventType::kMouseMove;
            e.mouseX = _mouse.first;
            e.mouseY = _mouse.second;
            _events.push_back(e);
            if (step.command == "click") {
                button(e, true, "left");
                button(e, false, "left");
            }
        } else if (step.command == "press" || step.command == "let") {
            button(e, step.command == "press", a.empty() ? "left" : a[0]);
        } else if (step.command == "pad" && holdPad(a)) {
            return;
        } else if (step.command == "type" && !a.empty()) {
            std::string words = a[0];
            for (size_t i = 1; i < a.size(); ++i)
                words += " " + a[i];
            typed(words);
        } else if ((step.command == "key" || step.command == "down" || step.command == "up") && a.size() == 1 &&
                   parseKey(a[0], e)) {
            keys(e, step.command != "up", step.command != "down");
        } else {
            fail(step);
        }
    }

    // The controller's buttons held from now on, instead of those before.
    bool holdPad(const std::vector<std::string> &names) {
        static const std::map<std::string, GamepadButton> kNames = {
            {"South", kPadSouth}, {"East", kPadEast},   {"West", kPadWest},      {"North", kPadNorth},
            {"Back", kPadBack},   {"Start", kPadStart}, {"Up", kPadUp},          {"Down", kPadDown},
            {"Left", kPadLeft},   {"Right", kPadRight}, {"L", kPadLeftShoulder}, {"R", kPadRightShoulder}};
        _pad.emplace();
        for (const std::string &name : names) {
            const auto found = kNames.find(name);
            if (found == kNames.end())
                return false;
            _pad->buttons |= 1u << found->second;
        }
        return true;
    }

    void button(Event e, bool down, const std::string &name) {
        e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        e.button = name == "right" ? MouseButton::kRight : MouseButton::kLeft;
        e.clicks = 1;
        _events.push_back(e);
    }

    // As a keyboard gives a chord: Shift, Ctrl and Alt with keys of their own.
    // Text typed, a letter to an event, as SDL gives it.
    void typed(const std::string &utf8) {
        for (size_t i = 0; i < utf8.size();) {
            size_t n = 1;
            while (i + n < utf8.size() && (uint8_t(utf8[i + n]) & 0xc0) == 0x80)
                ++n;
            Event t;
            t.type = EventType::kTextInput;
            utf8.copy(t.text, std::min(n, sizeof t.text - 1), i);
            _events.push_back(t);
            i += n;
        }
    }

    void keys(const Event &e, bool down, bool up) {
        const std::pair<uint16_t, uint32_t> kModifiers[] = {
            {keymod::kCtrl, key::kLCtrl}, {keymod::kShift, key::kLShift}, {keymod::kAlt, key::kLAlt}};
        Event m = e;
        const auto modifiers = [&] {
            for (const auto &[bit, key] : kModifiers)
                if (e.mods & bit) {
                    m.key = key;
                    _events.push_back(m);
                }
        };
        if (down) {
            m.type = EventType::kKeyDown;
            modifiers();
            _events.push_back(e);
            _events.back().type = EventType::kKeyDown;
            // While text is typed, a letter's key types it too, as SDL has it.
            const bool letter = (e.key >= 'a' && e.key <= 'z') || (e.key >= '0' && e.key <= '9') || e.key == ' ';
            if (_textInput && letter && !(e.mods & (keymod::kCtrl | keymod::kAlt)))
                typed(std::string(1, e.mods & keymod::kShift && e.key >= 'a' ? char(e.key - 'a' + 'A') : char(e.key)));
        }
        if (up) {
            _events.push_back(e);
            _events.back().type = EventType::kKeyUp;
            m.type = EventType::kKeyUp;
            modifiers();
        }
    }

    void shot(const std::string &name) {
        std::printf("%llu %s: %08x, pointer %s\n", static_cast<unsigned long long>(getMillis()), name.c_str(),
                    crc32(_picture.rgba.data(), _picture.rgba.size()), cursorVisible() ? "shown" : "hidden");
        if (!_frames.empty() && !writeFile(_frames / (name + ".png"), image::encodePng(_picture)))
            std::fprintf(stderr, "Can't write %s.png\n", name.c_str());
    }

    std::deque<Step> _steps;
    std::filesystem::path _frames;
    std::deque<Event> _events;
    std::pair<int, int> _mouse;
    std::optional<GamepadState> _pad;
    std::array<Color, 256> _palette{};
    image::Image _picture;
    AudioCallback _sound;
    uint64_t _played = 0;
    int _loudest = 0;
    mutable uint64_t _looks = 0;
    bool _failed = false;
    bool _textInput = false;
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

    GameTarget target;
    target.description = "SimAnt";
    target.path = argv[2];
    target.savePath = argv[3];
    std::filesystem::path frames;
    for (int i = 5; i < argc; ++i) {
        const std::string word = argv[i];
        const size_t equals = word.find('=');
        if (word == "--frames" && i + 1 < argc) {
            frames = argv[++i];
        } else if (equals != std::string::npos) {
            target.settings[word.substr(0, equals)] = word.substr(equals + 1);
        } else {
            std::fprintf(stderr, "%s", kUsage);
            return 2;
        }
    }
    const MetaEngine *engine = findEngine("simant");
    const std::vector<DetectedGame> games = engine ? engine->detect(target.path) : std::vector<DetectedGame>{};
    if (games.empty()) {
        std::fprintf(stderr, "%s isn't SimAnt\n", argv[2]);
        return 1;
    }
    target.gameId = games[0].gameId;
    ScriptedSystem system(std::move(steps), std::move(frames));
    const Error error = engine->create(system, target)->run();
    std::printf("%llu ended%s%s\n", static_cast<unsigned long long>(system.getMillis()), error ? ": " : "",
                error.message.c_str());
    return error || system.failed() ? 1 : 0;
}

const reluva::tool::Commands
    kCommands("simant",
              {{"play", "<game folder> <save folder> <script> [--frames <folder>] [<setting>=<value>...]",
                "play the game from a script (lines of a time in ms, then move or click <x> <y>, press, let, key, "
                "down or up <key>, type <text>, pad <buttons held>, shot <name>, sound, quit)",
                cmdPlay}});

} // namespace

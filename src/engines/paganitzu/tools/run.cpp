// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Paganitzu command that runs a part as the launcher does, its
// screen and menu too, by keys pressed at given times.

#include "common/headless_system.h"
#include "common/save_replace.h"
#include "devtools/tool.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/parts.h"
#include "engines/paganitzu/render/artwork.h"
#include "engines/paganitzu/tools/support.h"
#include "engines/paganitzu/ui/game.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::tool;

constexpr uint32_t kSeed = 1;

const std::map<std::string, uint32_t> kKeys{
    {"Up", key::kUp},         {"Down", key::kDown},    {"Left", key::kLeft},
    {"Right", key::kRight},   {"Enter", key::kReturn}, {"Space", key::kSpace},
    {"Escape", key::kEscape}, {"Tab", key::kTab},      {"Backspace", key::kBackspace},
    {"Ctrl", key::kLCtrl},    {"F1", key::kF1},        {"F6", key::kF1 + 5}};

uint32_t keyNamed(const std::string &name) {
    if (const auto found = kKeys.find(name); found != kKeys.end())
        return found->second;
    const bool isKey = name.size() == 1 && std::isalnum(static_cast<unsigned char>(name[0]));
    return isKey ? uint32_t(std::tolower(static_cast<unsigned char>(name[0]))) : key::kUnknown;
}

/** The player's moves: keys pressed and let go, and pictures taken, each at its time. */
class MovesSystem : public HeadlessSystem {
public:
    /** False for a word that isn't a move. */
    bool read(const std::string &word) {
        constexpr uint64_t kTapMs = 40;
        if (word.find_first_not_of("0123456789") == std::string::npos) {
            _time += uint64_t(std::atoll(word.c_str()));
            return true;
        }
        if (word[0] == '=') {
            _moves.push_back({_time, {}, word.substr(1)});
            return true;
        }
        if (word[0] == ':') {
            for (const char character : word.substr(1)) {
                Event typed;
                typed.type = EventType::kTextInput;
                typed.text[0] = character;
                _moves.push_back({_time, typed, {}});
            }
            return true;
        }
        const bool holds = word[0] == '+';
        const bool letsGo = word[0] == '-';
        const uint32_t key = keyNamed(word.substr(holds || letsGo ? 1 : 0));
        if (key == key::kUnknown)
            return false;
        if (!letsGo)
            add(EventType::kKeyDown, key);
        if (!holds && !letsGo)
            _time += kTapMs;
        if (!holds)
            add(EventType::kKeyUp, key);
        return true;
    }

    void end() { add(EventType::kQuit, key::kUnknown); }

    void setPalette(const Color *colors, int start, int count) override {
        std::copy_n(colors, count, _palette.begin() + start);
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = screen;
        while (!_moves.empty() && _moves.front().time <= getMillis() && !_moves.front().picture.empty()) {
            take(_moves.front().picture);
            _moves.pop_front();
        }
    }
    bool pollEvent(Event &event) override {
        if (_moves.empty() || _moves.front().time > getMillis() || !_moves.front().picture.empty())
            return false;
        event = _moves.front().event;
        _moves.pop_front();
        return true;
    }

private:
    struct Move {
        uint64_t time;
        Event event;
        std::string picture;
    };

    void add(EventType type, uint32_t key) {
        Event event;
        event.type = type;
        event.key = key;
        _moves.push_back({_time, event, {}});
    }

    void take(const std::string &name) {
        Checksum sum;
        sum.add(_screen);
        for (const Color &color : _palette)
            for (const uint8_t part : {color.r, color.g, color.b})
                sum.add(part);
        std::printf("%8" PRIu64 " ms  %s, sum %016" PRIx64 "\n", getMillis(), name.c_str(), sum.sum);
        if (!name.ends_with(".png"))
            return;
        image::Image picture{_screen.w, _screen.h, {}};
        for (int y = 0; y < _screen.h; ++y)
            for (int x = 0; x < _screen.w; ++x) {
                const Color &color = _palette[_screen.row(y)[x]];
                picture.rgba.insert(picture.rgba.end(), {color.r, color.g, color.b, 255});
            }
        if (!replaceSaveFile(name, image::encodePng(picture)))
            fail(name + " can't be written");
    }

    uint64_t _time = 0;
    std::deque<Move> _moves;
    std::array<Color, 256> _palette{};
    Surface _screen;
};

int cmdRun(int argc, char **argv) {
    if (argc < 5)
        return usage("run <game folder> <saves folder> <saved game, or 0> [cga] <moves>...");
    const Folder folder(argv[2]);
    if (!folder.part)
        return 1;
    MovesSystem system;
    const bool isCga = argc > 5 && std::string(argv[5]) == "cga";
    for (int i = isCga ? 6 : 5; i < argc; ++i)
        if (!system.read(argv[i]))
            return fail(
                std::string("a move is a time in milliseconds, a key, +key, -key, :text or =picture.png, not ") +
                argv[i]);
    system.end();
    GameTarget target;
    target.engineId = "paganitzu";
    target.gameId = folder.part->gameId;
    target.description = folder.part->name;
    target.path = folder.root;
    target.savePath = argv[3];
    if (std::atoi(argv[4]))
        target.resumeSave = argv[4];
    Artwork art;
    if (Error err = art.load(*folder.part, folder.root, isCga ? Display::kCga : Display::kEga))
        return fail(err.message);
    if (Error err = Game(system, target, art, kSeed).run())
        return fail(err.message);
    std::printf("%8" PRIu64 " ms  the end\n", system.getMillis());
    return 0;
}

const Commands kCommands("paganitzu",
                         {
                             {"run", "<game folder> <saves folder> <saved game, or 0> [cga] <moves>...",
                              "run a part, its menu too: a move is a wait in ms, a key pressed (Up, F1, "
                              "Enter, p), +key held (+7 for a digit's), -key let go, :TEXT typed, or =picture.png",
                              cmdRun},
                         });

} // namespace

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's AGI command that plays a game without a window, from a list
// of moves: to walk through it, see what is where, and keep what the screen
// shows (docs/engines/agi/games/mumg/TESTING.md).

#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/agi/game/interpreter.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

namespace {

using namespace reluva;
using namespace reluva::agi;

/** The player: goes through the moves as the game's clock ticks. */
class ToolHost : public Host {
public:
    explicit ToolHost(std::istream &moves) : _moves(moves) {}

    void play(Interpreter &game) { _game = &game; }
    void printEnd() const {
        std::printf("%u ticks, %u cycles, %u screens, checksum %08x\n", _ticks, _game->cycles(), _screens, _checksum);
    }

    bool nextTick(const Surface &screen) override {
        ++_ticks;
        if (screen.pixels != _last) {
            _last = screen.pixels;
            ++_screens;
            _checksum = crc32(_last.data(), _last.size(), _checksum);
            record(screen);
        }
        const uint8_t room = _game->state().variables[variable::kRoom];
        if (room != _room) {
            _room = room;
            std::printf("  -> room %d at tick %u\n", int(room), _ticks);
        }
        if (_waitingFor >= 0 && room == _waitingFor)
            _wait = 0;
        if (_wait > 0 && --_wait == 0 && _waitingFor >= 0)
            std::printf("  ! still in room %d\n", int(room));
        for (std::string line; _wait == 0 && !_done;) {
            _waitingFor = -1;
            if (!std::getline(_moves, line))
                _done = true;
            else if (!line.empty() && line[0] != '#')
                move(line, screen);
        }
        return !_done;
    }

private:
    void move(const std::string &line, const Surface &screen) {
        static const std::map<std::string, uint16_t> kKeys = {
            {"enter", pckey::kEnter}, {"escape", pckey::kEscape}, {"backspace", pckey::kBackspace}, {"space", ' '}};
        std::printf("%s\n", line.c_str());
        std::istringstream words(line);
        std::string what;
        std::string name;
        int number = 0;
        words >> what;
        if (what == "wait") {
            words >> number;
            _wait = number;
        } else if (what == "at") {
            words >> number;
            _wait = std::max(0, number - int(_ticks));
        } else if (what == "room") {
            constexpr int kLongest = 60 * kTicksPerSecond;
            words >> _waitingFor;
            _wait = kLongest;
        } else if (what == "key") {
            words >> name;
            const auto key = kKeys.find(name);
            _game->input().addKey(key != kKeys.end() ? key->second : uint16_t(tool::parseNumber(name.c_str())));
        } else if (what == "type") {
            words >> name;
            for (const char character : name)
                _game->input().addKey(uint8_t(character));
        } else if (what == "go") {
            words >> number;
            _game->input().addDirection(uint8_t(number));
        } else if (what == "shot") {
            std::getline(words >> std::ws, name);
            save(screen, name);
        } else if (what == "saves") {
            std::getline(words >> std::ws, name);
            _game->setSaves(name);
        } else if (what == "resume") {
            words >> number;
            _game->goOnWith(number);
        } else if (what == "record") {
            std::getline(words >> std::ws, _folder);
        } else if (what == "look") {
            look();
        } else {
            std::printf("  ! no move %s\n", what.c_str());
        }
    }

    void look() {
        const State &state = _game->state();
        std::printf("  tick %u, cycle %u, the %s in control\n", _ticks, _game->cycles(),
                    state.playerControl ? "player" : "script");
        for (size_t i = 0; i < state.variables.size(); ++i)
            if (state.variables[i])
                std::printf("  v%zu=%d", i, int(state.variables[i]));
        std::printf("\n");
        for (size_t i = 0; i < state.flags.size(); ++i)
            if (state.flags[i])
                std::printf("  f%zu", i);
        std::printf("\n");
        for (uint8_t i = 0; i < _game->stage().figures(); ++i) {
            const Figure &figure = _game->stage().figure(i);
            if (figure.has(kDrawn))
                std::printf("  figure %d at %d,%d view %d loop %d cel %d priority %d direction %d flags %04x\n", int(i),
                            figure.x, figure.y, int(figure.view), int(figure.loop), int(figure.cel),
                            int(figure.priority), int(figure.direction), unsigned(figure.flags));
        }
    }

    static bool save(const Surface &screen, const std::string &file) {
        image::Image picture{screen.w, screen.h, {}};
        for (const uint8_t pixel : screen.pixels) {
            const Color &colour = kColours[pixel];
            picture.rgba.insert(picture.rgba.end(), {colour.r, colour.g, colour.b, 0xff});
        }
        const std::vector<uint8_t> data = image::encodePng(picture);
        std::ofstream out(file, std::ios::binary);
        out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
        if (!out)
            std::printf("  ! %s can't be written\n", file.c_str());
        return bool(out);
    }

    // Named by its tick.
    void record(const Surface &screen) const {
        if (_folder.empty())
            return;
        char name[16];
        std::snprintf(name, sizeof name, "%06u.png", _ticks);
        save(screen, _folder + "/" + name);
    }

    std::istream &_moves;
    Interpreter *_game = nullptr;
    uint32_t _ticks = 0;
    int _wait = 0;
    int _waitingFor = -1; // a room
    int _room = -1;
    bool _done = false;
    std::string _folder;        // for each screen that isn't the same as the one before
    std::vector<uint8_t> _last; // that screen
    uint32_t _screens = 0;
    uint32_t _checksum = 0; // of them all
};

int cmdPlay(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: reluva-tool agi play <game folder> [moves file, or -] [seed] [tandy or speaker]\n");
        return 2;
    }
    std::ifstream file;
    if (argc > 3 && std::string(argv[3]) != "-") {
        file.open(argv[3]);
        if (!file) {
            std::fprintf(stderr, "%s can't be read\n", argv[3]);
            return 1;
        }
    }
    ToolHost host(file.is_open() ? file : std::cin);
    const bool speaker = argc > 5 && std::string(argv[5]) == "speaker";
    Interpreter game(host, argc > 4 ? uint16_t(tool::parseNumber(argv[4])) : uint16_t(1),
                     speaker ? SoundDevice::kSpeaker : SoundDevice::kTandy);
    host.play(game);
    Error err = game.open(argv[2]);
    if (!err)
        err = game.run();
    host.printEnd();
    if (err) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    return 0;
}

const tool::Commands kCommands("agi", {{"play", "<game folder> [moves file, or -] [seed] [tandy or speaker]",
                                        "play a game without a window, from a list of moves", cmdPlay}});

} // namespace

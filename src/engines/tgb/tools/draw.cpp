// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Torque Game Builder command that plays a game by a list of
// steps and keeps pictures of its screen.

#include "common/fs.h"
#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/majestymanor/players.h"
#include "engines/tgb/program.h"
#include "engines/tgb/script/values.h"
#include "graphics/draw.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>

namespace {

using namespace reluva;
using namespace reluva::tgb;
using namespace reluva::tool;

constexpr uint32_t kSeldom = 32; // frames to a drawing, about two a second

class Player {
public:
    /** `folder` is where scripts to load are. */
    Player(Program &program, std::filesystem::path folder, std::filesystem::path pictures)
        : _program(program), _folder(std::move(folder)), _pictures(std::move(pictures)) {
        _screen.create(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32);
        // For a script that plays: the click comes once the script is over, as a player's would.
        program.machine().addFunction("clickAt", 2, 2, [this](Machine &, const Arguments &a) -> Answer {
            _isToClick = true;
            _x = textInteger(a[0]);
            _y = textInteger(a[1]);
            return {};
        });
    }

    /** False if it isn't a step, or a picture can't be written. */
    bool step(const std::string &line) {
        std::istringstream words(line);
        std::string what;
        if (!(words >> what) || what[0] == '#')
            return true;
        std::string rest;
        std::getline(words >> std::ws, rest);
        std::istringstream values(rest);
        if (what == "wait")
            return wait(values, 1);
        if (what == "pass")
            return wait(values, kSeldom);
        if (what == "frame")
            return bool(values >> _frame) && _frame > 0;
        if (what == "resume")
            return majestymanor::resume(_program, rest, [] { return true; });
        if (what == "run")
            _program.machine().evaluate(rest);
        else if (what == "load")
            return load(rest);
        else if (what == "move" || what == "click")
            return click(values, what == "click");
        else if (what == "down" || what == "up")
            press(what == "down");
        else if (what == "type")
            type(rest);
        else if (what == "key")
            return key(values);
        else if (what == "draw")
            return keepPicture(rest);
        else
            return false;
        return true;
    }

private:
    bool load(const std::string &name) {
        std::ifstream file(_folder / name, std::ios::binary);
        if (!file)
            return false;
        std::ostringstream text;
        text << file.rdbuf();
        _program.machine().evaluate(text.str());
        return true;
    }

    // Drawn all along, or once in some frames, as some controls only go on when they're drawn.
    bool wait(std::istream &values, uint32_t framesADrawing) {
        uint32_t milliseconds = 0;
        if (!(values >> milliseconds))
            return false;
        uint32_t frames = 0;
        for (uint32_t passed = 0; passed < milliseconds && !_program.machine().hasQuit(); passed += _frame) {
            _program.advance(std::min(_frame, milliseconds - passed));
            if (std::exchange(_isToClick, false))
                click();
            if (++frames % framesADrawing == 0)
                _program.draw(_screen);
        }
        return true;
    }

    bool click(std::istream &values, bool presses) {
        if (!(values >> _x >> _y))
            return false;
        if (presses)
            click();
        else
            send(EventType::kMouseMove);
        return true;
    }
    void click() {
        send(EventType::kMouseMove);
        press(true);
        press(false);
    }
    void press(bool isDown) { send(isDown ? EventType::kMouseDown : EventType::kMouseUp); }

    void send(EventType type) {
        Event event;
        event.type = type;
        event.mouseX = _x;
        event.mouseY = _y;
        event.clicks = 1;
        event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
        _program.handle(event);
    }

    void type(const std::string &text) {
        for (const char character : text) {
            sendKey(uint8_t(fs::toLower(std::string(1, character))[0]), 0);
            Event event;
            event.type = EventType::kTextInput;
            event.text[0] = character;
            _program.handle(event);
        }
    }

    bool key(std::istream &values) {
        static const std::map<std::string, uint32_t> kNames = {
            {"backspace", key::kBackspace}, {"delete", key::kDelete}, {"down", key::kDown}, {"end", key::kEnd},
            {"escape", key::kEscape},       {"home", key::kHome},     {"left", key::kLeft}, {"return", key::kReturn},
            {"right", key::kRight},         {"space", key::kSpace},   {"tab", key::kTab},   {"up", key::kUp},
        };
        uint8_t modifiers = 0;
        std::string word;
        while (values >> word) {
            word = fs::toLower(word);
            const auto named = kNames.find(word);
            if (word == "shift")
                modifiers |= keymod::kShift;
            else if (word == "ctrl")
                modifiers |= keymod::kCtrl;
            else if (word == "alt")
                modifiers |= keymod::kAlt;
            else if (named != kNames.end())
                sendKey(named->second, modifiers);
            else if (word.size() == 1)
                sendKey(uint8_t(word[0]), modifiers);
            else
                return false;
        }
        return true;
    }
    void sendKey(uint32_t key, uint8_t modifiers) {
        for (const EventType type : {EventType::kKeyDown, EventType::kKeyUp}) {
            Event event;
            event.type = type;
            event.key = key;
            event.mods = modifiers;
            _program.handle(event);
        }
    }

    bool keepPicture(const std::string &name) {
        _program.draw(_screen);
        image::Image picture;
        picture.w = _screen.w;
        picture.h = _screen.h;
        for (int y = 0; y < _screen.h; y++)
            picture.rgba.insert(picture.rgba.end(), _screen.row(y), _screen.row(y) + size_t(_screen.w) * 4);
        std::printf("Drawn: %s %08x\n", name.c_str(), unsigned(crc32(picture.rgba.data(), picture.rgba.size())));
        if (_pictures == "-")
            return true;
        const std::vector<uint8_t> file = image::encodePng(picture);
        std::ofstream out(_pictures / (name + ".png"), std::ios::binary);
        out.write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
        return bool(out);
    }

    Program &_program;
    std::filesystem::path _folder;
    std::filesystem::path _pictures;
    Surface _screen;
    uint32_t _frame = 16; // milliseconds, about what the screen of a player's has
    int _x = 0;
    int _y = 0;
    bool _isToClick = false;
};

int cmdPlay(int argc, char **argv) {
    if (argc < 5 || argc > 6) {
        std::fprintf(stderr, "usage: reluva-tool tgb play <game folder> <file of steps> <folder for pictures> "
                             "[folder to write to]\n\n"
                             "With - for the folder for pictures, only their checksums are printed.\n"
                             "A step is a line: wait <milliseconds>, pass <milliseconds> (hardly drawn, so faster),\n"
                             "move <x> <y>, click <x> <y>, down, up, type <text>, key [shift] [ctrl] [alt] <name>,\n"
                             "run <script text>, load <script beside the steps>, which can call clickAt(x, y),\n"
                             "draw <the picture's name>, frame <milliseconds from one to the next>, or\n"
                             "resume <a saved investigator's place in the list> as the first step.\n");
        return 2;
    }
    ProgramOptions options;
    options.game = argv[2];
    options.written = argc > 5 ? argv[5] : "";
    options.host.log = [](Machine::Tone, const std::string &line) { std::printf("%s\n", line.c_str()); };
    crypto::Key key;
    if (Error err = findCipherKey(argv[2], key))
        std::fprintf(stderr, "%s\n", err.message.c_str());
    else
        options.key = key;
    std::ifstream steps(argv[3]);
    if (!steps) {
        std::fprintf(stderr, "%s: The file can't be read\n", argv[3]);
        return 1;
    }
    Program program(std::move(options));
    if (!program.start())
        return 1;
    Player player(program, std::filesystem::path(argv[3]).parent_path(), argv[4]);
    std::string line;
    for (int number = 1; std::getline(steps, line); number++)
        if (!player.step(line)) {
            std::fprintf(stderr, "%s (%d): Not a step that can be done: %s\n", argv[3], number, line.c_str());
            return 1;
        }
    program.stop();
    return 0;
}

const Commands kCommands("tgb", {{"play", "<game folder> <file of steps> <folder for pictures> [folder to write to]",
                                  "play a game by a list of steps, and keep pictures of its screen", cmdPlay}});

} // namespace

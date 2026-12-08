// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool storm3d engine-shot <game folder> <out.png> <ms> [-save dir]
// [-script file] [-load file] [-save-at ms file] [-save-program-at ms file]
// [-watch units] [-orders file] [event...]:
// runs the game itself (its front end) without a window, by a clock of its
// own, the player's moves given as events or as a script waiting on the
// screen (devtools/input_script.h), its player's files in `dir` if given,
// and writes the screen at `ms` as PNG, to set beside the original's frames
// from `host`. A run can start from a saved mission, save one at a time on
// its clock, and write units' state each second, so a mission is played to
// a checkpoint once and tried on from there; -save-at may be given more
// than once, and -save-program-at saves in the program's own form, for
// the original to load. -orders gives the player's orders by unit and place
// (play/order_script.h), beside or instead of the screen's clicks.

#include "common/headless_system.h"
#include "common/text.h"
#include "devtools/input_script.h"
#include "devtools/soft_renderer.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;

// Gives the events at their times, keeps the screen at `shotAt`, then quits.
// 3D screens (the loading screen) are drawn in software, so their frames
// can be kept too.
class ScriptSystem : public HeadlessSystem {
public:
    struct Timed {
        uint64_t at;
        Event ev;
    };
    std::vector<Timed> events; // sorted by time
    tools::InputScript *script = nullptr;
    uint64_t shotAt = 0;
    Surface shot;

    Error initGraphics(int width, int height, PixelFormat format) override {
        _in3D = false;
        return HeadlessSystem::initGraphics(width, height, format);
    }
    Error init3D(int width, int height, gfx::Renderer3D *&out) override {
        if (!_renderer || _renderer->width() != width || _renderer->height() != height)
            _renderer = std::make_unique<tools::SoftRenderer3D>(width, height);
        out = _renderer.get();
        _in3D = true;
        return Error::success();
    }
    void setTextInput(bool on) override { _textInput = on; }
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        _last = s;
    }
    bool pollEvent(Event &ev) override {
        // The screen as it was last shown, before this frame's events.
        // Nothing drawn till a second before the screen kept: a long run
        // costs what its game does, not its frames.
        // And drawn while the script waits on what's shown.
        // A frame for the script only once one has been drawn for it: the
        // last one drawn may be from long before.
        const bool wanted = script && script->watching(getMillis());
        const bool drawn = _drawing;
        _drawing = getMillis() + 1000 >= shotAt || wanted;
        if (_renderer)
            _renderer->drawing = _drawing;
        if (shot.pixels.empty() && getMillis() >= shotAt)
            shot = _in3D && _renderer ? _renderer->frame() : _last;
        if (script && _queued.empty() && script->failure().empty()) {
            const Surface &now = _in3D && _renderer ? _renderer->frame() : _last;
            image::Image screen;
            if (wanted && (drawn || !_in3D) && !now.pixels.empty()) {
                screen.w = now.w;
                screen.h = now.h;
                screen.rgba = now.pixels;
            }
            for (const tools::InputScript::Action &a : script->step(getMillis(), screen.w ? &screen : nullptr)) {
                _queued.push_back(eventOf(a));
                // A letter or digit also types itself while text is taken,
                // as a desktop's keyboard does.
                if (_textInput && a.kind == tools::InputScript::Action::Kind::kKey && a.key.size() == 1) {
                    Event typed;
                    typed.type = EventType::kTextInput;
                    typed.text[0] = a.key[0];
                    _queued.push_back(typed);
                }
            }
            for (const std::string &line : script->takeLog())
                std::fprintf(stderr, "script: %s\n", line.c_str());
            if (!script->failure().empty()) {
                std::fprintf(stderr, "script stopped: %s\n", script->failure().c_str());
                shot = _in3D && _renderer ? _renderer->frame() : _last;
            }
        }
        if (!_queued.empty()) {
            ev = _queued.front();
            _queued.erase(_queued.begin());
            return true;
        }
        if (_next < events.size() && events[_next].at <= getMillis()) {
            ev = events[_next++].ev;
            return true;
        }
        if (!shot.pixels.empty() && !_quit) {
            _quit = true;
            ev = Event{};
            ev.type = EventType::kQuit;
            return true;
        }
        return false;
    }

private:
    static Event eventOf(const tools::InputScript::Action &a) {
        Event ev;
        ev.mouseX = a.x;
        ev.mouseY = a.y;
        ev.button = a.button == 1 ? MouseButton::kRight : MouseButton::kLeft;
        using Kind = tools::InputScript::Action::Kind;
        switch (a.kind) {
        case Kind::kMove:
            ev.type = EventType::kMouseMove;
            break;
        case Kind::kDown:
            ev.type = EventType::kMouseDown;
            break;
        case Kind::kUp:
            ev.type = EventType::kMouseUp;
            break;
        case Kind::kKey:
        case Kind::kKeyUp:
            ev.type = a.kind == Kind::kKey ? EventType::kKeyDown : EventType::kKeyUp;
            ev.key = a.key == "escape"      ? key::kEscape
                     : a.key == "space"     ? key::kSpace
                     : a.key == "enter"     ? key::kReturn
                     : a.key == "backspace" ? key::kBackspace
                     : a.key == "left"      ? key::kLeft
                     : a.key == "right"     ? key::kRight
                     : a.key == "up"        ? key::kUp
                     : a.key == "down"      ? key::kDown
                     : a.key == "kp+"       ? key::kKpPlus
                     : a.key == "kp-"       ? key::kKpMinus
                     : a.key == "kp*"       ? key::kKpMultiply
                     : a.key == "kp/"       ? key::kKpDivide
                                            : uint32_t(a.key[0]);
            break;
        }
        return ev;
    }

    std::vector<Event> _queued; // the script's, given one a poll
    bool _drawing = false;      // whether the last pass was drawn
    size_t _next = 0;
    bool _quit = false;
    bool _in3D = false;
    bool _textInput = false;
    Surface _last;
    std::unique_ptr<tools::SoftRenderer3D> _renderer;
};

// "1500:move:90:18", "2000:click:90:18" (down, up a tenth of a second
// later), "2000:rclick:90:18" (the right button), "2000:down:90:18" and
// "2500:up:200:100" for a drag,
// "300:key:escape".
bool parseEvent(const std::string &text, std::vector<ScriptSystem::Timed> &out) {
    const std::vector<std::string> parts = text::split(text, ':');
    if (parts.size() < 3)
        return false;
    const uint64_t at = std::strtoull(parts[0].c_str(), nullptr, 10);
    Event ev;
    const bool mouse =
        parts[1] == "move" || parts[1] == "click" || parts[1] == "rclick" || parts[1] == "down" || parts[1] == "up";
    if (mouse && parts.size() == 4) {
        ev.mouseX = std::atoi(parts[2].c_str());
        ev.mouseY = std::atoi(parts[3].c_str());
        ev.button = MouseButton::kLeft;
        ev.type = EventType::kMouseMove;
        out.push_back({at, ev});
        if (parts[1] == "down" || parts[1] == "up") {
            ev.type = parts[1] == "down" ? EventType::kMouseDown : EventType::kMouseUp;
            out.push_back({at, ev});
        }
        if (parts[1] == "click" || parts[1] == "rclick") {
            if (parts[1] == "rclick")
                ev.button = MouseButton::kRight;
            ev.type = EventType::kMouseDown;
            out.push_back({at, ev});
            ev.type = EventType::kMouseUp;
            out.push_back({at + 100, ev});
        }
        return true;
    }
    if (parts[1] == "key" && parts.size() == 3) {
        ev.type = EventType::kKeyDown;
        if (parts[2] == "escape")
            ev.key = key::kEscape;
        else if (parts[2] == "space")
            ev.key = key::kSpace;
        else if (parts[2].size() == 1)
            ev.key = uint32_t(parts[2][0]);
        else
            return false;
        out.push_back({at, ev});
        return true;
    }
    return false;
}

int cmdEngineShot(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(
            stderr,
            "usage: reluva-tool storm3d engine-shot <game folder> <out.png> <ms> [-save dir] [-script file] "
            "[-load file] [-save-at ms file] [-save-program-at ms file] [-watch units] [-orders file] [event...]\n");
        return 2;
    }
    ScriptSystem sys;
    sys.shotAt = std::strtoull(argv[4], nullptr, 10);
    std::filesystem::path save;
    tools::InputScript script;
    std::map<std::string, std::string> settings{{"seed", "86"}};
    for (int i = 5; i < argc; ++i)
        if (std::string(argv[i]) == "-save" && i + 1 < argc) {
            save = argv[++i];
        } else if (std::string(argv[i]) == "-load" && i + 1 < argc) {
            settings["load"] = std::filesystem::absolute(argv[++i]).string();
        } else if (std::string(argv[i]) == "-save-at" && i + 2 < argc) {
            const std::string at = argv[++i];
            std::string &saves = settings["saveAt"];
            saves += (saves.empty() ? "" : "\n") + at + ":" + std::filesystem::absolute(argv[++i]).string();
        } else if (std::string(argv[i]) == "-save-program-at" && i + 2 < argc) {
            // Marked with a '!' before its file: in the program's form.
            const std::string at = argv[++i];
            std::string &saves = settings["saveAt"];
            saves += (saves.empty() ? "" : "\n") + at + ":!" + std::filesystem::absolute(argv[++i]).string();
        } else if (std::string(argv[i]) == "-watch" && i + 1 < argc) {
            settings["watch"] = argv[++i];
        } else if (std::string(argv[i]) == "-orders" && i + 1 < argc) {
            std::ifstream in(argv[++i]);
            if (!in) {
                std::fprintf(stderr, "can't read %s\n", argv[i]);
                return 2;
            }
            std::ostringstream text;
            text << in.rdbuf();
            settings["orders"] = text.str();
        } else if (std::string(argv[i]) == "-script" && i + 1 < argc) {
            if (Error err = script.readFile(argv[++i])) {
                std::fprintf(stderr, "%s\n", err.message.c_str());
                return 2;
            }
            sys.script = &script;
        } else if (!parseEvent(argv[i], sys.events)) {
            std::fprintf(stderr, "not an event: %s\n", argv[i]);
            return 2;
        }
    std::stable_sort(sys.events.begin(), sys.events.end(),
                     [](const ScriptSystem::Timed &a, const ScriptSystem::Timed &b) { return a.at < b.at; });
    const MetaEngine *engine = findEngine("storm3d");
    if (!engine)
        return 1;
    // Seed 86 rolls a skirmish's Random sides and places as the original's
    // runs in the emulator had them: the player at Camera_1, the computer
    // at Camera_4, both Federation.
    GameTarget target{"armada", "storm3d", "armada", "Star Trek: Armada", argv[2], save, settings};
    if (Error err = engine->create(sys, target)->run()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (sys.shot.pixels.empty()) {
        std::fprintf(stderr, "nothing shown by %s ms\n", argv[4]);
        return 1;
    }
    image::Image img;
    img.w = sys.shot.w;
    img.h = sys.shot.h;
    img.rgba = sys.shot.pixels;
    const std::vector<uint8_t> png = image::encodePng(img);
    std::ofstream out(argv[3], std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    // A script stopped short: the screen it stopped on is written, to see why.
    return out && script.failure().empty() ? 0 : 1;
}

const tool::Commands kCommands(
    "storm3d",
    {
        {"engine-shot",
         "<game folder> <out.png> <ms> [-save dir] [-script file] [-load file] [-save-at ms file] [-save-program-at ms file] [-watch units] "
         "[-orders file] [event...]",
         "the game run without a window, events at their times (1500:move:x:y, "
         "2000:click:x:y, 2000:rclick:x:y, 2000:down:x:y, 2500:up:x:y, 300:key:escape), the player's files in dir, its screen at ms written as PNG; "
         "started from a saved mission, saving one at ms, and writing the units named (an index, a definition, slotN, "
         "or a place, pX:Z, where it is on the screen; comma separated) each second; the player's orders given by unit "
         "and place from a file (select, move, attack, special, mine, build, at, wait, until)",
         cmdEngineShot},
    });

} // namespace

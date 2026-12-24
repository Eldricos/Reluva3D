// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft's unit tests: its controls, as the player binds them, turned
// into the input the game takes.

#include "engines/starcraft/host/controls.h"

#include "tests/support/test.h"

#include <filesystem>
#include <map>
#include <set>
#include <string>

using namespace reluva;
using namespace reluva::starcraft;

namespace {

/** The controls, with what they send written down: "+a" and "-a" for a key, "[" and "]" for the left button. */
struct Played {
    explicit Played(const std::map<std::string, std::string> &settings = {}, bool inPlay = true)
        : playing(inPlay), controls(settings, [this](const Event &ev) { write(ev); }) {
        tick();
    }
    void write(const Event &ev) {
        const std::map<uint32_t, std::string> names = {{key::kLShift, "Shift"},
                                                       {key::kLCtrl, "Ctrl"},
                                                       {key::kLAlt, "Alt"},
                                                       {key::kEscape, "Esc"},
                                                       {key::kF1 + 9, "F10"}};
        const auto name = names.find(ev.key);
        if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp)
            sent += (ev.type == EventType::kKeyDown ? "+" : "-") +
                    (name == names.end() ? std::string(1, char(ev.key)) : name->second);
        else if (ev.type == EventType::kMouseMove)
            x = ev.mouseX;
        else
            sent += std::string(ev.type == EventType::kMouseDown ? "[" : "]") +
                    (ev.button == MouseButton::kLeft ? "L" : "R");
    }
    void tick(uint64_t ms = 100) {
        now += ms;
        controls.update(now, {pad, std::nullopt}, playing, 640, 480);
    }
    void key(uint32_t code, bool down) {
        Event ev;
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = code;
        controls.event(ev);
        tick();
    }
    void button(MouseButton button, bool down) {
        Event ev;
        ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        ev.button = button;
        ev.mouseX = x;
        controls.event(ev);
        tick();
    }
    std::string taken() {
        std::string out;
        out.swap(sent);
        return out;
    }

    bool playing;
    std::string sent;
    int x = 320;
    uint64_t now = 0;
    GamepadState pad;
    Controls controls;
};

// Actions have IDs of their own in a context, bindings Reluva knows, and none share one by default.
void testActions(const std::filesystem::path &) {
    std::set<std::string> keys;
    std::set<std::string> tokens;
    for (const input::Action &action : controlActions()) {
        CHECK(keys.insert(input::bindingKey(action)).second);
        CHECK(!action.label.empty());
        for (const std::string &token : action.defaultBindings)
            if (!input::validBinding(token) || !tokens.insert(token).second)
                test::fail(action.label + ": " + token);
    }
}

// Bound as the game has them, keys and buttons go to it as they are.
void testAsTheyAre(const std::filesystem::path &) {
    Played game;
    game.key('s', true);
    game.key('s', false);
    CHECK(game.taken() == "+s-s");
    game.key(key::kRCtrl, true);
    game.key('1', true);
    game.key('1', false);
    game.key(key::kRCtrl, false);
    CHECK(game.taken() == "+Ctrl+1-1-Ctrl");
    game.button(MouseButton::kLeft, true);
    game.button(MouseButton::kLeft, false);
    CHECK(game.taken() == "[L]L");
}

void testMovedKeys(const std::filesystem::path &) {
    Played game({{"binding.commands.s", "key:F"}, {"binding.groups.assign1", "key:Z;mouse:middle"}});
    game.key('f', true);
    game.key('f', false);
    CHECK(game.taken() == "+s-s");
    // The old key does nothing, but for what it does with Ctrl.
    game.key('s', true);
    game.key('s', false);
    CHECK(game.taken().empty());
    game.key(key::kLCtrl, true);
    game.key('s', true);
    game.key('s', false);
    game.key(key::kLCtrl, false);
    CHECK(game.taken() == "+Ctrl+s-s-Ctrl");
    // An order queued with Shift stays so by its new key.
    game.key(key::kLShift, true);
    game.key('f', true);
    game.key('f', false);
    game.key(key::kLShift, false);
    CHECK(game.taken() == "+Shift+s-s-Shift");
    // The game's modifiers are pressed for it, the player's own left out.
    game.key('z', true);
    game.key('z', false);
    CHECK(game.taken() == "+Ctrl+1-1-Ctrl");
    game.button(MouseButton::kMiddle, true);
    game.button(MouseButton::kMiddle, false);
    CHECK(game.taken() == "+Ctrl+1-1-Ctrl");
}

// A chord bound to a plain key: the game doesn't see the player's Ctrl with it.
void testChord(const std::filesystem::path &) {
    Played game({{"binding.commands.a", "key:Ctrl+G"}});
    game.key(key::kLCtrl, true);
    game.taken();
    game.key('g', true);
    CHECK(game.taken() == "-Ctrl+a");
    game.key('g', false);
    CHECK(game.taken() == "-a+Ctrl");
    game.key(key::kLCtrl, false);
    CHECK(game.taken() == "-Ctrl");
}

// In a menu or a name, letters are letters; what's held as one opens is let go.
void testMenus(const std::filesystem::path &) {
    Played game({{"binding.commands.s", "key:F"}});
    game.key('f', true);
    game.playing = false;
    game.tick();
    CHECK(game.taken() == "+s-s");
    game.key('f', false);
    game.key('f', true);
    game.key('f', false);
    game.key('s', true);
    game.key('s', false);
    CHECK(game.taken() == "+f-f+s-s");
}

void testController(const std::filesystem::path &) {
    Played game;
    game.pad.axes[0] = 1;
    game.tick();
    game.tick();
    CHECK(game.x > 320);
    game.pad = {};
    game.pad.buttons = 1; // GamepadFaceDown
    game.tick();
    game.pad.buttons = 0;
    game.tick();
    CHECK(game.taken() == "[L]L");
    // Shift held on it queues an order given with it.
    game.pad.buttons = 1u << 9; // GamepadL1
    game.tick();
    game.pad.buttons |= 1u << 2; // GamepadFaceLeft
    game.tick();
    game.pad.buttons = 0;
    game.tick();
    CHECK(game.taken() == "+Shift+a-a-Shift");
    // In a menu it still clicks and leaves, but gives no commands.
    game.playing = false;
    game.tick();
    game.pad.buttons = 1u << 2 | 1u << 3; // GamepadFaceLeft, GamepadFaceUp
    game.tick();
    game.pad.buttons = 0;
    game.tick();
    CHECK(game.taken() == "+Esc-Esc");
}

// Nothing stays held when the window is left, or for a pause.
void testRelease(const std::filesystem::path &) {
    Played game({{"binding.commands.s", "key:F"}});
    game.key(key::kLShift, true);
    game.key('q', true);
    game.key('f', true);
    game.button(MouseButton::kLeft, true);
    game.taken();
    Event lost;
    lost.type = EventType::kFocusLost;
    game.controls.event(lost);
    std::string sent = game.taken();
    for (const char *up : {"-s", "-q", "-Shift", "]L"})
        CHECK(sent.find(up) != std::string::npos);
    CHECK(sent.find('+') == std::string::npos);
    game.key('q', true);
    CHECK(game.taken().empty());
}

const test::Suite kSuite("starcraft.unit.controls", {
                                                        {"actions", testActions},
                                                        {"as they are", testAsTheyAre},
                                                        {"moved keys", testMovedKeys},
                                                        {"a chord", testChord},
                                                        {"menus", testMenus},
                                                        {"controller", testController},
                                                        {"release", testRelease},
                                                    });

} // namespace

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The player's input as the game's program gets it.

#include "engines/legochess/controls.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace {

using namespace reluva;

// What the program was given: "+100" a key pressed (in hex), "-L" a button
// let go, "*61" a key repeated, "@5,6" the mouse, "~3,0" the pointer moved
// from where it is.
struct Player {
    explicit Player(const std::map<std::string, std::string> &settings = {}) : controls(settings) {
        controls.send = [this](const Event &e) {
            char text[32] = "?";
            const bool down = e.type == EventType::kKeyDown || e.type == EventType::kMouseDown;
            const char sign = e.repeat ? '*' : down ? '+' : '-';
            if (e.type == EventType::kKeyDown || e.type == EventType::kKeyUp)
                std::snprintf(text, sizeof text, "%c%x", sign, e.key);
            else if (e.type == EventType::kMouseDown || e.type == EventType::kMouseUp)
                std::snprintf(text, sizeof text, "%c%c", sign,
                              e.button == MouseButton::kLeft    ? 'L'
                              : e.button == MouseButton::kRight ? 'R'
                                                                : 'M');
            else if (e.type == EventType::kMouseMove && (e.moveX != 0 || e.moveY != 0))
                std::snprintf(text, sizeof text, "~%d,%d", int(e.moveX), int(e.moveY));
            else if (e.type == EventType::kMouseMove)
                std::snprintf(text, sizeof text, "@%d,%d", e.mouseX, e.mouseY);
            got += (got.empty() ? "" : " ") + std::string(text);
        };
        after();
    }
    void key(uint32_t k, bool down, uint16_t mods = 0, bool repeat = false) {
        controls.event(
            {.type = down ? EventType::kKeyDown : EventType::kKeyUp, .key = k, .mods = mods, .repeat = repeat}, typing);
    }
    void tap(uint32_t k) {
        key(k, true);
        key(k, false);
    }
    void mouse(MouseButton b, bool down) {
        controls.event({.type = down ? EventType::kMouseDown : EventType::kMouseUp, .button = b}, typing);
    }
    // What it was given, after a look at the input.
    std::string after(uint64_t ms = 1) {
        now += ms;
        controls.controller(0, hasPad ? &pad : nullptr);
        controls.controller(1, nullptr);
        controls.update(typing, now, 640);
        return std::exchange(got, {});
    }

    legochess::Controls controls;
    std::string got;
    uint64_t now = 1000;
    bool typing = false;
    bool hasPad = false;
    GamepadState pad;
};

void testDefaults() {
    Player p;
    p.tap(key::kReturn);
    CHECK(p.after() == "+d -d");
    p.controls.event({.type = EventType::kMouseMove, .mouseX = 5, .mouseY = 6, .moveX = 2}, false);
    p.mouse(MouseButton::kLeft, true);
    p.mouse(MouseButton::kLeft, false);
    p.mouse(MouseButton::kRight, true);
    p.mouse(MouseButton::kRight, false);
    CHECK(p.after() == "@5,6 +L -L +R -R");
    // Shift and an arrow together, Shift first and last.
    p.key(key::kLShift, true, keymod::kShift);
    CHECK(p.after().empty());
    p.key(key::kLeft, true, keymod::kShift);
    p.key(key::kLeft, true, keymod::kShift, true);
    p.key(key::kLeft, false, keymod::kShift);
    p.key(key::kLShift, false);
    CHECK(p.after() == "+130 +102 -102 -130");
    // A key that's no control does nothing.
    p.tap('q');
    CHECK(p.after().empty());
}

void testBindings() {
    Player p({{"binding.game.view_left", "key:Q"}, {"binding.game.select", "mouse:right"}});
    p.tap('q');
    CHECK(p.after() == "+130 +102 -102 -130");
    p.mouse(MouseButton::kRight, true);
    p.mouse(MouseButton::kRight, false);
    p.mouse(MouseButton::kLeft, true);
    p.mouse(MouseButton::kLeft, false);
    CHECK(p.after() == "+L -L");
}

void testTyping() {
    Player p({{"binding.game.cancel", "key:A"}, {"binding.game.select", "mouse:right;pad:GamepadFaceDown"}});
    p.typing = true;
    // Every key and button as it is, and a key held repeats.
    p.key('a', true);
    p.key('a', true, 0, true);
    p.key('a', false);
    p.mouse(MouseButton::kLeft, true);
    p.mouse(MouseButton::kLeft, false);
    CHECK(p.after() == "+61 *61 -61 +L -L");
    // A controller can still choose what's under the pointer.
    p.hasPad = true;
    p.pad.buttons = 1u << kPadSouth;
    CHECK(p.after() == "+L");
    // The field closes with the button and a key held: let go once.
    p.key('b', true);
    p.typing = false;
    CHECK(p.after() == "+62 -L");
    CHECK(p.after().empty());
    p.key('b', true, 0, true);
    p.key('b', false);
    p.pad.buttons = 0;
    CHECK(p.after() == "*62 -62");
    p.tap('a');
    CHECK(p.after() == "+1b -1b");
}

void testController() {
    Player p;
    p.hasPad = true;
    CHECK(p.after().empty());
    p.pad.axes[0] = 1;
    CHECK(p.after(25) == "~12,0"); // 640 x 0.75 a second
    p.pad.axes[0] = 0;
    p.pad.axes[2] = 1;
    CHECK(p.after() == "+130 +103");
    p.pad.axes[2] = 0;
    p.pad.buttons = 1u << kPadSouth;
    CHECK(p.after() == "-103 -130 +L");
    // Unplugged with the button held.
    p.hasPad = false;
    CHECK(p.after() == "-L");
}

void testFocus() {
    Player p;
    p.key(key::kUp, true);
    p.controls.event({.type = EventType::kFocusLost}, false);
    CHECK(p.after() == "+100 -100");
    p.hasPad = true;
    p.pad.buttons = 1u << kPadSouth;
    CHECK(p.after().empty());
    // Held as the focus comes back, it isn't a click.
    p.controls.event({.type = EventType::kFocusGained}, false);
    CHECK(p.after().empty());
    p.pad.buttons = 0;
    p.after();
    p.pad.buttons = 1u << kPadSouth;
    CHECK(p.after() == "+L");
}

void testActions() {
    std::set<std::string> ids;
    std::set<std::string> inputs;
    for (const input::Action &a : legochess::actions()) {
        CHECK(!a.label.empty() && !a.defaultBindings.empty() && ids.insert(a.id).second);
        for (const std::string &token : a.defaultBindings)
            CHECK(input::validBinding(token) && inputs.insert(token).second);
    }
}

const test::Suite kSuite("legochess.unit.controls",
                         {{"As They Come", [](const std::filesystem::path &) { testDefaults(); }},
                          {"Bound to Others", [](const std::filesystem::path &) { testBindings(); }},
                          {"A Name Typed", [](const std::filesystem::path &) { testTyping(); }},
                          {"A Controller", [](const std::filesystem::path &) { testController(); }},
                          {"Focus Lost", [](const std::filesystem::path &) { testFocus(); }},
                          {"What Game Controls Lists", [](const std::filesystem::path &) { testActions(); }}});

} // namespace

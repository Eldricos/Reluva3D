// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The player's input as the game's program gets it.

#include "engines/simant/controls.h"
#include "tests/support/test.h"

#include <map>
#include <set>
#include <string>

namespace {

using namespace reluva;

// What the program was given, "+10" for a key pressed (in hex), "-b1" for a
// button let go, "-12s" for Alt after a shortcut that wasn't the program's.
struct Player {
    explicit Player(const std::map<std::string, std::string> &settings = {}) : controls(settings) {
        controls.key = [this](uint8_t key, uint8_t scan, bool down, bool inShortcut) {
            char text[8];
            std::snprintf(text, sizeof text, "%c%02x%s ", down ? '+' : '-', key, inShortcut ? "s" : "");
            got += text;
            CHECK(scan != 0);
        };
        controls.button = [this](int button, bool down) {
            got += std::string(down ? "+" : "-") + "b" + std::to_string(button) + " ";
        };
    }
    void key(uint32_t k, bool down, uint16_t mods = 0, bool repeat = false) {
        controls.event(
            {.type = down ? EventType::kKeyDown : EventType::kKeyUp, .key = k, .mods = mods, .repeat = repeat}, plain,
            now);
    }
    void mouse(MouseButton b, bool down) {
        controls.event({.type = down ? EventType::kMouseDown : EventType::kMouseUp, .button = b}, plain, now);
    }
    // What it was given, after some time.
    std::string after(uint64_t ms = 0) {
        now += ms;
        controls.update(hasPad ? &pad : nullptr, plain, now);
        return std::exchange(got, {});
    }

    simant::Controls controls;
    std::string got;
    uint64_t now = 1000;
    bool plain = false;
    bool hasPad = false;
    GamepadState pad;
};

void testDefaults(const std::filesystem::path &) {
    Player p;
    // Ctrl+S, as a keyboard gives it: the control holds on for a while.
    p.key(key::kLCtrl, true);
    p.key('s', true, keymod::kCtrl);
    CHECK(p.after() == "+11 +53 ");
    p.key('s', false, keymod::kCtrl);
    p.key(key::kLCtrl, false);
    CHECK(p.after(20).empty() && p.after(100) == "-53 -11 ");
    // Letting go of Ctrl first doesn't make it another control.
    p.key(key::kLCtrl, true);
    p.key('2', true, keymod::kCtrl);
    CHECK(p.after(200) == "+11 +32 ");
    p.key(key::kLCtrl, false);
    CHECK(p.after(200) == "-32 -11 ");
    p.key('2', false);
    CHECK(p.after(200).empty());
    // A key that's no control goes as it is.
    p.key(key::kF1 + 1, true);
    p.key(key::kF1 + 1, false);
    CHECK(p.after() == "+71 -71 ");
    // The help pointer by either of its keys is Shift and F1 to the game.
    p.key(key::kDelete, true);
    p.key(key::kDelete, false);
    CHECK(p.after() == "+10 +70 " && p.after(200) == "-70 -10 ");
    p.mouse(MouseButton::kLeft, true);
    p.mouse(MouseButton::kLeft, false);
    p.mouse(MouseButton::kRight, true);
    CHECK(p.after() == "+b0 -b0 +b1 ");
    p.controls.release();
    CHECK(p.after() == "-b1 ");
    // Alt alone, then for Alt+Enter, then for Alt+Tab.
    p.key(key::kLAlt, true);
    p.key(key::kLAlt, false);
    CHECK(p.after() == "+12 -12 ");
    p.key(key::kLAlt, true);
    p.controls.event({.type = EventType::kKeyUp, .key = key::kLAlt, .inShortcut = true}, p.plain, p.now);
    CHECK(p.after() == "+12 -12s ");
    p.key(key::kLAlt, true);
    p.controls.release();
    CHECK(p.after() == "+12 -12s ");
}

void testRepeat(const std::filesystem::path &) {
    Player p;
    p.key(key::kLeft, true);
    p.key(key::kLeft, true, 0, true); // the keyboard's own repeats aren't added to ours
    CHECK(p.after() == "+25 " && p.after(300).empty() && p.after(101) == "+25 " && p.after(33) == "+25 ");
    p.key(key::kLeft, false);
    CHECK(p.after() == "-25 " && p.after(500).empty());
    // Recruiting once is once.
    p.key('1', true);
    CHECK(p.after() == "+31 " && p.after(2000).empty());
}

void testBindings(const std::filesystem::path &) {
    Player p({{"binding.game.save", "key:P"}, {"binding.ant.act", "key:G;pad:a"}});
    p.key('p', true);
    p.key('p', false);
    CHECK(p.after() == "+11 +53 " && p.after(200) == "-53 -11 ");
    // The key it was does nothing, nor does the mouse's button.
    p.key(key::kLCtrl, true);
    p.key('s', true, keymod::kCtrl);
    p.key('s', false, keymod::kCtrl);
    p.key(key::kLCtrl, false);
    p.mouse(MouseButton::kLeft, true);
    p.mouse(MouseButton::kLeft, false);
    CHECK(p.after(200) == "+11 -11 ");
    p.key('g', true);
    p.key('g', false);
    CHECK(p.after() == "+b0 -b0 ");
    // The help pointer on a controller, and then not on its keys.
    Player q({{"binding.help.pointer", "pad:GamepadBack"}});
    q.hasPad = true;
    q.pad.buttons = 1u << kPadBack;
    CHECK(q.after() == "+10 +70 ");
    q.pad.buttons = 0;
    CHECK(q.after(200) == "-70 -10 ");
    q.key(key::kDelete, true);
    CHECK(q.after(200).empty());

    // In a dialog, everything is as the keyboard and mouse have it.
    p.plain = true;
    p.key('p', true);
    p.key('p', false);
    p.mouse(MouseButton::kLeft, true);
    // Let go once the dialog has closed: still the button that was pressed.
    p.plain = false;
    p.mouse(MouseButton::kLeft, false);
    CHECK(p.after() == "+50 -50 +b0 -b0 ");
}

void testActions(const std::filesystem::path &) {
    std::set<std::string> seen;
    for (const input::Action &a : simant::actions()) {
        CHECK(!a.label.empty() && !a.defaultBindings.empty());
        for (const std::string &token : a.defaultBindings)
            if (!input::validBinding(token) || !seen.insert(token).second)
                test::fail(a.id + ": " + token + " isn't a binding, or is another's too");
        // Each reaches the program by its default.
        Player p({{input::bindingKey(a), "key:F9"}});
        p.key(key::kF1 + 8, true);
        if (p.after().empty())
            test::fail(a.id + " does nothing");
    }
}

} // namespace

static const test::Suite kSuite("simant.unit.controls", {{"the game's own keys", testDefaults},
                                                         {"repeating", testRepeat},
                                                         {"changed bindings", testBindings},
                                                         {"every action", testActions}});

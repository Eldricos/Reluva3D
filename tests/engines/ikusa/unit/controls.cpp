// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa's unit tests: Galaxy Angel's controls, by keys, mouse and controller.

#include "engines/ikusa/galaxyangel/host/controls.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::ikusa::galaxyangel;

namespace {

std::string code(uint32_t key) {
    return key > ' ' && key < 127 ? std::string(1, char(key)) : std::to_string(key);
}

// The controls, and what they give the game: "+a" a key pressed, "-a" let go, "+m0" the left button.
struct Player {
    Controls controls;
    std::vector<std::string> sent;
    std::vector<std::pair<int, int>> moves;
    uint64_t now = 1000;

    explicit Player(const std::map<std::string, std::string> &settings = {}) : controls(settings) {
        controls.key = [this](uint32_t key, bool down) { sent.push_back((down ? "+" : "-") + code(key)); };
        controls.button = [this](int button, bool down) {
            sent.push_back((down ? "+m" : "-m") + std::to_string(button));
        };
        controls.pointer = [this](int x, int y) { moves.emplace_back(x, y); };
        controls.wheel = [this](int notches) { sent.push_back("wheel" + std::to_string(notches)); };
    }

    std::vector<std::string> take() { return std::exchange(sent, {}); }
    void key(uint32_t code, bool down) {
        Event e;
        e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        e.key = code;
        controls.event(e);
    }
    void mouse(MouseButton button, bool down, int x = 5, int y = 6) {
        Event e;
        e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        e.button = button;
        e.mouseX = x;
        e.mouseY = y;
        controls.event(e);
    }
    void pad(const GamepadState *state) { controls.update(state, 640, 480, now += 50); }
};

using Sent = std::vector<std::string>;

// Every control is one the game's program can be given.
void testActions() {
    std::set<std::string> seen;
    for (const input::Action &a : actions()) {
        CHECK(seen.insert(input::bindingKey(a)).second);
        CHECK(!a.defaultBindings.empty());
        Player p({{input::bindingKey(a), "key:F12"}});
        p.controls.setBattle(a.context == "battle");
        p.key(key::kF1 + 11, true);
        if (a.id.starts_with("pointer_")) {
            p.pad(nullptr);
            CHECK(p.moves.size() == 1);
            continue;
        }
        CHECK(p.sent.size() == 1 && p.sent[0][0] == '+');
        if (p.sent.size() == 1 && p.sent[0][1] != 'm') {
            const uint32_t sent = p.sent[0].size() == 2 ? uint32_t(p.sent[0][1]) : uint32_t(std::stoul(p.sent[0]));
            uint32_t virtualKey = 0;
            uint32_t scanCode = 0;
            CHECK(x86::windowsKey(sent, virtualKey, scanCode));
        }
        p.take();
        p.key(key::kF1 + 11, false);
        CHECK(p.sent.size() == 1 && p.sent[0][0] == '-');
    }
}

void testKeys() {
    Player p;
    p.key(key::kReturn, true);
    p.key(key::kReturn, false);
    CHECK((p.take() == Sent{"+" + code(key::kReturn), "-" + code(key::kReturn)}));
    // A battle's keys are nothing of the story's, but go to the game as they are, as does one it has no use for.
    p.key('a', true);
    p.key('a', false);
    p.key('z', true);
    p.key('z', false);
    CHECK((p.take() == Sent{"+a", "-a", "+z", "-z"}));
    // Held by two inputs, a key is down till both are let go.
    p.key(key::kLCtrl, true);
    p.key(key::kRCtrl, true);
    p.key(key::kLCtrl, false);
    CHECK((p.take() == Sent{"+" + code(key::kLCtrl)}));
    p.key(key::kRCtrl, false);
    CHECK((p.take() == Sent{"-" + code(key::kLCtrl)}));
    // What's held is let go as a battle starts, and as the window loses focus.
    p.key(key::kLCtrl, true);
    p.take();
    p.controls.setBattle(true);
    CHECK((p.take() == Sent{"-" + code(key::kLCtrl)}));
    p.key(key::kLeft, true);
    p.key('z', true);
    Event lost;
    lost.type = EventType::kFocusLost;
    p.controls.event(lost);
    CHECK((p.take() == Sent{"+" + code(key::kLeft), "+z", "-" + code(key::kLeft), "-z"}));
}

// A control moved to another key leaves its own, which does nothing then.
void testRebinding() {
    Player p({{"binding.battle.attack", "key:J;mouse:middle"}});
    p.controls.setBattle(true);
    p.key('a', true);
    p.key('a', false);
    CHECK(p.take().empty());
    p.key('j', true);
    p.key('j', false);
    p.mouse(MouseButton::kMiddle, true);
    p.mouse(MouseButton::kMiddle, false);
    CHECK((p.take() == Sent{"+a", "-a", "+a", "-a"}));
    // In the story the key is free again.
    p.controls.setBattle(false);
    p.key('a', true);
    CHECK((p.take() == Sent{"+a"}));
}

void testMouse() {
    Player p;
    p.mouse(MouseButton::kLeft, true, 30, 40);
    p.mouse(MouseButton::kLeft, false, 31, 41);
    p.mouse(MouseButton::kRight, true);
    p.mouse(MouseButton::kRight, false);
    CHECK((p.take() == Sent{"+m0", "-m0", "+m1", "-m1"}));
    CHECK((p.moves[0] == std::pair{30, 40} && p.moves[1] == std::pair{31, 41}));
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = -1;
    p.controls.event(wheel);
    CHECK((p.take() == Sent{"wheel-1"}));
}

void testController() {
    Player p;
    GamepadState pad;
    p.pad(&pad);
    CHECK(p.sent.empty() && p.moves.empty());
    // The left stick moves the pointer from where it is, and no further than its edge.
    p.controls.pointerIsAt(320, 240);
    pad.axes[0] = 1;
    p.pad(&pad);
    CHECK(p.moves.size() == 1 && p.moves[0].first > 330 && p.moves[0].first < 350 && p.moves[0].second == 240);
    for (int i = 0; i < 40; ++i)
        p.pad(&pad);
    CHECK((p.moves.back() == std::pair{639, 240}));
    // And on from where the game put it.
    p.controls.pointerIsAt(100, 200);
    pad.axes[0] = 0;
    pad.axes[1] = -1;
    p.pad(&pad);
    CHECK(p.moves.back().first == 100 && p.moves.back().second < 200);
    pad.axes[1] = 0;
    pad.buttons = 1u << kPadSouth;
    p.pad(&pad);
    pad.buttons = 0;
    p.pad(&pad);
    CHECK((p.take() == Sent{"+m0", "-m0"}));
    // The right stick turns a battle's view, and does nothing in the story.
    pad.axes[2] = -1;
    p.pad(&pad);
    CHECK(p.take().empty());
    p.controls.setBattle(true);
    CHECK((p.take() == Sent{"+" + code(key::kLeft)}));
    // Unplugged, it holds nothing.
    p.pad(nullptr);
    CHECK((p.take() == Sent{"-" + code(key::kLeft)}));
}

const test::Suite kSuite("ikusa.unit.controls",
                         {
                             {"actions", [](const std::filesystem::path &) { testActions(); }},
                             {"keys", [](const std::filesystem::path &) { testKeys(); }},
                             {"rebinding", [](const std::filesystem::path &) { testRebinding(); }},
                             {"mouse", [](const std::filesystem::path &) { testMouse(); }},
                             {"controller", [](const std::filesystem::path &) { testController(); }},
                         });

} // namespace

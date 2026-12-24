// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Keyboard actions pressed from a mouse or controller input: the
// game's own key for each, pressed and released, and the input held back.
//
//   reluva-tests common.unit.native_action_keys

#include "common/native_action_keys.h"
#include "tests/support/test.h"

#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::input;

namespace {

using Sent = std::vector<std::pair<int, bool>>;

// Jump on the right mouse button, Fire on the pad's A and the left
// trigger, Next Weapon on the wheel, Forward on its key only.
NativeActionKeys bound(Sent &sent, NativeActionKeys::Send &send) {
    const std::vector<Action> actions = {
        {"jump", "Jump", "keyboard", {"key:X"}},
        {"fire", "Fire", "keyboard", {"key:Ctrl"}},
        {"next", "Next Weapon", "keyboard", {"key:Slash"}},
        {"forward", "Forward", "keyboard", {"key:W"}},
    };
    NativeActionKeys keys;
    keys.configure(actions, {{"binding.keyboard.jump", "mouse:right"},
                             {"binding.keyboard.fire", "key:Ctrl;pad:GamepadFaceDown;axis:4+"},
                             {"binding.keyboard.next", "wheel:up"},
                             {"binding.keyboard.forward", "key:Up"}});
    keys.setNative({{"jump", {0x2d}}, {"fire", {0x1d}}, {"next", {0x35, 0x0d}}, {"forward", {0x11}}});
    send = [&sent](int scan, bool down) { sent.emplace_back(scan, down); };
    return keys;
}

Event mouse(EventType type, MouseButton button) {
    Event ev;
    ev.type = type;
    ev.button = button;
    return ev;
}

void testPressed() {
    Sent sent;
    NativeActionKeys::Send send;
    NativeActionKeys keys = bound(sent, send);
    CHECK(keys.active());
    CHECK(keys.reserved() == (std::vector<std::string>{"mouse:right", "pad:GamepadFaceDown", "axis:4+", "wheel:up"}));

    // In the menus nothing is pressed, and the mouse is the game's.
    Event down = mouse(EventType::kMouseDown, MouseButton::kRight);
    keys.event(down, send);
    keys.update(send);
    CHECK(sent.empty());
    CHECK(!keys.withhold(down));
    keys.event(mouse(EventType::kMouseUp, MouseButton::kRight), send);

    // In play, the right button presses Jump's key, until it's let go;
    // the left button is the game's still.
    keys.setGameplay(true, send);
    keys.update(send);
    keys.event(down, send);
    keys.update(send);
    keys.update(send);
    CHECK(sent == (Sent{{0x2d, true}}));
    CHECK(keys.withhold(down));
    Event left = mouse(EventType::kMouseDown, MouseButton::kLeft);
    CHECK(!keys.withhold(left));
    keys.event(mouse(EventType::kMouseUp, MouseButton::kRight), send);
    keys.update(send);
    CHECK(sent == (Sent{{0x2d, true}, {0x2d, false}}));

    // The pad's A, then the trigger past half way, press Fire's key once.
    sent.clear();
    GamepadState pad;
    pad.buttons = 1u << kPadSouth;
    keys.controller(0, &pad);
    keys.update(send);
    pad.axes[4] = 0.8f;
    keys.controller(0, &pad);
    keys.update(send);
    pad.buttons = 0;
    keys.controller(0, &pad);
    keys.update(send);
    CHECK(sent == (Sent{{0x1d, true}}));
    pad.axes[4] = 0.2f;
    keys.controller(0, &pad);
    keys.update(send);
    CHECK(sent == (Sent{{0x1d, true}, {0x1d, false}}));

    // A turn of the wheel presses Next Weapon's first key for a frame.
    sent.clear();
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    CHECK(keys.withhold(wheel));
    keys.event(wheel, send);
    keys.update(send);
    keys.update(send);
    CHECK(sent == (Sent{{0x35, true}, {0x35, false}}));
}

void testReleased() {
    Sent sent;
    NativeActionKeys::Send send;
    NativeActionKeys keys = bound(sent, send);

    // Held as play starts: nothing until it's let go and pressed again.
    keys.event(mouse(EventType::kMouseDown, MouseButton::kRight), send);
    keys.setGameplay(true, send);
    keys.update(send);
    CHECK(sent.empty());
    keys.event(mouse(EventType::kMouseUp, MouseButton::kRight), send);
    keys.update(send);
    keys.event(mouse(EventType::kMouseDown, MouseButton::kRight), send);
    keys.update(send);
    CHECK(sent == (Sent{{0x2d, true}}));

    // Leaving the window lets the key go; so does going to the menus.
    Event lost;
    lost.type = EventType::kFocusLost;
    keys.event(lost, send);
    CHECK(sent == (Sent{{0x2d, true}, {0x2d, false}}));
    Event gained;
    gained.type = EventType::kFocusGained;
    keys.event(gained, send);
    keys.update(send);
    keys.event(mouse(EventType::kMouseDown, MouseButton::kRight), send);
    keys.update(send);
    keys.setGameplay(false, send);
    CHECK(sent == (Sent{{0x2d, true}, {0x2d, false}, {0x2d, true}, {0x2d, false}}));
}

// Movement bound along one axis leaves the other to turn the view.
void testMotion() {
    NativeActionKeys keys;
    keys.configure({{"lookup", "Look Up", "keyboard", {}}}, {{"binding.keyboard.lookup", "motion:y-"}});
    const NativeActionKeys::Send ignore = [](int, bool) {};
    keys.setGameplay(true, ignore);
    Event move;
    move.type = EventType::kMouseMove;
    move.moveX = 3;
    move.moveY = -2;
    CHECK(!keys.withhold(move));
    CHECK(move.moveX == 3 && move.moveY == 0);
    move.moveY = 2;
    keys.withhold(move);
    CHECK(move.moveY == 2);
}

// Keys alone are NativeKeyTranslation's.
void testKeysOnly() {
    NativeActionKeys keys;
    keys.configure({{"forward", "Forward", "keyboard", {"key:W"}}}, {{"binding.keyboard.forward", "key:Up"}});
    CHECK(!keys.active() && keys.reserved().empty());
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.native_action_keys",
                                        {
                                            {"pressed", [](const std::filesystem::path &) { testPressed(); }},
                                            {"released", [](const std::filesystem::path &) { testReleased(); }},
                                            {"mouse movement", [](const std::filesystem::path &) { testMotion(); }},
                                            {"keys only", [](const std::filesystem::path &) { testKeysOnly(); }},
                                        });

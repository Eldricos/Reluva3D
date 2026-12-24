// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Flight's commands from the inputs set in the launcher
// (src/engines/xwing/host/flight_controls.h).

#include "engines/xwing/host/flight_controls.h"

#include "tests/support/test.h"

#include <algorithm>
#include <set>
#include <string>

using namespace reluva;
using xwing::FlightControls;

namespace {

Event keyEvent(uint32_t code, bool down, uint16_t mods = 0) {
    Event e;
    e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    e.key = code;
    e.mods = mods;
    return e;
}

Event button(MouseButton which, bool down) {
    Event e;
    e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    e.button = which;
    return e;
}

Event wheel(int turn) {
    Event e;
    e.type = EventType::kMouseWheel;
    e.wheelY = turn;
    return e;
}

// "+k -k" for keys down and up, by their codes' characters; S, C and A for
// Shift, Ctrl and Alt, "?" for the rest.
std::string said(const std::vector<Event> &events) {
    std::string s;
    for (const Event &e : events) {
        s += s.empty() ? "" : " ";
        s += e.type == EventType::kKeyDown ? '+' : e.type == EventType::kKeyUp ? '-' : '~';
        s += e.key == key::kLShift || e.key == key::kRShift ? 'S'
             : e.key == key::kLCtrl                         ? 'C'
             : e.key == key::kLAlt                          ? 'A'
             : e.key > ' ' && e.key < 127                   ? char(e.key)
                                                            : '?';
    }
    return s;
}

struct Flight {
    FlightControls controls;
    bool heldBack = false;

    explicit Flight(const std::map<std::string, std::string> &settings, bool mouse = true) {
        controls.configure(settings);
        FlightControls::Output out;
        controls.setFlight(true, mouse, out);
    }
    FlightControls::Output event(Event e) {
        FlightControls::Output out;
        heldBack = controls.event(e, out);
        return out;
    }
    std::string game(const Event &e) { return said(event(e).game); }
    std::string frame(GamepadState &pad) {
        FlightControls::Output out;
        controls.controller(pad, out);
        return said(out.game);
    }
};

void testActions(const std::filesystem::path &) {
    const auto actions = xwing::flightActions();
    CHECK(actions.size() > 100);
    std::set<std::string> keys;
    for (size_t i = 0; i < actions.size(); ++i) {
        CHECK(input::validBindingList(actions[i].defaultBindings) && !actions[i].defaultBindings.empty());
        CHECK(keys.insert(input::bindingKey(actions[i])).second);
        // No input is two commands', as the game comes.
        for (size_t j = 0; j < i; ++j)
            for (const std::string &token : actions[i].defaultBindings)
                CHECK(!input::reservesNativeBinding(actions[j].defaultBindings, token, {}));
    }
}

// Nothing changed, or set to what it was: everything goes through as it is.
void testUnchanged(const std::filesystem::path &) {
    Flight flight({{"binding.targeting.next_target", "key:T"}});
    CHECK(!flight.controls.active());
    CHECK(flight.game(keyEvent('t', true)).empty() && !flight.heldBack);
    GamepadState pad;
    pad.axes[5] = 1;
    pad.buttons = 1u << kPadWest;
    CHECK(flight.frame(pad).empty() && pad.axes[5] == 1 && pad.buttons == 1u << kPadWest);
}

void testKeys(const std::filesystem::path &) {
    // Next Target on K; Attack My Target, the game's Shift+A, on H.
    Flight flight({{"binding.targeting.next_target", "key:K"}, {"binding.wingmen.attack", "key:H"}});
    CHECK(flight.game(keyEvent('k', true)) == "+t" && flight.heldBack);
    Event repeat = keyEvent('k', true);
    repeat.repeat = true;
    CHECK(flight.game(repeat).empty() && flight.heldBack);
    CHECK(flight.game(keyEvent('k', false)) == "-t" && flight.heldBack);
    // The key it had does nothing; others are the game's.
    CHECK(flight.game(keyEvent('t', true)).empty() && flight.heldBack);
    CHECK(flight.game(keyEvent('t', false)).empty() && flight.heldBack);
    CHECK(flight.game(keyEvent('y', true)).empty() && !flight.heldBack);
    CHECK(flight.game(keyEvent('h', true)) == "+S +a -S" && flight.heldBack);
    CHECK(flight.game(keyEvent('h', false)) == "-a");
    // Shift+K isn't K, and Shift+A is still Attack's, moved.
    CHECK(flight.game(keyEvent(key::kRShift, true, keymod::kShift)).empty() && !flight.heldBack);
    flight.event(keyEvent('k', true, keymod::kShift));
    CHECK(!flight.heldBack);
    flight.event(keyEvent('k', false, keymod::kShift));
    flight.event(keyEvent('a', true, keymod::kShift));
    CHECK(flight.heldBack);
}

// A command's Shift is held for its key alone, and one the player holds is
// let go for it.
void testModifiers(const std::filesystem::path &) {
    Flight flight({{"binding.targeting.next_target", "key:Shift+K"}, {"binding.wingmen.attack", "key:Shift+J"}});
    flight.event(keyEvent(key::kLShift, true, keymod::kShift));
    CHECK(flight.game(keyEvent('k', true, keymod::kShift)) == "-S +t +S");
    CHECK(flight.game(keyEvent('j', true, keymod::kShift)) == "+a");
    // Shift let go first doesn't let go of the command.
    CHECK(flight.game(keyEvent(key::kLShift, false)).empty() && !flight.heldBack);
    CHECK(flight.game(keyEvent('k', false)) == "-t" && flight.heldBack);
}

// An input two commands are given does both, and only one of them need be the player's doing.
void testShared(const std::filesystem::path &) {
    Flight flight({{"binding.targeting.nearest_fighter", "key:T"}});
    const std::string both = flight.game(keyEvent('t', true));
    CHECK((both == "+t +r" || both == "+r +t") && flight.heldBack);
    flight.event(keyEvent('t', false));
    // The same where the other's own input is written out in the settings.
    Flight written({{"binding.targeting.nearest_fighter", "key:T"}, {"binding.targeting.next_target", "key:T"}});
    CHECK(written.event(keyEvent('t', true)).game.size() == 2);
    // Swapped, each does the other's.
    Flight swapped({{"binding.targeting.nearest_fighter", "key:T"}, {"binding.targeting.next_target", "key:R"}});
    CHECK(swapped.game(keyEvent('t', true)) == "+r" && swapped.game(keyEvent('r', true)) == "+t");
}

void testController(const std::filesystem::path &) {
    // Fire on X, which was Nearest Fighter's, moved to the right trigger.
    Flight flight({{"binding.weapons.fire", "pad:GamepadFaceLeft"}, {"binding.targeting.nearest_fighter", "axis:5+"}});
    GamepadState pad;
    pad.buttons = 1u << kPadWest | 1u << kPadNorth;
    CHECK(flight.frame(pad).empty());
    CHECK(pad.buttons == 1u << kPadNorth && pad.axes[5] == 1);
    pad = {};
    pad.axes[5] = 0.9f;
    CHECK(flight.frame(pad) == "+r" && pad.axes[5] == 0);
    pad = {};
    CHECK(flight.frame(pad) == "-r");
    // A turn of the wheel is a press for a frame.
    Flight turned({{"binding.steering.throttle_up", "wheel:up"}});
    CHECK(turned.game(wheel(1)) == "+=" && turned.heldBack);
    CHECK(turned.frame(pad).empty() && turned.frame(pad) == "-=");
    turned.event(wheel(-1));
    CHECK(!turned.heldBack);
}

void testSteering(const std::filesystem::path &) {
    // Left and right on the right stick, the mouse up and down, or K and H; the rest as it was.
    Flight flight({{"binding.steering.stick_left", "axis:2-;motion:y-;key:K"},
                   {"binding.steering.stick_right", "axis:2+;motion:y+;key:H"},
                   {"binding.steering.rudder_left", "key:0"},
                   {"binding.steering.rudder_right", "axis:0+"}});
    GamepadState pad;
    pad.axes[0] = -1;
    pad.axes[1] = 0.25f;
    pad.axes[2] = 0.5f;
    flight.frame(pad);
    CHECK(pad.axes[0] == 0.5f && pad.axes[1] == 0.25f && pad.axes[2] == 0);
    pad = {};
    pad.axes[0] = 0.75f;
    flight.frame(pad);
    CHECK(pad.axes[0] == 0 && pad.axes[2] == 0.75f);
    auto out = flight.event(keyEvent('k', true));
    CHECK(out.game.empty() && out.stick.size() == 1 && out.stick[0].key == key::kLeft);
    out = flight.event(keyEvent('0', true));
    CHECK(out.stick.empty() && out.game.size() == 1 && out.game[0].key == key::kKp0 + 1);
    Event mouse;
    mouse.type = EventType::kMouseMove;
    mouse.moveX = 7;
    mouse.moveY = -5;
    FlightControls::Output moved;
    CHECK(!flight.controls.event(mouse, moved));
    // Up is both Stick Left's and Stick Forward's, which wasn't changed; to the side it's nobody's now.
    CHECK(moved.stick.size() == 1 && moved.stick[0].moveX == -5 && moved.stick[0].moveY == -5);
    CHECK(mouse.moveX == 0 && mouse.moveY == 0);
}

// The mouse's left and right buttons are commands only where it steers.
void testMouse(const std::filesystem::path &) {
    const std::map<std::string, std::string> settings = {{"binding.weapons.fire", "mouse:right"},
                                                         {"binding.views.map", "mouse:middle"}};
    Flight flight(settings);
    flight.event(button(MouseButton::kRight, true));
    CHECK(flight.heldBack);
    GamepadState pad;
    flight.frame(pad);
    // Roll keeps the right button too, not having been changed.
    CHECK(pad.axes[5] == 1 && pad.axes[4] == 1);
    flight.event(button(MouseButton::kLeft, true));
    CHECK(flight.heldBack);
    Flight pointer(settings, false);
    pointer.event(button(MouseButton::kRight, true));
    CHECK(!pointer.heldBack);
    CHECK(pointer.game(button(MouseButton::kMiddle, true)) == "+m" && pointer.heldBack);
}

// Out of flight every input is the game's own, and what was held is let go.
void testOutOfFlight(const std::filesystem::path &) {
    Flight flight({{"binding.targeting.next_target", "key:K;pad:GamepadGuide"}});
    CHECK(flight.game(keyEvent('k', true)) == "+t");
    FlightControls::Output out;
    flight.controls.setFlight(false, false, out);
    CHECK(said(out.game) == "-t");
    CHECK(flight.game(keyEvent('k', false)).empty() && flight.heldBack);
    CHECK(flight.game(keyEvent('k', true)).empty() && !flight.heldBack);
    // Held as flight starts, a button does nothing until pressed again.
    GamepadState pad;
    pad.buttons = 1u << kPadGuide;
    CHECK(flight.frame(pad).empty() && pad.buttons != 0);
    flight.controls.setFlight(true, false, out);
    CHECK(flight.frame(pad).empty() && pad.buttons == 0);
    flight.frame(pad);
    pad.buttons = 1u << kPadGuide;
    CHECK(flight.frame(pad) == "+t");
    // Nor does it stay held when the window loses its focus.
    Event lost;
    lost.type = EventType::kFocusLost;
    CHECK(flight.game(lost) == "-t" && !flight.heldBack);
}

} // namespace

static const reluva::test::Suite kSuite("xwing.unit.flight_controls", {
                                                                          {"actions", testActions},
                                                                          {"unchanged", testUnchanged},
                                                                          {"keys", testKeys},
                                                                          {"modifiers", testModifiers},
                                                                          {"shared inputs", testShared},
                                                                          {"controller", testController},
                                                                          {"steering", testSteering},
                                                                          {"mouse", testMouse},
                                                                          {"out of flight", testOutOfFlight},
                                                                      });

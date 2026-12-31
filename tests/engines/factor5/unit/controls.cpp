// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rogue Squadron 3D's controls set in the launcher: worked by the pilot's
// own inputs, in flight alone.
//
//   reluva-tests factor5.unit.controls

#include "engines/factor5/host/flight_controls.h"
#include "engines/registry.h"

#include "tests/support/test.h"

#include <set>

using namespace reluva;
using namespace reluva::factor5;

namespace {

// Commands, by the program's numbers.
constexpr size_t kThrust = 12;
constexpr size_t kFire = 13;
constexpr size_t kTurnLeft = 18;
constexpr size_t kPanLeft = 22;

// Keys, by DirectInput's codes.
constexpr uint8_t kSpaceKey = 0x39;
constexpr uint8_t kWKey = 0x11;
constexpr uint8_t kLeftKey = 0xcb;

PilotControls newPilot() {
    PilotControls pilot;
    pilot.padOn = pilot.mouseOn = pilot.keysOn = true;
    pilot.padAxes = {2, 1, 3};
    pilot.padButtons[kFire] = 0x1;
    pilot.padButtons[kThrust] = 0x4;
    pilot.padButtons[kPanLeft] = 0x8000;
    pilot.mouseButtons[kFire] = 1;
    pilot.keys[0][kFire] = kSpaceKey;
    pilot.keys[0][kThrust] = kWKey;
    pilot.keys[1][kTurnLeft] = kLeftKey;
    return pilot;
}

// The game's side: the keys held for it, and what it's given.
struct Flight {
    FlightControls controls;
    std::set<uint8_t> keys;
    GamepadState pad;   // the player's
    GamepadState given; // the game's
    FlightControls::SendKey send = [this](uint8_t code, bool down) {
        CHECK(keys.count(code) != size_t(down)); // never pressed twice
        down ? (void)keys.insert(code) : (void)keys.erase(code);
    };

    explicit Flight(const std::map<std::string, std::string> &settings, bool flying = true,
                    const PilotControls &pilot = newPilot()) {
        controls.configure(settings);
        controls.setFlight(flying, pilot, send);
        frame();
    }
    void frame() {
        given = pad;
        controls.update(given, send);
    }
    // Whether the game doesn't get the event itself.
    bool event(EventType type, uint32_t key, uint16_t mods = 0) {
        Event ev;
        ev.type = type;
        ev.key = key;
        ev.mods = mods;
        return controls.event(ev, send);
    }
    bool button(EventType type, MouseButton button) {
        Event ev;
        ev.type = type;
        ev.button = button;
        return controls.event(ev, send);
    }
    // The movement left to the game.
    float moved(float x) {
        Event ev;
        ev.type = EventType::kMouseMove;
        ev.moveX = x;
        CHECK(!controls.event(ev, send));
        return ev.moveX;
    }
    void focus(bool on) { event(on ? EventType::kFocusGained : EventType::kFocusLost, 0); }
};

constexpr EventType kDown = EventType::kKeyDown;
constexpr EventType kUp = EventType::kKeyUp;
constexpr uint32_t kSouth = 1u << kPadSouth;
using Keys = std::set<uint8_t>;

void testActions(const std::filesystem::path & /*tmp*/) {
    std::set<std::string> ids;
    std::set<std::string> inputs;
    for (const input::Action &action : flightActions()) {
        CHECK(ids.insert(action.id).second && !action.defaultBindings.empty());
        for (const std::string &token : action.defaultBindings)
            CHECK(input::validBinding(token) && inputs.insert(token).second);
    }
    CHECK(ids.size() == 32);
    CHECK(findEngine("factor5")->inputActions("rogue").size() == ids.size());
    CHECK(findEngine("factor5")->inputActions("another").empty());
    CHECK(directInputKey(key::kLeft) == kLeftKey && directInputKey('w') == kWKey);
    CHECK(directInputKey(key::kKpEnter) == 0x9c && directInputKey(key::kRAlt) == 0xb8 && !directInputKey(0x7fff));
    FlightControls none;
    none.configure({{"commandline", "x"}});
    CHECK(!none.active());
}

// A key for another key, a controller's button and a mouse's for a key.
void testButtons(const std::filesystem::path & /*tmp*/) {
    Flight f({{"binding.flight.fire_primary", "key:Q;pad:GamepadR1;mouse:middle"}});
    CHECK(f.controls.active());
    CHECK(f.event(kDown, 'q'));
    f.frame();
    CHECK((f.keys == Keys{kSpaceKey}));
    CHECK(f.event(kUp, 'q'));
    f.frame();
    CHECK(f.keys.empty());
    f.pad.buttons = 1u << kPadRightShoulder;
    f.frame();
    CHECK((f.keys == Keys{kSpaceKey}) && f.given.buttons == 0);
    f.pad.buttons = 0;
    CHECK(f.button(EventType::kMouseDown, MouseButton::kMiddle));
    f.frame();
    CHECK((f.keys == Keys{kSpaceKey}));
    CHECK(f.button(EventType::kMouseUp, MouseButton::kMiddle));

    // What the pilot had for it no longer fires; other controls are as they were.
    f.pad.buttons = kSouth | 1u << kPadWest;
    f.frame();
    CHECK(f.keys.empty() && f.given.buttons == 1u << kPadWest);
    CHECK(f.event(kDown, key::kSpace) && f.event(kUp, key::kSpace));
    CHECK(f.button(EventType::kMouseDown, MouseButton::kLeft));
    CHECK(!f.event(kDown, 'w') && !f.event(kUp, 'w'));
    CHECK(!f.button(EventType::kMouseDown, MouseButton::kRight));

    // Alt fires the second weapon, and doesn't change what Q does.
    CHECK(f.event(kDown, 'q', keymod::kAlt));
    f.frame();
    CHECK((f.keys == Keys{kSpaceKey}));

    // The window left: let go of.
    f.focus(false);
    CHECK(f.keys.empty());
}

void testMenus(const std::filesystem::path & /*tmp*/) {
    const std::map<std::string, std::string> settings = {{"binding.flight.fire_primary", "key:Q;pad:GamepadStart"}};
    Flight f(settings, false);
    CHECK(!f.event(kDown, 'q') && !f.event(kDown, key::kSpace));
    f.pad.buttons = kSouth | 1u << kPadStart;
    f.frame();
    CHECK(f.keys.empty() && f.given.buttons == f.pad.buttons);

    // Held as flight begins, it does nothing until it's let go of.
    f.controls.setFlight(true, newPilot(), f.send);
    f.frame();
    CHECK(f.keys.empty() && f.given.buttons == 0);
    CHECK(!f.event(kUp, 'q'));
    f.pad.buttons = 0;
    f.frame();
    f.pad.buttons = 1u << kPadStart;
    f.frame();
    CHECK((f.keys == Keys{kSpaceKey}));
    f.controls.setFlight(false, newPilot(), f.send);
    CHECK(f.keys.empty());
}

void testSteering(const std::filesystem::path & /*tmp*/) {
    // The right stick for the left turn: as far as it's pushed.
    Flight f({{"binding.flight.turn_left", "axis:2-"}});
    f.pad.axes[2] = -0.4f;
    f.frame();
    CHECK(f.given.axes[0] == -0.4f && f.given.axes[2] == 0 && f.keys.empty());
    f.pad.axes[2] = 0;
    f.pad.axes[0] = -1; // no longer its input
    f.frame();
    CHECK(f.given.axes[0] == 0);
    f.pad.axes[0] = 0.7f; // the right turn's still is
    f.frame();
    CHECK(f.given.axes[0] == 0.7f);
    CHECK(f.moved(-5) == 0 && f.moved(5) == 5);

    // A stick that steers bound to a button's action, and a button to a turn.
    Flight g({{"binding.flight.fire_primary", "axis:0-"}, {"binding.flight.turn_left", "pad:GamepadL1"}});
    g.pad.axes[0] = -0.8f;
    g.frame();
    CHECK((g.keys == Keys{kSpaceKey}) && g.given.axes[0] == 0);
    g.pad.axes[0] = 0;
    g.pad.buttons = 1u << kPadLeftShoulder;
    g.frame();
    CHECK((g.keys == Keys{kLeftKey}) && g.given.buttons == 0);

    // The triggers are one axis.
    Flight h({{"binding.flight.thrust", "axis:3-"}});
    h.pad.axes[3] = -0.5f;
    h.pad.axes[4] = 0.25f;
    h.pad.axes[5] = 1;
    h.frame();
    CHECK(h.given.axes[5] == 0.5f && h.given.axes[4] == 0.25f && h.given.axes[3] == 0);

    // The mouse kept for its own turn steers as before; for another action, it's a button.
    Flight i({{"binding.flight.turn_left", "motion:x-;key:Q"}});
    CHECK(i.moved(-5) == -5);
    i.frame();
    CHECK(i.keys.empty());
    Flight j({{"binding.flight.thrust", "motion:x-"}});
    CHECK(j.moved(-5) == 0);
    j.frame();
    CHECK((j.keys == Keys{kWKey}));
    j.frame();
    CHECK(j.keys.empty());
}

// The pilot's setup, whatever it is: an action it has no key for is given
// by the controller, or the mouse.
void testOtherPilots(const std::filesystem::path & /*tmp*/) {
    Flight f({{"binding.flight.pan_left", "key:Q"}});
    CHECK(f.event(kDown, 'q'));
    f.frame();
    CHECK(f.keys.empty() && f.given.buttons == 1u << kPadLeft);

    PilotControls pilot = newPilot();
    pilot.keysOn = pilot.padOn = false;
    Flight g({{"binding.flight.fire_primary", "key:Q"}}, true, pilot);
    CHECK(g.event(kDown, 'q'));
    g.frame();
    CHECK(g.keys.empty() && g.given.buttons == 0 && g.controls.mouseButtons() == 1);
    g.event(kUp, 'q');
    g.frame();
    CHECK(g.controls.mouseButtons() == 0);

    // No axis to turn with: the stick's a key.
    pilot = newPilot();
    pilot.padAxes = {};
    Flight h({{"binding.flight.turn_left", "axis:2-"}}, true, pilot);
    h.pad.axes[2] = -0.9f;
    h.frame();
    CHECK((h.keys == Keys{kLeftKey}));

    // Bound to nothing, it does nothing.
    Flight i({{"binding.flight.fire_primary", ""}});
    CHECK(i.controls.active() && i.event(kDown, key::kSpace));
    i.pad.buttons = kSouth;
    i.frame();
    CHECK(i.keys.empty() && i.given.buttons == 0);
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.controls", {
                                                                     {"actions", testActions},
                                                                     {"buttons", testButtons},
                                                                     {"menus", testMenus},
                                                                     {"steering", testSteering},
                                                                     {"other pilots", testOtherPilots},
                                                                 });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mini Golf Master 2's controls, as the player binds them, turned into the
// keys and the mouse's movement the game takes.
//
//   reluva-tests lithtech.unit.controls

#include "engines/lithtech/controls.h"

#include "tests/support/test.h"

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::lithtech;

namespace {

Event keyEvent(EventType type, uint32_t key) {
    Event ev;
    ev.type = type;
    ev.key = key;
    return ev;
}

Event button(EventType type, MouseButton which) {
    Event ev;
    ev.type = type;
    ev.button = which;
    return ev;
}

bool pass(Controls &controls, Event ev) {
    return controls.pass(ev);
}

bool press(Controls &controls, uint32_t key) {
    return pass(controls, keyEvent(EventType::kKeyDown, key));
}

bool release(Controls &controls, uint32_t key) {
    return pass(controls, keyEvent(EventType::kKeyUp, key));
}

// Whether a frame gives the game this one change and no other.
bool gives(Controls &controls, uint32_t key, bool down) {
    const Controls::Frame frame = controls.frame();
    return frame.keys.size() == 1 && frame.keys[0].key == key && frame.keys[0].down == down;
}

bool givesNothing(Controls &controls) {
    const Controls::Frame frame = controls.frame();
    return frame.keys.empty() && frame.aim == 0;
}

// On a hole, with nothing held.
Controls onAHole(const std::map<std::string, std::string> &settings) {
    Controls controls;
    controls.configure(settings);
    controls.setPlaying(true);
    controls.frame();
    return controls;
}

void testDeclared() {
    std::set<std::string> keys;
    std::set<std::string> taken;
    for (const input::Action &action : controlActions()) {
        CHECK(action.context == "play" || action.context == "menus");
        CHECK(!action.label.empty() && !action.defaultBindings.empty());
        CHECK(keys.insert(input::bindingKey(action)).second);
        for (const std::string &token : action.defaultBindings) {
            CHECK(input::validBinding(token));
            CHECK(taken.insert(action.context + token).second);
        }
    }
    CHECK(keys.size() == 21);
}

// Nothing changed, or changed back: the game's own way with it.
void testLeftAlone() {
    Controls controls;
    controls.configure({});
    CHECK(!controls.active());
    CHECK(press(controls, key::kSpace));
    controls.configure({{"binding.play.putt", "key:Space;mouse:left"}, {"binding.play.view", ""}});
    CHECK(controls.active());
    controls.setPlaying(true);
    controls.frame();
    CHECK(press(controls, key::kSpace));
    CHECK(pass(controls, button(EventType::kMouseDown, MouseButton::kLeft)));
    // Nothing chosen: the action is off.
    CHECK(!press(controls, 'v'));
    CHECK(!pass(controls, button(EventType::kMouseDown, MouseButton::kRight)));
    CHECK(givesNothing(controls));
}

void testKey() {
    Controls controls = onAHole({{"binding.play.putt", "key:P"}});
    CHECK(!press(controls, key::kSpace));
    CHECK(givesNothing(controls));
    CHECK(!pass(controls, button(EventType::kMouseDown, MouseButton::kLeft)));
    CHECK(!pass(controls, button(EventType::kMouseUp, MouseButton::kLeft)));
    CHECK(!press(controls, 'p'));
    CHECK(gives(controls, key::kSpace, true));
    CHECK(givesNothing(controls));
    CHECK(!release(controls, 'p'));
    CHECK(gives(controls, key::kSpace, false));
    CHECK(press(controls, 'c'));
    CHECK(release(controls, 'c'));
}

// Two actions that have changed places.
void testSwapped() {
    Controls controls = onAHole({{"binding.play.tee", "key:R"}, {"binding.play.restart", "key:C"}});
    CHECK(!press(controls, 'r'));
    CHECK(gives(controls, 'c', true));
    CHECK(!release(controls, 'r'));
    CHECK(gives(controls, 'c', false));
    CHECK(!press(controls, 'c'));
    CHECK(gives(controls, 'r', true));
}

void testMouse() {
    Controls controls = onAHole({{"binding.play.scorecard", "wheel:down"}, {"binding.play.menu", "mouse:middle"}});
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = -1;
    pass(controls, wheel);
    CHECK(gives(controls, key::kTab, true));
    CHECK(gives(controls, key::kTab, false));
    CHECK(!pass(controls, button(EventType::kMouseDown, MouseButton::kMiddle)));
    CHECK(gives(controls, key::kEscape, true));
}

// The controller plays, and what it's bound to is no longer the joystick's.
void testController() {
    Controls controls = onAHole({{"binding.play.putt", "pad:GamepadFaceDown"}, {"binding.play.view", "axis:2+"}});
    GamepadState pad;
    pad.axes[0] = 1;
    pad.axes[1] = 1;
    controls.mask(pad);
    CHECK(pad.axes[0] == 1);
    CHECK(pad.axes[1] == 0);
    pad.buttons = 1u << 0;
    controls.controller(&pad);
    CHECK(gives(controls, key::kSpace, true));
    controls.controller(nullptr);
    CHECK(gives(controls, key::kSpace, false));
}

void testAim() {
    Controls controls = onAHole({{"binding.play.aim", "axis:2"}});
    Event move;
    move.type = EventType::kMouseMove;
    move.moveX = 10;
    move.moveY = 4;
    CHECK(controls.pass(move));
    CHECK(move.moveX == 0);
    CHECK(move.moveY == 4);
    CHECK(controls.frame().aim == 0);
    GamepadState pad;
    pad.axes[2] = -1;
    controls.controller(&pad);
    const float whole = controls.frame().aim;
    CHECK(whole < 0);
    CHECK(controls.frame().aim == whole); // on for as long as it's held
    pad.axes[2] = 0.1f;
    controls.controller(&pad);
    CHECK(controls.frame().aim == 0);

    // By the mouse's other direction, each movement counts once.
    Controls upright = onAHole({{"binding.play.aim", "motion:y"}});
    move.moveX = 10;
    upright.pass(move);
    CHECK(upright.frame().aim == 4);
    CHECK(upright.frame().aim == 0);
}

// What's held as a hole starts or ends is let go, and has to be pressed again.
void testMenusAndPlay() {
    Controls controls = onAHole({{"binding.play.menu", "key:M"}, {"binding.menus.back", "key:M"}});
    CHECK(!press(controls, 'm'));
    CHECK(gives(controls, key::kEscape, true));
    controls.setPlaying(false);
    CHECK(gives(controls, key::kEscape, false));
    Event again = keyEvent(EventType::kKeyDown, 'm');
    again.repeat = true;
    CHECK(!controls.pass(again));
    CHECK(givesNothing(controls));
    release(controls, 'm');
    CHECK(givesNothing(controls));
    press(controls, 'm');
    CHECK(gives(controls, key::kEscape, true));

    // A button still down isn't a press either.
    Controls padded = onAHole({{"binding.play.putt", "pad:GamepadFaceDown"}});
    padded.configure({{"binding.play.menu", "pad:GamepadStart"}, {"binding.menus.back", "pad:GamepadStart"}});
    padded.frame();
    GamepadState pad;
    pad.buttons = 1u << 6;
    padded.controller(&pad);
    CHECK(gives(padded, key::kEscape, true));
    padded.setPlaying(false);
    padded.controller(&pad);
    CHECK(gives(padded, key::kEscape, false));
    padded.controller(&pad);
    CHECK(givesNothing(padded));

    // A key the game had is its to see let go, wherever it then is.
    Controls typed = onAHole({{"binding.menus.down", "key:C"}});
    CHECK(press(typed, 'c'));
    typed.setPlaying(false);
    CHECK(release(typed, 'c'));
}

void testFocus() {
    Controls controls = onAHole({{"binding.play.putt", "key:P"}});
    press(controls, 'p');
    CHECK(gives(controls, key::kSpace, true));
    Event focus;
    focus.type = EventType::kFocusLost;
    controls.pass(focus);
    CHECK(gives(controls, key::kSpace, false));
    press(controls, 'p');
    CHECK(givesNothing(controls));
    release(controls, 'p');
    focus.type = EventType::kFocusGained;
    controls.pass(focus);
    CHECK(givesNothing(controls));
    press(controls, 'p');
    CHECK(gives(controls, key::kSpace, true));
}

} // namespace

static const test::Suite kSuite("lithtech.unit.controls",
                                {
                                    {"declared", [](const std::filesystem::path &) { testDeclared(); }},
                                    {"left_alone", [](const std::filesystem::path &) { testLeftAlone(); }},
                                    {"key", [](const std::filesystem::path &) { testKey(); }},
                                    {"swapped", [](const std::filesystem::path &) { testSwapped(); }},
                                    {"mouse", [](const std::filesystem::path &) { testMouse(); }},
                                    {"controller", [](const std::filesystem::path &) { testController(); }},
                                    {"aim", [](const std::filesystem::path &) { testAim(); }},
                                    {"menus_and_play", [](const std::filesystem::path &) { testMenusAndPlay(); }},
                                    {"focus", [](const std::filesystem::path &) { testFocus(); }},
                                });

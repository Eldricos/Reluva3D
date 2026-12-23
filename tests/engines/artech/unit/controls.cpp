// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech's unit tests: Wheel of Fortune 2003's controls, as the player
// binds them, turned into the input the game takes.
//
//   reluva-tests artech.unit.controls

#include "engines/artech/host/controls.h"

#include "tests/support/test.h"

#include <cmath>
#include <filesystem>

using namespace reluva;
using namespace reluva::artech;

namespace {

struct Sent {
    std::vector<Event> events;
    Controls::Send send() {
        return [this](const Event &ev) { events.push_back(ev); };
    }
    bool has(EventType type, uint32_t key = key::kUnknown) const {
        for (const Event &ev : events)
            if (ev.type == type && (key == key::kUnknown || ev.key == key))
                return true;
        return false;
    }
};

Event mouse(EventType type, MouseButton button = MouseButton::kLeft) {
    Event ev;
    ev.type = type;
    ev.button = button;
    return ev;
}

Event keyEvent(EventType type, uint32_t key) {
    Event ev;
    ev.type = type;
    ev.key = key;
    return ev;
}

// Every action named and labelled, in one context, each with defaults.
void testDeclared() {
    const std::vector<input::Action> actions = controlActions();
    CHECK(actions.size() == 8);
    for (const input::Action &action : actions) {
        CHECK(action.context == "game" && !action.label.empty() && !action.defaultBindings.empty());
        for (const std::string &token : action.defaultBindings)
            CHECK(input::validBinding(token));
    }
}

// As the game has them: the mouse's movement and button, Escape, Enter
// and Up as they are, and a typed letter, Space and the right button
// passed on.
void testDefaults() {
    Sent sent;
    Controls controls({}, sent.send());
    controls.update(0, {});
    Event move = mouse(EventType::kMouseMove);
    move.moveX = 3;
    controls.event(move);
    controls.event(mouse(EventType::kMouseDown));
    controls.event(mouse(EventType::kMouseUp));
    for (const uint32_t key : {key::kEscape, key::kReturn, key::kUp, uint32_t('f'), key::kSpace}) {
        controls.event(keyEvent(EventType::kKeyDown, key));
        controls.event(keyEvent(EventType::kKeyUp, key));
    }
    controls.event(mouse(EventType::kMouseDown, MouseButton::kRight));
    controls.event(mouse(EventType::kMouseUp, MouseButton::kRight));
    CHECK(sent.events.size() == 15);
    if (sent.events.size() != 15)
        return;
    CHECK(sent.events[0].type == EventType::kMouseMove && sent.events[0].moveX == 3);
    CHECK(sent.events[1].type == EventType::kMouseDown && sent.events[1].button == MouseButton::kLeft);
    CHECK(sent.events[2].type == EventType::kMouseUp);
    CHECK(sent.events[3].type == EventType::kKeyDown && sent.events[3].key == key::kEscape);
    CHECK(sent.events[5].type == EventType::kKeyDown && sent.events[5].key == key::kReturn);
    CHECK(sent.events[7].type == EventType::kKeyDown && sent.events[7].key == key::kUp);
    CHECK(sent.events[9].type == EventType::kKeyDown && sent.events[9].key == 'f');
    CHECK(sent.events[11].type == EventType::kKeyDown && sent.events[11].key == key::kSpace);
    CHECK(sent.events[13].type == EventType::kMouseDown && sent.events[13].button == MouseButton::kRight);
}

// Bound elsewhere, the button and Enter are given by their new inputs,
// and the mouse's button, Enter and the keys taken go to the game no more.
void testRebound() {
    Sent sent;
    Controls controls({{"binding.game.click", "key:Space"}, {"binding.game.enter", "key:Q"}}, sent.send());
    controls.update(0, {});
    controls.event(mouse(EventType::kMouseDown));
    controls.event(keyEvent(EventType::kKeyDown, key::kReturn));
    CHECK(!sent.has(EventType::kMouseDown) && !sent.has(EventType::kKeyDown));
    controls.event(keyEvent(EventType::kKeyDown, key::kSpace));
    CHECK(sent.has(EventType::kMouseDown) && !sent.has(EventType::kKeyDown, key::kSpace));
    controls.event(keyEvent(EventType::kKeyUp, key::kSpace));
    CHECK(sent.has(EventType::kMouseUp));
    controls.event(keyEvent(EventType::kKeyDown, 'q'));
    CHECK(sent.has(EventType::kKeyDown, key::kReturn) && !sent.has(EventType::kKeyDown, 'q'));
}

// A stick moves the pointer by 30 pixels in a tick of 50 ms, as the mouse
// would, and its button clicks.
void testController() {
    Sent sent;
    Controls controls({}, sent.send());
    controls.update(0, {});
    GamepadState pad;
    pad.axes[0] = 1;
    controls.update(50, {pad, std::nullopt});
    CHECK(!sent.events.empty() && sent.events.back().type == EventType::kMouseMove &&
          std::abs(sent.events.back().moveX - 30) < 0.01f && sent.events.back().moveY == 0);
    pad.axes[0] = 0;
    pad.buttons = 1u << kPadSouth;
    controls.update(100, {pad, std::nullopt});
    CHECK(!sent.events.empty() && sent.events.back().type == EventType::kMouseDown);
    // A pause lets it go.
    controls.release();
    CHECK(sent.events.back().type == EventType::kMouseUp);
}

// A stick held as the game starts moves nothing until it's let go.
void testArming() {
    Sent sent;
    Controls controls({}, sent.send());
    GamepadState pad;
    pad.axes[0] = 1;
    controls.update(0, {pad, std::nullopt});
    controls.update(50, {pad, std::nullopt});
    CHECK(sent.events.empty());
}

// Keys held as the window loses focus are let go.
void testFocus() {
    Sent sent;
    Controls controls({}, sent.send());
    controls.update(0, {});
    controls.event(keyEvent(EventType::kKeyDown, 'a'));
    Event lost;
    lost.type = EventType::kFocusLost;
    controls.event(lost);
    CHECK(sent.events.size() == 2 && sent.events.back().type == EventType::kKeyUp && sent.events.back().key == 'a');
}

} // namespace

static const reluva::test::Suite kSuite("artech.unit.controls",
                                        {
                                            {"declared", [](const std::filesystem::path &) { testDeclared(); }},
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"rebound", [](const std::filesystem::path &) { testRebound(); }},
                                            {"controller", [](const std::filesystem::path &) { testController(); }},
                                            {"arming", [](const std::filesystem::path &) { testArming(); }},
                                            {"focus", [](const std::filesystem::path &) { testFocus(); }},
                                        });

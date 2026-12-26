// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph's unit tests: the game's controls, as the player binds them,
// turned into the input the game takes.
//
//   reluva-tests terraglyph.unit.controls

#include "engines/terraglyph/host/controls.h"

#include "tests/support/test.h"

#include <filesystem>

using namespace reluva;
using namespace reluva::terraglyph;

namespace {

using Pads = std::array<std::optional<GamepadState>, 2>;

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

Event mouse(EventType type, int x, int y) {
    Event ev;
    ev.type = type;
    ev.button = MouseButton::kLeft;
    ev.mouseX = x;
    ev.mouseY = y;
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
    CHECK(actions.size() == 6);
    for (const input::Action &action : actions) {
        CHECK(action.context == "game" && !action.label.empty() && !action.defaultBindings.empty());
        for (const std::string &token : action.defaultBindings)
            CHECK(input::validBinding(token));
    }
}

// As the game has them: the mouse's button clicks where the pointer is,
// Escape is Escape, and a typed letter is the letter.
void testDefaults() {
    Sent sent;
    Controls controls({}, sent.send());
    controls.update(0, {});
    controls.event(mouse(EventType::kMouseMove, 100, 50));
    controls.event(mouse(EventType::kMouseDown, 100, 50));
    controls.event(mouse(EventType::kMouseUp, 100, 50));
    controls.event(keyEvent(EventType::kKeyDown, key::kEscape));
    controls.event(keyEvent(EventType::kKeyUp, key::kEscape));
    controls.event(keyEvent(EventType::kKeyDown, 'f'));
    controls.event(keyEvent(EventType::kKeyUp, 'f'));
    CHECK(sent.events.size() == 7);
    if (sent.events.size() != 7)
        return;
    CHECK(sent.events[1].type == EventType::kMouseDown && sent.events[1].mouseX == 100 && sent.events[1].mouseY == 50);
    CHECK(sent.events[2].type == EventType::kMouseUp);
    CHECK(sent.events[3].type == EventType::kKeyDown && sent.events[3].key == key::kEscape);
    CHECK(sent.events[5].type == EventType::kKeyDown && sent.events[5].key == 'f');
}

// Bound elsewhere, the button and Escape are given by their new inputs,
// and the mouse's button, Escape and the keys taken go to the game no more.
void testRebound() {
    Sent sent;
    Controls controls({{"binding.game.click", "key:Space"}, {"binding.game.escape", "key:Q"}}, sent.send());
    controls.update(0, {});
    controls.event(mouse(EventType::kMouseMove, 30, 40));
    controls.event(mouse(EventType::kMouseDown, 30, 40));
    controls.event(keyEvent(EventType::kKeyDown, key::kEscape));
    CHECK(!sent.has(EventType::kMouseDown) && !sent.has(EventType::kKeyDown));
    controls.event(keyEvent(EventType::kKeyDown, key::kSpace));
    CHECK(sent.has(EventType::kMouseDown) && !sent.has(EventType::kKeyDown, key::kSpace));
    controls.event(keyEvent(EventType::kKeyUp, key::kSpace));
    CHECK(sent.has(EventType::kMouseUp));
    controls.event(keyEvent(EventType::kKeyDown, 'q'));
    CHECK(sent.has(EventType::kKeyDown, key::kEscape) && !sent.has(EventType::kKeyDown, 'q'));
}

// A stick moves the pointer, at most 24 pixels a tick of 50 ms, and its
// button clicks where the pointer has got to.
void testController() {
    Sent sent;
    Controls controls({}, sent.send());
    controls.update(0, {});
    controls.event(mouse(EventType::kMouseMove, 300, 200));
    GamepadState pad;
    pad.axes[0] = 1;
    controls.update(50, {pad, std::nullopt});
    CHECK(!sent.events.empty() && sent.events.back().type == EventType::kMouseMove &&
          sent.events.back().mouseX == 324 && sent.events.back().mouseY == 200);
    pad.axes[0] = 0;
    pad.buttons = 1u << kPadSouth;
    controls.update(100, {pad, std::nullopt});
    CHECK(!sent.events.empty() && sent.events.back().type == EventType::kMouseDown && sent.events.back().mouseX == 324);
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

static const reluva::test::Suite kSuite("terraglyph.unit.controls",
                                        {
                                            {"declared", [](const std::filesystem::path &) { testDeclared(); }},
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"rebound", [](const std::filesystem::path &) { testRebound(); }},
                                            {"controller", [](const std::filesystem::path &) { testController(); }},
                                            {"arming", [](const std::filesystem::path &) { testArming(); }},
                                            {"focus", [](const std::filesystem::path &) { testFocus(); }},
                                        });

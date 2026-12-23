// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: the game's controls as Game Controls binds them,
// by default and remapped to other inputs.

#include "engines/phoenixvr/controls.h"

#include "tests/support/test.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

Event keyEvent(uint32_t k, bool down) {
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = k;
    return ev;
}

Event buttonEvent(MouseButton button, bool down) {
    Event ev;
    ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    ev.button = button;
    return ev;
}

Event moveEvent(float x, float y) {
    Event ev;
    ev.type = EventType::kMouseMove;
    ev.moveX = x;
    ev.moveY = y;
    return ev;
}

void testActions() {
    std::set<std::string> ids;
    for (const input::Action &action : playActions()) {
        CHECK(action.context == "play" && !action.label.empty());
        CHECK(ids.insert(action.id).second);
        for (const std::string &token : action.defaultBindings)
            CHECK(input::validBinding(token));
    }
    CHECK(ids.size() == 10);
}

// The mouse, its buttons and the keys as the game had them.
void testDefaults() {
    Controls c({});
    c.event(moveEvent(3.5f, -2));
    CHECK(c.takeMove() == std::make_pair(3, -2));
    c.event(moveEvent(0.75f, 0));
    CHECK(c.takeMove() == std::make_pair(1, 0)); // the half left over, and this

    c.event(buttonEvent(MouseButton::kLeft, true));
    CHECK(c.left() && !c.right());
    c.event(buttonEvent(MouseButton::kLeft, false));
    CHECK(!c.left() && c.takePressed(false) && !c.takePressed(false) && !c.takePressed(true));
    c.event(buttonEvent(MouseButton::kRight, true));
    CHECK(c.right() && c.takePressed(true));

    // A, Esc and a key no action has reach the game, once each way; Esc skips a movie.
    c.event(keyEvent('a', true));
    c.event(keyEvent('a', false));
    c.event(keyEvent(key::kEscape, true));
    c.event(keyEvent('x', true));
    using Keys = std::vector<std::pair<uint32_t, bool>>;
    CHECK(c.takeKeys() == Keys({{'a', true}, {'a', false}, {key::kEscape, true}, {'x', true}}));
    CHECK(c.takeSkip() && !c.takeSkip());
    CHECK(c.takeKeys().empty());
}

// A controller's stick moves the pointer by time, its buttons click and skip.
void testController() {
    Controls c({});
    GamepadState pad;
    pad.axes[0] = 1;
    pad.axes[1] = -0.05f; // the stick's slack: no move
    c.step({&pad, nullptr}, 0.5f);
    CHECK(c.takeMove() == std::make_pair(240, 0));
    pad.axes[0] = 0;
    pad.buttons = 1u << unsigned(kPadSouth);
    c.step({&pad, nullptr}, 0.1f);
    CHECK(c.left() && c.takePressed(false));
    pad.buttons = 1u << unsigned(kPadStart);
    c.step({&pad, nullptr}, 0.1f);
    CHECK(!c.left() && c.takeSkip());
    // Gone, it lets go of what it held.
    c.step({nullptr, nullptr}, 0.1f);
    const auto keys = c.takeKeys();
    CHECK(!keys.empty() && keys.back() == std::make_pair(uint32_t(key::kEscape), false));
}

// Remapped, an action works from its new input alone, and the old one is the game's again.
void testRemapped() {
    Controls c({{"binding.play.click", "key:Enter"},
                {"binding.play.jump_a", "key:J"},
                {"binding.play.pointer_right", "key:RightArrow"}});
    c.event(buttonEvent(MouseButton::kLeft, true));
    CHECK(!c.left());
    c.event(keyEvent(key::kReturn, true));
    CHECK(c.left());
    c.event(keyEvent('j', true));
    c.event(keyEvent('a', true));
    using Keys = std::vector<std::pair<uint32_t, bool>>;
    CHECK(c.takeKeys() == Keys({{'a', true}, {'a', true}}));
    c.event(keyEvent(key::kRight, true));
    c.step({nullptr, nullptr}, 0.25f);
    CHECK(c.takeMove() == std::make_pair(120, 0));

    // The mouse's movement bound to an action no longer moves the pointer itself.
    Controls bound({{"binding.play.pointer_left", "motion:x-"}});
    bound.event(moveEvent(-5, 4));
    CHECK(bound.takeMove() == std::make_pair(0, 4));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.controls",
                                        {
                                            {"actions", [](const std::filesystem::path &) { testActions(); }},
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"controller", [](const std::filesystem::path &) { testController(); }},
                                            {"remapped", [](const std::filesystem::path &) { testRemapped(); }},
                                        });

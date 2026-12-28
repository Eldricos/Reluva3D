// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Crystal Key's controls: what each input gives the title, as bound by
// default and by the player.

#include "engines/ishell/controls.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::ishell;

namespace {

Event keyEvent(EventType type, uint32_t key) {
    Event ev;
    ev.type = type;
    ev.key = key;
    return ev;
}

void press(Controls &controls, uint32_t key) {
    controls.event(keyEvent(EventType::kKeyDown, key));
    if (key >= ' ' && key < 0x7f) {
        Event text;
        text.type = EventType::kTextInput;
        text.text[0] = char(key);
        text.text[1] = 0;
        controls.event(text);
    }
    controls.event(keyEvent(EventType::kKeyUp, key));
}

void mouse(Controls &controls, EventType type, int x, int y) {
    Event ev;
    ev.type = type;
    ev.button = MouseButton::kLeft;
    ev.mouseX = x;
    ev.mouseY = y;
    controls.event(ev);
}

void testDefaults() {
    Controls controls({}, 640, 480);
    mouse(controls, EventType::kMouseMove, 100, 50);
    mouse(controls, EventType::kMouseDown, 100, 50);
    mouse(controls, EventType::kMouseUp, 120, 700);
    CHECK(controls.x() == 120 && controls.y() == 479);
    CHECK(controls.takeClicks() == std::vector<bool>({true, false}) && controls.takeClicks().empty());
    // Each key once: as its action, or as the letter it types.
    press(controls, 's');
    press(controls, 'x');
    press(controls, key::kEscape);
    press(controls, key::kReturn);
    CHECK(controls.takeKeys() == "sx\x1b\r");
    controls.event(keyEvent(EventType::kKeyDown, key::kLShift));
    CHECK(controls.zoom() == 1);
    controls.event(keyEvent(EventType::kKeyUp, key::kLShift));
    CHECK(controls.zoom() == 0);
}

void testBound() {
    Controls controls({{"binding.play.quick_save", "key:F5"}, {"binding.play.click", "key:Space"}}, 640, 480);
    press(controls, key::kF1 + 4);
    CHECK(controls.takeKeys() == "s");
    press(controls, key::kSpace);
    CHECK(controls.takeKeys().empty() && controls.takeClicks() == std::vector<bool>({true, false}));
    mouse(controls, EventType::kMouseDown, 1, 1);
    CHECK(controls.takeClicks().empty());
}

void testTyping() {
    Controls controls({}, 640, 480);
    controls.setTyping(true);
    press(controls, 's');
    press(controls, 'a');
    press(controls, key::kBackspace);
    press(controls, key::kReturn);
    CHECK(controls.takeKeys() == "sa\b\r");
}

void testController() {
    Controls controls({}, 640, 480);
    GamepadState pad;
    pad.axes[0] = 1;
    controls.step({&pad, nullptr}, 0.1f);
    CHECK(controls.x() == 362 && controls.y() == 240);
    pad.axes[0] = 0;
    pad.buttons = 1;
    controls.step({&pad, nullptr}, 0.1f);
    controls.step({nullptr, nullptr}, 0.1f);
    CHECK(controls.x() == 362 && controls.takeClicks() == std::vector<bool>({true, false}));
}

} // namespace

static const reluva::test::Suite kSuite("ishell.unit.controls",
                                        {
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"bound", [](const std::filesystem::path &) { testBound(); }},
                                            {"typing", [](const std::filesystem::path &) { testTyping(); }},
                                            {"controller", [](const std::filesystem::path &) { testController(); }},
                                        });

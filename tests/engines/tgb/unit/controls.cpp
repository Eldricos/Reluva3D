// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Majesty Manor's controls: what each input gives the game, as bound by
// default and by the player.

#include "engines/tgb/controls.h"

#include "tests/support/test.h"

using namespace reluva;
using tgb::Controls;

namespace {

// What the game gets, in short: "move 1 2", "down 1 2", "key 97".
std::string told(const std::vector<Event> &events) {
    std::string text;
    for (const Event &event : events) {
        const std::string at = " " + std::to_string(event.mouseX) + " " + std::to_string(event.mouseY) + ";";
        switch (event.type) {
        case EventType::kMouseMove:
            text += "move" + at;
            break;
        case EventType::kMouseDown:
            text += (event.clicks == 2 ? "double" : "down") + at;
            break;
        case EventType::kMouseUp:
            text += "up" + at;
            break;
        case EventType::kMouseWheel:
            text += "wheel " + std::to_string(event.wheelY) + ";";
            break;
        case EventType::kKeyDown:
            text += "key " + std::to_string(event.key) + ";";
            break;
        case EventType::kTextInput:
            text += std::string("text ") + event.text + ";";
            break;
        case EventType::kFocusLost:
            text += "left;";
            break;
        default:
            break;
        }
    }
    return text;
}

Event mouse(EventType type, int x, int y, int clicks = 1) {
    Event event;
    event.type = type;
    event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
    event.mouseX = x;
    event.mouseY = y;
    event.clicks = clicks;
    return event;
}

Event key(EventType type, uint32_t key) {
    Event event;
    event.type = type;
    event.key = key;
    return event;
}

std::string give(Controls &controls, const std::vector<Event> &events) {
    std::vector<Event> out;
    for (const Event &event : events)
        controls.event(event, out);
    return told(out);
}

std::string step(Controls &controls, const GamepadState *pad, float seconds = 0.1F) {
    std::vector<Event> out;
    controls.step({pad, nullptr}, seconds, out);
    return told(out);
}

void testDefaults() {
    Controls controls({}, 1024, 768);
    CHECK(give(controls, {mouse(EventType::kMouseMove, 10, 20), mouse(EventType::kMouseDown, 11, 21),
                          mouse(EventType::kMouseUp, 11, 21), mouse(EventType::kMouseDown, 11, 21, 2),
                          mouse(EventType::kMouseUp, 5000, -5)}) == "move 10 20;down 11 21;up 11 21;double 11 21;"
                                                                    "up 1023 0;");
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = -2;
    CHECK(give(controls, {wheel, wheel}) == "wheel -2;wheel -2;");
    Event right = mouse(EventType::kMouseDown, 3, 3);
    right.button = MouseButton::kRight;
    CHECK(give(controls, {right, key(EventType::kKeyDown, 'a')}) == "key 97;");
}

void testBound() {
    Controls controls({{"binding.play.click", "key:Space"}}, 1024, 768);
    CHECK(give(controls, {mouse(EventType::kMouseDown, 7, 8), key(EventType::kKeyDown, key::kSpace),
                          key(EventType::kKeyUp, key::kSpace)}) == "down 7 8;up 7 8;");
    // In a name it's a space.
    controls.setTyping(true);
    Event text;
    text.type = EventType::kTextInput;
    text.text[0] = ' ';
    CHECK(give(controls, {key(EventType::kKeyDown, key::kSpace), text, key(EventType::kKeyUp, key::kSpace)}) ==
          "key 32;text  ;");
}

void testFocusLost() {
    Controls controls({}, 1024, 768);
    Event left;
    left.type = EventType::kFocusLost;
    CHECK(give(controls, {mouse(EventType::kMouseDown, 7, 8), left, mouse(EventType::kMouseUp, 7, 8)}) ==
          "down 7 8;left;");
}

void testController() {
    Controls controls({}, 1024, 768);
    GamepadState pad;
    pad.axes[0] = 1;
    CHECK(step(controls, &pad) == "move 580 384;" && controls.isSteered());
    pad.axes[0] = 0.05F; // its slack
    CHECK(step(controls, &pad).empty());
    pad.axes[0] = 0;
    pad.axes[1] = -1;
    CHECK(step(controls, &pad, 10) == "move 580 0;");
    pad.axes[1] = 0;
    pad.buttons = 1;
    CHECK(step(controls, &pad) == "down 580 0;" && step(controls, &pad).empty());
    CHECK(step(controls, nullptr) == "up 580 0;");
    give(controls, {mouse(EventType::kMouseMove, 1, 1)});
    CHECK(!controls.isSteered());
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.controls",
                                        {
                                            {"defaults", [](const std::filesystem::path &) { testDefaults(); }},
                                            {"bound", [](const std::filesystem::path &) { testBound(); }},
                                            {"focus lost", [](const std::filesystem::path &) { testFocusLost(); }},
                                            {"controller", [](const std::filesystem::path &) { testController(); }},
                                        });

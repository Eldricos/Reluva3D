// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Game Controls' Add Binding takes from a controller, pedals or a
// shifter, and the names the launcher shows bindings by.

#include "gui/binding_capture.h"
#include "gui/title_case.h"

#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <utility>

using namespace reluva;
using capture::Found;

namespace {

void expect(const Found &found, const std::string &token) {
    if (found.token != token || !found.error.empty())
        test::fail("took \"" + found.token + "\" (" + found.error + "), not \"" + token + "\"");
}

void expectError(const Found &found) {
    if (found.error.empty())
        test::fail("took \"" + found.token + "\" where it should have refused");
}

void testController(const std::filesystem::path &) {
    GamepadState rest;
    GamepadState now = rest;
    expect(capture::controllerInput(rest, now, 0, false), "");
    now.buttons = 1u << kPadSouth;
    expect(capture::controllerInput(rest, now, 0, false), "pad:GamepadFaceDown");
    expect(capture::controllerInput(rest, now, 1, false), "pad2:GamepadFaceDown");
    // Held when listening began: ignored until used again.
    expect(capture::controllerInput(now, now, 0, false), "");
    now = rest;
    now.axes[1] = -.9f;
    expect(capture::controllerInput(rest, now, 0, false), "axis:1-");
    expect(capture::controllerInput(rest, now, 0, true), "axis:1");
    now = rest;
    now.axes[5] = .8f;
    expect(capture::controllerInput(rest, now, 1, false), "axis2:5");
    now = rest;
    now.buttons = (1u << kPadSouth) | (1u << kPadEast);
    expectError(capture::controllerInput(rest, now, 0, false));
    // A gamepad's button moves its physical button too: the standard name wins.
    now = rest;
    now.buttons = 1u << kPadStart;
    now.physicalButtons = 1u << 7;
    expect(capture::controllerInput(rest, now, 0, false), "pad:GamepadStart");
    // A wheel's button past the standard layout.
    now = rest;
    now.physicalButtons = 1u << 20;
    expect(capture::controllerInput(rest, now, 0, false), "physical:20");
    now = rest;
    now.physicalAxes[6] = .9f;
    expect(capture::controllerInput(rest, now, 0, false), "physicalaxis:6+");
    // One that rests at its low end reads zero there going up.
    rest.physicalAxes[7] = -1;
    now = rest;
    now.physicalAxes[7] = 1;
    expect(capture::controllerInput(rest, now, 0, false), "physicalaxis:7+");
    // One partly moved at rest would read as used: a pedal to calibrate.
    rest.physicalAxes[7] = .4f;
    now = rest;
    now.physicalAxes[7] = 1;
    expectError(capture::controllerInput(rest, now, 0, false));
}

void testDevices(const std::filesystem::path &) {
    capture::Device rest{{0, 0, 0}, 0};
    capture::Device now = rest;
    now.buttons = 1u << 3;
    expect(capture::deviceInput(rest, now, 0, false, nullptr), "shifterbutton:3");
    settings::PedalProfile pedals;
    expect(capture::deviceInput(rest, now, 1, false, &pedals), "pedalbutton2:3");
    // Calibrated pedals: accelerator on axis 0 resting at -1, clutch on 2.
    pedals.axis[0] = 0;
    pedals.rest[0] = -1;
    pedals.full[0] = 1;
    pedals.axis[2] = 2;
    pedals.rest[2] = 1;
    pedals.full[2] = -1;
    rest = {{-1, 0, 1}, 0};
    now = rest;
    now.axes[0] = .6f;
    expect(capture::deviceInput(rest, now, 0, false, &pedals), "axis:5+");
    expect(capture::deviceInput(rest, now, 0, true, &pedals), "axis:5");
    now = rest;
    now.axes[2] = -.5f;
    expect(capture::deviceInput(rest, now, 1, false, &pedals), "clutch:2");
    now = rest;
    now.axes[1] = -.9f;
    expect(capture::deviceInput(rest, now, 0, false, &pedals), "pedalaxis:1-");
}

void testWholeAxis(const std::filesystem::path &) {
    CHECK(capture::wholeAxis({"steering", "Steering", "c", {"axis:0"}, true}));
    CHECK(!capture::wholeAxis({"left", "Left", "c", {"axis:0-"}, true}));
    CHECK(!capture::wholeAxis({"fire", "Fire", "c", {"axis:0"}, false}));
    CHECK(capture::wholeAxis({"look", "Look", "c", {"key:A", "motion:x"}, true}));
}

void testNames(const std::filesystem::path &) {
    const struct {
        const char *token;
        bool driving;
        const char *name;
    } cases[] = {
        {"key:A", false, "A"},
        {"key:LeftArrow", false, "Left Arrow"},
        {"key:Ctrl+Shift+PageUp", false, "Ctrl+Shift+Page Up"},
        {"key:Keypad8", false, "Keypad 8"},
        {"key:KeypadDecimal", false, "Keypad Decimal"},
        {"key:F12", false, "F12"},
        {"pad:GamepadFaceDown", false, "South Button (A / Cross)"},
        {"pad2:GamepadDpadUp", false, "Player 2 D-Pad Up"},
        {"axis:1-", false, "Left Stick Up"},
        {"axis:2", false, "Right Stick X"},
        {"axis:0", true, "Steering"},
        {"axis:0+", true, "Steer Right"},
        {"axis:5", false, "Right Trigger"},
        {"axis2:4+", true, "Player 2 Brake (Left Trigger)"},
        {"clutch:1", true, "Clutch"},
        {"physical:20", false, "Controller Button 20"},
        {"physicalaxis2:6+", false, "Player 2 Controller Axis 6+"},
        {"pedalaxis:1-", true, "Pedals Axis 1-"},
        {"shifterbutton:3", true, "Shifter Button 3"},
        {"joybutton:2", false, "Joystick Button 2"},
        {"hat2:left", false, "Player 2 Joystick Hat Left"},
        {"mouse:left", false, "Left Mouse Button"},
        {"wheel:down", false, "Mouse Wheel Down"},
        {"motion:x", false, "Mouse Left and Right"},
        {"motion:y-", false, "Mouse Up"},
        {"unknown", false, "unknown"},
    };
    for (const auto &c : cases) {
        const auto name = capture::bindingName(c.token, c.driving);
        if (name != c.name)
            test::fail(std::string(c.token) + " is named \"" + name + "\", not \"" + c.name + "\"");
        else if (std::string(c.token) != "unknown" && labels::titleCase(name) != name)
            test::fail("\"" + name + "\" isn't in Title Case");
    }
}

void testContextNames(const std::filesystem::path &) {
    for (const auto &[id, name] : {std::pair{"away", "Away"},
                                   {"virtual-joysticks", "Virtual Joysticks"},
                                   {"construction_yard", "Construction Yard"}})
        if (capture::contextName(id) != name)
            test::fail(std::string(id) + " is headed \"" + capture::contextName(id) + "\", not \"" + name + "\"");
}

void testButtonsHeld(const std::filesystem::path &) {
    CHECK(capture::padButtonsHeld(0) == "None");
    CHECK(capture::padButtonsHeld((1u << kPadSouth) | (1u << kPadStart)) == "South Button (A / Cross), Start");
    CHECK(capture::deviceButtonsHeld(0) == "None");
    CHECK(capture::deviceButtonsHeld((1u << 0) | (1u << 31)) == "Button 0, Button 31");
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.binding_capture", {
                                                                        {"controller", testController},
                                                                        {"pedals and shifter", testDevices},
                                                                        {"whole axis", testWholeAxis},
                                                                        {"binding names", testNames},
                                                                        {"context names", testContextNames},
                                                                        {"buttons held", testButtonsHeld},
                                                                    });

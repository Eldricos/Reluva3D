// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the SDL backend's game controllers (sdl_controller.cpp) against
// SDL's virtual joysticks: a wheel read by its axes, a pad's rumble from
// the forces a game asks for, and a second controller beside the first,
// with forces of its own. No window or real controller is needed.

#include "backends/platform/sdl3/sdl_controller.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/adventure_pointer.h"
#include "emulation/x86/joystick.h"
#include "engines/botf/interface_input.h"
#include "engines/sith/virtual_joystick_mapping.h"
#include "engines/netimmerse/pointer_input.h"
#include "common/input_actions.h"
#include "tests/support/test.h"

#include <filesystem>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>

namespace {

using namespace reluva;

namespace {

struct Rumble {
    int calls = 0;
    uint16_t low = 0;
    uint16_t high = 0;
    bool failActive = false;
    bool failStop = false;
    int activeCalls = 0;
};

bool SDLCALL rumble(void *userdata, Uint16 low, Uint16 high) {
    auto *r = static_cast<Rumble *>(userdata);
    ++r->calls;
    if (low || high)
        ++r->activeCalls;
    if (r->failStop && !low && !high)
        return SDL_SetError("Injected virtual stop failure");
    if (r->failActive && (low || high))
        return SDL_SetError("Injected virtual rumble failure");
    r->low = low;
    r->high = high;
    return true;
}

bool near(float a, float b) {
    return std::fabs(a - b) < 0.01f;
}

// Normalized event arbitration reads the sample that generated the event,
// not a newer physical state or another input-arming sample.
void testEventSampleSnapshot() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Event Snapshot Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    sys.setRawJoystickEvents(false);
    GamepadState pad;
    CHECK(!sys.joystickEventSample(0, pad));
    Event event{};
    for (int i = 0; i < 64 && sys.pollEvent(event); ++i) {}
    CHECK(sys.joystickEventSample(0, pad));
    CHECK(!sys.joystickEventSample(1, pad));
    CHECK(!sys.joystickEventSample(-1, pad));
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    bool pressed = false;
    for (int i = 0; i < 64 && sys.pollEvent(event); ++i)
        if (event.type == EventType::kJoyButtonDown && event.joyButton == kPadSouth) {
            pressed = true;
            break;
        }
    CHECK(pressed);
    CHECK(sys.joystickEventSample(0, pad) && (pad.buttons & (1u << kPadSouth)));
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.joystickEventSample(0, pad) && (pad.buttons & (1u << kPadSouth)));
    for (int i = 0; i < 64 && sys.pollEvent(event); ++i) {}
    CHECK(sys.joystickEventSample(0, pad) && !(pad.buttons & (1u << kPadSouth)));
    sys.setRawJoystickEvents(true);
    CHECK(!sys.joystickEventSample(0, pad) && pad.buttons == 0);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// Raw events from mapped pads must wait for a released stick as well.
void testRawGamepadArming() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Raw Arming Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 24000);
    SDL_UpdateJoysticks();
    Event ev{};
    auto drain = [&]() {
        bool axis = false;
        for (int i = 0; i < 128 && sys.pollEvent(ev); ++i)
            axis |= ev.type == EventType::kJoyAxis;
        return axis;
    };
    CHECK(!drain());
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 16000);
    SDL_UpdateJoysticks();
    CHECK(!drain());
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 0);
    SDL_UpdateJoysticks();
    CHECK(!drain());
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 24000);
    SDL_UpdateJoysticks();
    CHECK(drain());
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// A calibrated wheel may have a shifted centre and endpoint-rest pedals.
void testRawWheelArming() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_WHEEL;
    desc.naxes = 3;
    desc.nbuttons = 2;
    desc.name = "Raw Arming Wheel";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string key;
    for (const auto &[candidate, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Raw Arming Wheel"))
            key = candidate;
    CHECK(!key.empty());
    settings::ControllerProfile profile;
    profile.steeringCentre = .25f;
    profile.acceleratorAxis = 1;
    profile.acceleratorCalibrated = true;
    profile.acceleratorRest = 1;
    profile.acceleratorFull = -1;
    sys.setControllerProfile(0, profile, key);
    SDL_SetJoystickVirtualAxis(joystick, 0, 8192);
    SDL_SetJoystickVirtualAxis(joystick, 1, -32768);
    SDL_UpdateJoysticks();
    Event ev{};
    auto drain = [&]() {
        bool axis = false;
        for (int i = 0; i < 128 && sys.pollEvent(ev); ++i)
            axis |= ev.type == EventType::kJoyAxis;
        return axis;
    };
    CHECK(!drain());
    SDL_SetJoystickVirtualAxis(joystick, 0, 24000);
    SDL_SetJoystickVirtualAxis(joystick, 1, 32767);
    SDL_UpdateJoysticks();
    CHECK(!drain());
    SDL_SetJoystickVirtualAxis(joystick, 0, 8192);
    SDL_UpdateJoysticks();
    CHECK(!drain());
    SDL_SetJoystickVirtualAxis(joystick, 1, 0);
    SDL_UpdateJoysticks();
    CHECK(drain());
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// Explicit reassignment must release the old raw source before any new input.
void testRawReassignment() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Raw Reassignment Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string key;
    for (const auto &[candidate, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Raw Reassignment Pad"))
            key = candidate;
    CHECK(!key.empty());
    sys.setControllerProfile(0, {}, key);
    Event ev{};
    for (int i = 0; i < 128 && sys.pollEvent(ev); ++i) {}
    SDL_SetJoystickVirtualButton(joystick, 0, true);
    SDL_UpdateJoysticks();
    bool pressed = false;
    for (int i = 0; i < 128 && sys.pollEvent(ev); ++i)
        pressed |= ev.type == EventType::kJoyButtonDown && ev.joyButton == 0;
    CHECK(pressed);
    sys.setControllerProfile(0, {}, "disabled");
    CHECK(sys.pollEvent(ev) && ev.type == EventType::kJoyRemoved && ev.joyPlayer == 0);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// Changing a profile while a normalized batch is queued discards stale presses.
void testEventModeRecovery() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Event Mode Recovery";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    sys.setRawJoystickEvents(false);
    GamepadState pad{};
    CHECK(sys.readGamepad(0, pad));
    CHECK(sys.readGamepad(0, pad) && pad.inputReady);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, pad) && (pad.buttons & (1u << kPadSouth)));
    sys.setJoystickEventPlayers(2);
    CHECK(sys.readGamepad(0, pad) && pad.inputReady && (pad.buttons & (1u << kPadSouth)));
    sys.setJoystickEventPlayers(1);
    CHECK(sys.readGamepad(0, pad) && pad.inputReady && (pad.buttons & (1u << kPadSouth)));
    sys.setRawJoystickEvents(true);
    sys.setRawJoystickEvents(false);
    CHECK(sys.readGamepad(0, pad) && !pad.inputReady && pad.buttons == 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, pad));
    CHECK(sys.readGamepad(0, pad) && pad.inputReady);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

void testNormalizedDisconnectBatch() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Normalized Disconnect Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    sys.setRawJoystickEvents(false);
    Event ev{};
    for (int i = 0; i < 128 && sys.pollEvent(ev); ++i) {}
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 24000);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.pollEvent(ev) && ev.type == EventType::kJoyAxis);
    CHECK(SDL_DetachVirtualJoystick(id));
    SDL_CloseJoystick(joystick);
    CHECK(sys.pollEvent(ev) && ev.type == EventType::kJoyRemoved && ev.joyPlayer == 0);
    GamepadState sample;
    CHECK(!sys.joystickEventSample(0, sample));
    for (int i = 0; i < 128 && sys.pollEvent(ev); ++i)
        CHECK(ev.type != EventType::kJoyButtonDown);
}

void testNormalizedReassignment() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Normalized Reassignment Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    sys.setRawJoystickEvents(false);
    Event ev{};
    for (int i = 0; i < 128 && sys.pollEvent(ev); ++i) {}
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 24000);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.pollEvent(ev) && ev.type == EventType::kJoyAxis);
    sys.setControllerProfile(0, {}, "disabled");
    GamepadState sample;
    CHECK(!sys.joystickEventSample(0, sample));
    CHECK(sys.pollEvent(ev) && ev.type == EventType::kJoyRemoved && ev.joyPlayer == 0);
    for (int i = 0; i < 128 && sys.pollEvent(ev); ++i)
        CHECK(ev.type != EventType::kJoyButtonDown);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// A profile change must not disarm an independently assigned player.
void testIndependentProfileChange() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Profile Change First";
    const auto firstId = SDL_AttachVirtualJoystick(&desc);
    desc.name = "Profile Change Second";
    const auto secondId = SDL_AttachVirtualJoystick(&desc);
    CHECK(firstId && secondId);
    auto *second = SDL_OpenJoystick(secondId);
    CHECK(second != nullptr);
    std::string firstKey;
    std::string secondKey;
    for (const auto &[key, name] : SdlSystem::controllerDevices()) {
        if (name.starts_with("Profile Change First"))
            firstKey = key;
        if (name.starts_with("Profile Change Second"))
            secondKey = key;
    }
    CHECK(!firstKey.empty() && !secondKey.empty() && firstKey != secondKey);
    sys.setControllerProfile(0, {}, firstKey);
    sys.setControllerProfile(1, {}, secondKey);
    GamepadState sample;
    CHECK(sys.readGamepad(1, sample));
    CHECK(sys.readGamepad(1, sample) && sample.inputReady);
    SDL_SetJoystickVirtualButton(second, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, sample) && (sample.buttons & (1u << kPadSouth)));
    sys.setControllerProfile(0, {}, "disabled");
    CHECK(sys.readGamepad(1, sample) && sample.inputReady && (sample.buttons & (1u << kPadSouth)));
    SDL_CloseJoystick(second);
    SDL_DetachVirtualJoystick(firstId);
    SDL_DetachVirtualJoystick(secondId);
}

// Unrelated auxiliary edits must not disarm a held second-player device.
void testIndependentAuxiliaryChange() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 1;
    desc.nbuttons = 2;
    desc.name = "Independent Auxiliary";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string key;
    for (const auto &[candidate, name] : SdlSystem::controllerDevices(true))
        if (name.starts_with("Independent Auxiliary"))
            key = candidate;
    CHECK(!key.empty());
    sys.setControllerProfile(0, {}, "disabled");
    sys.setControllerProfile(1, {}, "disabled");
    sys.setAuxiliaryDevices(1, "", key);
    GamepadState sample;
    CHECK(sys.readGamepad(1, sample));
    CHECK(sys.readGamepad(1, sample) && sample.shifter.inputReady);
    SDL_SetJoystickVirtualButton(joystick, 0, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, sample) && (sample.shifter.buttons & 1u));
    sys.setAuxiliaryDevices(0, "", "");
    CHECK(sys.readGamepad(1, sample) && sample.shifter.inputReady && (sample.shifter.buttons & 1u));
    // Introducing a duplicate suppresses the existing owner.
    sys.setAuxiliaryDevices(0, "", key);
    CHECK(!sys.readGamepad(1, sample) && !sample.shifter.connected);
    // Removing the duplicate must require neutral before reactivation.
    sys.setAuxiliaryDevices(0, "", "");
    CHECK(sys.readGamepad(1, sample) && !sample.shifter.inputReady && sample.shifter.buttons == 0);
    SDL_SetJoystickVirtualButton(joystick, 0, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, sample));
    CHECK(sys.readGamepad(1, sample) && sample.shifter.inputReady);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// Duplicate explicit primary assignments are inactive, irrespective of poll order.
void testDuplicatePrimaryAssignment() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Duplicate Primary Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string key;
    for (const auto &[candidate, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Duplicate Primary Pad"))
            key = candidate;
    CHECK(!key.empty());
    sys.setControllerProfile(0, {}, key);
    sys.setControllerProfile(1, {}, "disabled");
    GamepadState sample;
    CHECK(sys.readGamepad(0, sample));
    CHECK(sys.readGamepad(0, sample) && sample.inputReady);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, sample) && (sample.buttons & (1u << kPadSouth)));
    sys.setControllerProfile(1, {}, key);
    CHECK(!sys.readGamepad(1, sample));
    CHECK(!sys.readGamepad(0, sample));
    sys.setControllerProfile(0, {}, "disabled");
    CHECK(sys.readGamepad(1, sample) && !sample.inputReady && sample.buttons == 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, sample));
    CHECK(sys.readGamepad(1, sample) && sample.inputReady);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, sample) && (sample.buttons & (1u << kPadSouth)));
    sys.setControllerProfile(0, {}, key);
    CHECK(!sys.readGamepad(0, sample));
    CHECK(!sys.readGamepad(1, sample));
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// Exercise SDL's actual mapping endpoints, not just synthetic float ranges.
void testDirectionalMappings() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Directional Mapping Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    char guid[33]{};
    SDL_GUIDToString(SDL_GetJoystickGUID(joystick), guid, sizeof(guid));
    const std::string mapping =
        std::string(guid) +
        ",Directional Mapping Pad,leftx:a0,lefty:a1,rightx:a2~,lefttrigger:-a3,righttrigger:+a3,a:b0,";
    CHECK(SDL_AddGamepadMapping(mapping.c_str()) >= 0);
    SDL_UpdateJoysticks();
    std::string device;
    for (const auto &[key, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Directional Mapping Pad"))
            device = key;
    CHECK(!device.empty());
    settings::ControllerProfile profile;
    profile.invertLeftY = false;
    auto aliases = SdlSystem::primaryBindingAliases(device, 0, profile, {});
    CHECK(input::bindingsConflict("axis:0+", "physicalaxis:0+", aliases));
    CHECK(input::bindingsConflict("axis:0-", "physicalaxis:0-", aliases));
    CHECK(!input::bindingsConflict("axis:0+", "physicalaxis:0-", aliases));
    CHECK(!input::bindingsConflict("axis:0-", "physicalaxis:0+", aliases));
    CHECK(input::bindingsConflict("axis:2+", "physicalaxis:2-", aliases));
    CHECK(!input::bindingsConflict("axis:2+", "physicalaxis:2+", aliases));
    CHECK(input::bindingsConflict("axis:4+", "physicalaxis:3-", aliases));
    CHECK(input::bindingsConflict("axis:5+", "physicalaxis:3+", aliases));
    CHECK(!input::bindingsConflict("axis:4+", "physicalaxis:3+", aliases));
    CHECK(!input::bindingsConflict("axis:5+", "physicalaxis:3-", aliases));
    profile.invertLeftY = true;
    aliases = SdlSystem::primaryBindingAliases(device, 1, profile, {});
    CHECK(input::bindingsConflict("axis2:1+", "physicalaxis2:1-", aliases));
    CHECK(!input::bindingsConflict("axis2:1+", "physicalaxis2:1+", aliases));
    CHECK(!input::bindingsConflict("axis:1+", "physicalaxis2:1-", aliases));
    settings::PedalProfile pedals;
    pedals.axis[0] = 0;
    aliases = SdlSystem::primaryBindingAliases(device, 0, profile, pedals);
    CHECK(!input::bindingsConflict("axis:5+", "physicalaxis:3+", aliases));
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// A virtual wheel: the wheel, two pedals resting at either end and a
// clutch half way, buttons and a hat.
void testWheel() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys; // ends SDL when it goes
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_WHEEL;
    desc.naxes = 4;
    desc.nbuttons = 8;
    desc.nhats = 1;
    desc.name = "Test Wheel";
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *j = SDL_OpenJoystick(id);
    CHECK(j != nullptr);
    auto set = [&](int axis, int16_t v) { SDL_SetJoystickVirtualAxis(j, axis, v); };
    set(0, 16384);
    set(1, 32767);  // the accelerator, up
    set(2, -32768); // the brake, up
    set(3, 0);
    SDL_UpdateJoysticks();
    {
        GamepadState s;
        CHECK(sys.readGamepad(s));
        CHECK(s.wheel && s.name == "Test Wheel" && !s.forceFeedback);
        CHECK(!s.inputReady && s.axes[0] == 0 && s.axes[4] == 0 && s.axes[5] == 0);
        set(0, 0);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(s));
        CHECK(!s.inputReady && s.axes[0] == 0);
        set(0, 16384);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(s));
        CHECK(s.inputReady && near(s.axes[0], 0.5f) && s.axes[4] == 0 && s.axes[5] == 0);
        // Pressed: the accelerator all the way, the brake half.
        set(1, -32768);
        set(2, 0);
        SDL_SetJoystickVirtualButton(j, 2, true);
        SDL_SetJoystickVirtualHat(j, 0, SDL_HAT_RIGHT);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(s));
        CHECK(near(s.axes[5], 1.0f) && near(s.axes[4], 0.5f));
        CHECK(s.buttons == (1u << 2 | 1u << kPadRight));
        // Pedals set by hand: the brake on 1, the accelerator on 2.
        sys.setWheelPedals(2, 1);
        CHECK(sys.readGamepad(s));
        CHECK(!s.inputReady && s.axes[4] == 0 && s.axes[5] == 0);
        set(0, 0);
        set(1, 32767);
        set(2, -32768);
        SDL_SetJoystickVirtualButton(j, 2, false);
        SDL_SetJoystickVirtualHat(j, 0, SDL_HAT_CENTERED);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(s));
        set(1, -32768);
        set(2, 0);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(s) && s.inputReady);
        CHECK(near(s.axes[4], 1.0f) && near(s.axes[5], 0.5f));
        // Forces with nothing to give them do nothing.
        GamepadForce f;
        f.constant = 0.5f;
        sys.setGamepadForce(f);
    }
    SDL_CloseJoystick(j);
    SDL_DetachVirtualJoystick(id);
}

// A virtual flight stick: read as a pad's left stick, its twist found past a
// throttle resting at an end, its buttons numbered as an emulated stick's.
void testFlightStick() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_FLIGHT_STICK;
    desc.naxes = 4;
    desc.nbuttons = 12;
    desc.nhats = 1;
    desc.name = "Test Stick";
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *j = SDL_OpenJoystick(id);
    CHECK(j != nullptr);
    SDL_SetJoystickVirtualAxis(j, 2, 32767); // the throttle, shut
    SDL_UpdateJoysticks();
    {
        GamepadState s;
        CHECK(sys.readGamepad(s));
        CHECK(!s.wheel && s.name == "Test Stick" && !s.forceFeedback);
        CHECK(sys.readGamepad(s) && s.inputReady && s.axes[2] == 0);
        SDL_SetJoystickVirtualAxis(j, 0, -32768);
        SDL_SetJoystickVirtualAxis(j, 1, 32767);
        SDL_SetJoystickVirtualAxis(j, 3, 32767);
        SDL_SetJoystickVirtualButton(j, 0, true);
        SDL_SetJoystickVirtualButton(j, 4, true);
        SDL_SetJoystickVirtualButton(j, 6, true);
        SDL_SetJoystickVirtualHat(j, 0, SDL_HAT_LEFTUP);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(s));
        CHECK(near(s.axes[0], -1) && near(s.axes[1], 1) && near(s.axes[2], 1) && s.axes[3] == 0);
        CHECK(s.axes[4] == 0 && s.axes[5] == 0);
        CHECK(s.buttons == (1u << kPadSouth | 1u << kPadLeftShoulder | 1u << kPadBack | 1u << kPadUp | 1u << kPadLeft));
        CHECK(x86::Joysticks::stateOf(s).buttons == (1u | 1u << 4 | 1u << 6));
        std::string device;
        for (const auto &[key, name] : SdlSystem::controllerDevices())
            if (name.starts_with("Test Stick"))
                device = key;
        CHECK(!device.empty());
        settings::ControllerProfile profile;
        profile.invertLeftY = true;
        const auto aliases = SdlSystem::primaryBindingAliases(device, 0, profile, {});
        CHECK(input::bindingsConflict("pad:GamepadL1", "physical:4", aliases));
        CHECK(input::bindingsConflict("axis:0+", "physicalaxis:0+", aliases));
        CHECK(input::bindingsConflict("axis:1+", "physicalaxis:1-", aliases));
        CHECK(!input::bindingsConflict("axis:1+", "physicalaxis:1+", aliases));
        // Without motors, forces do nothing.
        GamepadForce f;
        f.spring = f.springY = 1;
        sys.setGamepadForce(f);
    }
    SDL_CloseJoystick(j);
    SDL_DetachVirtualJoystick(id);
}

// What SDL's haptics are told: pushes come from the way they add up to, a
// spring has a part for each axis, and a stick is never left limp.
void testStickForces() {
    SDL_HapticEffect e = pushOf(SDL_HAPTIC_CONSTANT, -0.5f, 0);
    CHECK(e.constant.direction.dir[0] == 1 && e.constant.direction.dir[1] == 0 && e.constant.level == -16384);
    e = pushOf(SDL_HAPTIC_CONSTANT, 0.3f, -0.4f);
    CHECK(e.constant.direction.type == SDL_HAPTIC_CARTESIAN && e.constant.direction.dir[0] == 3000);
    CHECK(e.constant.direction.dir[1] == -4000 && std::abs(e.constant.level - 16384) <= 1);
    e = pushOf(SDL_HAPTIC_SINE, 0, 0.5f);
    CHECK(e.periodic.direction.dir[0] == 0 && e.periodic.direction.dir[1] == 5000 && e.periodic.magnitude == 16384);
    GamepadForce f;
    f.spring = 0.5f;
    f.springY = 1;
    f.springCentreY = -1;
    f.springSaturationY = 0;
    e = conditionOf(f, true, true);
    CHECK(e.type == SDL_HAPTIC_SPRING && e.condition.right_coeff[0] == 16384 && e.condition.left_coeff[0] == 16384);
    CHECK(e.condition.right_sat[0] == 65535 && e.condition.center[0] == 0);
    CHECK(e.condition.right_coeff[1] == 32767 && e.condition.right_sat[1] == 0 && e.condition.center[1] == -32767);
    e = conditionOf(f, true, false);
    CHECK(e.condition.right_coeff[0] == 16384 && e.condition.right_coeff[1] == 0);
    f.damperY = 0.5f;
    e = conditionOf(f, false, true);
    CHECK(e.type == SDL_HAPTIC_DAMPER && e.condition.right_coeff[0] == 0 && e.condition.right_coeff[1] == 16384);
    CHECK(e.condition.right_sat[1] == 65535);

    CHECK(stickCentring({}, true) == 100 && stickCentring({}, false) == 100);
    f.springY = 0.25f;
    CHECK(stickCentring(f, true) == 0);
    CHECK(stickCentring(f, false) == 50);
    f.autoCentre = true;
    CHECK(stickCentring(f, true) == 100);
}

// A virtual pad that can rumble: pushes on the heavy motor, quick
// vibrations on the light one.
void testPadRumble() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    Rumble r;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Test Pad";
    desc.Rumble = rumble;
    desc.userdata = &r;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    {
        GamepadState s;
        CHECK(sys.readGamepad(s));
        CHECK(!s.wheel && s.forceFeedback);
        GamepadForce f;
        f.constant = -0.5f;
        sys.setGamepadForce(f);
        CHECK(r.calls == 1 && r.low > 32000 && r.low < 33000 && r.high == 0);
        f.constant = 0;
        f.vibration = 0.4f;
        f.vibrationPeriodMs = 40;
        sys.setGamepadForce(f);
        CHECK(r.low == 0 && r.high > 26000 && r.high < 26500);
        f.vibrationPeriodMs = 83; // slow, like an engine's: the heavy motor
        sys.setGamepadForce(f);
        CHECK(r.low > 26000 && r.high == 0);
        sys.setGamepadForce({});
        CHECK(r.low == 0 && r.high == 0);
    }
    SDL_DetachVirtualJoystick(id);
}

// A pad and a wheel: the pad first, the wheel the second (a second
// player's joystick), its pedals found as they rest; then a second pad
// takes the wheel's place, and none is second once they're gone.
void testSecond() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc pad;
    SDL_INIT_INTERFACE(&pad);
    pad.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    pad.naxes = SDL_GAMEPAD_AXIS_COUNT;
    pad.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    pad.name = "Test Pad";
    const SDL_JoystickID padId = SDL_AttachVirtualJoystick(&pad);
    SDL_VirtualJoystickDesc wheel;
    SDL_INIT_INTERFACE(&wheel);
    wheel.type = SDL_JOYSTICK_TYPE_WHEEL;
    wheel.naxes = 3;
    wheel.nbuttons = 4;
    wheel.name = "Test Wheel";
    const SDL_JoystickID wheelId = SDL_AttachVirtualJoystick(&wheel);
    CHECK(padId != 0 && wheelId != 0);
    SDL_Joystick *w = SDL_OpenJoystick(wheelId);
    SDL_SetJoystickVirtualAxis(w, 0, -16384);
    SDL_SetJoystickVirtualAxis(w, 1, 32767); // the accelerator, up
    SDL_SetJoystickVirtualAxis(w, 2, 32767); // the brake, up
    SDL_UpdateJoysticks();
    {
        GamepadState first;
        GamepadState second;
        CHECK(sys.readGamepad(0, first) && first.name == "Test Pad" && !first.wheel);
        CHECK(sys.readGamepad(1, second) && second.name == "Test Wheel" && second.wheel);
        CHECK(!second.inputReady && second.axes[0] == 0 && second.axes[5] == 0 && second.axes[4] == 0);
        SDL_SetJoystickVirtualAxis(w, 0, 0);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(1, second));
        CHECK(!second.inputReady && second.axes[0] == 0);
        SDL_SetJoystickVirtualAxis(w, 0, -16384);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(1, second));
        CHECK(second.inputReady && near(second.axes[0], -0.5f) && second.axes[5] == 0 && second.axes[4] == 0);
        // The accelerator pressed all the way.
        SDL_SetJoystickVirtualAxis(w, 1, -32768);
        SDL_SetJoystickVirtualButton(w, 1, true);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(1, second) && near(second.axes[5], 1.0f) && second.buttons == 1u << 1);
        CHECK(sys.readGamepad(0, first) && first.axes[5] == 0); // the pad's own
        // The second wheel's pedals set the other way about: the pedal
        // pressed is now its brake.
        sys.setWheelPedals(1, 2, 1);
        CHECK(sys.readGamepad(1, second) && !second.inputReady && second.axes[4] == 0);
        SDL_SetJoystickVirtualAxis(w, 0, 0);
        SDL_SetJoystickVirtualAxis(w, 1, 32767);
        SDL_SetJoystickVirtualButton(w, 1, false);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(1, second));
        SDL_SetJoystickVirtualAxis(w, 1, -32768);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(1, second) && second.inputReady && near(second.axes[4], 1.0f) && second.axes[5] == 0);
        CHECK(!sys.readGamepad(2, second));
    }
    // With the wheel gone, a second pad is the second.
    SDL_CloseJoystick(w);
    SDL_DetachVirtualJoystick(wheelId);
    pad.name = "Second Pad";
    const SDL_JoystickID secondPadId = SDL_AttachVirtualJoystick(&pad);
    SDL_UpdateJoysticks();
    {
        GamepadState second;
        CHECK(sys.readGamepad(1, second) && second.name == "Second Pad" && !second.wheel);
    }
    SDL_DetachVirtualJoystick(secondPadId);
    SDL_UpdateJoysticks();
    {
        GamepadState second;
        CHECK(!sys.readGamepad(1, second));
    }
    SDL_DetachVirtualJoystick(padId);
}

// Two pads that rumble: each controller's forces go to it alone.
void testSecondForces() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    Rumble first;
    Rumble second;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.Rumble = rumble;
    desc.name = "First Pad";
    desc.userdata = &first;
    const SDL_JoystickID firstId = SDL_AttachVirtualJoystick(&desc);
    desc.name = "Second Pad";
    desc.userdata = &second;
    const SDL_JoystickID secondId = SDL_AttachVirtualJoystick(&desc);
    CHECK(firstId != 0 && secondId != 0);
    {
        GamepadState s;
        CHECK(sys.readGamepad(0, s) && s.name == "First Pad");
        CHECK(sys.readGamepad(1, s) && s.name == "Second Pad" && s.forceFeedback);
        GamepadForce f;
        f.constant = 1;
        sys.setGamepadForce(1, f);
        CHECK(second.calls == 1 && second.low == 65535 && first.calls == 0);
        GamepadForce half;
        half.constant = 0.5f;
        sys.setGamepadForce(0, half);
        CHECK(first.calls == 1 && first.low > 32000 && first.low < 33000 && second.low == 65535);
        sys.setGamepadForce(1, {});
        CHECK(second.low == 0 && first.low > 32000);
        sys.setGamepadForce(0, {});
        sys.setGamepadForce(2, f); // no third: nothing
        CHECK(first.low == 0 && second.low == 0);
    }
    SDL_DetachVirtualJoystick(secondId);
    SDL_DetachVirtualJoystick(firstId);
}

// Failed active commands are throttled; a zero command must not wait.
void testRumbleRecovery() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    Rumble r;
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Recovery Test Pad";
    desc.Rumble = rumble;
    desc.userdata = &r;
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    std::string device;
    for (const auto &[key, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Recovery Test Pad"))
            device = key;
    CHECK(!device.empty());
    sys.setControllerProfile(0, {}, device);
    GamepadState sample;
    CHECK(sys.readGamepad(sample));
    CHECK(sys.readGamepad(sample) && sample.inputReady && sample.forceFeedback);
    GamepadForce force;
    force.constant = .5f;
    sys.setGamepadForce(force);
    CHECK(r.low > 32000 && r.high == 0);

    r.failActive = true;
    force.constant = .8f;
    const int beforeFailure = r.calls;
    sys.setGamepadForce(force);
    CHECK(r.calls == beforeFailure + 1);
    CHECK(sys.forceReport(device).warnings & 16u);
    const int failed = r.calls;
    sys.setGamepadForce(force);
    CHECK(r.calls == failed);

    // The previous successful motor output must be stopped even during
    // the failed active command's cooldown.
    sys.setGamepadForce({});
    CHECK(r.calls > failed && r.low == 0 && r.high == 0);

    r.failActive = true;
    sys.setGamepadForce(force);
    const int retry = r.calls;
    sys.setGamepadForce(force);
    CHECK(r.calls == retry);
    r.failActive = false;
    SDL_Delay(120);
    sys.setGamepadForce(force);
    CHECK(r.calls > retry && r.low > 50000 && r.high == 0);
    sys.setGamepadForce({});
    CHECK(r.low == 0 && r.high == 0);
    CHECK(sys.forceReport(device).warnings & 16u);
    SDL_DetachVirtualJoystick(id);
    CHECK(!sys.readGamepad(sample));
    CHECK(sys.forceReport(device).warnings & 16u);
    sys.clearForceReport(device);
    CHECK(sys.forceReport(device).warnings == 0);
}

// A failed stop must never extend the previous motor command.
void testRumbleStopRecovery() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    Rumble r;
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Stop Recovery Pad";
    desc.Rumble = rumble;
    desc.userdata = &r;
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    std::string device;
    for (const auto &[key, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Stop Recovery Pad"))
            device = key;
    CHECK(!device.empty());
    sys.setControllerProfile(0, {}, device);
    GamepadState sample;
    CHECK(sys.readGamepad(sample));
    CHECK(sys.readGamepad(sample) && sample.inputReady);
    GamepadForce force;
    force.constant = .5f;
    sys.setGamepadForce(force);
    CHECK(r.low > 0);
    r.failStop = true;
    sys.setGamepadForce({});
    CHECK(sys.forceReport(device).warnings & 1024u);
    CHECK(sys.forceReport(device).liveHandle);
    CHECK(sys.forceReport(device).rumbleStopPending);
    const int active = r.activeCalls;
    SDL_Delay(550);
    CHECK(sys.readGamepad(sample));
    CHECK(r.activeCalls == active);
    sys.setGamepadForce(force);
    CHECK(r.activeCalls == active);
    r.failStop = false;
    CHECK(sys.readGamepad(sample));
    CHECK(r.low == 0 && r.high == 0);
    sys.setGamepadForce(force);
    CHECK(r.activeCalls > active && r.low > 0);
    CHECK(!sys.forceReport(device).rumbleStopPending);
    CHECK(sys.forceReport(device).warnings & 1024u);
    sys.setGamepadForce({});
    SDL_DetachVirtualJoystick(id);
}

// Polling player two must not consume player one's neutral arming sample.
void testIndependentPolling() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Polling First";
    const auto firstId = SDL_AttachVirtualJoystick(&desc);
    desc.name = "Polling Second";
    const auto secondId = SDL_AttachVirtualJoystick(&desc);
    CHECK(firstId != 0 && secondId != 0);
    SDL_Joystick *first = SDL_OpenJoystick(firstId);
    CHECK(first != nullptr);
    std::string firstKey;
    std::string secondKey;
    for (const auto &[key, name] : SdlSystem::controllerDevices()) {
        if (name.starts_with("Polling First"))
            firstKey = key;
        if (name.starts_with("Polling Second"))
            secondKey = key;
    }
    CHECK(!firstKey.empty() && !secondKey.empty() && firstKey != secondKey);
    sys.setControllerProfile(0, {}, firstKey);
    sys.setControllerProfile(1, {}, secondKey);
    GamepadState a;
    GamepadState b;
    CHECK(sys.readGamepad(1, b) && b.deviceInstance == secondId);
    CHECK(sys.readGamepad(1, b) && b.inputReady);
    SDL_SetJoystickVirtualButton(first, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && a.deviceInstance == firstId);
    CHECK(!a.inputReady && a.buttons == 0);
    SDL_SetJoystickVirtualButton(first, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, b) && b.inputReady);
    SDL_SetJoystickVirtualButton(first, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && !a.inputReady && a.buttons == 0);
    SDL_SetJoystickVirtualButton(first, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && !a.inputReady);
    SDL_SetJoystickVirtualButton(first, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && a.inputReady && (a.buttons & (1u << kPadSouth)));
    SDL_CloseJoystick(first);
    SDL_DetachVirtualJoystick(firstId);
    SDL_DetachVirtualJoystick(secondId);
}

// Explicitly assigned player two remains armed when player one disappears.
void testAuxiliaryRoleIsolation() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 1;
    desc.nbuttons = 2;
    desc.name = "Isolated Shifter";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string device;
    for (const auto &[key, name] : SdlSystem::controllerDevices(true))
        if (name.starts_with("Isolated Shifter"))
            device = key;
    CHECK(!device.empty());
    sys.setControllerProfile(0, {}, "disabled");
    sys.setAuxiliaryDevices(0, "", device, {});
    GamepadState pad{};
    CHECK(sys.readGamepad(0, pad));
    CHECK(sys.readGamepad(0, pad) && pad.shifter.inputReady);
    SDL_SetJoystickVirtualButton(joystick, 0, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, pad) && (pad.shifter.buttons & 1u));
    sys.setAuxiliaryDevices(0, "disabled", device, {});
    CHECK(sys.readGamepad(0, pad) && pad.shifter.inputReady && (pad.shifter.buttons & 1u));
    sys.setAuxiliaryDevices(1, "", device, {});
    CHECK(!sys.readGamepad(0, pad));
    sys.setAuxiliaryDevices(1, "", "", {});
    CHECK(sys.readGamepad(0, pad) && !pad.shifter.inputReady && pad.shifter.buttons == 0);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

void testLivePedalAssignmentRecovery() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Live Pedal Assignment";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string device;
    for (const auto &[key, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Live Pedal Assignment"))
            device = key;
    CHECK(!device.empty());
    sys.setControllerProfile(0, {}, device);
    sys.setControllerProfile(1, {}, "disabled");
    GamepadState pad{};
    CHECK(sys.readGamepad(0, pad));
    CHECK(sys.readGamepad(0, pad) && pad.inputReady);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, pad) && (pad.buttons & (1u << kPadSouth)));
    sys.setWheelPedals(0, 2, 3);
    CHECK(sys.readGamepad(0, pad) && !pad.inputReady && pad.buttons == 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, pad));
    CHECK(sys.readGamepad(0, pad) && pad.inputReady);
    sys.setWheelPedals(0, 2, 3);
    CHECK(sys.readGamepad(0, pad) && pad.inputReady);
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

void testPrimaryAuxiliaryConflict() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Primary Role Conflict";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    std::string device;
    for (const auto &[key, name] : SdlSystem::controllerDevices())
        if (name.starts_with("Primary Role Conflict"))
            device = key;
    CHECK(!device.empty());
    sys.setControllerProfile(0, {}, device);
    sys.setControllerProfile(1, {}, "disabled");
    GamepadState pad{};
    CHECK(sys.readGamepad(0, pad) && pad.deviceInstance == id);
    sys.setAuxiliaryDevices(1, device, "", {});
    CHECK(!sys.readGamepad(0, pad));
    CHECK(!sys.readGamepad(1, pad));
    sys.setAuxiliaryDevices(1, "", "", {});
    CHECK(sys.readGamepad(0, pad) && pad.deviceInstance == id);
    CHECK(!pad.inputReady);
    SDL_DetachVirtualJoystick(id);
}

void testAutomaticPreferenceRecovery() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Preference First";
    const auto first = SDL_AttachVirtualJoystick(&desc);
    desc.name = "Preference Second";
    const auto second = SDL_AttachVirtualJoystick(&desc);
    CHECK(first && second);
    std::string a;
    std::string b;
    for (const auto &[key, name] : SdlSystem::controllerDevices()) {
        if (name.starts_with("Preference First"))
            a = key;
        if (name.starts_with("Preference Second"))
            b = key;
    }
    CHECK(!a.empty() && !b.empty() && a != b);
    sys.setControllerProfile(0, {}, "auto");
    sys.setControllerProfile(1, {}, "disabled");
    sys.setAutomaticDevicePreference(0, a);
    GamepadState pad{};
    CHECK(sys.readGamepad(0, pad) && pad.deviceInstance == first);
    sys.setAutomaticDevicePreference(0, b);
    CHECK(sys.readGamepad(0, pad) && pad.deviceInstance == second);
    CHECK(sys.automaticDevicePreference(0) == b);
    sys.setControllerProfile(0, {}, a);
    sys.setAutomaticDevicePreference(0, b);
    CHECK(sys.readGamepad(0, pad) && pad.deviceInstance == first);
    SDL_DetachVirtualJoystick(first);
    SDL_DetachVirtualJoystick(second);
}

void testPrimaryReplacement() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Replacement Primary";
    const auto firstId = SDL_AttachVirtualJoystick(&desc);
    desc.name = "Independent Second";
    const auto secondId = SDL_AttachVirtualJoystick(&desc);
    CHECK(firstId && secondId);
    SDL_Joystick *second = SDL_OpenJoystick(secondId);
    CHECK(second != nullptr);
    std::string firstKey;
    std::string secondKey;
    for (const auto &[key, name] : SdlSystem::controllerDevices()) {
        if (name.starts_with("Replacement Primary"))
            firstKey = key;
        if (name.starts_with("Independent Second"))
            secondKey = key;
    }
    CHECK(!firstKey.empty() && !secondKey.empty() && firstKey != secondKey);
    sys.setControllerProfile(0, {}, firstKey);
    sys.setControllerProfile(1, {}, secondKey);
    GamepadState a;
    GamepadState b;
    CHECK(sys.readGamepad(0, a));
    CHECK(sys.readGamepad(1, b));
    CHECK(sys.readGamepad(1, b) && b.inputReady);
    SDL_SetJoystickVirtualButton(second, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(1, b) && (b.buttons & (1u << kPadSouth)));
    SDL_DetachVirtualJoystick(firstId);
    SDL_UpdateJoysticks();
    CHECK(!sys.readGamepad(0, a));
    CHECK(sys.readGamepad(1, b) && b.inputReady && b.deviceInstance == secondId);
    CHECK(b.buttons & (1u << kPadSouth));

    desc.name = "Replacement Primary";
    const auto replacementId = SDL_AttachVirtualJoystick(&desc);
    CHECK(replacementId && replacementId != firstId);
    SDL_Joystick *replacement = SDL_OpenJoystick(replacementId);
    CHECK(replacement != nullptr);
    SDL_SetJoystickVirtualButton(replacement, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && a.deviceInstance == replacementId);
    CHECK(!a.inputReady && a.buttons == 0 && a.physicalButtons == 0);
    SDL_SetJoystickVirtualButton(replacement, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && !a.inputReady);
    SDL_SetJoystickVirtualButton(replacement, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, a) && a.inputReady && (a.buttons & (1u << kPadSouth)));
    CHECK(sys.readGamepad(1, b) && b.inputReady && b.deviceInstance == secondId);
    SDL_CloseJoystick(replacement);
    SDL_CloseJoystick(second);
    SDL_DetachVirtualJoystick(replacementId);
    SDL_DetachVirtualJoystick(secondId);
}

// A standalone pedal set must neutralize assigned outputs on removal.
void testAuxiliaryPedalRemoval() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 3;
    desc.name = "Standalone Test Pedals";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *pedals = SDL_OpenJoystick(id);
    CHECK(pedals != nullptr);
    std::string key;
    for (const auto &[candidate, name] : SdlSystem::controllerDevices(true))
        if (name.starts_with("Standalone Test Pedals"))
            key = candidate;
    CHECK(!key.empty());
    settings::PedalProfile profile;
    for (int i = 0; i < 3; ++i) {
        profile.axis[i] = i;
        profile.rest[i] = -1;
        profile.full[i] = 1;
        SDL_SetJoystickVirtualAxis(pedals, i, -32768);
    }
    sys.setControllerProfile(0, {}, "disabled");
    sys.setAuxiliaryDevices(0, key, "", profile);
    SDL_UpdateJoysticks();
    GamepadState sample;
    CHECK(sys.readGamepad(0, sample));
    CHECK(!sample.pedals.inputReady && sample.axes[5] == 0);
    for (int i = 0; i < 3; ++i)
        SDL_SetJoystickVirtualAxis(pedals, i, 32767);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, sample) && sample.pedals.inputReady);
    CHECK(sample.pedals.deviceInstance == id);
    CHECK(near(sample.axes[5], 1) && near(sample.axes[4], 1) && near(sample.clutch, 1));
    SDL_CloseJoystick(pedals);
    SDL_DetachVirtualJoystick(id);
    SDL_UpdateJoysticks();
    CHECK(!sys.readGamepad(0, sample));
    CHECK(!sample.pedals.connected && sample.axes[5] == 0 && sample.axes[4] == 0 && sample.clutch == 0);

    // Reconnect the same model while all three pedals are depressed.
    const auto replacementId = SDL_AttachVirtualJoystick(&desc);
    CHECK(replacementId != 0 && replacementId != id);
    SDL_Joystick *replacement = SDL_OpenJoystick(replacementId);
    CHECK(replacement != nullptr);
    for (int i = 0; i < 3; ++i)
        SDL_SetJoystickVirtualAxis(replacement, i, 32767);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, sample));
    CHECK(!sample.pedals.inputReady && sample.axes[5] == 0 && sample.axes[4] == 0 && sample.clutch == 0);
    for (int i = 0; i < 3; ++i)
        SDL_SetJoystickVirtualAxis(replacement, i, -32768);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, sample) && !sample.pedals.inputReady);
    SDL_SetJoystickVirtualAxis(replacement, 0, 32767);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, sample) && sample.pedals.inputReady);
    CHECK(sample.pedals.deviceInstance == replacementId);
    CHECK(near(sample.axes[5], 1) && sample.axes[4] == 0 && sample.clutch == 0);
    SDL_CloseJoystick(replacement);
    SDL_DetachVirtualJoystick(replacementId);
}

// Focus events suspend polling even before the engine enters a blocking pause.
// Native and mapped ownership must keep a shared output held until the
// last source releases it, in either release order.
void testAdventurePointerOwnership() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    input::AdventurePointer pointer;
    pointer.configure(input::PointerCommands::kGenerations,
                      {{"binding.interface.enter", "key:A"}, {"binding.interface.left_click", "key:B"}});
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event out{};
    auto drain = [&] {
        std::vector<Event> events;
        for (int i = 0; i < 128 && pointer.poll(sys, out, 640, 480); ++i)
            events.push_back(out);
        return events;
    };
    auto keyEvent = [](SDL_EventType type, SDL_Keycode code) {
        SDL_Event ev{};
        ev.type = type;
        ev.key.key = code;
        CHECK(SDL_PushEvent(&ev));
    };
    auto mouseEvent = [](SDL_EventType type) {
        SDL_Event ev{};
        ev.type = type;
        ev.button.button = SDL_BUTTON_LEFT;
        ev.button.x = 100;
        ev.button.y = 100;
        CHECK(SDL_PushEvent(&ev));
    };
    auto step = [&] {
        SDL_Delay(2);
        return drain();
    };
    auto expect = [&](EventType type, uint32_t code) {
        const auto events = step();
        CHECK(events.size() == 1);
        if (events.size() == 1)
            CHECK(events[0].type == type && events[0].key == code);
    };
    step(); // establish neutral input
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN);
    expect(EventType::kKeyDown, key::kReturn);
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_A);
    CHECK(step().empty());
    keyEvent(SDL_EVENT_KEY_UP, SDLK_RETURN);
    CHECK(step().empty());
    keyEvent(SDL_EVENT_KEY_UP, SDLK_A);
    expect(EventType::kKeyUp, key::kReturn);

    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_A);
    expect(EventType::kKeyDown, key::kReturn);
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN);
    CHECK(step().empty());
    keyEvent(SDL_EVENT_KEY_UP, SDLK_A);
    CHECK(step().empty());
    keyEvent(SDL_EVENT_KEY_UP, SDLK_RETURN);
    expect(EventType::kKeyUp, key::kReturn);

    mouseEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
    auto events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kMouseDown);
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_B);
    CHECK(step().empty());
    mouseEvent(SDL_EVENT_MOUSE_BUTTON_UP);
    CHECK(step().empty());
    keyEvent(SDL_EVENT_KEY_UP, SDLK_B);
    events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kMouseUp);

    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_A);
    expect(EventType::kKeyDown, key::kReturn);
    pointer.textInput(true);
    expect(EventType::kKeyUp, key::kReturn);
    keyEvent(SDL_EVENT_KEY_UP, SDLK_A);
    expect(EventType::kKeyUp, 'a');
}

// Alt let go tells whether it was for Alt+Enter, which the game doesn't see.
void testAltInShortcut() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    const auto after = [&](SDL_EventType type, SDL_Keycode code) {
        SDL_Event ev{};
        ev.type = type;
        ev.key.key = code;
        CHECK(SDL_PushEvent(&ev));
        std::vector<Event> events;
        Event out;
        while (sys.pollEvent(out))
            events.push_back(out);
        return events;
    };
    CHECK(after(SDL_EVENT_KEY_DOWN, SDLK_LALT).size() == 1);
    CHECK(after(SDL_EVENT_KEY_DOWN, SDLK_RETURN).empty() && after(SDL_EVENT_KEY_UP, SDLK_RETURN).empty());
    auto events = after(SDL_EVENT_KEY_UP, SDLK_LALT);
    CHECK(events.size() == 1 && events[0].type == EventType::kKeyUp && events[0].inShortcut);
    after(SDL_EVENT_KEY_DOWN, SDLK_LALT);
    events = after(SDL_EVENT_KEY_UP, SDLK_LALT);
    CHECK(events.size() == 1 && !events[0].inShortcut);
}

// The basic set (Clue's) maps the left button, Escape and Enter alone: the
// right button and M stay the keyboard's and the mouse's own.
void testAdventurePointerBasic() {
    std::vector<std::string> ids;
    for (const auto &action : input::AdventurePointer::actions(input::PointerCommands::kBasic))
        ids.push_back(action.id);
    CHECK(ids == (std::vector<std::string>{"pointer_left", "pointer_right", "pointer_up", "pointer_down", "left_click",
                                           "escape", "enter"}));
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    input::AdventurePointer pointer;
    pointer.configure(input::PointerCommands::kBasic,
                      {{"binding.interface.escape", "key:A"}, {"binding.interface.left_click", "key:B"}});
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event out{};
    auto step = [&] {
        SDL_Delay(2);
        std::vector<Event> events;
        for (int i = 0; i < 128 && pointer.poll(sys, out, 640, 480); ++i)
            events.push_back(out);
        return events;
    };
    auto keyEvent = [](SDL_EventType type, SDL_Keycode code) {
        SDL_Event ev{};
        ev.type = type;
        ev.key.key = code;
        CHECK(SDL_PushEvent(&ev));
    };
    step(); // establish neutral input
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_A);
    auto events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kKeyDown && events[0].key == key::kEscape);
    keyEvent(SDL_EVENT_KEY_UP, SDLK_A);
    events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kKeyUp && events[0].key == key::kEscape);
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_B);
    events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kMouseDown && events[0].button == MouseButton::kLeft);
    keyEvent(SDL_EVENT_KEY_UP, SDLK_B);
    events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kMouseUp);
    // M is an ordinary key here, not Harbinger's deck map.
    keyEvent(SDL_EVENT_KEY_DOWN, SDLK_M);
    events = step();
    CHECK(events.size() == 1 && events[0].type == EventType::kKeyDown && events[0].key == 'm');
    keyEvent(SDL_EVENT_KEY_UP, SDLK_M);
    step();
}

void testNetImmersePointerOwnership() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    struct Sink {
        std::vector<Event> events;
        void input(const Event &ev) { events.push_back(ev); }
    } sink;
    netimmerse::PointerInput<Sink> pointer(
        {{"binding.pointer.enter", "key:A"}, {"binding.pointer.left_click", "key:B"}});
    uint64_t now = 1;
    auto tick = [&] { pointer.update(sys, sink, now += 10); };
    auto keyEvent = [&](EventType type, uint32_t code) {
        Event ev{};
        ev.type = type;
        ev.key = code;
        pointer.event(sink, ev);
        tick();
    };
    auto mouseEvent = [&](EventType type) {
        Event ev{};
        ev.type = type;
        ev.button = MouseButton::kLeft;
        pointer.event(sink, ev);
        tick();
    };
    tick();
    keyEvent(EventType::kKeyDown, key::kReturn);
    keyEvent(EventType::kKeyDown, 'a');
    keyEvent(EventType::kKeyUp, key::kReturn);
    CHECK(sink.events.size() == 1);
    keyEvent(EventType::kKeyUp, 'a');
    CHECK(sink.events.size() == 2);
    if (sink.events.size() == 2) {
        CHECK(sink.events[0].type == EventType::kKeyDown && sink.events[0].key == key::kReturn);
        CHECK(sink.events[1].type == EventType::kKeyUp && sink.events[1].key == key::kReturn);
    }
    sink.events.clear();
    mouseEvent(EventType::kMouseDown);
    keyEvent(EventType::kKeyDown, 'b');
    mouseEvent(EventType::kMouseUp);
    CHECK(sink.events.size() == 1);
    keyEvent(EventType::kKeyUp, 'b');
    CHECK(sink.events.size() == 2);
    if (sink.events.size() == 2) {
        CHECK(sink.events[0].type == EventType::kMouseDown);
        CHECK(sink.events[1].type == EventType::kMouseUp);
    }
    sink.events.clear();
    keyEvent(EventType::kKeyDown, 'a');
    Event removed{};
    removed.type = EventType::kJoyRemoved;
    pointer.event(sink, removed);
    CHECK(sink.events.size() >= 2);
    CHECK(sink.events[1].type == EventType::kKeyUp);
    keyEvent(EventType::kKeyUp, 'a');
    sink.events.clear();
    keyEvent(EventType::kKeyDown, 'a');
    Event focus{};
    focus.type = EventType::kFocusLost;
    pointer.event(sink, focus);
    CHECK(sink.events.size() == 2);
    if (sink.events.size() == 2)
        CHECK(sink.events[1].type == EventType::kKeyUp);
}

void testSithVirtualJoystickMapping() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Sith Mapping Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    struct Sink {
        GamepadState pads[2];
        bool connected[2] = {};
        void gamepad(int i, const GamepadState *pad) {
            connected[i] = pad != nullptr;
            pads[i] = pad ? *pad : GamepadState{};
        }
    } sink;
    sith::VirtualJoystickMapping mapping({{"binding.joystick1.button2", "pad:GamepadFaceDown"}});
    auto sample = [&] { mapping.sample(sys, sink, true); };
    sample();
    sample();
    CHECK(sink.connected[0]);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    sample();
    CHECK(sink.pads[0].buttons & (1u << kPadSouth));
    mapping.setGameplay(true);
    sample();
    CHECK(!(sink.pads[0].buttons & ((1u << kPadSouth) | (1u << kPadWest))));
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    sample();
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    sample();
    CHECK(!(sink.pads[0].buttons & (1u << kPadSouth)));
    CHECK(sink.pads[0].buttons & (1u << kPadWest));
    Event focus{};
    focus.type = EventType::kFocusLost;
    mapping.event(focus);
    sample();
    CHECK(sink.pads[0].buttons == 0);
    focus.type = EventType::kFocusGained;
    mapping.event(focus);
    sample();
    CHECK(sink.pads[0].buttons == 0);
    mapping.setGameplay(false);
    sample();
    CHECK(sink.pads[0].buttons & (1u << kPadSouth));
    mapping.setGameplay(true);
    mapping.sample(sys, sink, false);
    CHECK(!sink.connected[0] && !sink.connected[1]);
    sample();
    CHECK(!(sink.pads[0].buttons & ((1u << kPadSouth) | (1u << kPadWest))));
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    sample();
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    sample();
    CHECK(sink.pads[0].buttons & (1u << kPadWest));
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

void testBotfInterfaceInput() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    botf::InterfaceInput input({{"binding.interface.accept", "key:A"}, {"binding.interface.select", "key:B"}});
    std::deque<Event> events;
    auto sample = [&](bool dialog = true, bool fields = false, bool native = false) {
        input.sample(sys, events, dialog, fields, native);
    };
    auto keyEvent = [&](EventType type, uint32_t code, bool text = false) {
        Event ev{};
        ev.type = type;
        ev.key = code;
        input.event(ev, text);
        return input.reserves(ev, text);
    };
    sample();
    CHECK(keyEvent(EventType::kKeyDown, 'a'));
    sample(false);
    CHECK(events.empty());
    input.reset(true);
    sample();
    CHECK(events.empty());
    CHECK(!keyEvent(EventType::kKeyUp, 'a', true));
    sample();
    CHECK(events.empty());
    CHECK(!keyEvent(EventType::kKeyDown, 'a', true));
    sample(true, true);
    CHECK(events.empty());
    CHECK(keyEvent(EventType::kKeyDown, 'a'));
    sample();
    CHECK(events.empty());
    keyEvent(EventType::kKeyUp, 'a', true);
    sample();
    CHECK(keyEvent(EventType::kKeyDown, 'a'));
    sample();
    CHECK(events.size() == 1);
    if (events.size() == 1)
        CHECK(events.front().type == EventType::kKeyDown && events.front().key == key::kReturn);
    events.clear();
    sample();
    CHECK(events.empty());
    keyEvent(EventType::kKeyUp, 'a');
    CHECK(keyEvent(EventType::kKeyDown, 'b'));
    sample(true, false, true);
    CHECK(events.empty() && !input.heldSelect());
    sample();
    CHECK(events.size() == 1 && input.heldSelect());
    if (events.size() == 1)
        CHECK(events.front().type == EventType::kMouseDown);
    events.clear();
    keyEvent(EventType::kKeyUp, 'b');
    sample();
    CHECK(events.size() == 1 && !input.heldSelect());
    if (events.size() == 1)
        CHECK(events.front().type == EventType::kMouseUp);
    events.clear();
    CHECK(keyEvent(EventType::kKeyDown, 'b'));
    sample();
    CHECK(input.heldSelect());
    events.clear();
    Event removed{};
    removed.type = EventType::kJoyRemoved;
    input.event(removed, false);
    input.eventOutputs(removed, events, true, false, false);
    CHECK(!input.heldSelect());
    CHECK(events.size() == 1 && events.front().type == EventType::kMouseUp);
}

void testNetImmerseShortInput() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    struct Sink {
        std::vector<Event> events;
        void input(const Event &ev) { events.push_back(ev); }
    } sink;
    netimmerse::PointerInput<Sink> pointer({{"binding.pointer.enter", "key:A"},
                                            {"binding.pointer.left_click", "key:B"},
                                            {"binding.pointer.wheel_up", "wheel:down"}});
    pointer.update(sys, sink, 1);
    auto tap = [&](uint32_t key) {
        Event ev{};
        ev.type = EventType::kKeyDown;
        ev.key = key;
        pointer.event(sink, ev);
        ev.type = EventType::kKeyUp;
        pointer.event(sink, ev);
    };
    tap('a');
    tap('b');
    CHECK(sink.events.size() == 4);
    if (sink.events.size() == 4) {
        CHECK(sink.events[0].type == EventType::kKeyDown && sink.events[0].key == key::kReturn);
        CHECK(sink.events[1].type == EventType::kKeyUp && sink.events[1].key == key::kReturn);
        CHECK(sink.events[2].type == EventType::kMouseDown);
        CHECK(sink.events[3].type == EventType::kMouseUp);
    }
    sink.events.clear();
    Event wheel{};
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = -1;
    pointer.event(sink, wheel);
    pointer.event(sink, wheel);
    pointer.update(sys, sink, 11);
    CHECK(sink.events.size() == 2);
    for (const auto &ev : sink.events)
        CHECK(ev.type == EventType::kMouseWheel && ev.wheelY == 1);

    // Tab, the next camera view, from the key it's bound to; unbound, Tab
    // itself reaches the game.
    netimmerse::PointerInput<Sink> view({{"binding.pointer.tab", "key:C"}});
    view.update(sys, sink, 1);
    sink.events.clear();
    auto tapView = [&](uint32_t key) {
        Event ev{};
        ev.type = EventType::kKeyDown;
        ev.key = key;
        view.event(sink, ev);
        ev.type = EventType::kKeyUp;
        view.event(sink, ev);
    };
    tapView('c');
    CHECK(sink.events.size() == 2);
    if (sink.events.size() == 2)
        CHECK(sink.events[0].type == EventType::kKeyDown && sink.events[0].key == key::kTab &&
              sink.events[1].type == EventType::kKeyUp && sink.events[1].key == key::kTab);
    sink.events.clear();
    netimmerse::PointerInput<Sink> plain({});
    plain.update(sys, sink, 1);
    Event tab{};
    tab.type = EventType::kKeyDown;
    tab.key = key::kTab;
    plain.event(sink, tab);
    CHECK(sink.events.size() == 1 && sink.events[0].type == EventType::kKeyDown && sink.events[0].key == key::kTab);
}

void testAdventurePointerShortInput() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    input::AdventurePointer pointer;
    pointer.configure(input::PointerCommands::kGenerations, {{"binding.interface.enter", "key:A"},
                                                             {"binding.interface.left_click", "key:B"},
                                                             {"binding.interface.wheel_up", "wheel:down"}});
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event out{};
    auto drain = [&] {
        std::vector<Event> events;
        for (int i = 0; i < 128 && pointer.poll(sys, out, 640, 480); ++i)
            events.push_back(out);
        return events;
    };
    drain();
    auto tap = [](SDL_Keycode code) {
        SDL_Event ev{};
        ev.type = SDL_EVENT_KEY_DOWN;
        ev.key.key = code;
        CHECK(SDL_PushEvent(&ev));
        ev.type = SDL_EVENT_KEY_UP;
        CHECK(SDL_PushEvent(&ev));
    };
    tap(SDLK_A);
    tap(SDLK_B);
    auto events = drain();
    CHECK(events.size() == 4);
    if (events.size() == 4) {
        CHECK(events[0].type == EventType::kKeyDown && events[0].key == key::kReturn);
        CHECK(events[1].type == EventType::kKeyUp && events[1].key == key::kReturn);
        CHECK(events[2].type == EventType::kMouseDown);
        CHECK(events[3].type == EventType::kMouseUp);
    }
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = -1;
    wheel.wheel.integer_y = -1;
    CHECK(SDL_PushEvent(&wheel));
    CHECK(SDL_PushEvent(&wheel));
    events = drain();
    CHECK(events.size() == 2);
    for (const auto &ev : events)
        CHECK(ev.type == EventType::kMouseWheel && ev.wheelY == 1);
}

void testBotfShortInput() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    botf::InterfaceInput input({{"binding.interface.accept", "key:A"},
                                {"binding.interface.select", "key:B"},
                                {"binding.interface.cancel", "wheel:up"}});
    std::deque<Event> events;
    input.sample(sys, events, true, false, false);
    auto deliver = [&](const Event &ev, bool dialog = true, bool nativeDown = false) {
        input.event(ev, false);
        input.eventOutputs(ev, events, dialog, false, nativeDown);
    };
    auto tap = [&](uint32_t code, bool dialog = true, bool nativeDown = false) {
        Event ev{};
        ev.type = EventType::kKeyDown;
        ev.key = code;
        deliver(ev, dialog, nativeDown);
        ev.type = EventType::kKeyUp;
        deliver(ev, dialog, nativeDown);
    };
    tap('a');
    tap('b');
    CHECK(events.size() == 3);
    if (events.size() == 3) {
        CHECK(events[0].type == EventType::kKeyDown && events[0].key == key::kReturn);
        CHECK(events[1].type == EventType::kMouseDown);
        CHECK(events[2].type == EventType::kMouseUp);
    }
    events.clear();
    tap('a', false);
    tap('b', true, true);
    CHECK(events.empty());
    Event wheel{};
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    deliver(wheel);
    deliver(wheel);
    CHECK(events.size() == 2);
    for (const auto &ev : events)
        CHECK(ev.type == EventType::kKeyDown && ev.key == key::kEscape);
    events.clear();
    input.sample(sys, events, true, false, false);
    CHECK(events.empty());
}

void testModalInputRecovery() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Modal Recovery Pad";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    auto *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    GamepadState pad;
    CHECK(sys.readGamepad(pad));
    CHECK(sys.readGamepad(pad) && pad.inputReady);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_Event keyboard{};
    keyboard.type = SDL_EVENT_KEY_DOWN;
    keyboard.key.key = SDLK_SPACE;
    CHECK(SDL_PushEvent(&keyboard));
    Event out{};
    CHECK(sys.pollEvent(out) && out.type == EventType::kKeyDown);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    keyboard.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&keyboard));
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.button = SDL_BUTTON_LEFT;
    CHECK(SDL_PushEvent(&click));
    sys.recoverModalInput();
    CHECK(!sys.readGamepad(pad) && pad.buttons == 0);
    CHECK(sys.pollEvent(out) && out.type == EventType::kFocusLost);
    CHECK(!sys.readGamepad(pad) && pad.buttons == 0);
    CHECK(sys.pollEvent(out) && out.type == EventType::kFocusGained);
    CHECK(sys.readGamepad(pad) && !pad.inputReady && pad.buttons == 0);
    keyboard.type = SDL_EVENT_KEY_UP;
    keyboard.key.key = SDLK_SPACE;
    CHECK(SDL_PushEvent(&keyboard));
    keyboard.type = SDL_EVENT_KEY_DOWN;
    keyboard.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&keyboard));
    bool received = false;
    for (int attempt = 0; attempt < 4 && !received; ++attempt)
        received = sys.pollEvent(out);
    CHECK(received && out.type == EventType::kKeyDown && out.key == key::kReturn);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(pad));
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(pad) && pad.inputReady && (pad.buttons & (1u << kPadSouth)));
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

void testAdventurePointerFocusOrder() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    DisplayOptions options;
    options.pauseOnFocusLoss = false;
    sys.setDisplayOptions(options);
    input::AdventurePointer pointer;
    pointer.configure(input::PointerCommands::kGenerations, {});
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_Event keyboard{};
    keyboard.type = SDL_EVENT_KEY_DOWN;
    keyboard.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&keyboard));
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    CHECK(SDL_PushEvent(&focus));
    focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    CHECK(SDL_PushEvent(&focus));
    Event out{};
    CHECK(pointer.poll(sys, out, 640, 480) && out.type == EventType::kKeyDown && out.key == key::kReturn);
    CHECK(pointer.poll(sys, out, 640, 480) && out.type == EventType::kFocusLost);
    CHECK(pointer.poll(sys, out, 640, 480) && out.type == EventType::kKeyUp && out.key == key::kReturn);
    CHECK(pointer.poll(sys, out, 640, 480) && out.type == EventType::kFocusGained);
}

// SDL's poll sentinel can separate newly pushed synthetic events from
// the previous poll cycle. Retry an empty poll, never skip delivered events.
bool pollInjected(SdlSystem &sys, Event &out) {
    for (int attempt = 0; attempt < 4; ++attempt)
        if (sys.pollEvent(out))
            return true;
    return false;
}

void testGlobalHotkeyRepeat() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    auto push = [](SDL_EventType type, SDL_Keycode key, bool repeat = false) {
        SDL_Event ev{};
        ev.type = type;
        ev.key.key = key;
        ev.key.repeat = repeat;
        CHECK(SDL_PushEvent(&ev));
    };
    Event out{};
    push(SDL_EVENT_KEY_DOWN, SDLK_LCTRL);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown);
    push(SDL_EVENT_KEY_DOWN, SDLK_F5);
    CHECK(pollInjected(sys, out) && out.type == EventType::kReturnToLauncher);
    push(SDL_EVENT_KEY_DOWN, SDLK_F5, true);
    push(SDL_EVENT_KEY_UP, SDLK_F5);
    push(SDL_EVENT_KEY_UP, SDLK_LCTRL);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyUp && out.key == key::kLCtrl);
    push(SDL_EVENT_KEY_DOWN, SDLK_F5);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown && out.key == key::kF1 + 4);
    push(SDL_EVENT_KEY_DOWN, SDLK_LCTRL);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown);
    push(SDL_EVENT_KEY_DOWN, SDLK_F5, true);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown && out.repeat);
    push(SDL_EVENT_KEY_UP, SDLK_F5);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyUp && out.key == key::kF1 + 4);
}

void testDeliveredModifiers() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    DisplayOptions options;
    options.pauseOnFocusLoss = false;
    sys.setDisplayOptions(options);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    auto pushKey = [](SDL_EventType type, SDL_Keycode code, SDL_Keymod mods) {
        SDL_Event ev{};
        ev.type = type;
        ev.key.key = code;
        ev.key.mod = mods;
        CHECK(SDL_PushEvent(&ev));
    };
    auto focus = [](SDL_EventType type) {
        SDL_Event ev{};
        ev.type = type;
        CHECK(SDL_PushEvent(&ev));
    };
    Event out{};
    pushKey(SDL_EVENT_KEY_DOWN, SDLK_LSHIFT, SDL_KMOD_LSHIFT);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown && (out.mods & keymod::kShift));
    focus(SDL_EVENT_WINDOW_FOCUS_LOST);
    focus(SDL_EVENT_WINDOW_FOCUS_GAINED);
    CHECK(pollInjected(sys, out) && out.type == EventType::kFocusLost);
    CHECK(pollInjected(sys, out) && out.type == EventType::kFocusGained);
    pushKey(SDL_EVENT_KEY_DOWN, SDLK_SPACE, SDL_KMOD_LSHIFT);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown && out.mods == 0);
    pushKey(SDL_EVENT_KEY_UP, SDLK_LSHIFT, SDL_KMOD_NONE);
    pushKey(SDL_EVENT_KEY_DOWN, SDLK_RSHIFT, SDL_KMOD_RSHIFT);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyDown && (out.mods & keymod::kShift));
    pushKey(SDL_EVENT_KEY_DOWN, SDLK_LSHIFT, SDL_KMOD_SHIFT);
    CHECK(pollInjected(sys, out) && (out.mods & keymod::kShift));
    pushKey(SDL_EVENT_KEY_UP, SDLK_RSHIFT, SDL_KMOD_LSHIFT);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyUp && (out.mods & keymod::kShift));
    pushKey(SDL_EVENT_KEY_UP, SDLK_LSHIFT, SDL_KMOD_NONE);
    CHECK(pollInjected(sys, out) && out.type == EventType::kKeyUp && out.mods == 0);
}

void testUnfocusedEventQueue() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    DisplayOptions options;
    options.pauseOnFocusLoss = false;
    sys.setDisplayOptions(options);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_Event lost{};
    lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    CHECK(SDL_PushEvent(&lost));
    SDL_Event keyboard{};
    keyboard.type = SDL_EVENT_KEY_DOWN;
    keyboard.key.key = SDLK_SPACE;
    CHECK(SDL_PushEvent(&keyboard));
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.button = SDL_BUTTON_LEFT;
    CHECK(SDL_PushEvent(&click));
    SDL_Event gained{};
    gained.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    CHECK(SDL_PushEvent(&gained));
    keyboard.key.repeat = true;
    CHECK(SDL_PushEvent(&keyboard));
    keyboard.type = SDL_EVENT_KEY_UP;
    keyboard.key.repeat = false;
    CHECK(SDL_PushEvent(&keyboard));
    click.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&click));
    keyboard.type = SDL_EVENT_KEY_DOWN;
    keyboard.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&keyboard));
    keyboard.key.repeat = true;
    CHECK(SDL_PushEvent(&keyboard));
    keyboard.type = SDL_EVENT_KEY_UP;
    keyboard.key.repeat = false;
    CHECK(SDL_PushEvent(&keyboard));
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    CHECK(SDL_PushEvent(&click));
    click.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&click));
    Event out{};
    CHECK(sys.pollEvent(out) && out.type == EventType::kFocusLost);
    CHECK(sys.pollEvent(out) && out.type == EventType::kFocusGained);
    CHECK(sys.pollEvent(out) && out.type == EventType::kKeyDown && out.key == key::kReturn && !out.repeat);
    CHECK(sys.pollEvent(out) && out.type == EventType::kKeyDown && out.key == key::kReturn && out.repeat);
    CHECK(sys.pollEvent(out) && out.type == EventType::kKeyUp && out.key == key::kReturn);
    CHECK(sys.pollEvent(out) && out.type == EventType::kMouseDown && out.button == MouseButton::kLeft);
    CHECK(sys.pollEvent(out) && out.type == EventType::kMouseUp && out.button == MouseButton::kLeft);
}

void testControllerFocusLoss() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    Rumble r;
    SdlSystem sys;
    DisplayOptions options;
    options.pauseOnFocusLoss = false;
    sys.setDisplayOptions(options);
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Focus Test Pad";
    desc.Rumble = rumble;
    desc.userdata = &r;
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    GamepadState sample;
    CHECK(sys.readGamepad(sample));
    CHECK(sys.readGamepad(sample) && sample.inputReady);
    GamepadForce force;
    force.constant = .5f;
    sys.setGamepadForce(force);
    CHECK(r.low > 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    auto focus = [&](SDL_EventType type, EventType expected) {
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        SDL_Event ev{};
        ev.type = type;
        CHECK(SDL_PushEvent(&ev));
        Event out{};
        CHECK(sys.pollEvent(out) && out.type == expected);
    };
    focus(SDL_EVENT_WINDOW_FOCUS_LOST, EventType::kFocusLost);
    CHECK(r.low == 0 && r.high == 0);
    CHECK(!sys.readGamepad(sample) && sample.buttons == 0);
    sys.setGamepadForce(force);
    CHECK(r.low == 0 && r.high == 0);
    focus(SDL_EVENT_WINDOW_FOCUS_GAINED, EventType::kFocusGained);
    CHECK(sys.readGamepad(sample) && !sample.inputReady && sample.buttons == 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(sample) && !sample.inputReady);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(sample) && sample.inputReady && (sample.buttons & (1u << kPadSouth)));
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// The manual pause request must block input even before the pause loop starts.
void testManualPause() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    Rumble r;
    SdlSystem sys;
    DisplayOptions options;
    options.manualPause = true;
    options.pauseOnFocusLoss = false;
    sys.setDisplayOptions(options);
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Manual Pause Pad";
    desc.Rumble = rumble;
    desc.userdata = &r;
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    GamepadState sample;
    CHECK(sys.readGamepad(sample));
    CHECK(sys.readGamepad(sample) && sample.inputReady);
    GamepadForce force;
    force.constant = .5f;
    sys.setGamepadForce(force);
    CHECK(r.low > 0);
    SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_UpdateJoysticks();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    auto pushPause = [] {
        SDL_Event ev{};
        ev.type = SDL_EVENT_KEY_DOWN;
        ev.key.key = SDLK_PAUSE;
        return SDL_PushEvent(&ev);
    };
    CHECK(pushPause());
    Event out{};
    CHECK(sys.pollEvent(out) && out.type == EventType::kFocusLost);
    CHECK(r.low == 0 && r.high == 0);
    CHECK(!sys.readGamepad(sample) && sample.buttons == 0);
    sys.setGamepadForce(force);
    CHECK(r.low == 0 && r.high == 0);

    // Queue ordinary gameplay input before the resume hotkey; neither may
    // be delivered as gameplay input from the blocking pause loop.
    SDL_Event gameplay{};
    gameplay.type = SDL_EVENT_KEY_DOWN;
    gameplay.key.key = SDLK_SPACE;
    CHECK(SDL_PushEvent(&gameplay));
    if (pushPause()) {
        CHECK(sys.pollEvent(out) && out.type == EventType::kFocusGained);
        CHECK(sys.readGamepad(sample) && !sample.inputReady && sample.buttons == 0);
        SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(sample) && !sample.inputReady);
        SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true);
        SDL_UpdateJoysticks();
        CHECK(sys.readGamepad(sample) && sample.inputReady && (sample.buttons & (1u << kPadSouth)));
    } else {
        CHECK(false); // Do not enter a blocking loop without a queued resume.
    }
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

// Duplicate roles must not publish the same physical input to either player.
void testDuplicateAuxiliaryAssignment() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SdlSystem sys;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 1;
    desc.nbuttons = 2;
    desc.name = "Duplicate Assignment Test";
    const auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id != 0);
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    CHECK(joystick != nullptr);
    std::string key;
    for (const auto &[candidate, name] : SdlSystem::controllerDevices(true))
        if (name.starts_with("Duplicate Assignment Test"))
            key = candidate;
    CHECK(!key.empty());
    sys.setControllerProfile(0, {}, "disabled");
    sys.setControllerProfile(1, {}, "disabled");
    settings::PedalProfile profile;
    profile.axis[0] = 0;
    profile.rest[0] = -1;
    profile.full[0] = 1;
    sys.setAuxiliaryDevices(0, key, key, profile);
    SDL_SetJoystickVirtualAxis(joystick, 0, 32767);
    SDL_SetJoystickVirtualButton(joystick, 0, true);
    SDL_UpdateJoysticks();
    GamepadState first;
    GamepadState second;
    CHECK(!sys.readGamepad(0, first));
    CHECK(!first.pedals.connected && !first.shifter.connected && first.axes[5] == 0);
    // Move the duplicate to the other player's shifter.
    sys.setAuxiliaryDevices(0, key, "", profile);
    sys.setAuxiliaryDevices(1, "", key);
    CHECK(!sys.readGamepad(0, first) && !sys.readGamepad(1, second));
    CHECK(!first.pedals.connected && first.axes[5] == 0 && !second.shifter.connected);
    // Clearing the duplicate must not arm the pedal while it is held.
    sys.setAuxiliaryDevices(1, "", "");
    CHECK(sys.readGamepad(0, first) && !first.pedals.inputReady && first.axes[5] == 0);
    SDL_SetJoystickVirtualAxis(joystick, 0, -32768);
    SDL_SetJoystickVirtualButton(joystick, 0, false);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, first) && !first.pedals.inputReady);
    SDL_SetJoystickVirtualAxis(joystick, 0, 32767);
    SDL_UpdateJoysticks();
    CHECK(sys.readGamepad(0, first) && first.pedals.inputReady && near(first.axes[5], 1));
    CHECK(!sys.readGamepad(1, second));
    SDL_CloseJoystick(joystick);
    SDL_DetachVirtualJoystick(id);
}

} // namespace

} // namespace

static const reluva::test::Suite kSuite(
    "common.unit.sdl_controller",
    {
        {"wheel", [](const std::filesystem::path &) { testWheel(); }},
        {"raw reassignment release", [](const std::filesystem::path &) { testRawReassignment(); }},
        {"raw wheel neutral arming", [](const std::filesystem::path &) { testRawWheelArming(); }},
        {"raw gamepad neutral arming", [](const std::filesystem::path &) { testRawGamepadArming(); }},
        {"duplicate primary assignment", [](const std::filesystem::path &) { testDuplicatePrimaryAssignment(); }},
        {"independent auxiliary change", [](const std::filesystem::path &) { testIndependentAuxiliaryChange(); }},
        {"independent profile change", [](const std::filesystem::path &) { testIndependentProfileChange(); }},
        {"event mode recovery", [](const std::filesystem::path &) { testEventModeRecovery(); }},
        {"normalized disconnect batch", [](const std::filesystem::path &) { testNormalizedDisconnectBatch(); }},
        {"normalized reassignment", [](const std::filesystem::path &) { testNormalizedReassignment(); }},
        {"normalized event snapshot", [](const std::filesystem::path &) { testEventSampleSnapshot(); }},
        {"directional SDL mappings", [](const std::filesystem::path &) { testDirectionalMappings(); }},
        {"flight stick", [](const std::filesystem::path &) { testFlightStick(); }},
        {"stick forces", [](const std::filesystem::path &) { testStickForces(); }},
        {"pad rumble", [](const std::filesystem::path &) { testPadRumble(); }},
        {"second", [](const std::filesystem::path &) { testSecond(); }},
        {"rumble stop recovery", [](const std::filesystem::path &) { testRumbleStopRecovery(); }},
        {"rumble recovery", [](const std::filesystem::path &) { testRumbleRecovery(); }},
        {"independent player polling", [](const std::filesystem::path &) { testIndependentPolling(); }},
        {"auxiliary role isolation", [](const std::filesystem::path &) { testAuxiliaryRoleIsolation(); }},
        {"live pedal assignment recovery", [](const std::filesystem::path &) { testLivePedalAssignmentRecovery(); }},
        {"primary auxiliary conflict", [](const std::filesystem::path &) { testPrimaryAuxiliaryConflict(); }},
        {"automatic preference recovery", [](const std::filesystem::path &) { testAutomaticPreferenceRecovery(); }},
        {"primary replacement", [](const std::filesystem::path &) { testPrimaryReplacement(); }},
        {"auxiliary pedal reconnection", [](const std::filesystem::path &) { testAuxiliaryPedalRemoval(); }},
        {"manual pause", [](const std::filesystem::path &) { testManualPause(); }},
        {"adventure pointer short input", [](const std::filesystem::path &) { testAdventurePointerShortInput(); }},
        {"adventure pointer ownership", [](const std::filesystem::path &) { testAdventurePointerOwnership(); }},
        {"Alt in a shortcut", [](const std::filesystem::path &) { testAltInShortcut(); }},
        {"adventure pointer basic set", [](const std::filesystem::path &) { testAdventurePointerBasic(); }},
        {"NetImmerse short input", [](const std::filesystem::path &) { testNetImmerseShortInput(); }},
        {"NetImmerse pointer ownership", [](const std::filesystem::path &) { testNetImmersePointerOwnership(); }},
        {"Sith virtual joystick mapping", [](const std::filesystem::path &) { testSithVirtualJoystickMapping(); }},
        {"BOTF short input", [](const std::filesystem::path &) { testBotfShortInput(); }},
        {"BOTF interface input", [](const std::filesystem::path &) { testBotfInterfaceInput(); }},
        {"modal input recovery", [](const std::filesystem::path &) { testModalInputRecovery(); }},
        {"adventure pointer focus order", [](const std::filesystem::path &) { testAdventurePointerFocusOrder(); }},
        {"global hotkey repeat", [](const std::filesystem::path &) { testGlobalHotkeyRepeat(); }},
        {"delivered modifiers", [](const std::filesystem::path &) { testDeliveredModifiers(); }},
        {"unfocused event queue", [](const std::filesystem::path &) { testUnfocusedEventQueue(); }},
        {"controller focus loss", [](const std::filesystem::path &) { testControllerFocusLoss(); }},
        {"duplicate auxiliary assignment", [](const std::filesystem::path &) { testDuplicateAuxiliaryAssignment(); }},
        {"second's forces", [](const std::filesystem::path &) { testSecondForces(); }},
    });

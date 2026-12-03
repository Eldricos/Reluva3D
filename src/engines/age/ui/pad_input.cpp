// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/age/ui/pad_input.h"

#include <algorithm>
#include <cmath>

namespace reluva::age {

namespace {

constexpr float kTriggerZone = 0.05f; // of a trigger's
constexpr int kAxisLeftX = 0;         // GamepadState::axes' order
constexpr int kAxisLeftTrigger = 4;
constexpr int kAxisRightTrigger = 5;
constexpr uint32_t kShakeMs = 200;
constexpr uint32_t kShakePeriodMs = 40;

// Past the dead zone, rescaled to the rest of the travel.
float outside(float v, float zone) {
    const float a = std::fabs(v);
    if (a <= zone)
        return 0;
    return std::copysign(std::min(1.0f, (a - zone) / (1 - zone)), v);
}

uint32_t keyOf(Control c, const GameOptions &o) {
    const auto &keys = o.keys[size_t(c)];
    return keys[0] ? keys[0] : keys[1];
}

} // namespace

void PadDrive::axis(int axis, float value) {
    switch (axis) {
    case kAxisLeftX:
        steer = outside(value, deadZone);
        break;
    case kAxisRightTrigger:
        throttle = outside(value, kTriggerZone);
        break;
    case kAxisLeftTrigger:
        brake = outside(value, kTriggerZone);
        break;
    default:
        break;
    }
}

void PadDrive::apply(CarControls &c) const {
    if (std::fabs(steer) > std::fabs(c.steer))
        c.steer = steer;
    c.throttle = std::max(c.throttle, throttle);
    c.brake = std::max(c.brake, brake);
}

void maskNativePad(GamepadState &state, const std::vector<std::string> &reserved, bool normalizedEvents) {
    input::BindingAliases aliases;
    if (normalizedEvents)
        input::addNormalizedEventAliases(aliases, 0);
    input::maskReservedController(state, reserved, aliases, (1u << kAxisLeftX) | (1u << kAxisLeftTrigger) |
                                                               (1u << kAxisRightTrigger),
                                  ~(1u << kPadStart));
}

void PadDrive::gateContext(GamepadState &state, bool driving) {
    if (_rearmPending || (_contextKnown && driving != _driving)) {
        _blockedButtons = state.buttons;
        _blockedAxes = driving ? (1u << kAxisLeftX) | (1u << kAxisLeftTrigger) | (1u << kAxisRightTrigger) : 0;
        // The previous context owns its releases; do not synthesize new-context keys.
        buttons = 0;
    }
    _contextKnown = true;
    _driving = driving;
    _rearmPending = false;
    _blockedButtons &= state.buttons;
    state.buttons &= ~_blockedButtons;
    for (int a : {kAxisLeftX, kAxisLeftTrigger, kAxisRightTrigger}) {
        const float zone = a == kAxisLeftX ? deadZone : kTriggerZone;
        if (std::isfinite(state.axes[a]) && std::fabs(state.axes[a]) <= zone)
            _blockedAxes &= ~(1u << a);
        if (_blockedAxes & (1u << a))
            state.axes[a] = 0;
    }
}

bool pollPad(System &sys, PadDrive &pad, bool driving, bool axes, const GameOptions &options, std::vector<Event> &keys,
             GamepadState *sample, const std::vector<std::string> &reserved, bool normalizedEvents) {
    GamepadState state;
    const bool connected = options.controller != GameOptions::kKeyboardOnly && sys.readGamepad(state);
    if (!connected)
        state = {}; // the keyboard alone, or unplugged: everything let go
    if (sample)
        *sample = state;
    pad.deadZone = options.deadZone * 0.5f;
    pad.gateContext(state, driving);
    if (driving)
        maskNativePad(state, reserved, normalizedEvents);
    if (axes)
        for (int a : {kAxisLeftX, kAxisLeftTrigger, kAxisRightTrigger})
            pad.axis(a, state.axes[a]);
    const uint32_t changed = state.buttons ^ pad.buttons;
    for (int b = 0; b < kPadButtons; ++b) {
        if (!(changed >> b & 1))
            continue;
        if (const uint32_t k = padKey(b, driving, options)) {
            Event ev;
            ev.type = state.buttons >> b & 1 ? EventType::kKeyDown : EventType::kKeyUp;
            ev.key = k;
            keys.push_back(ev);
        }
    }
    pad.buttons = state.buttons;
    return connected;
}

uint32_t padKey(int button, bool driving, const GameOptions &options) {
    if (!driving) {
        switch (button) {
        case kPadUp:
            return key::kUp;
        case kPadDown:
            return key::kDown;
        case kPadLeft:
            return key::kLeft;
        case kPadRight:
            return key::kRight;
        case kPadSouth:
        case kPadStart:
            return key::kReturn;
        case kPadEast:
        case kPadBack:
            return key::kEscape;
        default:
            return 0;
        }
    }
    switch (button) {
    case kPadSouth:
        return keyOf(Control::kHandbrake, options);
    case kPadEast:
        return keyOf(Control::kHorn, options);
    case kPadWest:
        return keyOf(Control::kReverse, options);
    case kPadNorth:
        return keyOf(Control::kChangeCamera, options);
    case kPadLeftShoulder:
        return keyOf(Control::kShiftDown, options);
    case kPadRightShoulder:
        return keyOf(Control::kShiftUp, options);
    case kPadBack:
        return keyOf(Control::kMapToggle, options);
    case kPadStart:
        return key::kEscape;
    case kPadLeftStick:
        return keyOf(Control::kThrillCam, options);
    case kPadRightStick:
        return keyOf(Control::kLookBack, options);
    case kPadUp:
        return keyOf(Control::kNextCheckpoint, options);
    case kPadDown:
        return keyOf(Control::kRearViewMirror, options);
    case kPadLeft:
        return keyOf(Control::kLookLeft, options);
    case kPadRight:
        return keyOf(Control::kLookRight, options);
    default:
        return 0;
    }
}

float padRumble(float impact) {
    // A knock from 2 m/s up, full by 15.
    return !std::isfinite(impact) || impact < 2 ? 0 : std::min(1.0f, (impact - 2) / 13);
}

void PadShaker::knock(System &sys, float strength, uint64_t nowMs) {
    if (!std::isfinite(strength) || strength <= 0)
        return;
    GamepadForce force;
    force.vibration = std::clamp(strength, 0.0f, 1.0f);
    force.vibrationPeriodMs = kShakePeriodMs;
    sys.setGamepadForce(force);
    _until = nowMs + kShakeMs;
}

void PadShaker::update(System &sys, uint64_t nowMs) {
    if (_until && nowMs >= _until)
        stop(sys);
}

void PadShaker::stop(System &sys) {
    if (_until)
        sys.setGamepadForce({});
    _until = 0;
}

} // namespace reluva::age

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/client/joystick_input.h"

#include <algorithm>
#include <cmath>

namespace reluva::idtech3 {

namespace {

constexpr int32_t kJoy1 = 185; // JOY1; JOY32 is 216
// The key for each of the original's direction bits: an axis's way below
// and above the threshold (x, y, the third and fourth axes; the fifth and
// sixth never read), then the hat up, down, right, left.
constexpr std::array<int32_t, 16> kWayKeys = {134, 135, 132, 133, 200, 201, 202, 203,
                                              204, 205, 206, 207, 208, 209, 210, 211};

} // namespace

void JoystickInput::registerCvars(CvarStore &cvars) {
    // As the original registers them (in_joystick is also latched there,
    // taking effect on in_restart; here at once).
    cvars.create("in_joystick", "0", CvarStore::kArchive);
    cvars.create("joy_threshold", "0.15", CvarStore::kArchive);
    cvars.create("joy_xbutton", "1", CvarStore::kArchive);
    cvars.create("joy_ybutton", "0", CvarStore::kArchive);
}

void JoystickInput::event(const Event &ev) {
    // The legacy joystick belongs to player one; shared actions can use both.
    if (ev.type != EventType::kFocusLost && ev.type != EventType::kFocusGained && ev.joyPlayer != 0)
        return;
    switch (ev.type) {
    case EventType::kJoyButtonDown:
    case EventType::kJoyButtonUp:
        if (ev.joyButton >= 0 && ev.joyButton < 32) {
            const uint32_t bit = 1u << ev.joyButton;
            _buttons = ev.type == EventType::kJoyButtonDown ? _buttons | bit : _buttons & ~bit;
        }
        break;
    case EventType::kJoyAxis:
        if (ev.joyAxis >= 0 && ev.joyAxis < int(_axes.size()))
            _axes[size_t(ev.joyAxis)] = ev.joyValue;
        break;
    case EventType::kJoyHat:
        _hat = ev.joyHat;
        break;
    case EventType::kFocusLost:
    case EventType::kFocusGained:
    case EventType::kJoyRemoved:
        _buttons = 0;
        _axes = {};
        _hat = 0;
        rearm();
        break;
    default:
        break;
    }
}

void JoystickInput::rollbackKey(int32_t key, bool down) {
    if (down)
        _lastKeys.erase(key);
    else
        _lastKeys.insert(key);
}

JoystickInput::Frame JoystickInput::frame(const CvarStore &cvars, const std::vector<std::string> &reserved,
                                          const input::BindingAliases &aliases) {
    Frame out;
    // Invalid configuration must not prevent neutral rearming or turn rest into movement.
    const float configured = cvars.value("joy_threshold");
    const float threshold = std::isfinite(configured) ? std::clamp(configured, 0.0f, 1.0f) : 0.15f;
    if (!_armed) {
        bool neutral = !_buttons && !_hat;
        for (const auto axis : _axes) {
            const float range = axis < 0 ? 32768.0f : 32767.0f;
            neutral &= std::abs(float(axis) / range) <= threshold;
        }
        _armed = neutral;
    }
    const bool on = _armed && cvars.find("in_joystick") && cvars.integer("in_joystick") != 0;
    // The buttons that changed.
    auto claimed = [&](const std::string &token) { return input::reservesNativeBinding(reserved, token, aliases); };
    uint32_t buttons = on ? _buttons : 0;
    if (!reserved.empty())
        for (int i = 0; i < 32; ++i)
            if ((buttons & (1u << i)) && claimed("joybutton:" + std::to_string(i)))
                buttons &= ~(1u << i);
    std::set<int32_t> keys;
    for (int i = 0; i < 32; ++i)
        if (buttons & (1u << i))
            keys.insert(kJoy1 + i);
    // The axes, each -1 to 1: x and y analog unless joy_xbutton or
    // joy_ybutton says to take them as keys, which the third and fourth
    // always are; inside the threshold, nothing.
    uint32_t ways = 0;
    if (on) {
        for (size_t i = 0; i < _axes.size(); ++i) {
            // Signed joystick samples have one extra negative value.
            const float range = _axes[i] < 0 ? 32768.0f : 32767.0f;
            float v = std::clamp(float(_axes[i]) / range, -1.0f, 1.0f);
            if (v != 0 && claimed("joyaxis:" + std::to_string(i) + (v < 0 ? "-" : "+")))
                v = 0;
            const bool analog =
                (i == 0 && cvars.integer("joy_xbutton") == 0) || (i == 1 && cvars.integer("joy_ybutton") == 0);
            if (analog) {
                const int32_t value = v < -threshold || v > threshold ? int32_t(-(v * 127)) : 0;
                (i == 0 ? out.x : out.y) = value;
            } else if (v < -threshold) {
                ways |= 1u << (2 * i);
            } else if (v > threshold) {
                ways |= 1u << (2 * i + 1);
            }
        }
        // The hat: one way at a time (the original's reading has no
        // diagonals).
        switch (_hat) {
        case joyhat::kUp:
            if (!claimed("hat:up"))
                ways |= 0x1000;
            break;
        case joyhat::kDown:
            if (!claimed("hat:down"))
                ways |= 0x2000;
            break;
        case joyhat::kRight:
            if (!claimed("hat:right"))
                ways |= 0x4000;
            break;
        case joyhat::kLeft:
            if (!claimed("hat:left"))
                ways |= 0x8000;
            break;
        default:
            break;
        }
    }
    // Multiple physical controls may generate the same native key number.
    // Emit one press on first ownership and one release on last ownership.
    for (size_t i = 0; i < kWayKeys.size(); ++i)
        if (ways & (1u << i))
            keys.insert(kWayKeys[i]);
    for (int32_t key : _lastKeys)
        if (!keys.count(key))
            out.keys.emplace_back(key, false);
    for (int32_t key : keys)
        if (!_lastKeys.count(key))
            out.keys.emplace_back(key, true);
    _lastKeys = std::move(keys);
    return out;
}

} // namespace reluva::idtech3

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/menu_pad.h"

#include "engines/jedi/screen.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr const char *kContext = "menus";
constexpr float kSpeed = 0.2F;  // pixels a millisecond, at most
constexpr float kLongest = 50;  // milliseconds that count as moving, after a slow frame or a pause
constexpr float kStill = 0.15F; // a stick this near its middle

} // namespace

std::vector<input::Action> menuActions() {
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-", "pad:GamepadDpadLeft"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+", "pad:GamepadDpadRight"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-", "pad:GamepadDpadUp"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+", "pad:GamepadDpadDown"}, true},
            {"press", "Press, or Next Scene", kContext, {"pad:GamepadFaceDown"}},
            {"leave", "Leave, or Skip Scenes", kContext, {"pad:GamepadFaceRight"}}};
}

MenuPad::MenuPad(const std::map<std::string, std::string> &bindings) {
    _resolver.configure(menuActions(), bindings);
    _resolver.setContext(kContext);
}

void MenuPad::handle(const Event &event) {
    if (event.type == EventType::kMouseMove || event.type == EventType::kMouseDown ||
        event.type == EventType::kMouseUp) {
        _x = float(event.mouseX);
        _y = float(event.mouseY);
    }
    if (event.type == EventType::kFocusLost || event.type == EventType::kFocusGained)
        release();
    _resolver.event(event);
}

void MenuPad::release() {
    _resolver.clear();
    _events.clear();
    _isPressed = _isLeaving = _isArmed = false;
}

void MenuPad::read(const GamepadState *pad, uint64_t now) {
    const float passed = std::min(float(now - std::exchange(_last, now)), kLongest);
    _resolver.controller(0, pad);
    if (!_isArmed) {
        _isArmed = std::ranges::all_of(menuActions(), [this](const input::Action &action) {
            return std::abs(_resolver.value(action.id)) < kStill;
        });
        return;
    }
    const auto towards = [this](const char *more, const char *less) {
        const float place = std::abs(_resolver.value(more)) - std::abs(_resolver.value(less));
        return std::abs(place) < kStill ? 0 : std::clamp(place, -1.0F, 1.0F);
    };
    const float x =
        std::clamp(_x + towards("pointer_right", "pointer_left") * kSpeed * passed, 0.0F, float(kScreenWidth - 1));
    const float y =
        std::clamp(_y + towards("pointer_down", "pointer_up") * kSpeed * passed, 0.0F, float(kScreenHeight - 1));
    const bool hasMoved = int(x) != int(_x) || int(y) != int(_y);
    _x = x;
    _y = y;
    if (hasMoved)
        _events.push_back({.type = EventType::kMouseMove, .mouseX = int(_x), .mouseY = int(_y)});
    press("press", _isPressed, EventType::kMouseDown, EventType::kMouseUp);
    press("leave", _isLeaving, EventType::kKeyDown, EventType::kKeyUp);
    _resolver.beginFrame();
}

void MenuPad::press(const char *action, bool &isDown, EventType down, EventType up) {
    const bool isNow = _resolver.value(action) != 0;
    if (isNow == isDown)
        return;
    isDown = isNow;
    Event event;
    event.type = isNow ? down : up;
    if (down == EventType::kKeyDown) {
        event.key = key::kEscape;
    } else {
        event.button = MouseButton::kLeft;
        event.clicks = 1;
        event.mouseX = int(_x);
        event.mouseY = int(_y);
    }
    _events.push_back(event);
}

bool MenuPad::poll(Event &event) {
    if (_events.empty())
        return false;
    event = _events.front();
    _events.pop_front();
    return true;
}

} // namespace reluva::jedi

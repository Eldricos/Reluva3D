// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/controls.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace reluva::tgb {

namespace {

const char *const kContext = "play";

// A stick held right over crosses the screen in about a second and a half.
constexpr float kStickSpeed = 680;
constexpr float kDeadZone = 0.1F;

} // namespace

std::vector<input::Action> playActions() {
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+"}, true},
            {"click", "Click", kContext, {"mouse:left", "pad:GamepadFaceDown"}},
            {"scroll_up", "Scroll Up", kContext, {"wheel:up", "pad:GamepadDpadUp"}},
            {"scroll_down", "Scroll Down", kContext, {"wheel:down", "pad:GamepadDpadDown"}}};
}

Controls::Controls(const std::map<std::string, std::string> &settings, int width, int height)
    : _width(width), _height(height), _x(float(width) / 2), _y(float(height) / 2) {
    const std::vector<input::Action> actions = playActions();
    for (const input::Action &action : actions) {
        const auto it = settings.find("binding." + action.context + "." + action.id);
        const std::vector<std::string> tokens =
            it != settings.end() ? input::bindings(it->second) : action.defaultBindings;
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
}

void Controls::event(const Event &event, std::vector<Event> &out) {
    const bool isKey = event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
    if (_isTyping && event.type == EventType::kKeyDown) {
        out.push_back(event);
        return;
    }
    _resolver.event(event);
    _mods = event.mods;
    switch (event.type) {
    case EventType::kMouseMove:
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        if (input::unreservedMouseMotion(_reserved, 'x', 1) != 0)
            _x = std::clamp(float(event.mouseX), 0.0F, float(_width - 1));
        if (input::unreservedMouseMotion(_reserved, 'y', 1) != 0)
            _y = std::clamp(float(event.mouseY), 0.0F, float(_height - 1));
        _isSteered = false;
        if (event.type == EventType::kMouseMove)
            out.push_back(mouse(EventType::kMouseMove));
        break;
    case EventType::kMouseWheel:
        break;
    case EventType::kFocusLost:
        // What was held is let go of, which isn't a click.
        _isPressed = false;
        _isScrolling = {};
        out.push_back(event);
        break;
    default:
        if (!isKey || _isTyping || !input::reservesNativeKey(_reserved, event.key))
            out.push_back(event);
        break;
    }
    sample(&event, out);
    if (event.type == EventType::kMouseWheel) {
        _resolver.clearWheel();
        sample(nullptr, out);
    }
}

void Controls::step(const std::array<const GamepadState *, 2> &pads, float seconds, std::vector<Event> &out) {
    for (int player = 0; player < 2; player++)
        _resolver.controller(player, pads[size_t(player)]);
    const auto amount = [&](const char *id) {
        const float value = std::min(std::abs(_resolver.value(id)), 1.0F);
        return value < kDeadZone ? 0.0F : value;
    };
    const int beforeX = x();
    const int beforeY = y();
    _x += kStickSpeed * seconds * (amount("pointer_right") - amount("pointer_left"));
    _y += kStickSpeed * seconds * (amount("pointer_down") - amount("pointer_up"));
    _x = std::clamp(_x, 0.0F, float(_width - 1));
    _y = std::clamp(_y, 0.0F, float(_height - 1));
    if (x() != beforeX || y() != beforeY) {
        _isSteered = true;
        out.push_back(mouse(EventType::kMouseMove));
    }
    // The mouse's movement is a step's alone.
    _resolver.beginFrame();
    sample(nullptr, out);
}

void Controls::sample(const Event *cause, std::vector<Event> &out) {
    const bool isPressed = _resolver.value("click") != 0;
    if (isPressed != _isPressed) {
        _isPressed = isPressed;
        out.push_back(mouse(isPressed ? EventType::kMouseDown : EventType::kMouseUp));
        out.back().button = MouseButton::kLeft;
        const bool isMouse = cause && (cause->type == EventType::kMouseDown || cause->type == EventType::kMouseUp);
        out.back().clicks = isMouse ? cause->clicks : 1;
    }
    for (const bool isDown : {false, true}) {
        const bool isScrolling = _resolver.value(isDown ? "scroll_down" : "scroll_up") != 0;
        if (std::exchange(_isScrolling[isDown], isScrolling) || !isScrolling)
            continue;
        const int steps = cause && cause->type == EventType::kMouseWheel ? std::max(std::abs(cause->wheelY), 1) : 1;
        out.push_back(mouse(EventType::kMouseWheel));
        out.back().wheelY = isDown ? -steps : steps;
    }
}

Event Controls::mouse(EventType type) const {
    Event event;
    event.type = type;
    event.mods = _mods;
    event.mouseX = x();
    event.mouseY = y();
    return event;
}

} // namespace reluva::tgb

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/controls.h"

#include "engines/scoobydoo/host/player.h"

#include <algorithm>
#include <cmath>

namespace reluva::scoobydoo {

namespace {

constexpr const char *kContext = "game";
// Across the picture in about a second and a third at a stick's full tilt.
constexpr float kPointerSpeed = 480; // pixels a second

} // namespace

std::vector<input::Action> controlActions() {
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-", "pad:GamepadDpadLeft"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+", "pad:GamepadDpadRight"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-", "pad:GamepadDpadUp"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+", "pad:GamepadDpadDown"}, true},
            // The only button the game acts on (running.md).
            {"click", "Click / Drag", kContext, {"mouse:left", "pad:GamepadFaceDown"}, false},
            // Its command 5, the one key it acts on: it skips a film, cuts a
            // line short, and leaves the diary and the map (screens.md).
            {"escape", "Skip or Leave", kContext, {"key:Escape", "pad:GamepadFaceRight"}, false}};
}

Controls::Controls(const std::map<std::string, std::string> &settings, Send send) : _send(std::move(send)) {
    std::vector<input::Action> actions = controlActions();
    for (input::Action &action : actions) {
        action.exclusive = true;
        const auto it = settings.find("binding." + action.context + "." + action.id);
        const std::vector<std::string> tokens =
            it == settings.end() ? action.defaultBindings : input::bindings(it->second);
        _bound.insert(_bound.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
}

bool Controls::reserved(const std::string &token) const {
    return input::reservesNativeBinding(_bound, token, {});
}

void Controls::event(const Event &ev) {
    if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
        release();
        _focused = ev.type == EventType::kFocusGained;
        return;
    }
    if (!_focused)
        return;
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        _x = float(ev.mouseX);
        _y = float(ev.mouseY);
    }
    _resolver.event(ev);
    switch (ev.type) {
    case EventType::kMouseMove:
        _send(ev);
        return;
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        // The left button is the game's only by its action.
        if (ev.button == MouseButton::kLeft)
            break;
        const std::string token = ev.button == MouseButton::kRight ? "mouse:right" : "mouse:middle";
        const bool down = ev.type == EventType::kMouseDown;
        if (down && reserved(token))
            break;
        if (down)
            _buttonsPassed.insert(ev.button);
        else if (!_buttonsPassed.erase(ev.button))
            break;
        _send(ev);
        break;
    }
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        // Escape is the game's only by its action, as above.
        const bool down = ev.type == EventType::kKeyDown;
        if (ev.key == key::kEscape || (down && input::reservesNativeKey(_bound, ev.key)))
            break;
        if (down)
            _keysPassed.insert(ev.key);
        else if (!_keysPassed.erase(ev.key))
            break;
        _send(ev);
        break;
    }
    default:
        break;
    }
    sync();
}

void Controls::update(uint64_t now, const std::array<std::optional<GamepadState>, 2> &pads) {
    // Long gaps (a pause, a slow frame) move it no further than 50 ms would.
    const float dt = _timed ? std::min(0.05f, float(now - _last) / 1000.0f) : 0.0f;
    _last = now;
    _timed = true;
    if (!_focused)
        return;
    for (int i = 0; i < 2; ++i)
        _resolver.controller(i, pads[size_t(i)] ? &*pads[size_t(i)] : nullptr);
    // Nothing bound counts until all are let go, as a stick held as the
    // game starts would otherwise push the pointer at once.
    if (!_armed) {
        bool neutral = true;
        for (const input::Action &action : controlActions())
            neutral &= std::abs(_resolver.value(action.id)) < 0.05f;
        _armed = neutral;
    }
    auto value = [&](const char *id) { return _armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f; };
    const float dx = kPointerSpeed * dt * (value("pointer_right") - value("pointer_left"));
    const float dy = kPointerSpeed * dt * (value("pointer_down") - value("pointer_up"));
    if (dx != 0 || dy != 0) {
        const int oldX = int(_x);
        const int oldY = int(_y);
        _x = std::clamp(_x + dx, 0.0f, float(Player::kWidth - 1));
        _y = std::clamp(_y + dy, 0.0f, float(Player::kHeight - 1));
        if (int(_x) != oldX || int(_y) != oldY) {
            Event move;
            move.type = EventType::kMouseMove;
            move.mouseX = int(_x);
            move.mouseY = int(_y);
            _send(move);
        }
    }
    sync();
    _resolver.beginFrame();
}

void Controls::release() {
    _resolver.clear();
    _armed = false;
    _timed = false;
    sendButton(false);
    sendEscape(false);
    for (const uint32_t key : _keysPassed) {
        Event up;
        up.type = EventType::kKeyUp;
        up.key = key;
        _send(up);
    }
    _keysPassed.clear();
    for (const MouseButton button : _buttonsPassed) {
        Event up;
        up.type = EventType::kMouseUp;
        up.button = button;
        up.mouseX = int(_x);
        up.mouseY = int(_y);
        _send(up);
    }
    _buttonsPassed.clear();
}

void Controls::sync() {
    const bool armed = _armed;
    sendButton(armed && _resolver.value("click") != 0);
    sendEscape(armed && _resolver.value("escape") != 0);
}

void Controls::sendButton(bool down) {
    if (down == _button)
        return;
    _button = down;
    Event ev;
    ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    ev.button = MouseButton::kLeft;
    ev.clicks = 1;
    ev.mouseX = int(_x);
    ev.mouseY = int(_y);
    _send(ev);
}

void Controls::sendEscape(bool down) {
    if (down == _escape)
        return;
    _escape = down;
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = key::kEscape;
    _send(ev);
}

} // namespace reluva::scoobydoo

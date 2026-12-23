// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/artech/host/controls.h"

#include <algorithm>
#include <cmath>

namespace reluva::artech {

namespace {

constexpr const char *kContext = "game";
// Across the 800-pixel screen in about a second and a third at a stick's full tilt.
constexpr float kPointerSpeed = 600; // pixels a second

// The keys the game acts on besides typing, with their actions, in the
// order of Controls::_keys.
struct KeyAction {
    const char *id;
    uint32_t key;
};
constexpr std::array<KeyAction, 3> kKeyActions = {
    {{"escape", key::kEscape}, {"enter", key::kReturn}, {"faster", key::kUp}}};

} // namespace

std::vector<input::Action> controlActions() {
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-", "pad:GamepadDpadLeft"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+", "pad:GamepadDpadRight"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-", "pad:GamepadDpadUp"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+", "pad:GamepadDpadDown"}, true},
            // The button every screen is played with (hosting.md).
            {"click", "Click", kContext, {"mouse:left", "pad:GamepadFaceDown"}, false},
            // It skips the intro movies, opens the PAUSED screen during a
            // turn and ends the credits (play.md).
            {"escape", "Skip or Pause", kContext, {"key:Escape", "pad:GamepadFaceRight"}, false},
            // A typed name or solve is done with it (play.md).
            {"enter", "Enter", kContext, {"key:Enter", "pad:GamepadStart"}, false},
            // Held, the credits roll ten times as fast (0x4042dc).
            {"faster", "Roll Credits Faster", kContext, {"key:UpArrow"}, false}};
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
        // The actions' keys are the game's only by their actions, as above.
        const bool down = ev.type == EventType::kKeyDown;
        const bool actions = std::any_of(kKeyActions.begin(), kKeyActions.end(),
                                         [&](const KeyAction &action) { return action.key == ev.key; });
        if (actions || (down && input::reservesNativeKey(_bound, ev.key)))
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
    // The game keeps its own pointer from the mouse's movement (hosting.md),
    // so it's given as movement; Player keeps the fractions.
    if (dx != 0 || dy != 0) {
        Event move;
        move.type = EventType::kMouseMove;
        move.moveX = dx;
        move.moveY = dy;
        _send(move);
    }
    sync();
    _resolver.beginFrame();
}

void Controls::release() {
    _resolver.clear();
    _armed = false;
    _timed = false;
    sendButton(false);
    for (size_t i = 0; i < kKeyActions.size(); ++i)
        sendKey(i, false);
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
        _send(up);
    }
    _buttonsPassed.clear();
}

void Controls::sync() {
    sendButton(_armed && _resolver.value("click") != 0);
    for (size_t i = 0; i < kKeyActions.size(); ++i)
        sendKey(i, _armed && _resolver.value(kKeyActions[i].id) != 0);
}

void Controls::sendButton(bool down) {
    if (down == _button)
        return;
    _button = down;
    Event ev;
    ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    ev.button = MouseButton::kLeft;
    ev.clicks = 1;
    _send(ev);
}

void Controls::sendKey(size_t which, bool down) {
    if (down == _keys[which])
        return;
    _keys[which] = down;
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = kKeyActions[which].key;
    _send(ev);
}

} // namespace reluva::artech

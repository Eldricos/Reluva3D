// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/native_action_keys.h"

#include <cmath>

namespace reluva::input {

namespace {

// Half way: a trigger or stick past it, as a button pressed.
constexpr float kPressed = 0.5f;
constexpr float kNeutral = 0.05f;

} // namespace

void NativeActionKeys::configure(const std::vector<Action> &actions,
                                 const std::map<std::string, std::string> &settings) {
    std::vector<Action> bound;
    std::map<std::string, std::string> values;
    _ids.clear();
    _reserved.clear();
    for (Action action : actions) {
        const auto it = settings.find(bindingKey(action));
        if (it == settings.end())
            continue;
        std::vector<std::string> tokens;
        for (const std::string &token : bindings(it->second))
            if (!token.starts_with("key:") && validBinding(token))
                tokens.push_back(token);
        if (tokens.empty())
            continue;
        _ids.push_back(action.id);
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
        values[bindingKey(action)] = encodeBindings(tokens);
        bound.push_back(std::move(action));
    }
    _resolver.configure(bound, values);
    _resolver.setContext("keyboard");
}

void NativeActionKeys::setGameplay(bool gameplay, const Send &send) {
    if (gameplay == _gameplay)
        return;
    _gameplay = gameplay;
    releaseAll(send);
    _resolver.beginFrame();
}

void NativeActionKeys::event(const Event &event, const Send &send) {
    if (event.type == EventType::kFocusLost || event.type == EventType::kFocusGained) {
        _focused = event.type == EventType::kFocusGained;
        _resolver.clear();
        releaseAll(send);
        return;
    }
    if (_focused)
        _resolver.event(event);
}

bool NativeActionKeys::withhold(Event &event) const {
    if (!_gameplay || _reserved.empty())
        return false;
    switch (event.type) {
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const char *button = event.button == MouseButton::kLeft    ? "mouse:left"
                             : event.button == MouseButton::kRight ? "mouse:right"
                                                                   : "mouse:middle";
        return reservesNativeBinding(_reserved, button, {});
    }
    case EventType::kMouseWheel:
        return event.wheelY != 0 && reservesNativeBinding(_reserved, event.wheelY > 0 ? "wheel:up" : "wheel:down", {});
    case EventType::kMouseMove:
        event.moveX = unreservedMouseMotion(_reserved, 'x', event.moveX);
        event.moveY = unreservedMouseMotion(_reserved, 'y', event.moveY);
        return false;
    default:
        return false;
    }
}

void NativeActionKeys::update(const Send &send) {
    if (!_gameplay || !_focused) {
        _resolver.beginFrame();
        return;
    }
    if (!_armed) {
        bool neutral = true;
        for (const std::string &id : _ids)
            neutral &= std::abs(_resolver.value(id)) < kNeutral;
        _armed = neutral;
    }
    for (const std::string &id : _ids) {
        const bool down = _armed && std::abs(_resolver.value(id)) >= kPressed;
        const auto held = _held.find(id);
        if (down && held == _held.end()) {
            const auto keys = _native.find(id);
            if (keys == _native.end() || keys->second.empty())
                continue;
            _held[id] = keys->second.front();
            send(keys->second.front(), true);
        } else if (!down && held != _held.end()) {
            send(held->second, false);
            _held.erase(held);
        }
    }
    // A wheel's turn presses its action for one frame.
    _resolver.beginFrame();
}

void NativeActionKeys::releaseAll(const Send &send) {
    for (const auto &[id, key] : _held)
        send(key, false);
    _held.clear();
    _armed = false;
}

} // namespace reluva::input

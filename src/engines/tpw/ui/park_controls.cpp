// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tpw/ui/park_controls.h"

#include <algorithm>
#include <iterator>

namespace reluva::tpw {

namespace {

const char *const kContext = "park";

/** An action and the game's own key for it, which the park reads. */
struct ParkKey {
    const char *id;
    const char *label;
    uint32_t key;
    std::vector<std::string> defaults;
};

// Each with the key the park reads for it (controls.md).
const std::vector<ParkKey> &parkKeys() {
    static const std::vector<ParkKey> kKeys = {
        {"camera_forward", "Move Camera Forward", key::kUp, {"key:UpArrow", "pad:GamepadDpadUp"}},
        {"camera_back", "Move Camera Back", key::kDown, {"key:DownArrow", "pad:GamepadDpadDown"}},
        {"camera_left", "Move Camera Left", key::kLeft, {"key:LeftArrow", "pad:GamepadDpadLeft"}},
        {"camera_right", "Move Camera Right", key::kRight, {"key:RightArrow", "pad:GamepadDpadRight"}},
        {"turn_left", "Turn Camera Left", 'q', {"key:Q", "pad:GamepadL1"}},
        {"turn_right", "Turn Camera Right", 'e', {"key:E", "pad:GamepadR1"}},
        {"zoom_in", "Zoom In", key::kPageUp, {"key:PageUp", "pad:GamepadFaceUp"}},
        {"zoom_out", "Zoom Out", key::kPageDown, {"key:PageDown", "pad:GamepadFaceDown"}},
        {"camera_home", "Reset Camera", key::kHome, {"key:Home", "pad:GamepadL3"}},
        {"tip", "Tip of the Day", key::kF1, {"key:F1", "pad:GamepadBack"}},
        {"menu", "Game Menu, or Cancel", key::kEscape, {"key:Escape", "pad:GamepadStart"}},
        {"undo", "Undo Path or Queue", key::kBackspace, {"key:Backspace", "pad:GamepadFaceRight"}},
        {"turn_object_left", "Turn Object Left", ',', {"key:Comma", "pad:GamepadFaceLeft"}},
        {"turn_object_right", "Turn Object Right", '.', {"key:Period", "pad:GamepadR3"}},
    };
    return kKeys;
}

constexpr int kPads = 2;

} // namespace

std::vector<input::Action> parkActions() {
    std::vector<input::Action> actions;
    for (const ParkKey &k : parkKeys())
        actions.push_back({k.id, k.label, kContext, k.defaults});
    return actions;
}

ParkControls::ParkControls(const std::map<std::string, std::string> &settings)
    : _actions(parkActions()), _held(_actions.size(), false) {
    for (const input::Action &action : _actions) {
        const auto it = settings.find(input::bindingKey(action));
        const std::vector<std::string> tokens =
            it != settings.end() ? input::bindings(it->second) : action.defaultBindings;
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(_actions, settings);
    _resolver.setContext(kContext);
}

void ParkControls::setTyping(bool on) {
    if (on == _typing)
        return;
    _typing = on;
    _resolver.clear();
    sample();
}

bool ParkControls::withheld(const Event &ev) const {
    const auto bound = [&](const std::string &token) {
        return std::find(_reserved.begin(), _reserved.end(), token) != _reserved.end();
    };
    switch (ev.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        return input::reservesNativeKey(_reserved, ev.key) ||
               std::any_of(parkKeys().begin(), parkKeys().end(), [&](const ParkKey &k) { return k.key == ev.key; });
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        return (ev.button == MouseButton::kLeft && bound("mouse:left")) ||
               (ev.button == MouseButton::kRight && bound("mouse:right")) ||
               (ev.button == MouseButton::kMiddle && bound("mouse:middle"));
    case EventType::kMouseWheel:
        return (ev.wheelY > 0 && bound("wheel:up")) || (ev.wheelY < 0 && bound("wheel:down"));
    default:
        return false;
    }
}

void ParkControls::sample() {
    for (size_t i = 0; i < _actions.size(); ++i) {
        const bool held = !_typing && _resolver.value(_actions[i].id) != 0;
        if (held == _held[i])
            continue;
        _held[i] = held;
        Event ev;
        ev.type = held ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = parkKeys()[i].key;
        _queued.push_back(ev);
    }
}

bool ParkControls::poll(System &sys, Event &ev) {
    if (!_frameStarted) {
        _frameStarted = true;
        _resolver.beginFrame();
    }
    for (;;) {
        if (!_queued.empty()) {
            ev = _queued.front();
            _queued.pop_front();
            return true;
        }
        Event raw;
        if (!sys.pollEvent(raw))
            break;
        if (_typing) {
            ev = raw;
            return true;
        }
        // A pause takes the window's input: what was let go meanwhile is never told.
        if (raw.type == EventType::kFocusLost || raw.type == EventType::kFocusGained)
            _resolver.clear();
        else
            _resolver.event(raw);
        sample();
        if (!withheld(raw))
            _queued.push_back(raw);
    }
    // The controllers, once the frame's events are in.
    for (int pad = 0; pad < kPads; ++pad) {
        GamepadState state;
        const bool there = sys.readGamepad(pad, state);
        _resolver.controller(pad, there ? &state : nullptr);
    }
    sample();
    if (!_queued.empty()) {
        ev = _queued.front();
        _queued.pop_front();
        return true;
    }
    _frameStarted = false;
    return false;
}

} // namespace reluva::tpw

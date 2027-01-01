// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/controls.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace reluva::lithtech {

namespace {

constexpr const char *kPlay = "play";
constexpr const char *kMenus = "menus";
// Aim Freely is two of the resolver's actions: the mouse's movement counts
// as it comes, and a stick's position is a speed.
constexpr const char *kAim = "aim";
constexpr const char *kAimByMouse = "aim mouse";
constexpr const char *kAimByStick = "aim stick";
constexpr float kStickSpeed = 6; // of the mouse's counts a frame, at full
constexpr float kStickStill = 0.15f;

// The game's key for each action; none for Aim Freely, which is the mouse's.
struct Control {
    const char *context;
    const char *id;
    const char *label;
    uint32_t key;
    std::vector<std::string> bindings;
};

const std::vector<Control> &controls() {
    static const std::vector<Control> kControls = {
        {kPlay, "putt", "Putt", key::kSpace, {"key:Space", "mouse:left"}},
        {kPlay, "aimleft", "Aim Left", key::kLeft, {"key:LeftArrow", "axis:0-"}},
        {kPlay, "aimright", "Aim Right", key::kRight, {"key:RightArrow", "axis:0+"}},
        {kPlay, kAim, "Aim Freely", 0, {"motion:x"}},
        {kPlay, "tiltup", "Tilt Camera Up", key::kUp, {"key:UpArrow"}},
        {kPlay, "tiltdown", "Tilt Camera Down", key::kDown, {"key:DownArrow"}},
        {kPlay, "view", "Change View", 'v', {"key:V", "mouse:right", "axis:1+"}},
        {kPlay, "tee", "Change Tee Position", 'c', {"key:C"}},
        {kPlay, "scorecard", "Scorecard", key::kTab, {"key:Tab"}},
        {kPlay, "help", "Help", key::kF1, {"key:F1", "key:H"}},
        {kPlay, "menu", "Menu", key::kEscape, {"key:Escape"}},
        {kPlay, "previoushole", "Previous Hole (Practice)", ',', {"key:Comma"}},
        {kPlay, "nexthole", "Next Hole (Practice)", '.', {"key:Period"}},
        {kPlay, "restart", "Restart Hole", 'r', {"key:R"}},
        {kPlay, "quit", "Quit Game at Once", 'q', {"key:Q"}},
        {kMenus, "up", "Up", key::kUp, {"key:UpArrow"}},
        {kMenus, "down", "Down", key::kDown, {"key:DownArrow"}},
        {kMenus, "left", "Left", key::kLeft, {"key:LeftArrow"}},
        {kMenus, "right", "Right", key::kRight, {"key:RightArrow"}},
        {kMenus, "select", "Select", key::kReturn, {"key:Enter"}},
        {kMenus, "back", "Back", key::kEscape, {"key:Escape"}},
    };
    return kControls;
}

input::Action actionOf(const Control &control) {
    input::Action action{control.id, control.label, control.context, control.bindings};
    action.analogue = control.key == 0;
    action.exclusive = true;
    return action;
}

const char *nameOf(MouseButton button) {
    return button == MouseButton::kLeft ? "mouse:left" : button == MouseButton::kRight ? "mouse:right" : "mouse:middle";
}

} // namespace

std::vector<input::Action> controlActions() {
    std::vector<input::Action> out;
    for (const Control &control : controls())
        out.push_back(actionOf(control));
    return out;
}

void Controls::configure(const std::map<std::string, std::string> &settings) {
    _contexts.clear();
    std::vector<input::Action> bound;
    std::map<std::string, std::string> values;
    const auto bind = [&](input::Action action, const std::string &id, const std::vector<std::string> &tokens) {
        action.id = id;
        values[input::bindingKey(action)] = input::encodeBindings(tokens);
        bound.push_back(std::move(action));
    };
    for (const Control &control : controls()) {
        const input::Action action = actionOf(control);
        const auto it = settings.find(input::bindingKey(action));
        if (it == settings.end())
            continue;
        std::vector<std::string> tokens = input::bindings(it->second);
        std::erase_if(tokens, [](const std::string &token) { return !input::validBinding(token); });
        if (tokens == control.bindings)
            continue;
        Context &context = _contexts[control.context];
        context.taken.insert(context.taken.end(), control.bindings.begin(), control.bindings.end());
        context.taken.insert(context.taken.end(), tokens.begin(), tokens.end());
        if (!action.analogue) {
            context.keys[control.id] = control.key;
            bind(action, control.id, tokens);
            continue;
        }
        context.aim = true;
        const auto stick = std::stable_partition(tokens.begin(), tokens.end(),
                                                 [](const std::string &token) { return token.starts_with("motion:"); });
        bind(action, kAimByMouse, {tokens.begin(), stick});
        bind(action, kAimByStick, {stick, tokens.end()});
    }
    _resolver.configure(bound, values);
    _resolver.setContext(_context);
}

const Controls::Context *Controls::current() const {
    const auto it = _contexts.find(_context);
    return it == _contexts.end() ? nullptr : &it->second;
}

void Controls::setPlaying(bool playing) {
    const char *context = playing ? kPlay : kMenus;
    if (_context == context)
        return;
    letGo();
    _context = context;
    _resolver.setContext(_context);
}

void Controls::letGo() {
    if (const Context *context = current())
        for (const std::string &id : _held)
            _due.push_back({context->keys.at(id), false});
    _held.clear();
    _armed = false;
}

bool Controls::taken(const Event &event) const {
    const Context *context = current();
    if (!context)
        return false;
    if (event.type == EventType::kMouseDown)
        return input::reservesNativeBinding(context->taken, nameOf(event.button), {});
    return input::reservesNativeKey(context->taken, event.key);
}

bool Controls::pass(Event &event) {
    if (!active())
        return true;
    if (event.type == EventType::kFocusLost || event.type == EventType::kFocusGained) {
        _focused = event.type == EventType::kFocusGained;
        _resolver.clear();
        letGo();
        return true;
    }
    // A key that repeats was held before the list changed, and isn't a press.
    if (!event.repeat)
        _resolver.event(event);
    // A release goes where its press went, whatever has changed since.
    switch (event.type) {
    case EventType::kKeyDown:
        if (taken(event))
            return false;
        _gameKeys.insert(event.key);
        return true;
    case EventType::kKeyUp:
        return _gameKeys.erase(event.key) != 0;
    case EventType::kMouseDown:
        if (taken(event))
            return false;
        _gameButtons.insert(event.button);
        return true;
    case EventType::kMouseUp:
        return _gameButtons.erase(event.button) != 0;
    case EventType::kMouseMove:
        if (const Context *context = current()) {
            event.moveX = input::unreservedMouseMotion(context->taken, 'x', event.moveX);
            event.moveY = input::unreservedMouseMotion(context->taken, 'y', event.moveY);
        }
        return true;
    default:
        return true;
    }
}

void Controls::mask(GamepadState &pad) const {
    // The joystick is only read on a hole, whichever list holds now.
    if (const auto it = _contexts.find(kPlay); it != _contexts.end())
        input::maskReservedController(pad, it->second.taken, {});
}

Controls::Frame Controls::frame() {
    Frame out;
    out.keys.swap(_due);
    const Context *context = current();
    if (context && _focused) {
        const auto down = [&](const std::string &id) { return _resolver.value(id) != 0; };
        if (!_armed)
            _armed = std::ranges::none_of(context->keys, [&](const auto &k) { return down(k.first); });
        for (const auto &[id, key] : context->keys) {
            const bool now = _armed && down(id);
            if (now == (_held.count(id) != 0))
                continue;
            out.keys.push_back({key, now});
            if (now)
                _held.insert(id);
            else
                _held.erase(id);
        }
        if (context->aim) {
            const float stick = _resolver.value(kAimByStick);
            out.aim = _resolver.value(kAimByMouse) + (std::abs(stick) < kStickStill ? 0.0f : stick * kStickSpeed);
        }
    }
    _resolver.beginFrame();
    return out;
}

} // namespace reluva::lithtech

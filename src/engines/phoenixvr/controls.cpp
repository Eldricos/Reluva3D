// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/controls.h"

#include <algorithm>
#include <cmath>

namespace reluva::phoenixvr {

namespace {

const char *const kContext = "play";

// A stick held right over moves the pointer this far a second, in the mouse's units: across the
// screen's 640 in under a second and a half.
constexpr float kStickSpeed = 480;

// A stick's slack at rest, below which it doesn't move the pointer.
constexpr float kDeadZone = 0.1f;

// The digital actions, in Controls::Digital's order.
const char *const kDigitalIds[] = {"click", "right_click", "escape", "space", "jump_a", "jump_s"};

// The key each digital action from kEscape on gives the game (0x43e290 keeps them by their key code).
const uint32_t kDigitalKeys[] = {0, 0, key::kEscape, key::kSpace, 'a', 's'};

} // namespace

std::vector<input::Action> playActions() {
    // Either button clicks (0x437dc0); the right one also undoes a griddlers cell. Esc and the space bar
    // skip a movie (0x43c97c); the scripts tie A and S to warps with Set_Jump_Key.
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+"}, true},
            {"click", "Click", kContext, {"mouse:left", "pad:GamepadFaceDown"}},
            {"right_click", "Right Click", kContext, {"mouse:right", "pad:GamepadFaceRight"}},
            {"escape", "Skip Movie (Esc)", kContext, {"key:Escape", "pad:GamepadStart"}},
            {"space", "Skip Movie (Space)", kContext, {"key:Space"}},
            {"jump_a", "Skip Level 2's Slider (A)", kContext, {"key:A"}},
            {"jump_s", "Level 4's Jump Key (S)", kContext, {"key:S"}}};
}

Controls::Controls(const std::map<std::string, std::string> &settings) {
    const std::vector<input::Action> actions = playActions();
    // A key or button any action takes, as bound now, no longer reaches the game as itself.
    for (const input::Action &action : actions) {
        const auto it = settings.find("binding." + action.context + "." + action.id);
        const std::vector<std::string> tokens =
            it != settings.end() ? input::bindings(it->second) : action.defaultBindings;
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
}

void Controls::event(const Event &ev) {
    _resolver.event(ev);
    if ((ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp) &&
        !input::reservesNativeKey(_reserved, ev.key))
        _keys.emplace_back(ev.key, ev.type == EventType::kKeyDown);
    if (ev.type == EventType::kMouseMove) {
        _moveX += input::unreservedMouseMotion(_reserved, 'x', ev.moveX);
        _moveY += input::unreservedMouseMotion(_reserved, 'y', ev.moveY);
    }
    sample();
}

void Controls::step(const std::array<const GamepadState *, 2> &pads, float seconds) {
    for (int player = 0; player < 2; player++)
        _resolver.controller(player, pads[size_t(player)]);
    sample();
    const auto amount = [&](const char *id) {
        const float v = std::min(std::abs(_resolver.value(id)), 1.0f);
        return v < kDeadZone ? 0.0f : v;
    };
    _moveX += kStickSpeed * seconds * (amount("pointer_right") - amount("pointer_left"));
    _moveY += kStickSpeed * seconds * (amount("pointer_down") - amount("pointer_up"));
    // The mouse's movement and the wheel are a step's alone.
    _resolver.beginFrame();
    sample();
}

void Controls::sample() {
    for (int d = 0; d < kDigitals; d++) {
        const bool held = _resolver.value(kDigitalIds[d]) != 0;
        if (held == _held[size_t(d)])
            continue;
        _held[size_t(d)] = held;
        if (d == kLeft || d == kRight) {
            if (held)
                _pressed[size_t(d)] = true;
            continue;
        }
        _keys.emplace_back(kDigitalKeys[d], held);
        if (held && (d == kEscape || d == kSpace))
            _skip = true;
    }
}

std::pair<int, int> Controls::takeMove() {
    const float dx = std::trunc(_moveX);
    const float dy = std::trunc(_moveY);
    _moveX -= dx;
    _moveY -= dy;
    return {int(dx), int(dy)};
}

bool Controls::takePressed(bool rightButton) {
    const bool pressed = _pressed[rightButton ? 1 : 0];
    _pressed[rightButton ? 1 : 0] = false;
    return pressed;
}

std::vector<std::pair<uint32_t, bool>> Controls::takeKeys() {
    std::vector<std::pair<uint32_t, bool>> keys;
    keys.swap(_keys);
    return keys;
}

bool Controls::takeSkip() {
    const bool skip = _skip;
    _skip = false;
    return skip;
}

} // namespace reluva::phoenixvr

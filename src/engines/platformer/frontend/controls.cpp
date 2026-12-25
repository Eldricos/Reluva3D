// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/frontend/controls.h"

namespace reluva::platformer {

namespace {

constexpr const char *kPlay = "play";
constexpr const char *kMenu = "menu";
// A menu key held repeats after this long, then this often.
constexpr uint64_t kRepeatAfter = 400;
constexpr uint64_t kRepeatEvery = 110;

const char *const kMenuIds[size_t(MenuKey::kCount)] = {"menu_up",    "menu_down", "menu_left",
                                                       "menu_right", "accept",    "back"};

} // namespace

std::vector<input::Action> controlActions() {
    // The keys are those of the genre's games on a PC: arrows, Ctrl, Alt and Space.
    return {
        {"left", "Walk Left", kPlay, {"key:LeftArrow", "pad:GamepadDpadLeft", "axis:0-"}},
        {"right", "Walk Right", kPlay, {"key:RightArrow", "pad:GamepadDpadRight", "axis:0+"}},
        {"up", "Look Up and Use", kPlay, {"key:UpArrow", "pad:GamepadDpadUp", "axis:1-"}},
        {"down", "Look Down", kPlay, {"key:DownArrow", "pad:GamepadDpadDown", "axis:1+"}},
        {"jump", "Jump", kPlay, {"key:LeftCtrl", "key:Z", "pad:GamepadFaceDown"}},
        {"pogo", "Pogo Stick", kPlay, {"key:LeftAlt", "key:X", "pad:GamepadFaceRight"}},
        {"shoot", "Shoot", kPlay, {"key:Space", "key:C", "pad:GamepadFaceLeft"}},
        {"status", "Status Window", kPlay, {"key:Enter", "pad:GamepadFaceUp"}},
        {"menu", "Main Menu", kPlay, {"key:Escape", "pad:GamepadStart"}},
        {"menu_up", "Up", kMenu, {"key:UpArrow", "pad:GamepadDpadUp", "axis:1-"}},
        {"menu_down", "Down", kMenu, {"key:DownArrow", "pad:GamepadDpadDown", "axis:1+"}},
        {"menu_left", "Left", kMenu, {"key:LeftArrow", "pad:GamepadDpadLeft", "axis:0-"}},
        {"menu_right", "Right", kMenu, {"key:RightArrow", "pad:GamepadDpadRight", "axis:0+"}},
        {"accept", "Choose", kMenu, {"key:Enter", "key:KeypadEnter", "key:Space", "pad:GamepadFaceDown"}},
        {"back", "Back", kMenu, {"key:Escape", "pad:GamepadFaceRight", "pad:GamepadStart"}},
    };
}

void ControlInput::configure(const std::map<std::string, std::string> &settings) {
    _resolver.configure(controlActions(), settings);
    _resolver.setContext(kMenu);
    _playing = false;
}

void ControlInput::setPlaying(bool playing) {
    if (playing == _playing)
        return;
    _playing = playing;
    _resolver.setContext(playing ? kPlay : kMenu);
    clear();
}

void ControlInput::clear() {
    _resolver.clear();
    // Held till let go, so that the key that changed the screen does nothing more.
    for (size_t i = 0; i < size_t(MenuKey::kCount); ++i) {
        _held[i] = true;
        _pressed[i] = false;
    }
    _statusWas = _menuWas = true;
    _statusPressed = _menuPressed = false;
    _any = _anyEvent = false;
}

void ControlInput::event(const Event &event) {
    _resolver.event(event);
    if ((event.type == EventType::kKeyDown && !event.repeat) || event.type == EventType::kMouseDown ||
        event.type == EventType::kJoyButtonDown)
        _anyEvent = true;
}

void ControlInput::frame(System &sys, uint64_t millis) {
    GamepadState pad;
    _resolver.controller(0, sys.readGamepad(0, pad) ? &pad : nullptr);
    _any = _anyEvent;
    _anyEvent = false;
    if (_playing) {
        const bool status = _resolver.value("status") > .5f;
        const bool menu = _resolver.value("menu") > .5f;
        _statusPressed = status && !_statusWas;
        _menuPressed = menu && !_menuWas;
        _statusWas = status;
        _menuWas = menu;
        for (bool &p : _pressed)
            p = false;
    } else {
        for (size_t i = 0; i < size_t(MenuKey::kCount); ++i) {
            const bool held = _resolver.value(kMenuIds[i]) > .5f;
            _pressed[i] = false;
            if (held && !_held[i]) {
                _pressed[i] = true;
                _repeatAt[i] = millis + kRepeatAfter;
                _any = true;
            } else if (held && millis >= _repeatAt[i] && i < size_t(MenuKey::kAccept)) {
                _pressed[i] = true;
                _repeatAt[i] = millis + kRepeatEvery;
            }
            _held[i] = held;
        }
    }
    _resolver.beginFrame();
}

Controls ControlInput::controls() const {
    Controls c;
    if (!_playing)
        return c;
    c.left = _resolver.value("left") > .5f;
    c.right = _resolver.value("right") > .5f;
    c.up = _resolver.value("up") > .5f;
    c.down = _resolver.value("down") > .5f;
    c.jump = _resolver.value("jump") > .5f;
    c.pogo = _resolver.value("pogo") > .5f;
    c.shoot = _resolver.value("shoot") > .5f;
    return c;
}

} // namespace reluva::platformer

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/controls.h"

#include "engines/tilepuzzle/game/world.h"

namespace reluva::tilepuzzle {

namespace {

constexpr const char *kContext = "game";
constexpr const char *kWays[] = {"up", "right", "down", "left"}; // in Direction's order
constexpr int kFirstRepeat = kTicksPerSecond * 2 / 5;
constexpr int kNextRepeat = kTicksPerSecond / 12;

} // namespace

std::vector<input::Action> gameActions() {
    return {
        {"up", "Move Up", kContext, {"key:UpArrow", "key:W", "pad:GamepadDpadUp", "axis:1-"}},
        {"down", "Move Down", kContext, {"key:DownArrow", "key:S", "pad:GamepadDpadDown", "axis:1+"}},
        {"left", "Move Left", kContext, {"key:LeftArrow", "key:A", "pad:GamepadDpadLeft", "axis:0-"}},
        {"right", "Move Right", kContext, {"key:RightArrow", "key:D", "pad:GamepadDpadRight", "axis:0+"}},
        {"select", "Select", kContext, {"key:Enter", "key:Space", "pad:GamepadFaceDown"}},
        {"rewind", "Rewind", kContext, {"key:Backspace", "key:Z", "pad:GamepadL1"}},
        {"map", "Level Map", kContext, {"key:M", "key:Tab", "pad:GamepadBack"}},
        {"restart", "Restart Level", kContext, {"key:R", "pad:GamepadFaceUp"}},
        {"menu", "Menu or Back", kContext, {"key:Escape", "pad:GamepadStart"}},
    };
}

bool Controls::Repeat::update(bool pressed, bool held, int ticks) {
    if (pressed) {
        _until = kFirstRepeat;
        return true;
    }
    if (!held || (_until -= ticks) > 0)
        return false;
    _until = kNextRepeat;
    return true;
}

Controls::Controls(const std::map<std::string, std::string> &settings) : _actions(gameActions()) {
    _resolver.configure(_actions, settings);
    _resolver.setContext(kContext);
    _edges.rearmIfNeutral();
}

void Controls::beginFrame() {
    _resolver.beginFrame();
    _pressed.clear();
}

void Controls::event(const Event &event) {
    _resolver.event(event);
    // After each event, not once a frame: a quick tap can begin and end within one.
    _pressed.merge(_edges.observe(_resolver, _actions));
}

void Controls::endFrame(System &sys, int ticks) {
    GamepadState pad;
    _resolver.controller(0, sys.readGamepad(pad) ? &pad : nullptr);
    _pressed.merge(_edges.observe(_resolver, _actions));
    _edges.rearmIfNeutral();

    _pressedWay = Direction::kNone;
    for (Direction d : kDirections)
        if (_pressed.count(kWays[size_t(d)]))
            _pressedWay = d;
    if (_pressedWay != Direction::kNone) {
        _held = _pressedWay;
    } else if (_held == Direction::kNone || _resolver.value(kWays[size_t(_held)]) == 0) {
        _held = Direction::kNone;
        for (Direction d : kDirections)
            if (_resolver.value(kWays[size_t(d)]) != 0)
                _held = d;
    }

    _repeated =
        _repeatWay.update(_pressedWay != Direction::kNone, _held != Direction::kNone, ticks) ? _held : Direction::kNone;
    _rewind = _repeatRewind.update(_pressed.count("rewind") != 0, _resolver.value("rewind") != 0, ticks);
}

} // namespace reluva::tilepuzzle

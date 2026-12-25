// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/controls.h"

#include "engines/paganitzu/game/rules.h"

#include <array>
#include <utility>

namespace reluva::paganitzu {

namespace {

const char *const kPlay = "play";
const char *const kMenu = "menu";

const char *idOf(Command command) {
    switch (command) {
    case Command::kMenu:
        return "menu";
    case Command::kPause:
        return "pause";
    case Command::kGiveUp:
        return "give_up";
    case Command::kStartAgain:
        return "start_again";
    case Command::kUp:
        return "menu_up";
    case Command::kDown:
        return "menu_down";
    case Command::kOther:
        return "menu_other";
    case Command::kSelect:
        return "select";
    case Command::kBack:
        return "back";
    }
    return "";
}

// The program looks at them in this order (0x29cb).
constexpr std::array<std::pair<const char *, int>, 4> kSteps{
    {{"up", kStepUp}, {"down", kStepDown}, {"right", kStepRight}, {"left", kStepLeft}}};

} // namespace

std::vector<input::Action> playActions() {
    return {{"up", "Up", kPlay, {"key:UpArrow", "pad:GamepadDpadUp", "axis:1-"}},
            {"down", "Down", kPlay, {"key:DownArrow", "pad:GamepadDpadDown", "axis:1+"}},
            {"left", "Left", kPlay, {"key:LeftArrow", "pad:GamepadDpadLeft", "axis:0-"}},
            {"right", "Right", kPlay, {"key:RightArrow", "pad:GamepadDpadRight", "axis:0+"}},
            {"menu", "Game Menu", kPlay, {"key:F1", "key:Escape", "pad:GamepadStart"}},
            {"pause", "Pause", kPlay, {"key:P", "pad:GamepadBack"}},
            {"give_up", "Give Up a Life and Start the Room Again", kPlay, {"key:F6", "pad:GamepadFaceUp"}},
            {"start_again", "Start the Room Again Once Dead", kPlay, {"key:Enter", "key:Space", "pad:GamepadFaceDown"}},
            {"menu_up", "Menu Up", kMenu, {"key:UpArrow", "pad:GamepadDpadUp", "axis:1-"}},
            {"menu_down", "Menu Down", kMenu, {"key:DownArrow", "pad:GamepadDpadDown", "axis:1+"}},
            {"menu_other", "The Other Answer", kMenu, {"key:Tab"}},
            {"select", "Select, or Close a Message", kMenu, {"key:Enter", "key:Space", "pad:GamepadFaceDown"}},
            {"back", "Go Back, or Close a Message", kMenu, {"key:Escape", "pad:GamepadFaceRight"}}};
}

Controls::Controls(const std::map<std::string, std::string> &settings) : _actions(playActions()) {
    _resolver.configure(_actions, settings);
    setInBox(false);
}

void Controls::event(const Event &event) {
    _isSettled = false;
    _resolver.event(event);
    const bool repeats = event.type == EventType::kKeyDown && event.repeat;
    if (event.type == EventType::kFocusLost)
        _keys.clear();
    if (event.type == EventType::kKeyUp)
        _keys.erase(event.key);
    if (event.type == EventType::kKeyDown) {
        _keys.insert(event.key);
        if (event.key >= '0' && event.key <= '9' && !repeats)
            _digits.push_back(int(event.key - '0'));
        else if (event.key >= key::kKp0 && event.key <= key::kKp0 + 9 && !repeats)
            _digits.push_back(int(event.key - key::kKp0));
    }
    // One held since before a box opened or closed is held there too, but not pressed again.
    sample(!repeats);
}

void Controls::controller(const GamepadState *state) {
    // Asked far more often than a key is pressed.
    if (!state && _isSettled)
        return;
    _resolver.controller(0, state);
    sample(true);
    _resolver.beginFrame();
    _isSettled = !state;
}

void Controls::sample(bool remember) {
    const std::set<std::string> pressed = _edges.observe(_resolver, _actions);
    if (remember)
        _pressed.insert(pressed.begin(), pressed.end());
    _edges.rearmIfNeutral();
}

void Controls::setInBox(bool on) {
    _isSettled = false;
    _resolver.setContext(on ? kMenu : kPlay);
    _edges.clear();
    forget();
}

int Controls::step() const {
    for (const auto &[id, step] : kSteps)
        if (_resolver.value(id) != 0)
            return step;
    return 0;
}

bool Controls::isHeld(Command command) const {
    return _resolver.value(idOf(command)) != 0;
}

bool Controls::take(Command command) {
    return _pressed.erase(idOf(command)) != 0;
}

void Controls::forget() {
    _pressed.clear();
    _digits.clear();
}

bool Controls::codeKeysHeld() const {
    return (_keys.contains(key::kLCtrl) || _keys.contains(key::kRCtrl)) && _keys.contains('a') && _keys.contains('l');
}

std::optional<int> Controls::takeDigit() {
    if (_digits.empty())
        return std::nullopt;
    const int digit = _digits.front();
    _digits.pop_front();
    return digit;
}

} // namespace reluva::paganitzu

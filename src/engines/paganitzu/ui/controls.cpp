// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/controls.h"

#include "engines/paganitzu/game/part_state.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <string_view>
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
    case Command::kUseThing:
        return "amulet";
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

// The program looks at them in these orders, the keyboard's (0x29cb) and the joystick's (0x2a2d).
constexpr std::array<std::pair<const char *, int>, 4> kKeySteps{
    {{"up", kStepUp}, {"down", kStepDown}, {"right", kStepRight}, {"left", kStepLeft}}};
constexpr std::array<std::pair<const char *, int>, 4> kJoystickSteps{
    {{"left", kStepLeft}, {"right", kStepRight}, {"up", kStepUp}, {"down", kStepDown}}};

// How far a stick has to go from its middle to count: 20 of the 100 or so that BASIC gives half its way (0x59c3 in the title).
constexpr float kStickMiddle = 0.2F;

} // namespace

std::vector<input::Action> playActions(int part) {
    std::vector<input::Action> actions{
        {"up", "Up", kPlay, {"key:UpArrow", "pad:GamepadDpadUp", "axis:1-"}},
        {"down", "Down", kPlay, {"key:DownArrow", "pad:GamepadDpadDown", "axis:1+"}},
        {"left", "Left", kPlay, {"key:LeftArrow", "pad:GamepadDpadLeft", "axis:0-"}},
        {"right", "Right", kPlay, {"key:RightArrow", "pad:GamepadDpadRight", "axis:0+"}},
        {"menu", "Game Menu", kPlay, {"key:F1", "key:Escape", "pad:GamepadStart", "pad:GamepadFaceRight"}},
        {"pause", "Pause", kPlay, {"key:P", "pad:GamepadBack"}},
        {"give_up", "Give Up a Life and Start the Room Again", kPlay, {"key:F6", "pad:GamepadFaceUp"}},
        {"start_again", "Start the Room Again Once Dead", kPlay, {"key:Enter", "key:Space", "pad:GamepadFaceDown"}},
        {"menu_up", "Menu Up", kMenu, {"key:UpArrow", "pad:GamepadDpadUp", "axis:1-"}},
        {"menu_down", "Menu Down", kMenu, {"key:DownArrow", "pad:GamepadDpadDown", "axis:1+"}},
        {"menu_other", "The Other Answer", kMenu, {"key:Tab"}},
        {"select", "Select, or Close a Message", kMenu, {"key:Enter", "key:Space", "pad:GamepadFaceDown"}},
        {"back", "Go Back, or Close a Message", kMenu, {"key:Escape", "pad:GamepadFaceRight"}}};
    if (part == 2) {
        const auto startAgain = std::ranges::find(actions, "start_again", &input::Action::id);
        startAgain->conflictGroup = "once alive, once dead"; // as in the original
        input::Action amulet = *startAgain;
        amulet.id = "amulet";
        amulet.label = "Put Down an Amulet";
        actions.insert(startAgain, std::move(amulet));
    }
    return actions;
}

Controls::Controls(int part, const std::map<std::string, std::string> &settings) : _actions(playActions(part)) {
    _resolver.configure(_actions, settings);
    setInBox(false);
}

void Controls::event(const Event &event) {
    if (_isTyping && event.type == EventType::kKeyDown) {
        typeKey(event);
        return;
    }
    if (event.type == EventType::kTextInput) {
        for (const char character : std::string_view(event.text))
            _characters.push_back(character);
        return;
    }
    _isSettled = false;
    _resolver.event(event);
    const bool repeats = event.type == EventType::kKeyDown && event.repeat;
    if (event.type == EventType::kFocusLost)
        _keys.clear();
    if (event.type == EventType::kKeyUp)
        _keys.erase(event.key);
    if (event.type == EventType::kKeyDown) {
        _keys.insert(event.key);
        // Shift, Ctrl and Alt alone aren't keys to BASIC's INKEY$.
        if (!repeats && (event.key < key::kLShift || event.key > key::kRAlt))
            _anyKeyPressed = true;
        if (event.key >= '0' && event.key <= '9' && !repeats)
            _digits.push_back(int(event.key - '0'));
        else if (event.key >= key::kKp0 && event.key <= key::kKp0 + 9 && !repeats)
            _digits.push_back(int(event.key - key::kKp0));
    }
    // One held since before a box opened or closed is held there too, but not pressed again.
    sample(!repeats);
}

void Controls::typeKey(const Event &event) {
    if ((event.key == key::kReturn || event.key == key::kKpEnter) && !event.repeat)
        _characters.push_back('\r');
    else if (event.key == key::kEscape)
        _characters.push_back('\x1b');
    else if (event.key == key::kBackspace)
        _characters.push_back('\b');
}

void Controls::controller(const GamepadState *state) {
    // Asked far more often than a key is pressed.
    if (!state && _isSettled)
        return;
    if (state) {
        GamepadState steady = *state;
        for (float &axis : steady.axes)
            axis = std::abs(axis) < kStickMiddle ? 0 : axis;
        _resolver.controller(0, &steady);
    } else {
        _resolver.controller(0, nullptr);
    }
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

void Controls::setTyping(bool on) {
    _isTyping = on;
    setInBox(true);
}

int Controls::step() const {
    for (const auto &[id, step] : _keys.empty() ? kJoystickSteps : kKeySteps)
        if (_resolver.value(id) != 0)
            return step;
    return 0;
}

bool Controls::isHeld(Command command) const {
    return _resolver.value(idOf(command)) != 0;
}

bool Controls::take(Command command) {
    if (_pressed.erase(idOf(command)) == 0)
        return false;
    _anyKeyPressed = false; // or its key would turn the next page too
    return true;
}

bool Controls::takeAnyKey() {
    if (!take(Command::kSelect) && !_anyKeyPressed)
        return false;
    forget();
    return true;
}

void Controls::forget() {
    _pressed.clear();
    _anyKeyPressed = false;
    _digits.clear();
    _characters.clear();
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

std::optional<char> Controls::takeCharacter() {
    if (_characters.empty())
        return std::nullopt;
    const char character = _characters.front();
    _characters.pop_front();
    return character;
}

} // namespace reluva::paganitzu

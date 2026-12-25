// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/controls.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <string>
#include <utility>

namespace reluva::noid {

namespace {

constexpr const char *kKeysContext = "keys";
constexpr const char *kJoystickContext = "joystick";

// The game's keys (0525:00eb), the keypad's as they are without Num Lock.
// A controller has the rest of what's needed beside the joystick's own.
struct KeyAction {
    Command command;
    const char *id;
    const char *label;
    const char *bindings; // as input::bindings reads them
};
constexpr KeyAction kKeyActions[] = {
    {Command::kLeft, "left", "Speed Up Left", "key:LeftArrow;key:Keypad4"},
    {Command::kRight, "right", "Speed Up Right", "key:RightArrow;key:Keypad6"},
    {Command::kUp, "up", "Stairs Up, or Jump", "key:UpArrow;key:Keypad8"},
    {Command::kDown, "down", "Stairs Down, or Roll", "key:DownArrow;key:Keypad2"},
    {Command::kJump, "jump", "Jump", "key:Space"},
    {Command::kJumpLeft, "jump_left", "Jump Left", "key:Home;key:Keypad7"},
    {Command::kJumpRight, "jump_right", "Jump Right", "key:PageUp;key:Keypad9"},
    {Command::kRoll, "roll", "Roll", "key:Insert;key:Keypad0;pad:GamepadFaceLeft"},
    {Command::kRollLeft, "roll_left", "Roll Left", "key:End;key:Keypad1"},
    {Command::kRollRight, "roll_right", "Roll Right", "key:PageDown;key:Keypad3"},
    {Command::kUse, "use", "Use Door or Phone", "key:Enter;key:KeypadEnter;key:A"},
    {Command::kAvoider, "avoider", "Use Noid Avoider",
     "key:R;key:Minus;key:Equal;key:Shift+Equal;key:KeypadSubtract;key:KeypadAdd;pad:GamepadFaceUp"},
    {Command::kHelp, "help", "Help", "key:F1;pad:GamepadBack"},
    {Command::kPause, "pause", "Pause", "key:Escape;pad:GamepadStart"},
    {Command::kMusic, "music", "Music On or Off", "key:F3"},
    {Command::kTones, "tones", "Tones On or Off", "key:F4"},
    {Command::kClipTunes, "clip_tunes", "Clipped Tunes On or Off", "key:F5"},
    {Command::kSamples, "samples", "Effects and Laughs On or Off", "key:F6"},
    {Command::kAllSound, "all_sound", "All Sound On or Off", "key:F9;key:S;key:Ctrl+S"},
    {Command::kQuit, "quit", "Quit", "key:Alt+X"},
};

constexpr const char *kStickLeft = "stick_left";
constexpr const char *kStickRight = "stick_right";
constexpr const char *kStickUp = "stick_up";
constexpr const char *kStickDown = "stick_down";
constexpr const char *kButtons[] = {"button_1", "button_2"};

// What the program does with them once it's started with SYZYGY (0525:039f, 0525:03c9, 0525:03d9).
Command cheatOf(uint32_t key, uint16_t mods) {
    if (!(mods & keymod::kAlt))
        return Command::kOther;
    return key == 'k'   ? Command::kMoreKeys
           : key == 'n' ? Command::kMoreAvoiders
           : key == 'm' ? Command::kMorePizzas
                        : Command::kOther;
}

} // namespace

std::vector<input::Action> controlActions() {
    std::vector<input::Action> actions;
    for (const KeyAction &a : kKeyActions)
        actions.push_back({a.id, a.label, kKeysContext, input::bindings(a.bindings)});
    const auto stick = [&](const char *id, const char *label, const char *axis, const char *button) {
        actions.push_back({id, label, kJoystickContext, {axis, button}, true});
    };
    stick(kStickLeft, "Stick Left", "axis:0-", "pad:GamepadDpadLeft");
    stick(kStickRight, "Stick Right", "axis:0+", "pad:GamepadDpadRight");
    stick(kStickUp, "Stick Up", "axis:1-", "pad:GamepadDpadUp");
    stick(kStickDown, "Stick Down", "axis:1+", "pad:GamepadDpadDown");
    actions.push_back({kButtons[0], "Button 1 (Jump or Roll)", kJoystickContext, {"pad:GamepadFaceDown"}});
    actions.push_back({kButtons[1], "Button 2 (Door or Phone)", kJoystickContext, {"pad:GamepadFaceRight"}});
    // Both groups work at once, so an input can't be in each for another thing.
    for (input::Action &action : actions)
        action.conflictContext = "play";
    return actions;
}

Controls::Controls(const std::map<std::string, std::string> &settings, bool cheats)
    : _cheats(cheats), _down(std::size(kKeyActions)) {
    const std::vector<input::Action> actions = controlActions();
    _keys.configure(actions, settings);
    _keys.setContext(kKeysContext);
    _joystick.configure(actions, settings);
    _joystick.setContext(kJoystickContext);
}

// Takes note of what's down, and gives what wasn't the last time, pressed by
// that key if it's one. Without `pressing`, nobody pressed it.
std::vector<KeyPress> Controls::look(uint32_t key, bool pressing) {
    std::vector<KeyPress> presses;
    const std::set<std::string> keys = _keys.held();
    for (size_t i = 0; i < _down.size(); ++i) {
        const bool down = keys.contains(kKeyActions[i].id);
        if (down && !_down[i] && pressing) {
            presses.push_back({key, kKeyActions[i].command});
            _last = presses.back();
            _lastAction = i;
        } else if (!down && _lastAction == i) {
            _last.reset();
            _lastAction.reset();
        }
        _down[i] = down;
    }
    for (size_t i = 0; i < _buttons.size(); ++i) {
        const bool down = _joystick.value(kButtons[i]) != 0;
        if (down && !_buttons[i] && pressing) {
            _tapped[i] = true;
            // A screen that waits for a key takes a button too (0525:0d47).
            if (presses.empty())
                presses.push_back({key, Command::kOther});
        }
        _buttons[i] = down;
    }
    return presses;
}

std::vector<KeyPress> Controls::event(const Event &event) {
    _keys.event(event);
    _joystick.event(event);
    if (event.type == EventType::kFocusLost) {
        release();
        return {};
    }
    if (event.type == EventType::kKeyUp) {
        // Without Shift, a key that's still down may count again.
        look(event.key, false);
        if (_last && !_lastAction && _last->key == event.key)
            _last.reset();
        return {};
    }
    const bool pressed = event.type == EventType::kKeyDown && !event.repeat;
    std::vector<KeyPress> presses = look(pressed ? event.key : key::kUnknown);
    if (event.type == EventType::kMouseWheel) {
        _keys.clearWheel(); // it's never held
        look(key::kUnknown, false);
    }
    // The program is given no sign of a Shift, Ctrl or Alt by itself.
    if (pressed && presses.empty() && (event.key < key::kLShift || event.key > key::kRAlt)) {
        _last = {event.key, _cheats ? cheatOf(event.key, event.mods) : Command::kOther};
        _lastAction.reset();
        presses.push_back(*_last);
    }
    return presses;
}

std::vector<KeyPress> Controls::controllers(const std::array<const GamepadState *, 2> &pads) {
    for (size_t i = 0; i < pads.size(); ++i) {
        _keys.controller(int(i), pads[i]);
        _joystick.controller(int(i), pads[i]);
    }
    // A button held since before the game wasn't pressed in it.
    std::vector<KeyPress> presses = look(key::kUnknown, std::exchange(_sampled, true));
    // The mouse's movement counts until now.
    _keys.beginFrame();
    return presses;
}

Stick Controls::stick() {
    const auto way = [&](const char *less, const char *more) {
        return std::clamp(_joystick.value(more), 0.0f, 1.0f) - std::clamp(_joystick.value(less), 0.0f, 1.0f);
    };
    const Stick stick{way(kStickLeft, kStickRight), way(kStickUp, kStickDown), _buttons[0] || _tapped[0],
                      _buttons[1] || _tapped[1]};
    dropButtons();
    // The wheel and the mouse push the stick for a frame.
    _joystick.beginFrame();
    return stick;
}

void Controls::release() {
    std::fill(_down.begin(), _down.end(), false);
    _buttons = _tapped = {};
    _sampled = false;
    _last.reset();
    _lastAction.reset();
}

} // namespace reluva::noid

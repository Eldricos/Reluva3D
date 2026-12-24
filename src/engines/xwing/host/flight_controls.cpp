// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/host/flight_controls.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::xwing {

namespace {

// What a command is given to the game as.
enum class Kind {
    kKey, // the game's key for it, its first in the list
    // Joystick buttons 1 and 2, by the triggers FlightStick takes for them:
    // the game's keys for these don't stay held.
    kFire,
    kRoll,
    // The joystick's X and Y.
    kLeft,
    kRight,
    kForward,
    kBack,
    // Its rudder, or the game's key where the input isn't an axis.
    kRudderLeft,
    kRudderRight,
};

constexpr const char *kSteering = "steering";
constexpr const char *kWeapons = "weapons";
constexpr const char *kTargeting = "targeting";
constexpr const char *kWingmen = "wingmen";
constexpr const char *kViews = "views";

struct Command {
    const char *context;
    const char *id;
    const char *label;
    Kind kind;
    std::vector<std::string> inputs; // the game's own, as a new pilot has them
};

// The commands of the install's JOYSTICK.TXT, and the keypad's 1, 3 and 5,
// which it leaves out: held, the first two are the rudder (0x43248d), and
// the last looks ahead (0x4f3c9a). Escape, for the game's menu, stays its
// own.
const std::vector<Command> &commands() {
    static const std::vector<Command> kCommands = {
        {kSteering, "stick_left", "Stick Left", Kind::kLeft, {"axis:0-", "key:LeftArrow", "motion:x-"}},
        {kSteering, "stick_right", "Stick Right", Kind::kRight, {"axis:0+", "key:RightArrow", "motion:x+"}},
        {kSteering, "stick_forward", "Stick Forward", Kind::kForward, {"axis:1-", "key:UpArrow", "motion:y-"}},
        {kSteering, "stick_back", "Stick Back", Kind::kBack, {"axis:1+", "key:DownArrow", "motion:y+"}},
        {kSteering, "rudder_left", "Rudder Left", Kind::kRudderLeft, {"key:Keypad1", "axis:2-"}},
        {kSteering, "rudder_right", "Rudder Right", Kind::kRudderRight, {"key:Keypad3", "axis:2+"}},
        {kSteering,
         "roll",
         "Roll / Target Ship in Sights",
         Kind::kRoll,
         {"key:Alt+3", "mouse:right", "pad:GamepadFaceRight", "axis:4+"}},
        {kSteering, "throttle_full", "Full Throttle", Kind::kKey, {"key:Backspace", "pad:GamepadStart"}},
        {kSteering, "throttle_two_thirds", "Two-Thirds Throttle", Kind::kKey, {"key:RightBracket", "pad:GamepadR3"}},
        {kSteering, "throttle_third", "One-Third Throttle", Kind::kKey, {"key:LeftBracket", "pad:GamepadBack"}},
        {kSteering, "throttle_zero", "Zero Throttle", Kind::kKey, {"key:Backslash"}},
        {kSteering, "throttle_up", "Increase Throttle", Kind::kKey, {"key:Equal"}},
        {kSteering, "throttle_down", "Decrease Throttle", Kind::kKey, {"key:Minus"}},
        {kSteering, "match_speed", "Match Target's Speed", Kind::kKey, {"key:Enter", "pad:GamepadL3"}},
        {kSteering, "s_foils", "S-Foils", Kind::kKey, {"key:V"}},
        {kSteering, "dock", "Dock with Target", Kind::kKey, {"key:Shift+D"}},
        {kSteering, "pick_up", "Pick Up Target", Kind::kKey, {"key:Shift+P"}},
        {kSteering, "release", "Release Carried Object", Kind::kKey, {"key:Shift+R"}},
        {kSteering, "eject", "Eject", Kind::kKey, {"key:Alt+E"}},
        {kWeapons, "fire", "Fire", Kind::kFire, {"key:Alt+2", "mouse:left", "pad:GamepadFaceDown", "axis:5+"}},
        {kWeapons, "weapon", "Next Weapon", Kind::kKey, {"key:W"}},
        {kWeapons, "firing_mode", "Firing Mode", Kind::kKey, {"key:X"}},
        {kWeapons, "convergence", "Laser Convergence", Kind::kKey, {"key:Z"}},
        {kWeapons, "countermeasure", "Countermeasure", Kind::kKey, {"key:C"}},
        {kWeapons, "beam", "Beam Weapon", Kind::kKey, {"key:B"}},
        {kWeapons, "turret", "Pilot or Turret Position", Kind::kKey, {"key:G"}},
        {kWeapons, "turret_auto", "Turret Automatic Fire", Kind::kKey, {"key:F"}},
        {kWeapons, "shields", "Shield Settings", Kind::kKey, {"key:S"}},
        {kWeapons, "laser_recharge", "Laser Recharge Rate", Kind::kKey, {"key:F9"}},
        {kWeapons, "shield_recharge", "Shield Recharge Rate", Kind::kKey, {"key:F10"}},
        {kWeapons, "beam_recharge", "Beam Recharge Rate", Kind::kKey, {"key:F8"}},
        {kWeapons, "shields_to_lasers", "Shield Energy to Lasers", Kind::kKey, {"key:Semicolon", "key:Shift+F9"}},
        {kWeapons, "lasers_to_shields", "Laser Energy to Shields", Kind::kKey, {"key:Apostrophe", "key:Shift+F10"}},
        {kWeapons, "all_lasers_to_shields", "All Laser Energy to Shields", Kind::kKey, {"key:Shift+Apostrophe"}},
        {kWeapons, "power_1", "Power Preset 1", Kind::kKey, {"key:F11"}},
        {kWeapons, "power_2", "Power Preset 2", Kind::kKey, {"key:F12"}},
        {kWeapons, "save_power_1", "Save Power Preset 1", Kind::kKey, {"key:Shift+F11"}},
        {kWeapons, "save_power_2", "Save Power Preset 2", Kind::kKey, {"key:Shift+F12"}},
        {kTargeting, "next_target", "Next Target", Kind::kKey, {"key:T"}},
        {kTargeting, "previous_target", "Previous Target", Kind::kKey, {"key:Y"}},
        {kTargeting, "nearest_fighter", "Nearest Fighter", Kind::kKey, {"key:R", "pad:GamepadFaceLeft"}},
        {kTargeting, "targeting_you", "Fighters Targeting You", Kind::kKey, {"key:E", "pad:GamepadL1"}},
        {kTargeting, "nearest_warhead", "Nearest Incoming Warhead", Kind::kKey, {"key:I", "pad:GamepadR1"}},
        {kTargeting, "attacker", "Attacker of Target", Kind::kKey, {"key:A"}},
        {kTargeting, "nearest_objective", "Nearest Objective Craft", Kind::kKey, {"key:O"}},
        {kTargeting, "nearest_player", "Nearest Player Craft", Kind::kKey, {"key:P"}},
        {kTargeting, "newest", "Newest Craft", Kind::kKey, {"key:U"}},
        {kTargeting, "hyper_buoy", "Next Hyper Buoy", Kind::kKey, {"key:N"}},
        {kTargeting, "in_sights", "Target in Sights", Kind::kKey, {"key:Alt+1"}},
        {kTargeting, "next_friendly", "Next Friendly Craft", Kind::kKey, {"key:F1"}},
        {kTargeting, "previous_friendly", "Previous Friendly Craft", Kind::kKey, {"key:Shift+F1"}},
        {kTargeting, "next_neutral", "Next Neutral Craft", Kind::kKey, {"key:F2"}},
        {kTargeting, "previous_neutral", "Previous Neutral Craft", Kind::kKey, {"key:Shift+F2"}},
        {kTargeting, "next_enemy", "Next Enemy Craft", Kind::kKey, {"key:F3"}},
        {kTargeting, "previous_enemy", "Previous Enemy Craft", Kind::kKey, {"key:F4", "key:Shift+F3"}},
        {kTargeting, "preset_1", "Target Preset 1", Kind::kKey, {"key:F5"}},
        {kTargeting, "preset_2", "Target Preset 2", Kind::kKey, {"key:F6"}},
        {kTargeting, "preset_3", "Target Preset 3", Kind::kKey, {"key:F7"}},
        {kTargeting, "save_preset_1", "Save Target Preset 1", Kind::kKey, {"key:Shift+F5"}},
        {kTargeting, "save_preset_2", "Save Target Preset 2", Kind::kKey, {"key:Shift+F6"}},
        {kTargeting, "save_preset_3", "Save Target Preset 3", Kind::kKey, {"key:Shift+F7"}},
        {kTargeting, "next_component", "Target's Next Component", Kind::kKey, {"key:Comma"}},
        {kTargeting, "previous_component", "Target's Previous Component", Kind::kKey, {"key:Shift+Comma"}},
        {kWingmen, "command_screen", "Wingman Command Screen", Kind::kKey, {"key:Tab"}},
        {kWingmen, "command_1", "Command Screen Option 1", Kind::kKey, {"key:1"}},
        {kWingmen, "command_2", "Command Screen Option 2", Kind::kKey, {"key:2"}},
        {kWingmen, "command_3", "Command Screen Option 3", Kind::kKey, {"key:3"}},
        {kWingmen, "command_4", "Command Screen Option 4", Kind::kKey, {"key:4"}},
        {kWingmen, "command_5", "Command Screen Option 5", Kind::kKey, {"key:5"}},
        {kWingmen, "command_6", "Command Screen Option 6", Kind::kKey, {"key:6"}},
        {kWingmen, "command_7", "Command Screen Option 7", Kind::kKey, {"key:7"}},
        {kWingmen, "command_8", "Command Screen Option 8", Kind::kKey, {"key:8"}},
        {kWingmen, "command_9", "Command Screen Option 9", Kind::kKey, {"key:9"}},
        {kWingmen, "confirm", "Confirm Critical Order", Kind::kKey, {"key:Space"}},
        {kWingmen, "attack", "Attack My Target", Kind::kKey, {"key:Shift+A"}},
        {kWingmen, "ignore", "Ignore My Target", Kind::kKey, {"key:Shift+I"}},
        {kWingmen, "cover", "Cover Me", Kind::kKey, {"key:Shift+C"}},
        {kWingmen, "evade", "Evade", Kind::kKey, {"key:Shift+E"}},
        {kWingmen, "wait", "Wait", Kind::kKey, {"key:Shift+W"}},
        {kWingmen, "go", "Go Ahead", Kind::kKey, {"key:Shift+G"}},
        {kWingmen, "go_home", "Go Home", Kind::kKey, {"key:Shift+H"}},
        {kWingmen, "resupply", "Call Resupply Ship", Kind::kKey, {"key:Shift+B"}},
        {kWingmen, "reinforcements", "Call Reinforcements", Kind::kKey, {"key:Shift+S"}},
        {kWingmen, "jump_craft", "Jump to New Craft", Kind::kKey, {"key:J"}},
        {kWingmen, "taunt_1", "Taunt 1", Kind::kKey, {"key:Shift+1"}},
        {kWingmen, "taunt_2", "Taunt 2", Kind::kKey, {"key:Shift+2"}},
        {kWingmen, "taunt_3", "Taunt 3", Kind::kKey, {"key:Shift+3"}},
        {kWingmen, "taunt_4", "Taunt 4", Kind::kKey, {"key:Shift+4"}},
        {kViews, "look_up", "Look Up", Kind::kKey, {"key:Keypad8", "pad:GamepadDpadUp"}},
        {kViews, "look_down", "Look Down", Kind::kKey, {"key:Keypad2", "pad:GamepadDpadDown"}},
        {kViews, "look_left", "Look Left", Kind::kKey, {"key:Keypad4", "pad:GamepadDpadLeft"}},
        {kViews, "look_right", "Look Right", Kind::kKey, {"key:Keypad6", "pad:GamepadDpadRight"}},
        {kViews, "look_ahead", "Look Ahead", Kind::kKey, {"key:Keypad5"}},
        {kViews, "mouse_look", "Mouse Look", Kind::kKey, {"key:ScrollLock"}},
        {kViews, "padlock", "Padlock View", Kind::kKey, {"key:L", "pad:GamepadFaceUp"}},
        {kViews, "cockpit", "Cockpit", Kind::kKey, {"key:Period"}},
        {kViews, "external", "External Camera", Kind::kKey, {"key:KeypadDivide"}},
        {kViews, "external_move", "Move External Camera", Kind::kKey, {"key:KeypadMultiply"}},
        {kViews, "flyby", "Flyby Camera", Kind::kKey, {"key:Alt+J"}},
        {kViews, "missile_camera", "Missile Camera", Kind::kKey, {"key:Alt+N"}},
        {kViews, "target_camera", "Target Camera", Kind::kKey, {"key:Alt+U"}},
        {kViews, "map", "Map", Kind::kKey, {"key:M"}},
        {kViews, "left_display", "Left Display", Kind::kKey, {"key:Delete"}},
        {kViews, "right_display", "Right Display", Kind::kKey, {"key:PageDown"}},
        {kViews, "left_sensor", "Left Sensor and Shield Indicator", Kind::kKey, {"key:Insert"}},
        {kViews, "right_sensor", "Right Sensor and Beam Indicator", Kind::kKey, {"key:PageUp"}},
        {kViews, "target_display", "Target Display", Kind::kKey, {"key:End"}},
        {kViews, "clear_target_display", "Clear Target Display", Kind::kKey, {"key:Alt+C"}},
        {kViews, "centre_indicators", "Center Indicators", Kind::kKey, {"key:Home"}},
        {kViews, "messages", "System Messages", Kind::kKey, {"key:Alt+S"}},
        {kViews, "brightness", "Brightness", Kind::kKey, {"key:Alt+B"}},
        {kViews, "detail", "Graphics Detail", Kind::kKey, {"key:Alt+D"}},
        {kViews, "pause", "Pause", Kind::kKey, {"key:Alt+P"}},
        {kViews, "version", "Game Version", Kind::kKey, {"key:Alt+V"}},
        {kViews, "quit_mission", "Quit Mission", Kind::kKey, {"key:Q"}},
    };
    return kCommands;
}

// Half way: a trigger or stick past it is a button pressed.
constexpr float kPressed = 0.5f;
constexpr const char *kContext = "flight"; // of the resolvers here

bool steers(Kind kind) {
    return kind == Kind::kLeft || kind == Kind::kRight || kind == Kind::kForward || kind == Kind::kBack;
}

bool isAxis(const std::string &token) {
    return token.substr(0, token.find(':')).find("axis") != std::string::npos || token.starts_with("clutch:");
}

// The names a command has in the resolvers, by the inputs under each.
std::string pressedId(size_t command) {
    return "pressed" + std::to_string(command);
}
std::string axisId(size_t command) {
    return "axis" + std::to_string(command);
}
std::string heldBackId(size_t command) {
    return "held back" + std::to_string(command);
}

input::Action resolved(std::string id, std::vector<std::string> tokens, bool analogue = false) {
    input::Action action;
    action.id = std::move(id);
    action.context = kContext;
    action.defaultBindings = std::move(tokens);
    action.analogue = analogue;
    return action;
}

uint16_t modifierOf(uint32_t key) {
    return key == key::kLShift || key == key::kRShift ? keymod::kShift
           : key == key::kLCtrl || key == key::kRCtrl ? keymod::kCtrl
           : key == key::kLAlt || key == key::kRAlt   ? keymod::kAlt
                                                      : 0;
}

Event keyEvent(uint32_t key, bool down) {
    Event event;
    event.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    event.key = key;
    return event;
}

} // namespace

std::vector<input::Action> flightActions() {
    std::vector<input::Action> actions;
    for (const Command &command : commands()) {
        input::Action action;
        action.context = command.context;
        action.id = command.id;
        action.label = command.label;
        action.defaultBindings = command.inputs;
        action.analogue = steers(command.kind) || command.kind == Kind::kRudderLeft || //
                          command.kind == Kind::kRudderRight;
        action.conflictContext = kContext;
        actions.push_back(std::move(action));
    }
    return actions;
}

void FlightControls::configure(const std::map<std::string, std::string> &settings) {
    const std::vector<input::Action> actions = flightActions();
    // Each command's inputs here, by its place in the list.
    std::map<size_t, std::vector<std::string>> inputs;
    std::vector<std::string> taken;
    for (size_t i = 0; i < actions.size(); ++i) {
        const auto it = settings.find(input::bindingKey(actions[i]));
        if (it == settings.end())
            continue;
        const std::vector<std::string> tokens = input::bindings(it->second);
        if (tokens == actions[i].defaultBindings)
            continue;
        inputs[i] = tokens;
        taken.insert(taken.end(), tokens.begin(), tokens.end());
        taken.insert(taken.end(), actions[i].defaultBindings.begin(), actions[i].defaultBindings.end());
    }
    // An unchanged command keeps an input a changed one was given too: held
    // back from the game, it does both.
    for (size_t i = 0; i < actions.size(); ++i) {
        if (inputs.count(i))
            continue;
        std::vector<std::string> shared;
        for (const std::string &token : actions[i].defaultBindings)
            if (input::reservesNativeBinding(taken, token, {}))
                shared.push_back(token);
        if (!shared.empty())
            inputs[i] = std::move(shared);
    }

    _changed.clear();
    _taken.clear();
    std::vector<input::Action> keys;
    std::vector<input::Action> others;
    std::vector<input::Action> motion;
    for (const auto &[i, tokens] : inputs) {
        const Kind kind = commands()[i].kind;
        const bool analogue = actions[i].analogue;
        std::vector<std::string> pressed;
        std::vector<std::string> axes;
        std::vector<std::string> moved;
        std::vector<std::string> pressedKeys;
        std::vector<std::string> gameKeys;
        for (const std::string &token : tokens) {
            if (token.starts_with("key:"))
                pressedKeys.push_back(token);
            else if (analogue && isAxis(token))
                axes.push_back(token);
            else if (steers(kind) && token.starts_with("motion:"))
                moved.push_back(token);
            else
                pressed.push_back(token);
        }
        for (const std::string &token : actions[i].defaultBindings)
            if (token.starts_with("key:"))
                gameKeys.push_back(token);
        _changed.push_back(i);
        keys.push_back(resolved(pressedId(i), std::move(pressedKeys)));
        keys.push_back(resolved(heldBackId(i), std::move(gameKeys)));
        others.push_back(resolved(pressedId(i), std::move(pressed)));
        others.push_back(resolved(axisId(i), std::move(axes), true));
        motion.push_back(resolved(axisId(i), std::move(moved), true));
    }
    for (std::string &token : taken)
        if (!token.starts_with("key:"))
            _taken.push_back(std::move(token));
    _keys.configure(keys, {});
    _others.configure(others, {});
    _motion.configure(motion, {});
    for (input::Resolver *resolver : {&_keys, &_others, &_motion})
        resolver->setContext(kContext);
}

void FlightControls::setFlight(bool flying, bool mouseSteers, Output &out) {
    _mouseSteers = mouseSteers;
    if (flying == _flying)
        return;
    _flying = flying;
    releaseAll(out);
    _stale.clear();
    if (flying)
        for (const size_t i : _changed)
            if (std::abs(_others.value(pressedId(i))) >= kPressed)
                _stale.insert(i);
}

bool FlightControls::heldBack(const std::string &token) const {
    return _flying && input::reservesNativeBinding(_taken, token, {});
}

bool FlightControls::event(Event &event, Output &out) {
    if (!active())
        return false;
    switch (event.type) {
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        releaseAll(out);
        _keysDown.clear();
        _modifiers.clear();
        _others.clear();
        _buttonsDown = 0;
        return false;
    case EventType::kKeyDown: {
        if (_keysDown.count(event.key))
            return true;
        if (_flying && !event.repeat) {
            _keys.clear();
            _keys.event(event);
            std::vector<size_t> held;
            bool taken = false;
            for (const size_t i : _changed) {
                if (_keys.value(pressedId(i)) != 0)
                    held.push_back(i);
                taken = taken || _keys.value(heldBackId(i)) != 0;
            }
            if (taken || !held.empty()) {
                for (const size_t i : held)
                    hold(i, true, out);
                _keysDown[event.key] = std::move(held);
                return true;
            }
        }
        if (modifierOf(event.key))
            _modifiers.insert(event.key);
        return false;
    }
    case EventType::kKeyUp: {
        const auto it = _keysDown.find(event.key);
        if (it == _keysDown.end()) {
            _modifiers.erase(event.key);
            return false;
        }
        const std::vector<size_t> held = std::move(it->second);
        _keysDown.erase(it);
        for (const size_t i : held)
            hold(i, false, out);
        return true;
    }
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const uint32_t bit = 1u << unsigned(event.button);
        bool taken = (_buttonsDown & bit) != 0;
        if (event.type == EventType::kMouseUp) {
            _buttonsDown &= ~bit;
        } else {
            const bool pointer = event.button == MouseButton::kLeft || event.button == MouseButton::kRight;
            if (pointer && !_mouseSteers)
                return false;
            taken = heldBack(event.button == MouseButton::kLeft    ? "mouse:left"
                             : event.button == MouseButton::kRight ? "mouse:right"
                                                                   : "mouse:middle");
            if (taken)
                _buttonsDown |= bit;
        }
        _others.event(event);
        refresh(out);
        return taken;
    }
    case EventType::kMouseWheel:
        if (event.wheelY == 0 || !heldBack(event.wheelY > 0 ? "wheel:up" : "wheel:down"))
            return false;
        _others.event(event);
        refresh(out);
        return true;
    case EventType::kMouseMove: {
        if (!_flying || !_mouseSteers)
            return false;
        _motion.beginFrame();
        _motion.event(event);
        Event moved;
        moved.type = EventType::kMouseMove;
        for (const size_t i : _changed) {
            const float by = std::abs(_motion.value(axisId(i)));
            switch (commands()[i].kind) {
            case Kind::kLeft:
                moved.moveX -= by;
                break;
            case Kind::kRight:
                moved.moveX += by;
                break;
            case Kind::kForward:
                moved.moveY -= by;
                break;
            case Kind::kBack:
                moved.moveY += by;
                break;
            default:
                break;
            }
        }
        if (moved.moveX != 0 || moved.moveY != 0)
            out.stick.push_back(moved);
        _others.event(event);
        refresh(out);
        event.moveX = input::unreservedMouseMotion(_taken, 'x', event.moveX);
        event.moveY = input::unreservedMouseMotion(_taken, 'y', event.moveY);
        return false;
    }
    default:
        _others.event(event);
        refresh(out);
        return false;
    }
}

void FlightControls::controller(GamepadState &pad, Output &out) {
    if (!active())
        return;
    _others.controller(0, &pad);
    refresh(out);
    if (_flying) {
        input::maskReservedController(pad, _taken, {});
        const auto push = [&pad](int axis, float by) { pad.axes[axis] = std::clamp(pad.axes[axis] + by, -1.0f, 1.0f); };
        for (const size_t i : _changed) {
            const float by = std::abs(_others.value(axisId(i)));
            switch (commands()[i].kind) {
            case Kind::kLeft:
                push(0, -by);
                break;
            case Kind::kRight:
                push(0, by);
                break;
            case Kind::kForward:
                push(1, -by);
                break;
            case Kind::kBack:
                push(1, by);
                break;
            case Kind::kRudderLeft:
                push(2, -by);
                break;
            case Kind::kRudderRight:
                push(2, by);
                break;
            case Kind::kFire:
                push(5, isHeld(i) ? 1.0f : 0.0f);
                break;
            case Kind::kRoll:
                push(4, isHeld(i) ? 1.0f : 0.0f);
                break;
            case Kind::kKey:
                break;
            }
        }
    }
    // A turn of the wheel holds its command for one frame.
    _others.beginFrame();
}

// Holds and lets go of commands as the inputs of _others are now.
void FlightControls::refresh(Output &out) {
    if (!_flying)
        return;
    for (const size_t i : _changed) {
        const bool down = std::abs(_others.value(pressedId(i))) >= kPressed;
        if (!down)
            _stale.erase(i);
        if (down == (_othersHold.count(i) != 0) || _stale.count(i))
            continue;
        if (down)
            _othersHold.insert(i);
        else
            _othersHold.erase(i);
        hold(i, down, out);
    }
}

void FlightControls::hold(size_t command, bool down, Output &out) {
    if (down) {
        if (++_held[command] == 1)
            press(command, true, out);
        return;
    }
    const auto it = _held.find(command);
    if (it == _held.end() || --it->second > 0)
        return;
    _held.erase(it);
    press(command, false, out);
}

void FlightControls::press(size_t command, bool down, Output &out) {
    const Command &c = commands()[command];
    switch (c.kind) {
    case Kind::kLeft:
        out.stick.push_back(keyEvent(key::kLeft, down));
        break;
    case Kind::kRight:
        out.stick.push_back(keyEvent(key::kRight, down));
        break;
    case Kind::kForward:
        out.stick.push_back(keyEvent(key::kUp, down));
        break;
    case Kind::kBack:
        out.stick.push_back(keyEvent(key::kDown, down));
        break;
    case Kind::kFire:
    case Kind::kRoll:
        break; // by controller()
    default: {
        uint16_t mods = 0;
        const uint32_t key = input::boundKey(c.inputs.front(), mods);
        sendKey(key, mods, down, out.game);
        break;
    }
    }
}

void FlightControls::releaseAll(Output &out) {
    for (const auto &[command, inputs] : std::exchange(_held, {}))
        press(command, false, out);
    _othersHold.clear();
    // Still down, and held back until they're let go.
    for (auto &[key, held] : _keysDown)
        held.clear();
}

// The game tells Shift and Alt by the order of the keys it's given
// (0x4292c0): they're put as `mods` for the press alone, then back.
void FlightControls::sendKey(uint32_t key, uint16_t mods, bool down, std::vector<Event> &out) {
    if (!down) {
        out.push_back(keyEvent(key, false));
        return;
    }
    std::vector<Event> back;
    uint16_t held = 0;
    for (const uint32_t modifier : _modifiers) {
        held |= modifierOf(modifier);
        if (modifierOf(modifier) & ~mods) {
            out.push_back(keyEvent(modifier, false));
            back.push_back(keyEvent(modifier, true));
        }
    }
    for (const uint32_t modifier : {key::kLShift, key::kLCtrl, key::kLAlt})
        if (modifierOf(modifier) & mods & ~held) {
            out.push_back(keyEvent(modifier, true));
            back.push_back(keyEvent(modifier, false));
        }
    out.push_back(keyEvent(key, true));
    out.insert(out.end(), back.begin(), back.end());
}

} // namespace reluva::xwing

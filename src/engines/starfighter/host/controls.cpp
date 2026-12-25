// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// docs/engines/starfighter/systems/controls.md

#include "engines/starfighter/host/controls.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

namespace reluva::starfighter {

namespace {

// Half way: a trigger or stick past it, as a button pressed.
constexpr float kPressed = 0.5f;
// So that a turn of the mouse's wheel is seen by a game that looks once a frame.
constexpr uint32_t kShortestPress = 50; // ms

struct FlightAction {
    int key; // its progkey_
    const char *id;
    const char *label;
    std::vector<std::string> inputs;
};

// By the installer's registry and the game's controller maps (default.ctrl
// and the pilots' own); the names are its readme's, but for the nose's: Up,
// its Pitch Up, pushes the nose down. A mouse's buttons are to the game a
// controller's first three.
const std::vector<FlightAction> &flightActions() {
    static const std::vector<FlightAction> kActions = {
        {0, "fire", "Fire Lasers", {"key:Space", "mouse:left", "pad:GamepadFaceDown"}},
        {3, "secondary", "Fire Secondary Weapon", {"key:C", "mouse:right", "pad:GamepadFaceRight"}},
        {2, "auto_target", "Auto Target", {"key:D"}},
        {1, "manual_target", "Manual Target", {"key:X"}},
        {4, "zoom", "Zoom", {"key:Q", "pad:GamepadStart"}},
        {12, "boost", "Boost", {"key:W", "mouse:middle", "pad:GamepadFaceLeft"}},
        {10, "brake", "Brake", {"key:S", "pad:GamepadFaceUp"}},
        {17, "turn_left", "Turn Left", {"key:LeftArrow", "motion:x-", "axis:0-"}},
        {18, "turn_right", "Turn Right", {"key:RightArrow", "motion:x+", "axis:0+"}},
        {20, "nose_down", "Nose Down", {"key:UpArrow", "motion:y-", "axis:1-"}},
        {19, "nose_up", "Nose Up", {"key:DownArrow", "motion:y+", "axis:1+"}},
        {22, "roll_left", "Roll Left", {"key:E"}},
        {21, "roll_right", "Roll Right", {"key:R"}},
        {15, "roll_modifier", "Roll Modifier", {"key:Keypad0", "pad:GamepadL1"}},
        {5, "report_in", "Report In", {"key:1", "pad:GamepadBack"}},
        {6, "attack_target", "Attack Target", {"key:2"}},
        {7, "defend_target", "Defend Target", {"key:3"}},
        {8, "cover_me", "Cover Me", {"key:4", "pad:GamepadR1"}},
        {14, "view", "Change View", {"key:`"}},
        {13, "pause", "Pause", {"key:Escape"}},
    };
    return kActions;
}

// Codes a PC's keyboard doesn't send and DirectInput doesn't name.
constexpr uint32_t kSpareKeys[] = {0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62,
                                   0x63, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f};

// DirectInput's code for a token's key; none for a chord, or another input.
std::optional<uint32_t> keyCode(const std::string &token) {
    uint32_t virtualKey = 0;
    uint32_t scan = 0;
    const uint32_t key = input::plainKey(token);
    if (!key || !x86::windowsKey(key, virtualKey, scan))
        return std::nullopt;
    return (scan & 0x7f) | (scan & 0x100 ? 0x80 : 0);
}

int directionOf(const std::string &token) {
    return token.back() == '+' ? 1 : token.back() == '-' ? -1 : 0;
}

float along(float value, int direction) {
    return direction ? std::max(0.0f, value * float(direction)) : value;
}

} // namespace

const ProgKeys &installedKeys() {
    static const ProgKeys kKeys = {57, 45, 32, 46, 16,     2,   3,   4,   5,   kNoKey, 31, kNoKey,
                                   17, 1,  41, 82, kNoKey, 203, 205, 208, 200, 19,     18};
    return kKeys;
}

std::vector<input::Action> Controls::actions() {
    std::vector<input::Action> out;
    for (const FlightAction &action : flightActions())
        out.push_back({action.id, action.label, "flight", action.inputs});
    return out;
}

void Controls::configure(const std::map<std::string, std::string> &settings, bool sticks) {
    _keys = installedKeys();
    _code.clear();
    _steer.clear();
    const std::vector<input::Action> all = actions();
    std::vector<std::vector<std::string>> tokens;
    std::map<uint32_t, int> uses; // of each key, by how many actions
    for (const input::Action &action : all) {
        const auto set = settings.find(input::bindingKey(action));
        std::vector<std::string> own = set == settings.end() ? action.defaultBindings : input::bindings(set->second);
        std::erase_if(own, [](const std::string &token) { return !input::validBinding(token); });
        std::set<uint32_t> codes;
        for (const std::string &token : own)
            if (const auto code = keyCode(token))
                codes.insert(*code);
        for (const uint32_t code : codes)
            ++uses[code];
        tokens.push_back(std::move(own));
    }
    std::vector<input::Action> pressing;
    std::map<std::string, std::string> pressedBy;
    for (size_t i = 0; i < all.size(); ++i) {
        uint32_t &key = _keys[size_t(flightActions()[i].key)];
        key = kSpareKeys[i];
        std::vector<std::string> others;
        bool own = false; // whether the game has a key of the player's
        for (const std::string &token : tokens[i]) {
            // A key of two actions would do only the last the game binds.
            const auto code = keyCode(token);
            if (code && !own && uses[*code] == 1) {
                own = true;
                key = *code;
                continue;
            }
            const std::string &id = all[i].id;
            const bool turn = id == "turn_left" || id == "turn_right";
            const bool pitch = id == "nose_down" || id == "nose_up";
            const bool mouse = token.starts_with("motion:");
            if ((turn || pitch) && (mouse || (sticks && token.starts_with("axis:")))) {
                Steer steer;
                steer.mouse = mouse;
                steer.axis = mouse ? token[7] - 'x' : token[5] - '0';
                steer.direction = directionOf(token);
                steer.to = pitch;
                steer.sign = id == "turn_left" || id == "nose_down" ? -1.0f : 1.0f;
                _steer.push_back(steer);
                continue;
            }
            others.push_back(token);
        }
        if (others.empty())
            continue;
        _code[all[i].id] = key;
        pressedBy[input::bindingKey(all[i])] = input::encodeBindings(others);
        pressing.push_back(all[i]);
    }
    _resolver.configure(pressing, pressedBy);
    _resolver.setContext("flight");
}

void Controls::letGo(const Send &send) {
    for (const auto &[id, pressed] : std::exchange(_held, {}))
        if (!_keysDown.count(pressed.code))
            send(pressed.code, false);
}

void Controls::setFlight(bool flight, const Send &send) {
    if (flight == _flight)
        return;
    _flight = flight;
    letGo(send);
    _stale.clear();
    for (const auto &[id, code] : _code)
        if (std::abs(_resolver.value(id)) >= kPressed)
            _stale.insert(id);
}

float Controls::steering(const Steer &steer, float moved) const {
    return steer.sign * along(moved, steer.direction);
}

bool Controls::event(Event &event, const Send &send) {
    _resolver.event(event);
    switch (event.type) {
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        _keysDown.clear();
        letGo(send);
        return true;
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        return !_flight;
    case EventType::kMouseMove: {
        if (!_flight)
            return true;
        const float moved[2] = {event.moveX, event.moveY};
        float out[2] = {};
        for (const Steer &steer : _steer)
            if (steer.mouse)
                out[steer.to] += steering(steer, moved[steer.axis]);
        event.moveX = out[0];
        event.moveY = out[1];
        return true;
    }
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        uint32_t virtualKey = 0;
        uint32_t scan = 0;
        if (!x86::windowsKey(event.key, virtualKey, scan))
            return true;
        const uint32_t code = (scan & 0x7f) | (scan & 0x100 ? 0x80 : 0);
        if (event.type == EventType::kKeyDown)
            _keysDown.insert(code);
        else
            _keysDown.erase(code);
        // Down already, or to stay down, by another input of its action's.
        return std::none_of(_held.begin(), _held.end(), [code](const auto &held) { return held.second.code == code; });
    }
    default:
        return true;
    }
}

GamepadState Controls::controller(const GamepadState *state) {
    _resolver.controller(0, state);
    GamepadState out = state ? *state : GamepadState{};
    if (!_flight)
        return out;
    out.buttons = 0;
    std::fill(std::begin(out.axes), std::end(out.axes), 0.0f);
    if (state)
        for (const Steer &steer : _steer)
            if (!steer.mouse)
                out.axes[steer.to] += steering(steer, state->axes[steer.axis]);
    for (float &axis : out.axes)
        axis = std::clamp(axis, -1.0f, 1.0f);
    return out;
}

void Controls::update(uint32_t now, const Send &send) {
    for (const auto &[id, code] : _code) {
        const bool down = std::abs(_resolver.value(id)) >= kPressed;
        if (!down)
            _stale.erase(id);
        const auto held = _held.find(id);
        if (_flight && down && held == _held.end() && !_stale.count(id)) {
            _held[id] = {code, now};
            if (!_keysDown.count(code))
                send(code, true);
        } else if (!down && held != _held.end() && now - held->second.since >= kShortestPress) {
            if (!_keysDown.count(code))
                send(code, false);
            _held.erase(held);
        }
    }
    // The wheel and the mouse's movement count once.
    _resolver.beginFrame();
}

} // namespace reluva::starfighter

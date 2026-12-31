// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/flight_controls.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr const char *kContext = "flight";
constexpr float kPressed = 0.5f; // of a trigger's or stick's way, as a button pressed
constexpr float kNeutral = 0.05f;

struct Command {
    size_t number; // the program's own (its table of names at 0x603128)
    const char *id;
    const char *label;
    std::vector<std::string> defaults;
};

// The labels are the Controls menu's, or say what's seen where it has none.
// The defaults are a new pilot's (0x603490). 7 and 8 have none and aren't in
// the menu.
const std::vector<Command> &commands() {
    static const std::vector<Command> kTable = {
        {18, "turn_left", "Turn Left", {"key:LeftArrow", "key:Keypad4", "key:J", "axis:0-", "motion:x-"}},
        {19, "turn_right", "Turn Right", {"key:RightArrow", "key:Keypad6", "key:L", "axis:0+", "motion:x+"}},
        {20, "pitch_up", "Pitch Up", {"key:DownArrow", "key:Keypad2", "key:K", "axis:1+", "motion:y+"}},
        {21, "pitch_down", "Pitch Down", {"key:UpArrow", "key:Keypad8", "key:I", "axis:1-", "motion:y-"}},
        {12, "thrust", "Thrust", {"key:W", "pad:GamepadFaceLeft", "axis:5+"}},
        {9, "brakes", "Brakes", {"key:S", "mouse:middle", "pad:GamepadFaceUp", "axis:4+"}},
        {10, "left_brake", "Left Brake", {"key:A", "pad:GamepadR3"}},
        {11, "right_brake", "Right Brake", {"key:D", "pad:GamepadL3"}},
        {16, "roll", "Roll", {"key:E", "pad:GamepadBack"}},
        {13,
         "fire_primary",
         "Fire Primary",
         {"key:Space", "key:LeftCtrl", "key:Keypad0", "mouse:left", "pad:GamepadFaceDown"}},
        {14,
         "fire_secondary",
         "Fire Secondary",
         {"key:LeftAlt", "key:RightAlt", "key:KeypadEnter", "mouse:right", "pad:GamepadFaceRight"}},
        {15, "fire_mode", "Fire Mode", {"key:X", "pad:GamepadR1"}},
        {17, "special", "Special", {"key:F", "pad:GamepadL1"}},
        {1, "camera_cycle", "Camera Cycle", {"key:`", "pad:GamepadStart"}},
        {2, "drop_camera", "Drop Camera", {"key:Z"}},
        {3, "camera_rotate", "Camera Rotate", {"key:Tab"}},
        {22, "pan_left", "Pan Camera Left", {"pad:GamepadDpadLeft"}},
        {23, "pan_right", "Pan Camera Right", {"pad:GamepadDpadRight"}},
        {24, "pan_up", "Pan Camera Up", {"pad:GamepadDpadUp"}},
        {25, "pan_down", "Pan Camera Down", {"pad:GamepadDpadDown"}},
        {28, "camera_front", "Camera Front", {"key:Home"}},
        {29, "camera_back", "Camera Back", {"key:End"}},
        {26, "camera_left", "Camera Left", {"key:Delete"}},
        {27, "camera_right", "Camera Right", {"key:PageDown"}},
        {5, "view_near", "View from Behind, Near", {"key:F1"}},
        {4, "view_front", "View from the Front", {"key:F2"}},
        {6, "view_far", "View from Behind, Far", {"key:F3"}},
        {30, "view_left", "View from the Left", {"key:F4"}},
        {31, "view_right", "View from the Right", {"key:F5"}},
        {32, "view_above", "View from Above", {"key:F6"}},
        {33, "view_cockpit", "View from the Cockpit", {"key:F8"}},
        {0, "menu", "Menu", {"key:Escape"}},
    };
    return kTable;
}

// The commands an axis works, each way, by its place in PilotControls::padAxes.
// Z falls with the right trigger and rises with the left (GameProcess::setController).
struct Steering {
    size_t minus;
    size_t plus;
};
constexpr std::array<Steering, 3> kSteering = {{{21, 20}, {18, 19}, {12, 9}}};

// PilotControls::padButtons' bits, as joysticks are numbered from a
// controller (docs/common/x86/joystick.md).
constexpr std::array<std::pair<uint16_t, GamepadButton>, 14> kPadBits = {{{0x1, kPadSouth},
                                                                          {0x2, kPadEast},
                                                                          {0x4, kPadWest},
                                                                          {0x8, kPadNorth},
                                                                          {0x10, kPadLeftShoulder},
                                                                          {0x20, kPadRightShoulder},
                                                                          {0x40, kPadBack},
                                                                          {0x80, kPadStart},
                                                                          {0x100, kPadLeftStick},
                                                                          {0x200, kPadRightStick},
                                                                          {0x1000, kPadUp},
                                                                          {0x2000, kPadRight},
                                                                          {0x4000, kPadDown},
                                                                          {0x8000, kPadLeft}}};

bool isAnalogue(const std::string &token) {
    // joyaxis:, physicalaxis: and the like too.
    return token.starts_with("clutch:") || token.substr(0, token.find(':')).find("axis") != std::string::npos;
}

const char *buttonToken(MouseButton button) {
    return button == MouseButton::kLeft ? "mouse:left" : button == MouseButton::kRight ? "mouse:right" : "mouse:middle";
}

uint16_t buttonBit(MouseButton button) {
    return button == MouseButton::kLeft ? 1 : button == MouseButton::kRight ? 2 : 4;
}

} // namespace

uint8_t directInputKey(uint32_t key) {
    uint32_t virtualKey = 0;
    uint32_t scan = 0;
    if (!x86::windowsKey(key, virtualKey, scan))
        return 0;
    return uint8_t((scan & 0x7f) | (scan & 0x100 ? 0x80 : 0));
}

std::vector<input::Action> flightActions() {
    std::vector<input::Action> actions;
    for (const Command &c : commands())
        actions.push_back({c.id, c.label, kContext, c.defaults});
    return actions;
}

void FlightControls::configure(const std::map<std::string, std::string> &settings) {
    _bound.clear();
    _commands.clear();
    _reserved.clear();
    _motion.clear();
    _chordMods = 0;
    std::vector<input::Action> actions;
    for (const Command &c : commands()) {
        input::Action action{c.id, c.label, kContext, {}};
        const auto it = settings.find(input::bindingKey(action));
        if (it == settings.end())
            continue;
        input::Action analogue = action;
        analogue.id += "_analogue";
        analogue.analogue = true;
        for (const std::string &token : input::bindings(it->second)) {
            if (!input::validBinding(token))
                continue;
            (isAnalogue(token) ? analogue : action).defaultBindings.push_back(token);
            _reserved.push_back(token);
            if (token.starts_with("motion:"))
                _motion[c.number].push_back(token);
            if (token.starts_with("key:"))
                _chordMods |= uint16_t((token.find("Ctrl+") != std::string::npos ? keymod::kCtrl : 0) |
                                       (token.find("Shift+") != std::string::npos ? keymod::kShift : 0) |
                                       (token.find("Alt+") != std::string::npos ? keymod::kAlt : 0));
        }
        _commands.insert(c.number);
        _bound.push_back({c.number, action.id, analogue.id});
        actions.push_back(std::move(action));
        actions.push_back(std::move(analogue));
    }
    _resolver.configure(actions, {});
    _resolver.setContext(kContext);
}

void FlightControls::setFlight(bool flying, const PilotControls &pilot, const SendKey &send) {
    _pilot = pilot;
    if (flying == _flying)
        return;
    _flying = flying;
    releaseAll(send);
    _resolver.beginFrame();
}

void FlightControls::releaseAll(const SendKey &send) {
    press({}, send);
    _mouseButtons = 0;
    for (Bound &bound : _bound)
        bound.armed = false;
}

void FlightControls::press(std::set<uint8_t> keys, const SendKey &send) {
    for (const uint8_t key : _keys)
        if (!keys.count(key))
            send(key, false);
    for (const uint8_t key : keys)
        if (!_keys.count(key))
            send(key, true);
    _keys = std::move(keys);
}

// Whether an input of the player's stays Reluva's: it's bound here, or the
// pilot has it only for actions bound to something else.
bool FlightControls::heldBack(const std::string &token, const std::function<bool(size_t)> &pilotHas) const {
    if (!token.empty() && input::reservesNativeBinding(_reserved, token, {}))
        return true;
    bool forBound = false;
    for (size_t command = 0; command < kCommands; ++command) {
        if (!pilotHas(command))
            continue;
        if (!isBound(command))
            return false;
        forBound = true;
    }
    return forBound;
}

bool FlightControls::event(Event &event, const SendKey &send) {
    switch (event.type) {
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        _focused = event.type == EventType::kFocusGained;
        _resolver.clear();
        _heldBack.clear();
        _heldBackButtons.clear();
        releaseAll(send);
        return false;
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        // Ctrl and Alt fire: held, they don't change what another key does,
        // unless a binding asks for the two together.
        Event plain = event;
        plain.mods &= _chordMods;
        _resolver.event(plain);
        if (event.type == EventType::kKeyUp)
            return _heldBack.erase(event.key) != 0;
        if (!_flying)
            return false;
        const uint8_t code = directInputKey(event.key);
        const auto pilotHas = [&](size_t command) {
            return code && std::any_of(_pilot.keys.begin(), _pilot.keys.end(),
                                       [&](const auto &keys) { return keys[command] == code; });
        };
        if (!input::reservesNativeKey(_reserved, event.key) && !heldBack({}, pilotHas))
            return false;
        _heldBack.insert(event.key);
        return true;
    }
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        _resolver.event(event);
        if (event.type == EventType::kMouseUp)
            return _heldBackButtons.erase(event.button) != 0;
        const uint16_t bit = buttonBit(event.button);
        if (!_flying ||
            !heldBack(buttonToken(event.button), [&](size_t command) { return _pilot.mouseButtons[command] == bit; }))
            return false;
        _heldBackButtons.insert(event.button);
        return true;
    }
    case EventType::kMouseWheel:
        _resolver.event(event);
        return _flying && event.wheelY != 0 &&
               input::reservesNativeBinding(_reserved, event.wheelY > 0 ? "wheel:up" : "wheel:down", {});
    case EventType::kMouseMove: {
        if (!_flying)
            return false;
        // Movement bound to the turn it steers anyway goes to the game,
        // which steers by how far it is; bound elsewhere, it's a button.
        Event rest = event;
        const auto along = [&](float &move, float &bound, char axis, const Steering &ways) {
            if (move == 0)
                return;
            const std::string token = std::string("motion:") + axis + (move < 0 ? '-' : '+');
            const size_t command = move < 0 ? ways.minus : ways.plus;
            bool taken = false; // bound to an action other than its own
            bool kept = !isBound(command);
            for (const auto &[number, tokens] : _motion)
                if (input::reservesNativeBinding(tokens, token, {}))
                    (number == command ? kept : taken) = true;
            if (taken || !kept)
                move = 0;
            if (!taken)
                bound = 0;
        };
        along(event.moveX, rest.moveX, 'x', kSteering[1]);
        along(event.moveY, rest.moveY, 'y', kSteering[0]);
        _resolver.event(rest);
        return false;
    }
    default:
        _resolver.event(event);
        return false;
    }
}

// The pilot's axes: what of them is bound elsewhere taken out, and the
// actions' own analogue inputs put in.
void FlightControls::steer(GamepadState &pad, std::set<size_t> &steered) const {
    if (!_pilot.padOn)
        return;
    for (size_t i = 0; i < kSteering.size(); ++i) {
        const uint16_t axis = _pilot.padAxes[i];
        if (axis < 1 || axis > 3)
            continue;
        float minus = axis == 3 ? pad.axes[5] : std::max(0.0f, -pad.axes[axis - 1]);
        float plus = axis == 3 ? pad.axes[4] : std::max(0.0f, pad.axes[axis - 1]);
        for (const Bound &bound : _bound) {
            if (bound.command != kSteering[i].minus && bound.command != kSteering[i].plus)
                continue;
            (bound.command == kSteering[i].minus ? minus : plus) =
                std::min(1.0f, std::abs(_resolver.value(bound.analogue)));
            steered.insert(bound.command);
        }
        if (axis == 3) {
            pad.axes[5] = minus;
            pad.axes[4] = plus;
        } else {
            pad.axes[axis - 1] = plus - minus;
        }
    }
}

void FlightControls::update(GamepadState &pad, const SendKey &send) {
    _resolver.controller(0, &pad);
    _mouseButtons = 0;
    if (!_flying || !_focused) {
        _resolver.beginFrame();
        return;
    }
    input::maskReservedController(pad, _reserved, {});
    for (const auto &[bit, button] : kPadBits)
        if (heldBack({}, [&, wanted = bit](size_t command) { return _pilot.padButtons[command] == wanted; }))
            pad.buttons &= ~(1u << button);
    std::set<size_t> steered;
    steer(pad, steered);

    std::set<uint8_t> keys;
    for (Bound &bound : _bound) {
        float value = _resolver.value(bound.digital);
        if (!steered.count(bound.command))
            value = std::max(value, std::abs(_resolver.value(bound.analogue)));
        if (value < kNeutral)
            bound.armed = true;
        if (value < kPressed || !bound.armed)
            continue;
        const auto key = std::find_if(_pilot.keys.begin(), _pilot.keys.end(),
                                      [&](const auto &one) { return one[bound.command] != 0; });
        if (_pilot.keysOn && key != _pilot.keys.end())
            keys.insert(uint8_t((*key)[bound.command]));
        else if (_pilot.padOn && _pilot.padButtons[bound.command])
            for (const auto &[bit, button] : kPadBits)
                pad.buttons |= _pilot.padButtons[bound.command] & bit ? 1u << button : 0;
        else if (_pilot.mouseOn)
            _mouseButtons |= _pilot.mouseButtons[bound.command];
    }
    press(std::move(keys), send);
    // The wheel's turn and the mouse's movement press their actions for one frame.
    _resolver.beginFrame();
}

} // namespace reluva::factor5

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/player_input.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace reluva::testdrive {

namespace {

constexpr const char *kDriving = "driving";
constexpr const char *kScreens = "screens";
constexpr const char *kSound = "sound";
constexpr const char *kSteer = "steer"; // either way, by how far it's moved

/** A control, and what's bound to it unless the player changes it. */
struct Control {
    const char *context;
    const char *id;
    const char *label;
    Act act;
    std::vector<std::string> defaults;
};

// The keys are the original's (0x5c24 while driving, 0x68f4 on the other
// screens); the pad's are ours. A direction pad is all that its joystick was.
const std::vector<Control> &controls() {
    static const std::vector<Control> kControls = {
        {kDriving,
         "accelerate",
         "Accelerate",
         Act::kAccelerate,
         {"key:UpArrow", "key:Home", "key:PageUp", "key:Keypad8", "key:Keypad7", "key:Keypad9", "axis:5+",
          "pad:GamepadDpadUp"}},
        {kDriving,
         "brake",
         "Brake",
         Act::kBrake,
         {"key:DownArrow", "key:End", "key:PageDown", "key:Keypad2", "key:Keypad1", "key:Keypad3", "axis:4+",
          "pad:GamepadDpadDown"}},
        {kDriving, kSteer, "Steer", Act::kSteerRight, {"axis:0"}},
        {kDriving,
         "steer_left",
         "Steer Left",
         Act::kSteerLeft,
         {"key:LeftArrow", "key:Home", "key:End", "key:Keypad4", "key:Keypad7", "key:Keypad1", "pad:GamepadDpadLeft"}},
        {kDriving,
         "steer_right",
         "Steer Right",
         Act::kSteerRight,
         {"key:RightArrow", "key:PageUp", "key:PageDown", "key:Keypad6", "key:Keypad9", "key:Keypad3",
          "pad:GamepadDpadRight"}},
        {kDriving, "gear_up", "Gear Up", Act::kGearUp, {"key:A", "key:7", "key:8", "key:9", "pad:GamepadR1"}},
        {kDriving, "gear_down", "Gear Down", Act::kGearDown, {"key:Z", "key:1", "key:2", "key:3", "pad:GamepadL1"}},
        {kDriving, "gear_lever", "Hold to Move Gear Lever", Act::kGearLever, {"pad:GamepadFaceDown"}},
        {kDriving, "show_lever", "Show Gear Lever", Act::kShowLever, {"key:D", "pad:GamepadFaceUp"}},
        {kDriving, "switch_lever", "Joystick Gear Lever", Act::kSwitchLever, {"key:O", "pad:GamepadFaceLeft"}},
        {kDriving, "pause", "Pause", Act::kPause, {"key:P", "key:Ctrl+P", "pad:GamepadStart"}},
        {kDriving, "leave", "Leave the Drive", Act::kLeave, {"key:Escape", "pad:GamepadBack"}},

        {kScreens, "up", "Up", Act::kUp, {"key:UpArrow", "key:Keypad8", "axis:1-", "pad:GamepadDpadUp"}},
        {kScreens, "down", "Down", Act::kDown, {"key:DownArrow", "key:Keypad2", "axis:1+", "pad:GamepadDpadDown"}},
        {kScreens, "left", "Left", Act::kLeft, {"key:LeftArrow", "key:Keypad4", "axis:0-", "pad:GamepadDpadLeft"}},
        {kScreens, "right", "Right", Act::kRight, {"key:RightArrow", "key:Keypad6", "axis:0+", "pad:GamepadDpadRight"}},
        {kScreens,
         "select",
         "Select",
         Act::kSelect,
         {"key:Enter", "key:KeypadEnter", "pad:GamepadFaceDown", "pad:GamepadStart"}},
        {kScreens, "back", "Leave", Act::kBack, {"key:Escape", "pad:GamepadFaceRight", "pad:GamepadBack"}},
        {kScreens, "yes", "Answer Yes", Act::kYes, {"key:Y", "pad:GamepadFaceUp"}},
        {kScreens, "pause", "Pause", Act::kPause, {"key:Ctrl+P"}},

        {kSound, "on", "Sound On", Act::kSoundOn, {"key:Ctrl+S"}},
        {kSound, "off", "Sound Off", Act::kSoundOff, {"key:Ctrl+Q"}},
    };
    return kControls;
}

// Whether a binding is told by a single event, and not by looking at how things are.
bool isOfEvent(const std::string &token) {
    return token.starts_with("key:") || token.starts_with("mouse:") || token.starts_with("wheel:");
}

uint16_t modifierOf(uint32_t key) {
    switch (key) {
    case key::kLShift:
    case key::kRShift:
        return keymod::kShift;
    case key::kLCtrl:
    case key::kRCtrl:
        return keymod::kCtrl;
    case key::kLAlt:
    case key::kRAlt:
        return keymod::kAlt;
    default:
        return 0;
    }
}

constexpr uint32_t kMouseButton = 0x80000000; // above any key

} // namespace

bool isDirection(Act act) {
    return act >= Act::kAccelerate && act <= Act::kSteerRight;
}

const std::vector<input::Action> &PlayerInput::actions() {
    static const std::vector<input::Action> kActions = [] {
        std::vector<input::Action> out;
        for (const Control &control : controls()) {
            input::Action action;
            action.id = control.id;
            action.label = control.label;
            action.context = control.context;
            action.defaultBindings = control.defaults;
            action.analogue = std::string_view(control.id) == kSteer;
            action.exclusive = true;
            // Home and the like are two of these at once, but never two opposites.
            if (isDirection(control.act)) {
                const bool isPedal = control.act == Act::kAccelerate || control.act == Act::kBrake;
                action.conflictGroup = "directions";
                action.conflictOpposites = isPedal ? "pedals" : "steering";
            }
            if (std::string_view(control.context) == kSound)
                action.conflictContext = input::kEveryContext;
            out.push_back(std::move(action));
        }
        return out;
    }();
    return kActions;
}

void PlayerInput::Resolvers::configure(const std::map<std::string, std::string> &settings) {
    parts.assign(2, {});
    for (input::Resolver &part : parts)
        part.configure(actions(), settings);
    parts[1].setContext(kSound);
}

void PlayerInput::Resolvers::setPlace(Place place) {
    parts[0].setContext(place == Place::kDriving ? kDriving : kScreens);
}

std::set<Act> PlayerInput::Resolvers::acts(const Event &event) {
    std::set<Act> out;
    for (input::Resolver &part : parts) {
        part.clear();
        part.event(event);
    }
    for (const Control &control : controls())
        if (std::ranges::any_of(parts, [&](const input::Resolver &part) { return part.value(control.id) != 0; }))
            out.insert(control.act);
    return out;
}

PlayerInput::PlayerInput(const std::map<std::string, std::string> &settings)
    : _transmission(settings::transmissionProfile(settings, 0)) {
    _bound.configure(settings);
    _byDefault.configure({});
    std::map<std::string, std::string> polled;
    for (const input::Action &action : actions()) {
        const std::string key = input::bindingKey(action);
        const auto found = settings.find(key);
        std::vector<std::string> tokens =
            found == settings.end() ? action.defaultBindings : input::bindings(found->second);
        std::erase_if(tokens, isOfEvent);
        polled[key] = input::encodeBindings(tokens);
    }
    _polled.configure(polled);
    setPlace(Place::kScreens);
}

void PlayerInput::setPlace(Place place) {
    _place = place;
    for (Resolvers *resolvers : {&_bound, &_byDefault, &_polled})
        resolvers->setPlace(place);
    _held.clear();
    _polledHeld.clear();
    _inputs.clear();
    _isPlaceNew = true;
    _isWheelSteering = false;
    resetGear();
}

void PlayerInput::take(const Event &event) {
    switch (event.type) {
    case EventType::kKeyDown:
        press(event.key, event);
        break;
    case EventType::kKeyUp:
        release(event.key, event);
        break;
    case EventType::kMouseDown:
        press(kMouseButton | uint32_t(event.button), event);
        break;
    case EventType::kMouseUp:
        release(kMouseButton | uint32_t(event.button), event);
        break;
    case EventType::kMouseWheel:
        for (const Act act : _bound.acts(event)) {
            add(act, Input::Change::kPressed);
            add(act, Input::Change::kReleased);
        }
        break;
    case EventType::kFocusLost:
        _held.clear();
        _polledHeld.clear();
        for (input::Resolver &part : _polled.parts)
            part.clear();
        add(Act::kNone, Input::Change::kReleased, event);
        break;
    case EventType::kTextInput:
        add(Act::kNone, Input::Change::kPressed, event);
        break;
    case EventType::kMouseMove:
    case EventType::kJoyAxis:
    case EventType::kJoyButtonDown:
    case EventType::kJoyButtonUp:
    case EventType::kJoyHat:
    case EventType::kJoyRemoved:
        _hasMoved = true;
        for (input::Resolver &part : _polled.parts)
            part.event(event);
        break;
    default:
        break;
    }
}

uint16_t PlayerInput::boundModifiers() const {
    uint16_t out = 0;
    for (const Held &held : _held)
        if (std::ranges::none_of(held.acts, [](Act act) { return act == Act::kNone || act == Act::kOther; }))
            out |= modifierOf(held.input);
    return out;
}

// Shift changes nothing in the original, and here only where it's bound
// with the key; nor does a Shift, Ctrl or Alt that has an act of its own.
std::vector<Act> PlayerInput::actsOf(Event event) {
    if (event.type == EventType::kKeyDown && _isTyping && (event.mods & keymod::kCtrl) == 0)
        return {Act::kNone};
    Event plain = event;
    plain.mods &= uint16_t(~(boundModifiers() | keymod::kShift));
    for (Resolvers *resolvers : {&_bound, &_byDefault})
        for (const Event &as : {event, plain})
            if (const std::set<Act> acts = resolvers->acts(as); !acts.empty())
                return resolvers == &_bound ? std::vector(acts.begin(), acts.end()) : std::vector{Act::kOther};
    return {Act::kNone};
}

void PlayerInput::press(uint32_t input, const Event &event) {
    const auto held = std::ranges::find(_held, input, &Held::input);
    if (held != _held.end() && event.repeat) {
        for (const Act act : held->acts)
            add(act, Input::Change::kRepeated, event);
        return;
    }
    if (held != _held.end())
        _held.erase(held);
    const std::vector<Act> acts = actsOf(event);
    _held.push_back({input, acts});
    // One held since before the drive is heard of by its repeats.
    for (const Act act : acts)
        add(act, event.repeat && !isDirection(act) ? Input::Change::kRepeated : Input::Change::kPressed, event);
}

void PlayerInput::release(uint32_t input, const Event &event) {
    const auto held = std::ranges::find(_held, input, &Held::input);
    if (held == _held.end())
        return;
    const std::vector<Act> acts = std::move(held->acts);
    _held.erase(held);
    for (const Act act : acts)
        if (!isHeld(act))
            add(act, Input::Change::kReleased, event);
}

bool PlayerInput::isHeld(Act act) const {
    return _polledHeld.contains(act) || std::ranges::any_of(_held, [&](const Held &held) {
               return std::ranges::find(held.acts, act) != held.acts.end();
           });
}

void PlayerInput::add(Act act, Input::Change change, const Event &event) {
    if (change == Input::Change::kPressed && (act == Act::kSteerLeft || act == Act::kSteerRight))
        _isWheelSteering = false;
    _inputs.push_back({act, change, event});
}

std::set<Act> PlayerInput::polledActs(const GamepadState &pad) {
    constexpr float kHalf = 0.5f;
    constexpr float kTurned = 0.05f; // far enough for a wheel to take over
    std::set<Act> out;
    for (const Control &control : controls()) {
        float value = 0;
        for (const input::Resolver &part : _polled.parts)
            value += part.value(control.id);
        if (std::string_view(control.id) != kSteer) {
            if (value != 0)
                out.insert(control.act);
        } else if (pad.wheel) {
            _wheel = std::clamp(value, -1.0f, 1.0f);
            _isWheelSteering = _isWheelSteering || std::abs(_wheel) > kTurned;
        } else if (std::abs(value) >= kHalf) {
            out.insert(value < 0 ? Act::kSteerLeft : Act::kSteerRight);
        }
    }
    return out;
}

void PlayerInput::poll(const GamepadState *pad) {
    if (pad && !pad->inputReady)
        pad = nullptr;
    _hasController = pad != nullptr;
    _shifter = pad ? pad->shifter : AuxiliaryInputState{};
    _clutch = pad ? pad->clutch : 0;
    if (!pad || !pad->wheel)
        _isWheelSteering = false;
    std::set<Act> now;
    // Most ticks of most games have nothing to look at.
    if (pad || _hasMoved || !_polledHeld.empty()) {
        for (input::Resolver &part : _polled.parts)
            part.controller(0, pad);
        now = polledActs(pad ? *pad : GamepadState{});
        for (input::Resolver &part : _polled.parts)
            part.beginFrame();
    }
    _hasMoved = false;
    const std::set<Act> before = std::exchange(_polledHeld, now);
    for (const Act act : now)
        if (!before.contains(act) && (!_isPlaceNew || isDirection(act)))
            add(act, Input::Change::kPressed);
    for (const Act act : before)
        if (!isHeld(act))
            add(act, Input::Change::kReleased);
    _isPlaceNew = false;
}

bool PlayerInput::next(Input &input) {
    if (_inputs.empty())
        return false;
    input = _inputs.front();
    _inputs.pop_front();
    return true;
}

// A change of gear without the clutch, where the player has asked for one, gets to neutral.
std::optional<int> PlayerInput::gear(int gears, int now) {
    const settings::GearSelection selection = _gears.update(_transmission, _shifter, gears);
    if (!selection.valid || selection.gear < 0)
        return {};
    const bool isClutchDown = !_transmission.clutchRequired || _clutch >= _transmission.clutchThreshold;
    return isClutchDown || selection.gear == now ? selection.gear : 0;
}

} // namespace reluva::testdrive

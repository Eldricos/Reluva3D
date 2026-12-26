// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/frontend/controls.h"

#include <cctype>
#include <utility>

namespace reluva::platformer {

namespace {

constexpr const char *kPlay = "play";
constexpr const char *kMenu = "menu";
// A menu key held repeats after this long, then this often.
constexpr uint64_t kRepeatAfter = 400;
constexpr uint64_t kRepeatEvery = 110;

const char *const kMenuIds[size_t(MenuKey::kCount)] = {"menu_up",    "menu_down", "menu_left",
                                                       "menu_right", "accept",    "back"};

// The World's controls and the actions they're read from.
struct Move {
    bool Controls::*field;
    const char *id;
};
const Move kMoves[] = {{&Controls::left, "left"},  {&Controls::right, "right"}, {&Controls::up, "up"},
                       {&Controls::down, "down"},  {&Controls::jump, "jump"},   {&Controls::pogo, "pogo"},
                       {&Controls::shoot, "shoot"}};

// A gamepad's buttons by their pad: tokens, named as the README names them.
const std::pair<const char *, const char *> kPadNames[] = {
    {"GamepadFaceDown", "Pad A"},      {"GamepadFaceRight", "Pad B"},     {"GamepadFaceLeft", "Pad X"},
    {"GamepadFaceUp", "Pad Y"},        {"GamepadBack", "Pad Back"},       {"GamepadGuide", "Pad Guide"},
    {"GamepadStart", "Pad Start"},     {"GamepadL3", "Left Stick Press"}, {"GamepadR3", "Right Stick Press"},
    {"GamepadL1", "Left Shoulder"},    {"GamepadR1", "Right Shoulder"},   {"GamepadDpadUp", "D-Pad Up"},
    {"GamepadDpadDown", "D-Pad Down"}, {"GamepadDpadLeft", "D-Pad Left"}, {"GamepadDpadRight", "D-Pad Right"}};

// The standard axes, 0 to 5, each way: minus, then plus.
const char *const kAxisNames[] = {"Stick Left",       "Stick Right",       "Stick Up",       "Stick Down",
                                  "Right Stick Left", "Right Stick Right", "Right Stick Up", "Right Stick Down",
                                  "Left Trigger",     "Left Trigger",      "Right Trigger",  "Right Trigger"};

// A key's name in words: "LeftCtrl" is "Left Ctrl", "F12" stays.
std::string spaced(const std::string &name) {
    std::string out;
    for (size_t i = 0; i < name.size(); ++i) {
        const auto c = static_cast<unsigned char>(name[i]);
        if (i > 0 && std::isupper(c) && std::islower(static_cast<unsigned char>(name[i - 1])))
            out += ' ';
        out += name[i];
    }
    return out;
}

} // namespace

std::vector<BoundControl> boundControls(const std::map<std::string, std::string> &settings) {
    std::vector<BoundControl> out;
    for (const input::Action &action : controlActions()) {
        // As input::Resolver reads them: an empty binding of the launcher's is none.
        const auto set = settings.find(input::bindingKey(action));
        const std::vector<std::string> tokens =
            set == settings.end() ? action.defaultBindings : input::bindings(set->second);
        BoundControl control{action.label, action.context, {}};
        for (const std::string &token : tokens)
            if (input::validBinding(token))
                control.inputs.push_back(inputName(token));
        out.push_back(std::move(control));
    }
    return out;
}

std::string inputName(const std::string &token) {
    const size_t colon = token.find(':');
    if (colon == std::string::npos)
        return token;
    std::string family = token.substr(0, colon);
    const std::string value = token.substr(colon + 1);
    std::string player;
    if (family.size() > 1 && family.back() == '2') {
        family.pop_back();
        player = "Player 2 ";
    }
    if (family == "key") {
        // A chord's modifiers stay as they are: "Ctrl+Shift+A".
        const size_t plus = value.rfind('+');
        return plus == std::string::npos || plus + 1 == value.size()
                   ? spaced(value)
                   : value.substr(0, plus + 1) + spaced(value.substr(plus + 1));
    }
    if (family == "pad") {
        for (const auto &[id, name] : kPadNames)
            if (value == id)
                return player + name;
    }
    if (family == "axis" && value.size() == 2 && value[0] >= '0' && value[0] <= '5' &&
        (value[1] == '-' || value[1] == '+'))
        return player + kAxisNames[(value[0] - '0') * 2 + (value[1] == '+' ? 1 : 0)];
    if (family == "mouse")
        return value == "left" ? "Left Click" : value == "right" ? "Right Click" : "Middle Click";
    if (family == "wheel")
        return value == "up" ? "Wheel Up" : "Wheel Down";
    if (family == "joybutton")
        return player + "Joystick Button " + value;
    if (family == "joyaxis")
        return player + "Joystick Axis " + value;
    if (family == "hat" && !value.empty())
        return player + "Joystick Hat " + char(std::toupper(static_cast<unsigned char>(value[0]))) + value.substr(1);
    return token;
}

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
    _moveSeen = _moveWas = {};
    _statusSeen = _menuSeen = false;
    _any = _anyEvent = false;
    _dropTaps = true;
}

void ControlInput::event(const Event &event) {
    _resolver.event(event);
    const bool down = (event.type == EventType::kKeyDown && !event.repeat) || event.type == EventType::kMouseDown ||
                      event.type == EventType::kJoyButtonDown;
    if (down)
        _anyEvent = true;
    // What it pressed is kept, as its key may be up again before the frame or the tick reads it. Axes, which come
    // in floods, count only as they're held then.
    if (down || event.type == EventType::kJoyHat)
        latch();
}

void ControlInput::latch() {
    if (!_playing)
        return;
    for (const Move &move : kMoves)
        _moveSeen.*move.field = _moveSeen.*move.field || _resolver.value(move.id) > .5f;
    _statusSeen = _statusSeen || _resolver.value("status") > .5f;
    _menuSeen = _menuSeen || _resolver.value("menu") > .5f;
}

void ControlInput::frame(System &sys, uint64_t millis) {
    GamepadState pad;
    const bool padded = sys.readGamepad(0, pad);
    // Taken every frame, so that what's kept is this frame's; one from before clear() was for another screen.
    const uint32_t taps = padded ? sys.takeGamepadPresses(0) : 0;
    _any = _anyEvent;
    _anyEvent = false;
    if (_playing && taps != 0 && !_dropTaps) {
        // A pad's button pressed since the last frame, even if up again, counts as a key's press does.
        GamepadState tapped;
        tapped.buttons = taps;
        tapped.bindingAliases = pad.bindingAliases;
        _resolver.controller(0, &tapped);
        for (const Move &move : kMoves)
            _moveSeen.*move.field = _moveSeen.*move.field || _resolver.value(move.id) > .5f;
        _statusSeen = _statusSeen || _resolver.value("status") > .5f;
        _menuSeen = _menuSeen || _resolver.value("menu") > .5f;
    }
    _dropTaps = false;
    _resolver.controller(0, padded ? &pad : nullptr);
    if (_playing) {
        // A pad's button seen newly down is kept for the next tick, which may be frames away. Keys, and a
        // joystick's buttons and hat, were kept as their events came.
        if (padded) {
            for (const Move &move : kMoves) {
                const bool held = _resolver.value(move.id) > .5f;
                if (held && !(_moveWas.*move.field))
                    _moveSeen.*move.field = true;
                _moveWas.*move.field = held;
            }
        }
        const bool status = _resolver.value("status") > .5f;
        const bool menu = _resolver.value("menu") > .5f;
        _statusPressed = (status || _statusSeen) && !_statusWas;
        _menuPressed = (menu || _menuSeen) && !_menuWas;
        _statusWas = status;
        _menuWas = menu;
        _statusSeen = _menuSeen = false;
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

Controls ControlInput::takeControls() {
    Controls c;
    if (!_playing)
        return c;
    for (const Move &move : kMoves)
        c.*move.field = _moveSeen.*move.field || _resolver.value(move.id) > .5f;
    _moveSeen = {};
    return c;
}

} // namespace reluva::platformer

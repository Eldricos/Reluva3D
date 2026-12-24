// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/host/controls.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace reluva::starcraft {

namespace {

constexpr const char *kPointer = "pointer";
constexpr const char *kMap = "map";
constexpr const char *kCommands = "commands";
constexpr const char *kGroups = "groups";
constexpr const char *kGame = "game";

// Across the picture in about a second and a third at a stick's full tilt.
constexpr float kPointerSpeed = 480; // pixels a second
// Half way: a trigger or stick past it, as a button pressed.
constexpr float kPressed = 0.5f;
constexpr float kNeutral = 0.05f;
// A wheel's turn has no length; the game reads the modifiers a moment after the key.
constexpr uint64_t kShortestPress = 60; // milliseconds

// A control, and what the game itself takes for it: the first of its keys is the one pressed for it.
struct Control {
    std::string id;
    std::string label;
    std::string context;
    std::vector<std::string> own;
    std::vector<std::string> added = {}; // the launcher's defaults the game doesn't have
    bool analogue = false;
    uint16_t holds = 0; // a modifier key, in place of `own`
};

std::vector<Control> makeControls() {
    // From the readme's Keyboard Shortcuts, the game's own help (help_txt.tbl) and its tips (tips.tbl).
    std::vector<Control> controls = {
        {"left", "Pointer Left", kPointer, {}, {"axis:0-"}, true},
        {"right", "Pointer Right", kPointer, {}, {"axis:0+"}, true},
        {"up", "Pointer Up", kPointer, {}, {"axis:1-"}, true},
        {"down", "Pointer Down", kPointer, {}, {"axis:1+"}, true},
        {"select", "Select / Click", kPointer, {"mouse:left"}, {"pad:GamepadFaceDown"}},
        {"order", "Give Order", kPointer, {"mouse:right"}, {"pad:GamepadFaceRight"}},
        {"cancel", "Cancel / Leave Menu", kPointer, {"key:Escape"}, {"pad:GamepadFaceUp"}},
        {"queue", "Queue Orders / Add To Selection", kPointer, {}, {"pad:GamepadL1"}, false, keymod::kShift},
        {"alike", "Select All Alike", kPointer, {}, {"pad:GamepadR1"}, false, keymod::kCtrl},
        {"regroup", "Select Unit's Group", kPointer, {}, {}, false, keymod::kAlt},
        {"left", "Scroll Left", kMap, {"key:LeftArrow"}, {"axis:2-"}},
        {"right", "Scroll Right", kMap, {"key:RightArrow"}, {"axis:2+"}},
        {"up", "Scroll Up", kMap, {"key:UpArrow"}, {"axis:3-"}},
        {"down", "Scroll Down", kMap, {"key:DownArrow"}, {"axis:3+"}},
        {"transmission", "Last Transmission", kMap, {"key:Space"}, {"pad:GamepadBack"}},
        {"center", "Center On Selection", kMap, {"key:Ctrl+C", "key:Alt+C"}, {"pad:GamepadR3"}},
        {"terrain", "Small Map Terrain", kMap, {"key:Tab"}},
        {"colors", "Small Map Colors", kMap, {"key:Shift+Tab"}},
    };
    for (const char *n : {"2", "3", "4"}) {
        const std::string f = std::string("F") + n;
        const std::string place = std::to_string(n[0] - '1');
        controls.push_back({"place" + place, "Go To Location " + place, kMap, {"key:" + f}});
        controls.push_back({"setplace" + place, "Set Location " + place, kMap, {"key:Shift+" + f}});
    }
    // What a letter does depends on what's selected; these five are every unit's.
    const std::map<char, const char *> orders = {
        {'A', "Attack"}, {'H', "Hold Position"}, {'M', "Move"}, {'P', "Patrol"}, {'S', "Stop"}};
    for (char c = 'A'; c <= 'Z'; ++c) {
        if (c == 'X')
            continue; // no command has it
        const auto order = orders.find(c);
        const std::string letter(1, c);
        controls.push_back({std::string(1, char(c - 'A' + 'a')),
                            "Command " + letter + (order == orders.end() ? "" : std::string(" / ") + order->second),
                            kCommands,
                            {"key:" + letter},
                            c == 'A' ? std::vector<std::string>{"pad:GamepadFaceLeft"} : std::vector<std::string>{}});
    }
    for (const char c : std::string("1234567890")) {
        const std::string n(1, c);
        const char *const pads[] = {"pad:GamepadDpadUp", "pad:GamepadDpadRight", "pad:GamepadDpadDown",
                                    "pad:GamepadDpadLeft"};
        std::vector<std::string> added;
        if (c >= '1' && c <= '4')
            added.push_back(pads[c - '1']);
        controls.push_back({"select" + n, "Select Group " + n, kGroups, {"key:" + n}, added});
        controls.push_back({"assign" + n, "Assign Group " + n, kGroups, {"key:Ctrl+" + n}});
    }
    const std::vector<Control> game = {
        {"menu", "Game Menu", kGame, {"key:F10", "key:Alt+M"}, {"pad:GamepadStart"}},
        {"save", "Save Game", kGame, {"key:Alt+S"}},
        {"load", "Load Game", kGame, {"key:Alt+L"}},
        {"options", "Options", kGame, {"key:Alt+O"}},
        {"help", "Help", kGame, {"key:F1", "key:Alt+H"}},
        {"faster", "Faster", kGame, {"key:Equal"}},
        {"slower", "Slower", kGame, {"key:Minus"}},
        {"music", "Music On / Off", kGame, {"key:Ctrl+M"}},
        {"sounds", "Sound Effects On / Off", kGame, {"key:Ctrl+S"}},
        {"message", "Send Message", kGame, {"key:Enter"}},
        {"messageall", "Message To All", kGame, {"key:Shift+Enter"}},
        {"messageallies", "Message To Allies", kGame, {"key:Ctrl+Enter"}},
        {"ranking", "Leader Board", kGame, {"key:Ctrl+R"}},
        {"quitmission", "Quit Mission", kGame, {"key:Ctrl+Q", "key:Alt+Q"}},
        {"exit", "Exit Game", kGame, {"key:Ctrl+X", "key:Alt+X"}},
    };
    controls.insert(controls.end(), game.begin(), game.end());
    return controls;
}

const std::vector<Control> &allControls() {
    static const std::vector<Control> kControls = makeControls();
    return kControls;
}

input::Action actionOf(const Control &control) {
    input::Action action{control.id, control.label, control.context, control.own, control.analogue};
    action.defaultBindings.insert(action.defaultBindings.end(), control.added.begin(), control.added.end());
    return action;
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

std::optional<MouseButton> buttonOf(const std::string &token) {
    return token == "mouse:left"     ? std::optional(MouseButton::kLeft)
           : token == "mouse:right"  ? std::optional(MouseButton::kRight)
           : token == "mouse:middle" ? std::optional(MouseButton::kMiddle)
                                     : std::nullopt;
}

} // namespace

std::vector<input::Action> controlActions() {
    std::vector<input::Action> actions;
    for (const Control &control : allControls())
        actions.push_back(actionOf(control));
    return actions;
}

Controls::Chord Controls::chordOf(const std::string &token) {
    const input::KeyChord parsed = input::keyChord(token);
    return {parsed.key, parsed.mods, parsed.mods == 0 && parsed.key >= 'a' && parsed.key <= 'z'};
}

bool Controls::matches(const Chord &chord, uint32_t key, uint16_t mods) {
    if (chord.key != key)
        return false;
    const uint16_t ignored = uint16_t(modifierOf(key) | (chord.anyShift ? keymod::kShift : 0));
    return (chord.mods & ~ignored) == (mods & ~ignored);
}

Controls::Controls(const std::map<std::string, std::string> &settings, Send send) : _send(std::move(send)) {
    std::map<std::string, std::vector<input::Action>> polled;
    std::map<std::string, std::string> polledSettings;
    const std::vector<Control> &controls = allControls();
    for (size_t i = 0; i < controls.size(); ++i) {
        const Control &control = controls[i];
        const input::Action action = actionOf(control);
        const auto set = settings.find(input::bindingKey(action));
        const std::vector<std::string> tokens =
            set == settings.end() ? action.defaultBindings : input::bindings(set->second);
        Bound bound;
        bound.control = i;
        bound.context = control.context;
        bound.id = control.id;
        std::vector<std::string> others;
        for (const std::string &token : tokens) {
            if (std::find(control.own.begin(), control.own.end(), token) != control.own.end())
                continue;
            if (const auto button = buttonOf(token))
                bound.buttons.push_back(*button);
            else if (token.starts_with("key:"))
                bound.keys.push_back(chordOf(token));
            else
                others.push_back(token);
        }
        for (const std::string &token : control.own) {
            if (std::find(tokens.begin(), tokens.end(), token) != tokens.end())
                continue;
            if (const auto button = buttonOf(token))
                _movedButtons.insert(*button);
            else
                _movedKeys.push_back(chordOf(token));
        }
        polledSettings[input::bindingKey(action)] = input::encodeBindings(others);
        polled[control.context].push_back(action);
        _bound.push_back(std::move(bound));
    }
    for (const auto &[context, actions] : polled) {
        _resolvers[context].configure(actions, polledSettings);
        _resolvers[context].setContext(context);
    }
}

float Controls::value(const std::string &context, const std::string &id) const {
    return _armed ? std::abs(_resolvers.at(context).value(id)) : 0.0f;
}

void Controls::event(const Event &ev) {
    if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
        release();
        _focused = ev.type == EventType::kFocusGained;
        return;
    }
    if (!_focused)
        return;
    switch (ev.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        key(ev);
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        _x = float(ev.mouseX);
        _y = float(ev.mouseY);
        button(ev);
        break;
    case EventType::kMouseMove:
        _x = float(ev.mouseX);
        _y = float(ev.mouseY);
        _send(ev);
        [[fallthrough]];
    default:
        for (auto &[context, resolver] : _resolvers)
            resolver.event(ev);
        break;
    }
    sync();
}

void Controls::key(const Event &ev) {
    if (ev.type == EventType::kKeyUp) {
        for (Bound &bound : _bound)
            bound.keysHeld.erase(ev.key);
        _modifierKeys.erase(ev.key);
        if (_keysPassed.erase(ev.key))
            _send(ev);
        return;
    }
    if (_inPlay) {
        uint16_t mods = 0;
        for (const uint32_t held : _modifierKeys)
            mods |= modifierOf(held);
        bool taken = false;
        for (Bound &bound : _bound)
            for (const Chord &chord : bound.keys)
                if (matches(chord, ev.key, mods)) {
                    bound.keysHeld.insert(ev.key);
                    taken = true;
                }
        if (taken)
            return;
        if (!modifierOf(ev.key) && std::any_of(_movedKeys.begin(), _movedKeys.end(),
                                               [&](const Chord &chord) { return matches(chord, ev.key, mods); }))
            return;
    }
    if (modifierOf(ev.key)) {
        _modifierKeys.insert(ev.key);
        return;
    }
    _keysPassed.insert(ev.key);
    _send(ev);
}

void Controls::button(const Event &ev) {
    if (ev.type == EventType::kMouseUp) {
        for (Bound &bound : _bound)
            bound.buttonsHeld.erase(ev.button);
        if (_buttonsPassed.erase(ev.button))
            _send(ev);
        return;
    }
    if (_inPlay) {
        bool taken = false;
        for (Bound &bound : _bound)
            if (std::find(bound.buttons.begin(), bound.buttons.end(), ev.button) != bound.buttons.end()) {
                bound.buttonsHeld.insert(ev.button);
                taken = true;
            }
        if (taken || _movedButtons.count(ev.button))
            return;
    }
    _buttonsPassed.insert(ev.button);
    _send(ev);
}

void Controls::update(uint64_t now, const std::array<std::optional<GamepadState>, 2> &pads, bool inPlay, int width,
                      int height) {
    // Long gaps (a pause, a slow frame) move the pointer no further than 50 ms would.
    const float dt = _timed ? std::min(0.05f, float(now - _now) / 1000.0f) : 0.0f;
    _now = now;
    _timed = true;
    if (!_focused)
        return;
    if (inPlay != _inPlay) {
        letGo();
        _inPlay = inPlay;
    }
    bool neutral = true;
    for (auto &[context, resolver] : _resolvers)
        for (int i = 0; i < 2; ++i)
            resolver.controller(i, pads[size_t(i)] ? &*pads[size_t(i)] : nullptr);
    // Nothing bound counts until all are let go: a stick held as the game
    // starts would otherwise push the pointer, and a button that left a menu
    // give an order.
    if (!_armed) {
        for (const Bound &bound : _bound)
            neutral &= std::abs(_resolvers.at(bound.context).value(bound.id)) < kNeutral;
        _armed = neutral;
    }
    movePointer(dt, width, height);
    sync();
    for (auto &[context, resolver] : _resolvers)
        resolver.beginFrame();
}

void Controls::movePointer(float dt, int width, int height) {
    float dx = value(kPointer, "right") - value(kPointer, "left");
    float dy = value(kPointer, "down") - value(kPointer, "up");
    for (const Bound &bound : _bound) {
        if (bound.context != kPointer || !allControls()[bound.control].analogue)
            continue;
        if (bound.keysHeld.empty() && bound.buttonsHeld.empty())
            continue;
        dx += bound.id == "right" ? 1.0f : bound.id == "left" ? -1.0f : 0.0f;
        dy += bound.id == "down" ? 1.0f : bound.id == "up" ? -1.0f : 0.0f;
    }
    const int oldX = int(_x);
    const int oldY = int(_y);
    _x = std::clamp(_x + kPointerSpeed * dt * std::clamp(dx, -1.0f, 1.0f), 0.0f, float(width - 1));
    _y = std::clamp(_y + kPointerSpeed * dt * std::clamp(dy, -1.0f, 1.0f), 0.0f, float(height - 1));
    if (int(_x) == oldX && int(_y) == oldY)
        return;
    Event move;
    move.type = EventType::kMouseMove;
    move.mouseX = int(_x);
    move.mouseY = int(_y);
    _send(move);
}

void Controls::sync() {
    // A menu's or a name's letters aren't commands, whatever is bound to them.
    const auto wanted = [&](const Bound &bound) {
        return !bound.keysHeld.empty() || !bound.buttonsHeld.empty() ||
               ((_inPlay || bound.context == kPointer) && value(bound.context, bound.id) >= kPressed);
    };
    const std::vector<Control> &controls = allControls();
    for (Bound &bound : _bound) {
        if (controls[bound.control].analogue)
            continue;
        const bool down = wanted(bound);
        if (down == bound.pressed || (!down && _now < bound.pressedAt + kShortestPress))
            continue;
        press(bound, down);
    }
    syncModifiers();
}

void Controls::press(Bound &bound, bool down) {
    const Control &control = allControls()[bound.control];
    if (down) {
        bound.pressedAt = _now;
        // Shift held stays with an order, which it queues.
        const Chord own = control.own.empty() ? Chord{} : chordOf(control.own.front());
        bound.withMods = uint16_t(own.mods | (own.anyShift ? _modsSent & keymod::kShift : 0));
    }
    bound.pressed = down;
    if (control.holds)
        return;
    if (const auto button = buttonOf(control.own.front())) {
        syncModifiers();
        sendButton(*button, down);
        return;
    }
    const uint32_t key = chordOf(control.own.front()).key;
    if (down) {
        syncModifiers();
        sendKey(key, true);
    } else {
        sendKey(key, false);
    }
}

void Controls::syncModifiers() {
    uint16_t mods = 0;
    for (const uint32_t key : _modifierKeys)
        mods |= modifierOf(key);
    for (const Bound &bound : _bound)
        if (bound.pressed)
            mods |= allControls()[bound.control].holds;
    // While a key is pressed for an action, the game sees that key's modifiers and no others.
    const std::vector<Control> &controls = allControls();
    for (const Bound &bound : _bound)
        if (bound.pressed && !controls[bound.control].holds && controls[bound.control].own.front().starts_with("key:"))
            mods = bound.withMods;
    constexpr std::pair<uint16_t, uint32_t> kKeys[] = {
        {keymod::kShift, key::kLShift}, {keymod::kCtrl, key::kLCtrl}, {keymod::kAlt, key::kLAlt}};
    for (const auto &[bit, key] : kKeys)
        if ((mods ^ _modsSent) & bit)
            sendKey(key, (mods & bit) != 0);
    _modsSent = mods;
}

void Controls::sendKey(uint32_t key, bool down) {
    Event ev;
    ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    ev.key = key;
    _send(ev);
}

void Controls::sendButton(MouseButton button, bool down) {
    Event ev;
    ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    ev.button = button;
    ev.clicks = 1;
    ev.mouseX = int(_x);
    ev.mouseY = int(_y);
    _send(ev);
}

void Controls::letGo() {
    _armed = false;
    for (Bound &bound : _bound) {
        bound.keysHeld.clear();
        bound.buttonsHeld.clear();
        if (bound.pressed)
            press(bound, false);
    }
    syncModifiers();
}

void Controls::release() {
    for (auto &[context, resolver] : _resolvers)
        resolver.clear();
    _modifierKeys.clear();
    letGo();
    for (const uint32_t key : _keysPassed)
        sendKey(key, false);
    _keysPassed.clear();
    for (const MouseButton button : _buttonsPassed)
        sendButton(button, false);
    _buttonsPassed.clear();
    _timed = false;
}

} // namespace reluva::starcraft

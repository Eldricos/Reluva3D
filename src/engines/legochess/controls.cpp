// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/controls.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace reluva::legochess {

namespace {

constexpr const char *kContext = "game";
constexpr const char *kSelect = "select";

// A control that's one of the program's keys, with Shift or without.
struct KeyControl {
    const char *id;
    const char *label;
    std::vector<std::string> defaults;
    uint32_t key;
    bool shift = false;
};

// What each does is in the program's play loop (0x40d480), but Skip and
// Cancel, which its films and screens look for themselves.
const std::vector<KeyControl> &keyControls() {
    static const std::vector<KeyControl> kControls = {
        {"square_left", "Square Left", {"key:LeftArrow", "pad:GamepadDpadLeft"}, key::kLeft},
        {"square_right", "Square Right", {"key:RightArrow", "pad:GamepadDpadRight"}, key::kRight},
        {"square_up", "Square Up", {"key:UpArrow", "pad:GamepadDpadUp"}, key::kUp},
        {"square_down", "Square Down", {"key:DownArrow", "pad:GamepadDpadDown"}, key::kDown},
        {"choose_square", "Choose Square", {"key:Enter", "pad:GamepadFaceLeft"}, key::kReturn},
        {"view_left", "Rotate View Left", {"key:Shift+LeftArrow", "axis:2-"}, key::kLeft, true},
        {"view_right", "Rotate View Right", {"key:Shift+RightArrow", "axis:2+"}, key::kRight, true},
        {"view_up", "Tilt View Up", {"key:Shift+UpArrow", "axis:3-"}, key::kUp, true},
        {"view_down", "Tilt View Down", {"key:Shift+DownArrow", "axis:3+"}, key::kDown, true},
        {"next_button", "Pointer to Next Button", {"key:Tab", "pad:GamepadR1"}, key::kTab},
        {"settings", "Settings", {"key:F1", "pad:GamepadStart"}, key::kF1},
        {"skip", "Skip Film or Credits", {"key:Space", "pad:GamepadFaceUp"}, key::kSpace},
        {"cancel", "Cancel", {"key:Escape", "pad:GamepadFaceRight"}, key::kEscape},
        {"delete_player", "Delete Player", {"key:Delete"}, key::kDelete},
    };
    return kControls;
}

input::Action action(const char *id, const char *label, std::vector<std::string> defaults, bool analogue = false) {
    input::Action a;
    a.id = id;
    a.label = label;
    a.context = kContext;
    a.defaultBindings = std::move(defaults);
    a.analogue = analogue;
    a.exclusive = true;
    return a;
}

const char *tokenOf(MouseButton button) {
    switch (button) {
    case MouseButton::kLeft:
        return "mouse:left";
    case MouseButton::kRight:
        return "mouse:right";
    case MouseButton::kMiddle:
        return "mouse:middle";
    default:
        return "";
    }
}

} // namespace

const std::vector<input::Action> &actions() {
    static const std::vector<input::Action> kActions = [] {
        std::vector<input::Action> out;
        out.push_back(action(kSelect, "Select", {"mouse:left", "pad:GamepadFaceDown"}));
        out.push_back(action("pointer_left", "Pointer Left", {"axis:0-"}, true));
        out.push_back(action("pointer_right", "Pointer Right", {"axis:0+"}, true));
        out.push_back(action("pointer_up", "Pointer Up", {"axis:1-"}, true));
        out.push_back(action("pointer_down", "Pointer Down", {"axis:1+"}, true));
        for (const KeyControl &c : keyControls())
            out.push_back(action(c.id, c.label, c.defaults));
        return out;
    }();
    return kActions;
}

Controls::Controls(const std::map<std::string, std::string> &settings) {
    _resolver.configure(actions(), settings);
    _resolver.setContext(kContext);
    for (const input::Action &a : actions()) {
        const auto changed = settings.find(input::bindingKey(a));
        const std::vector<std::string> tokens =
            changed == settings.end() ? a.defaultBindings : input::bindings(changed->second);
        _bound.insert(_bound.end(), tokens.begin(), tokens.end());
    }
}

bool Controls::isOn(const char *id) const {
    return _armed && std::abs(_resolver.value(id)) >= 0.5f;
}

bool Controls::setTyping(bool typing) {
    if (typing == _typing)
        return false;
    _typing = typing;
    // A key that's a control isn't one as the field opens, nor the other
    // way round as it closes.
    _resolver.clear();
    _armed = false;
    return true;
}

void Controls::event(const Event &event, bool typing) {
    if (event.type == EventType::kFocusLost || event.type == EventType::kFocusGained) {
        release();
        _focused = event.type == EventType::kFocusGained;
        return;
    }
    if (!_focused)
        return;
    setTyping(typing);
    switch (event.type) {
    case EventType::kMouseMove: {
        Event move = event;
        _mouseX = event.mouseX;
        _mouseY = event.mouseY;
        move.moveX = 0;
        move.moveY = 0;
        send(move);
        return;
    }
    case EventType::kKeyDown:
        if (typing && !event.repeat)
            _plainKeys.insert(event.key);
        else if (event.repeat && _plainKeys.contains(event.key))
            sendKey(event.key, true, true); // Windows repeats a letter held
        break;
    case EventType::kKeyUp:
        _plainKeys.erase(event.key);
        break;
    case EventType::kMouseDown:
        _mouseX = event.mouseX;
        _mouseY = event.mouseY;
        if (typing ||
            (event.button != MouseButton::kLeft && !input::reservesNativeBinding(_bound, tokenOf(event.button), {})))
            _plainButtons.insert(event.button);
        break;
    case EventType::kMouseUp:
        _mouseX = event.mouseX;
        _mouseY = event.mouseY;
        _plainButtons.erase(event.button);
        break;
    default:
        break;
    }
    // While a name is typed only a controller is still what it's bound to.
    const bool isKeyboardOrMouse = event.type == EventType::kKeyDown || event.type == EventType::kMouseDown ||
                                   event.type == EventType::kMouseWheel;
    if (!event.repeat && (!typing || !isKeyboardOrMouse))
        _resolver.event(event);
    sync();
    if (event.type == EventType::kMouseWheel) {
        _resolver.clearWheel();
        sync();
    }
}

void Controls::update(bool typing, uint64_t now, int width) {
    if (!_focused)
        return;
    // As it changes, the controllers' state is gone too, not let go.
    const bool changed = setTyping(typing);
    if (!_armed && !changed)
        _armed = std::ranges::all_of(actions(), [this](const input::Action &a) { //
            return std::abs(_resolver.value(a.id)) < 0.5f;
        });
    sync();
    movePointer(now, width);
    _resolver.beginFrame();
}

void Controls::movePointer(uint64_t now, int width) {
    // No more than a twentieth of a second at once, after a wait.
    const float seconds = _last ? float(std::min<uint64_t>(now - _last, 50)) / 1000 : 0;
    _last = now;
    if (!_armed)
        return;
    const auto axis = [this](const char *less, const char *more) {
        return std::clamp(std::abs(_resolver.value(more)), 0.0f, 1.0f) -
               std::clamp(std::abs(_resolver.value(less)), 0.0f, 1.0f);
    };
    // Across the picture in a second and a third.
    const float speed = float(width) * 0.75f * seconds;
    _partX += axis("pointer_left", "pointer_right") * speed;
    _partY += axis("pointer_up", "pointer_down") * speed;
    Event move;
    move.type = EventType::kMouseMove;
    move.mouseX = _mouseX;
    move.mouseY = _mouseY;
    move.moveX = std::trunc(_partX);
    move.moveY = std::trunc(_partY);
    _partX -= move.moveX;
    _partY -= move.moveY;
    if (move.moveX != 0 || move.moveY != 0)
        send(move);
}

void Controls::sync() {
    std::set<uint32_t> keys = _plainKeys;
    std::set<MouseButton> buttons = _plainButtons;
    for (const KeyControl &c : keyControls())
        if (isOn(c.id)) {
            keys.insert(c.key);
            if (c.shift)
                keys.insert(key::kLShift);
        }
    if (isOn(kSelect))
        buttons.insert(MouseButton::kLeft);

    // Shift goes down before the key it's for, and up after it: alone, an
    // arrow moves the square.
    std::vector<uint32_t> up;
    std::vector<uint32_t> down;
    std::ranges::set_difference(_sentKeys, keys, std::back_inserter(up));
    std::ranges::set_difference(keys, _sentKeys, std::back_inserter(down));
    const auto isShift = [](uint32_t k) { return k == key::kLShift; };
    std::ranges::stable_partition(up, std::not_fn(isShift));
    std::ranges::stable_partition(down, isShift);
    for (const uint32_t k : up)
        sendKey(k, false);
    for (const uint32_t k : down)
        sendKey(k, true);
    for (const MouseButton b : {MouseButton::kLeft, MouseButton::kRight, MouseButton::kMiddle})
        if (buttons.contains(b) != _sentButtons.contains(b))
            sendButton(b, buttons.contains(b));
    _sentKeys = std::move(keys);
    _sentButtons = std::move(buttons);
}

void Controls::release() {
    _resolver.clear();
    _armed = false;
    _plainKeys.clear();
    _plainButtons.clear();
    _last = 0;
    sync();
}

void Controls::sendKey(uint32_t key, bool down, bool repeat) const {
    Event e;
    e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    e.key = key;
    e.repeat = repeat;
    send(e);
}

void Controls::sendButton(MouseButton button, bool down) const {
    Event e;
    e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    e.button = button;
    e.mouseX = _mouseX;
    e.mouseY = _mouseY;
    send(e);
}

} // namespace reluva::legochess

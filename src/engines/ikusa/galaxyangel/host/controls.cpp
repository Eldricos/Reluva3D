// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/host/controls.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::ikusa::galaxyangel {

namespace {

// What a control is to the game, besides a key.
constexpr int kLeftButton = 0;
constexpr int kRightButton = 1;
constexpr int kNoButton = -1;

struct Control {
    const char *context;
    const char *id;
    const char *label;
    std::vector<std::string> defaults;
    uint32_t key = 0; // events.h's; 0 and no button for the pointer's
    int button = kNoButton;
};

constexpr const char *kContexts[] = {"game", "story", "battle"}; // as Controls::Part has them

// The keys are those the program looks for: the story's (0x4233d0, 0x423710),
// with Ctrl (0x4246f3), and a battle's (0x4176e0). The other screens' are
// among the story's (0x40c4d0, 0x410a90, 0x413380).
const std::vector<Control> &controls() {
    static const std::vector<Control> kControls = {
        {"game", "left_click", "Select or Go On", {"mouse:left", "pad:GamepadFaceDown"}, 0, kLeftButton},
        {"game", "right_click", "Cancel, Menu or Hide Text", {"mouse:right", "pad:GamepadFaceRight"}, 0, kRightButton},
        {"game", "pointer_left", "Pointer Left", {"axis:0-"}},
        {"game", "pointer_right", "Pointer Right", {"axis:0+"}},
        {"game", "pointer_up", "Pointer Up", {"axis:1-"}},
        {"game", "pointer_down", "Pointer Down", {"axis:1+"}},
        {"game", "escape", "Close, Menu or Skip Movie", {"key:Escape", "pad:GamepadStart"}, key::kEscape},

        {"story", "go_on", "Go On or Choose", {"key:Enter", "key:KeypadEnter", "pad:GamepadFaceLeft"}, key::kReturn},
        {"story", "previous", "Previous Choice", {"key:UpArrow", "key:LeftArrow", "pad:GamepadDpadUp"}, key::kUp},
        {"story", "next", "Next Choice", {"key:DownArrow", "key:RightArrow", "pad:GamepadDpadDown"}, key::kDown},
        {"story", "hurry", "Hurry While Held", {"key:LeftCtrl", "key:RightCtrl", "axis:5+"}, key::kLCtrl},
        {"story", "hide_text", "Hide or Show Text", {"key:Space", "pad:GamepadFaceUp"}, key::kSpace},
        {"story", "earlier", "Earlier Text", {"key:PageUp", "pad:GamepadL1"}, key::kPageUp},
        {"story", "later", "Later Text", {"key:PageDown", "pad:GamepadR1"}, key::kPageDown},

        {"battle", "ship_0", "Choose the Elsior", {"key:0"}, '0'},
        {"battle", "ship_1", "Choose Ship 1", {"key:1"}, '1'},
        {"battle", "ship_2", "Choose Ship 2", {"key:2"}, '2'},
        {"battle", "ship_3", "Choose Ship 3", {"key:3"}, '3'},
        {"battle", "ship_4", "Choose Ship 4", {"key:4"}, '4'},
        {"battle", "ship_5", "Choose Ship 5", {"key:5"}, '5'},
        {"battle", "ship_before", "Previous Ship", {"key:PageUp", "pad:GamepadL1"}, key::kPageUp},
        {"battle", "ship_after", "Next Ship", {"key:PageDown", "pad:GamepadR1"}, key::kPageDown},
        {"battle", "attack", "Attack", {"key:A", "pad:GamepadFaceLeft"}, 'a'},
        {"battle", "special", "Special Attack", {"key:F", "pad:GamepadFaceUp"}, 'f'},
        {"battle", "move", "Move", {"key:M"}, 'm'},
        {"battle", "guard", "Guard", {"key:G"}, 'g'},
        {"battle", "supply", "Return for Repairs", {"key:S"}, 's'},
        {"battle", "wait", "Wait", {"key:H"}, 'h'},
        {"battle", "ship_facts", "Ship Information", {"key:I"}, 'i'},
        {"battle", "goals", "Battle Information", {"key:O"}, 'o'},
        {"battle", "stop_clock", "Stop or Start the Clock", {"key:P", "pad:GamepadBack"}, 'p'},
        {"battle", "overview", "Overview", {"key:C", "pad:GamepadR3"}, 'c'},
        {"battle", "look_at_ship", "Look at the Chosen Ship", {"key:Space", "pad:GamepadL3"}, key::kSpace},
        {"battle", "turn_left", "Turn View Left", {"key:LeftArrow", "axis:2-"}, key::kLeft},
        {"battle", "turn_right", "Turn View Right", {"key:RightArrow", "axis:2+"}, key::kRight},
        {"battle", "turn_up", "Tilt View Up", {"key:UpArrow", "axis:3-"}, key::kUp},
        {"battle", "turn_down", "Tilt View Down", {"key:DownArrow", "axis:3+"}, key::kDown},
        {"battle", "move_left", "Move View Left", {"key:Keypad4", "pad:GamepadDpadLeft"}, key::kKp0 + 4},
        {"battle", "move_right", "Move View Right", {"key:Keypad6", "pad:GamepadDpadRight"}, key::kKp0 + 6},
        {"battle", "move_up", "Move View Up", {"key:Keypad8", "pad:GamepadDpadUp"}, key::kKp0 + 8},
        {"battle", "move_down", "Move View Down", {"key:Keypad2", "pad:GamepadDpadDown"}, key::kKp0 + 2},
        {"battle", "nearer", "View Nearer", {"key:KeypadAdd", "axis:5+"}, key::kKpPlus},
        {"battle", "further", "View Further", {"key:KeypadSubtract", "axis:4+"}, key::kKpMinus},
        {"battle", "nearest", "View as Near as It Goes", {"key:Home"}, key::kHome},
        {"battle", "furthest", "View as Far as It Goes", {"key:End"}, key::kEnd},
        {"battle", "small_map", "Change the Small Map", {"key:W"}, 'w'},
        {"battle", "go_on", "Go On", {"key:Enter", "key:KeypadEnter"}, key::kReturn},
        {"battle", "smooth_view", "Smooth View On or Off", {"key:F2"}, key::kF1 + 1},
        {"battle", "turn_with_ship", "View Turns with Ship On or Off", {"key:F3"}, key::kF1 + 2},
        {"battle", "automatic_view", "Automatic View On or Off", {"key:F4"}, key::kF1 + 3},
        {"battle", "ship_labels", "Change the Ships' Labels", {"key:F5"}, key::kF1 + 4},
        {"battle", "map_panel", "Show or Hide the Small Map", {"key:F6"}, key::kF1 + 5},
        {"battle", "button_panel", "Show or Hide the Buttons", {"key:F7"}, key::kF1 + 6},
        {"battle", "target_marks", "Show or Hide Target Marks", {"key:F8"}, key::kF1 + 7},
    };
    return kControls;
}

constexpr float kPointerSpeed = 420; // the picture's pixels a second

int buttonOf(MouseButton button) {
    return button == MouseButton::kLeft     ? kLeftButton
           : button == MouseButton::kRight  ? kRightButton
           : button == MouseButton::kMiddle ? 2
                                            : kNoButton;
}

std::string tokenOf(MouseButton button) {
    return button == MouseButton::kLeft ? "mouse:left" : button == MouseButton::kRight ? "mouse:right" : "mouse:middle";
}

} // namespace

const std::vector<input::Action> &actions() {
    static const std::vector<input::Action> kActions = [] {
        std::vector<input::Action> out;
        for (const Control &c : controls()) {
            input::Action a;
            a.id = c.id;
            a.label = c.label;
            a.context = c.context;
            a.defaultBindings = c.defaults;
            out.push_back(std::move(a));
        }
        return out;
    }();
    return kActions;
}

Controls::Controls(const std::map<std::string, std::string> &settings) : _held(controls().size()) {
    for (const input::Action &a : actions()) {
        const auto own = settings.find(input::bindingKey(a));
        _isChanged.push_back(own != settings.end());
        _bound.push_back(_isChanged.back() ? input::bindings(own->second) : a.defaultBindings);
    }
    for (size_t i = 0; i < _resolvers.size(); ++i) {
        _resolvers[i].configure(actions(), settings);
        _resolvers[i].setContext(kContexts[i]);
    }
}

Controls::Part Controls::partOf(const char *context) {
    return Part(std::ranges::find(kContexts, std::string_view(context)) - std::begin(kContexts));
}

void Controls::setBattle(bool battle) {
    if (battle == _battle)
        return;
    _battle = battle;
    look();
}

// Whether the game isn't to have an input as it is: a control is on by it, or
// had it before the player bound that to something else.
bool Controls::isTaken(const Event &event) const {
    const auto isIn = [&](const std::vector<std::string> &tokens) {
        if (event.type == EventType::kKeyDown)
            return input::reservesNativeKey(tokens, event.key);
        const std::string token = event.type == EventType::kMouseWheel ? (event.wheelY > 0 ? "wheel:up" : "wheel:down")
                                                                       : tokenOf(event.button);
        return std::ranges::find(tokens, token) != tokens.end();
    };
    for (size_t i = 0; i < controls().size(); ++i) {
        if (!isShown(partOf(controls()[i].context)))
            continue;
        const bool on = _held[i];
        if ((isIn(controls()[i].defaults) && (on || _isChanged[i])) || (on && isIn(_bound[i])))
            return true;
    }
    return false;
}

void Controls::event(const Event &event) {
    switch (event.type) {
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        release();
        return;
    case EventType::kMouseMove:
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        _x = float(event.mouseX);
        _y = float(event.mouseY);
        pointer(event.mouseX, event.mouseY);
        break;
    default:
        break;
    }
    const auto count = [this] { return std::ranges::count(_held, true); };
    const auto before = count();
    for (input::Resolver &r : _resolvers)
        r.event(event);
    look();
    const int which = buttonOf(event.button);
    if (event.type == EventType::kKeyUp && _plainKeys.erase(event.key))
        sendKey(event.key, false);
    else if (event.type == EventType::kMouseUp && which >= 0 && std::exchange(_plainButtons[size_t(which)], false))
        sendButton(size_t(which), false);
    else if (count() > before || event.repeat)
        return;
    else if (event.type == EventType::kKeyDown && !isTaken(event)) {
        if (_plainKeys.insert(event.key).second)
            sendKey(event.key, true);
    } else if (event.type == EventType::kMouseDown && which >= 0 && !isTaken(event)) {
        if (!std::exchange(_plainButtons[size_t(which)], true))
            sendButton(size_t(which), true);
    } else if (event.type == EventType::kMouseWheel && !isTaken(event))
        wheel(event.wheelY);
}

void Controls::update(const GamepadState *pad, int width, int height, uint64_t now) {
    for (input::Resolver &r : _resolvers)
        r.controller(0, pad);
    look();
    movePointer(width, height, now);
    for (input::Resolver &r : _resolvers)
        r.beginFrame();
}

void Controls::pointerIsAt(int x, int y) {
    if (int(_x) == x && int(_y) == y)
        return; // with the part of a pixel the stick has got to
    _x = float(x);
    _y = float(y);
}

void Controls::movePointer(int width, int height, uint64_t now) {
    const float seconds = float(std::min<uint64_t>(now - std::exchange(_last, now), 50)) / 1000;
    const auto along = [this](const char *less, const char *more) {
        const auto value = [this](const char *id) {
            return std::clamp(std::fabs(_resolvers[kGame].value(id)), 0.f, 1.f);
        };
        return value(more) - value(less);
    };
    const float right = along("pointer_left", "pointer_right");
    const float down = along("pointer_up", "pointer_down");
    if ((right == 0 && down == 0) || width <= 0 || height <= 0)
        return;
    _x = std::clamp(_x + right * kPointerSpeed * seconds, 0.f, float(width - 1));
    _y = std::clamp(_y + down * kPointerSpeed * seconds, 0.f, float(height - 1));
    pointer(int(_x), int(_y));
}

// Presses the controls the player now holds, and lets go of the others.
void Controls::look() {
    for (size_t i = 0; i < controls().size(); ++i) {
        const Control &c = controls()[i];
        const Part part = partOf(c.context);
        const bool on = isShown(part) && std::fabs(_resolvers[part].value(c.id)) > 0.5f;
        if (on != _held[i]) {
            _held[i] = on;
            press(i, on);
        }
    }
}

void Controls::press(size_t control, bool down) {
    const Control &c = controls()[control];
    if (c.button != kNoButton)
        sendButton(size_t(c.button), down);
    else if (c.key)
        sendKey(c.key, down);
}

// Two inputs may hold one of the game's keys: it's down till both are let go.
void Controls::sendKey(uint32_t gameKey, bool down) {
    int &holders = _keys[gameKey];
    holders = std::max(0, holders + (down ? 1 : -1));
    if (holders == (down ? 1 : 0))
        key(gameKey, down);
}

void Controls::sendButton(size_t gameButton, bool down) {
    int &holders = _buttons[gameButton];
    holders = std::max(0, holders + (down ? 1 : -1));
    if (holders == (down ? 1 : 0))
        button(int(gameButton), down);
}

void Controls::release() {
    for (input::Resolver &r : _resolvers)
        r.clear();
    look();
    for (const uint32_t k : std::exchange(_plainKeys, {}))
        sendKey(k, false);
    for (size_t i = 0; i < _plainButtons.size(); ++i)
        if (std::exchange(_plainButtons[i], false))
            sendButton(i, false);
}

} // namespace reluva::ikusa::galaxyangel

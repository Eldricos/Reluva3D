// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/controls.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <string_view>

namespace reluva::agi {

namespace {

const char *const kContext = "play";

// How far a stick is pushed before it counts.
constexpr float kPushed = 0.5f;

/** A key without a character, as the BIOS gives it: its scan code in the high byte. */
constexpr uint16_t scanCode(uint8_t code) {
    return uint16_t(code << 8);
}

/** The ways to walk, as steps right and down. */
struct Walk {
    const char *id;
    const char *label;
    int right;
    int down;
    std::vector<std::string> bindings;
};

/** The actions that are a key of the original's. */
struct KeyAction {
    const char *id;
    const char *label;
    uint16_t key;
    std::vector<std::string> bindings;
};

const std::vector<Walk> &walks() {
    static const std::vector<Walk> kWalks = {
        {"up", "Walk Up", 0, -1, {"key:UpArrow", "key:Keypad8", "pad:GamepadDpadUp", "axis:1-"}},
        {"up_right", "Walk Up and Right", 1, -1, {"key:PageUp", "key:Keypad9"}},
        {"right", "Walk Right", 1, 0, {"key:RightArrow", "key:Keypad6", "pad:GamepadDpadRight", "axis:0+"}},
        {"down_right", "Walk Down and Right", 1, 1, {"key:PageDown", "key:Keypad3"}},
        {"down", "Walk Down", 0, 1, {"key:DownArrow", "key:Keypad2", "pad:GamepadDpadDown", "axis:1+"}},
        {"down_left", "Walk Down and Left", -1, 1, {"key:End", "key:Keypad1"}},
        {"left", "Walk Left", -1, 0, {"key:LeftArrow", "key:Keypad4", "pad:GamepadDpadLeft", "axis:0-"}},
        {"up_left", "Walk Up and Left", -1, -1, {"key:Home", "key:Keypad7"}}};
    return kWalks;
}

// The game's own, by logic 101's set.key actions, but for those of the
// joystick and the monitor, which do nothing in Reluva.
const std::vector<KeyAction> &keyActions() {
    static const std::vector<KeyAction> kKeyActions = {
        {"accept",
         "Choose, or Close a Message",
         pckey::kEnter,
         {"key:Enter", "key:KeypadEnter", "pad:GamepadFaceDown"}},
        {"menu", "Menu, or Cancel", pckey::kEscape, {"key:Escape", "pad:GamepadStart"}},
        {"help", "Help", scanCode(0x3b), {"key:F1"}},
        {"sound", "Sound On or Off", scanCode(0x3c), {"key:F2", "key:Ctrl+S"}},
        {"save", "Put Away My Game", scanCode(0x3f), {"key:F5"}},
        {"restore", "Begin Where I Left Off", scanCode(0x41), {"key:F7"}},
        {"restart", "Begin a Brand New Game", scanCode(0x43), {"key:F9"}},
        {"quit", "Quit This Game", scanCode(0x2c), {"key:Alt+Z"}},
        {"louder", "Louder", '=', {"key:Equal", "key:KeypadAdd"}},
        {"quieter", "Quieter", '-', {"key:Minus", "key:KeypadSubtract"}}};
    return kKeyActions;
}

/** The direction of a step, as the game numbers them: up is 1, and on clockwise. */
uint8_t directionOf(int right, int down) {
    constexpr uint8_t kDirections[3][3] = {{8, 1, 2}, {7, 0, 3}, {6, 5, 4}};
    return kDirections[std::clamp(down, -1, 1) + 1][std::clamp(right, -1, 1) + 1];
}

} // namespace

std::vector<input::Action> playActions() {
    std::vector<input::Action> actions;
    for (const Walk &walk : walks())
        actions.push_back({walk.id, walk.label, kContext, walk.bindings});
    for (const KeyAction &action : keyActions())
        actions.push_back({action.id, action.label, kContext, action.bindings});
    return actions;
}

Controls::Controls(const std::map<std::string, std::string> &settings) : _held(keyActions().size()) {
    const std::vector<input::Action> actions = playActions();
    for (const input::Action &action : actions) {
        const auto found = settings.find(input::bindingKey(action));
        const std::vector<std::string> tokens =
            found != settings.end() ? input::bindings(found->second) : action.defaultBindings;
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
}

void Controls::event(const Event &ev, InputQueue &queue) {
    _resolver.event(ev);
    if (ev.type == EventType::kTextInput) {
        for (const char character : std::string_view(ev.text)) {
            const bool printable = character >= ' ' && character < 0x7f;
            // One bound to an action is that action's, not a letter, unless a line is typed in.
            if (printable &&
                (_typing || !input::reservesNativeKey(_reserved, uint32_t(std::tolower(uint8_t(character))))))
                queue.addKey(uint8_t(character));
        }
    }
    if (ev.type == EventType::kKeyDown) {
        const bool clears = (ev.mods & keymod::kCtrl) && (ev.key == 'c' || ev.key == 'x');
        if (_typing && clears)
            queue.addKey(ev.key == 'c' ? pckey::kCtrlC : pckey::kCtrlX);
        else if (ev.key == key::kBackspace && (_typing || !input::reservesNativeKey(_reserved, ev.key)))
            queue.addKey(pckey::kBackspace);
        else if (_typing && ev.key == key::kReturn && !input::reservesNativeKey(_reserved, ev.key))
            queue.addKey(pckey::kEnter);
    }
    sample(queue);
}

void Controls::step(const std::array<const GamepadState *, 2> &pads, InputQueue &queue) {
    // The mouse's movement and the wheel are over once their event has been
    // taken, so that the next turn of the wheel counts as another.
    _resolver.beginFrame();
    for (int player = 0; player < 2; ++player)
        _resolver.controller(player, pads[size_t(player)]);
    sample(queue);
}

void Controls::sample(InputQueue &queue) {
    int right = 0;
    int down = 0;
    for (const Walk &walk : walks()) {
        if (_resolver.value(walk.id) < kPushed)
            continue;
        right += walk.right;
        down += walk.down;
    }
    // A quick tap is let go before the game has taken it, and would be lost:
    // that waits until it has.
    const uint8_t direction = directionOf(right, down);
    if (direction != _direction && (direction != 0 || !queue.hasDirection())) {
        _direction = direction;
        queue.addDirection(direction);
    }
    const std::vector<KeyAction> &actions = keyActions();
    for (size_t i = 0; i < actions.size(); ++i) {
        const bool held = _resolver.value(actions[i].id) >= kPushed;
        const uint16_t key = actions[i].key;
        // What has a character comes as text while a line is typed in.
        if (held && !_held[i] && (!_typing || key < ' ' || key > 0xff))
            queue.addKey(key);
        _held[i] = held;
    }
}

} // namespace reluva::agi

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/controls.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace reluva::simant {

/** A control, and the key or button of the game's own that it is. */
struct Control {
    const char *context;
    const char *id;
    const char *label;
    std::vector<std::string> defaults; // the first is `key` with its modifiers
    uint32_t key = 0;                  // events.h's
    uint16_t modifiers = 0;
    int button = -1; // or a mouse button
    bool repeats = false;
};

namespace {

// How long a key is held at least: the game looks at Shift and Ctrl as they
// are when it gets to it, not as they were.
constexpr uint64_t kLeastMs = 100;
// As a keyboard repeats a key held down.
constexpr uint64_t kRepeatAfterMs = 400;
constexpr uint64_t kRepeatEveryMs = 33;

// Read from the program's accelerators and its keyboard routines (1:0de6, 1:0e8c, 1:8562, 1:3360).
const std::vector<Control> &controls() {
    using namespace keymod;
    static const std::vector<Control> kControls = {
        {"ant", "act", "Select or Move", {"mouse:left"}, 0, 0, 0},
        {"ant", "menu", "Ant Menu", {"mouse:right"}, 0, 0, 1},
        {"ant", "click_with_key", "Click with Keyboard", {"key:Space", "key:Insert"}, key::kSpace},
        {"ant", "pointer_left", "Pointer Left", {"key:LeftArrow"}, key::kLeft, 0, -1, true},
        {"ant", "pointer_right", "Pointer Right", {"key:RightArrow"}, key::kRight, 0, -1, true},
        {"ant", "pointer_up", "Pointer Up", {"key:UpArrow"}, key::kUp, 0, -1, true},
        {"ant", "pointer_down", "Pointer Down", {"key:DownArrow"}, key::kDown, 0, -1, true},
        {"ant", "center", "Center on Yellow Ant", {"key:Backspace"}, key::kBackspace},
        {"ant", "go_to", "Go to Yellow Ant", {"key:Shift+Backspace", "key:Home"}, key::kBackspace, kShift},
        {"ant", "recruit_5", "Recruit 5", {"key:1", "key:Keypad1"}, '1'},
        {"ant", "recruit_10", "Recruit 10", {"key:2", "key:Keypad2"}, '2'},
        {"ant", "recruit_all", "Recruit All", {"key:Ctrl+2", "key:Ctrl+Keypad2"}, '2', kCtrl},
        {"ant", "release_half", "Release Half", {"key:3", "key:Keypad3"}, '3'},
        {"ant", "release_all", "Release All", {"key:4", "key:Keypad4"}, '4'},
        {"ant", "exchange", "Exchange", {"key:X"}, 'x'},
        {"ant", "alarm", "Alarm Scent", {"key:0", "key:Keypad0"}, '0'},

        {"speed", "pause", "Pause Simulation", {"key:Shift+0"}, '0', kShift},
        {"speed", "slow", "Slow", {"key:Shift+1"}, '1', kShift},
        {"speed", "normal", "Normal", {"key:Shift+2"}, '2', kShift},
        {"speed", "fast", "Fast", {"key:Shift+3"}, '3', kShift},
        {"speed", "ultra", "Ultra", {"key:Shift+4"}, '4', kShift},

        {"view", "scroll_left", "Scroll Left", {"key:Ctrl+LeftArrow"}, key::kLeft, kCtrl, -1, true},
        {"view", "scroll_right", "Scroll Right", {"key:Ctrl+RightArrow"}, key::kRight, kCtrl, -1, true},
        {"view", "scroll_up", "Scroll Up", {"key:Ctrl+UpArrow"}, key::kUp, kCtrl, -1, true},
        {"view", "scroll_down", "Scroll Down", {"key:Ctrl+DownArrow"}, key::kDown, kCtrl, -1, true},
        {"view", "yard", "Yard", {"key:Ctrl+Y"}, 'y', kCtrl},
        {"view", "house", "House", {"key:Ctrl+5"}, '5', kCtrl},
        {"view", "strategic", "Strategic", {"key:Ctrl+6"}, '6', kCtrl},
        {"view", "graphic", "Graphic", {"key:Ctrl+7"}, '7', kCtrl},
        {"view", "surface", "Surface", {"key:Ctrl+8"}, '8', kCtrl},
        {"view", "black_nest", "Black Nest", {"key:Ctrl+9"}, '9', kCtrl},
        {"view", "red_nest", "Red Nest", {"key:Ctrl+0"}, '0', kCtrl},

        {"window", "edit", "Edit", {"key:Ctrl+E"}, 'e', kCtrl},
        {"window", "map", "Map", {"key:Ctrl+M"}, 'm', kCtrl},
        {"window", "behavior", "Behavior", {"key:Ctrl+B"}, 'b', kCtrl},
        {"window", "caste", "Caste", {"key:Ctrl+C"}, 'c', kCtrl},
        {"window", "history", "History", {"key:Ctrl+H"}, 'h', kCtrl},
        {"window", "info", "Info", {"key:Ctrl+I"}, 'i', kCtrl},
        {"window", "status", "Status", {"key:Ctrl+T"}, 't', kCtrl},
        {"window", "next", "Next Window", {"key:Ctrl+F6"}, key::kF1 + 5, kCtrl},
        {"window", "close", "Close Window", {"key:Ctrl+F4"}, key::kF1 + 3, kCtrl},
        {"window", "zoom", "Zoom Edit Window", {"key:Ctrl+Z"}, 'z', kCtrl},
        {"window", "move", "Move Window", {"key:Ctrl+P"}, 'p', kCtrl},

        {"game", "new", "New Game", {"key:Ctrl+N"}, 'n', kCtrl},
        {"game", "load", "Load Game", {"key:Ctrl+L"}, 'l', kCtrl},
        {"game", "save", "Save Game", {"key:Ctrl+S"}, 's', kCtrl},
        {"game", "save_as", "Save Game As", {"key:Ctrl+A"}, 'a', kCtrl},
        {"game", "quit", "Quit", {"key:Ctrl+Q"}, 'q', kCtrl},
        {"game", "autotrack", "AutoTrack", {"key:Ctrl+G"}, 'g', kCtrl},
        {"game", "music", "Music", {"key:Ctrl+J"}, 'j', kCtrl},
        {"game", "sound", "Sound Effects", {"key:Ctrl+K"}, 'k', kCtrl},

        {"help", "contents", "Help", {"key:F1"}, key::kF1},
        {"help", "pointer", "Help Pointer", {"key:Shift+F1", "key:Delete"}, key::kF1, kShift},
        {"help", "cancel_pointer", "Cancel Help Pointer", {"key:Escape"}, key::kEscape},
    };
    return kControls;
}

struct Modifier {
    uint16_t bit;
    uint32_t key;
};
constexpr std::array<Modifier, 3> kModifiers = {
    {{keymod::kShift, key::kLShift}, {keymod::kCtrl, key::kLCtrl}, {keymod::kAlt, key::kLAlt}}};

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

int buttonOf(MouseButton button) {
    switch (button) {
    case MouseButton::kLeft:
        return 0;
    case MouseButton::kRight:
        return 1;
    case MouseButton::kMiddle:
        return 2;
    default:
        return -1;
    }
}

// Whether a control's own key, by default, is this one.
bool isDefaultFor(const Control &control, uint32_t key, uint16_t mods) {
    input::Action alone;
    alone.id = "own";
    alone.context = "own";
    alone.defaultBindings = control.defaults;
    input::Resolver resolver;
    resolver.configure({alone}, {});
    resolver.setContext("own");
    Event e;
    e.type = EventType::kKeyDown;
    e.key = key;
    e.mods = mods;
    resolver.event(e);
    return resolver.value("own") != 0;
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
            a.exclusive = true;
            // The headings are for the player: all of them work at once.
            a.conflictContext = "simant";
            out.push_back(std::move(a));
        }
        return out;
    }();
    return kActions;
}

Controls::Controls(const std::map<std::string, std::string> &settings) {
    std::vector<std::string> contexts;
    for (const input::Action &a : actions())
        if (std::ranges::find(contexts, a.context) == contexts.end())
            contexts.push_back(a.context);
    for (const std::string &context : contexts) {
        input::Resolver &r = _resolvers.emplace_back();
        r.configure(actions(), settings);
        r.setContext(context);
    }
}

bool Controls::isOn(const Control &control) const {
    // A context has one resolver, and only its own actions have a value there.
    return std::ranges::any_of(_resolvers, [&](const input::Resolver &r) { return r.value(control.id) != 0; });
}

// A key the game would take for a control that the player has given another.
bool Controls::isOverridden(uint32_t key, uint16_t mods) const {
    return std::ranges::any_of(controls(), [&](const Control &c) { return isDefaultFor(c, key, mods); });
}

void Controls::event(const Event &event, bool plain, uint64_t now) {
    const bool isKey = event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
    const bool isButton = event.type == EventType::kMouseDown || event.type == EventType::kMouseUp;
    const bool down = event.type == EventType::kKeyDown || event.type == EventType::kMouseDown;
    if (isKey)
        if (const uint16_t bit = modifierOf(event.key)) {
            _modifiers = uint16_t(down ? _modifiers | bit : _modifiers & ~bit);
            setModifiers(event.inShortcut);
        }
    // Before anything else: what went as it was is let go so.
    if (event.type == EventType::kKeyUp && _plainKeys.erase(event.key))
        sendKey(event.key, false);
    if (event.type == EventType::kMouseUp && _plainButtons.erase(buttonOf(event.button)))
        button(buttonOf(event.button), false);

    if (!plain) {
        const auto held = [this] { return std::ranges::count_if(_held, [](const Held &h) { return h.wanted; }); };
        const auto before = held();
        for (input::Resolver &r : _resolvers)
            r.event(event);
        if (event.type == EventType::kKeyUp && modifierOf(event.key))
            for (const Control &c : controls())
                if (isOn(c) && std::ranges::none_of(_held, [&](const Held &h) { return h.control == &c; }))
                    _leftOver.insert(&c);
        look(plain, now);
        if (held() > before || !down)
            return;
        // A key that repeats does so by the control it's bound to.
        if (event.repeat && !_plainKeys.contains(event.key))
            return;
        if (isKey && isOverridden(event.key, event.mods))
            return;
        if (isButton && event.button != MouseButton::kMiddle)
            return;
    }
    if (isKey && down && !modifierOf(event.key)) {
        _plainKeys.insert(event.key);
        sendKey(event.key, true);
    } else if (isButton && down && buttonOf(event.button) >= 0) {
        _plainButtons.insert(buttonOf(event.button));
        button(buttonOf(event.button), true);
    }
}

void Controls::update(const GamepadState *pad, bool plain, uint64_t now) {
    for (input::Resolver &r : _resolvers) {
        if (plain)
            r.clear();
        else
            r.controller(0, pad);
    }
    look(plain, now);
    for (input::Resolver &r : _resolvers)
        r.beginFrame();
    for (Held &h : _held)
        if (h.wanted && h.control->repeats && now >= h.repeatAt) {
            send(*h.control, true);
            h.repeatAt = now + kRepeatEveryMs;
        }
}

// Presses the controls the player now holds, and lets go of the others once
// the game has had time to see them.
void Controls::look(bool plain, uint64_t now) {
    for (const Control &c : controls()) {
        bool on = !plain && isOn(c);
        if (!on)
            _leftOver.erase(&c);
        on = on && !_leftOver.contains(&c);
        const auto found = std::ranges::find_if(_held, [&](const Held &h) { return h.control == &c; });
        if (found != _held.end()) {
            if (on && !found->wanted) { // pressed again before it was let go
                send(c, false);
                send(c, true);
                found->since = now;
                found->repeatAt = now + kRepeatAfterMs;
            }
            found->wanted = on;
        } else if (on) {
            _held.push_back({&c, now, now + kRepeatAfterMs, true});
            setModifiers();
            send(c, true);
        }
    }
    const auto done = [&](const Held &h) {
        return !h.wanted && (plain || h.control->button >= 0 || now - h.since >= kLeastMs);
    };
    for (const Held &h : _held)
        if (done(h))
            send(*h.control, false);
    std::erase_if(_held, done);
    setModifiers();
}

void Controls::release() {
    for (input::Resolver &r : _resolvers)
        r.clear();
    for (const Held &h : _held)
        send(*h.control, false);
    _held.clear();
    _leftOver.clear();
    for (const uint32_t k : std::exchange(_plainKeys, {}))
        sendKey(k, false);
    for (const int b : std::exchange(_plainButtons, {}))
        button(b, false);
    _modifiers = 0;
    setModifiers(true); // as Alt+Tab, not Alt alone
}

void Controls::send(const Control &control, bool down) {
    if (control.button >= 0)
        button(control.button, down);
    else
        sendKey(control.key, down);
}

// The game is to have Shift and Ctrl as the last control pressed needs them,
// whatever the player holds to press it.
void Controls::setModifiers(bool inShortcut) {
    uint16_t wanted = _modifiers;
    for (const Held &h : _held)
        if (h.control->button < 0)
            wanted = h.control->modifiers;
    for (const Modifier &m : kModifiers)
        if ((wanted ^ _sentModifiers) & m.bit)
            sendKey(m.key, wanted & m.bit, inShortcut);
    _sentModifiers = wanted;
}

void Controls::sendKey(uint32_t key, bool down, bool inShortcut) const {
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    if (x86::windowsKey(key, virtualKey, scanCode))
        this->key(uint8_t(virtualKey), uint8_t(scanCode), down, inShortcut);
}

} // namespace reluva::simant

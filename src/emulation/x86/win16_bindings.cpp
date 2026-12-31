// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win16_bindings.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::x86 {

namespace {

// How long a key is held at least: a program may look at Shift and Ctrl as
// they are when it gets to a key, not as they were.
constexpr uint64_t kLeastMs = 100;
// As a keyboard repeats a key held down.
constexpr uint64_t kRepeatAfterMs = 400;
constexpr uint64_t kRepeatEveryMs = 33;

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
bool isDefaultFor(const Win16Control &control, uint32_t key, uint16_t mods) {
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

std::vector<input::Action> win16Actions(const std::vector<Win16Control> &controls) {
    std::vector<input::Action> actions;
    for (const Win16Control &c : controls) {
        input::Action a;
        a.id = c.id;
        a.label = c.label;
        a.context = c.context;
        a.defaultBindings = c.defaults;
        a.exclusive = true;
        // The headings are for the player: all of them work at once.
        a.conflictContext = "win16";
        actions.push_back(std::move(a));
    }
    return actions;
}

Win16Bindings::Win16Bindings(const std::vector<Win16Control> &controls,
                             const std::map<std::string, std::string> &settings)
    : _controls(controls) {
    const std::vector<input::Action> actions = win16Actions(controls);
    std::vector<std::string> contexts;
    for (const input::Action &a : actions)
        if (std::ranges::find(contexts, a.context) == contexts.end())
            contexts.push_back(a.context);
    for (const std::string &context : contexts) {
        input::Resolver &r = _resolvers.emplace_back();
        r.configure(actions, settings);
        r.setContext(context);
    }
}

bool Win16Bindings::isOn(const Win16Control &control) const {
    // A context has one resolver, and only its own actions have a value there.
    return std::ranges::any_of(_resolvers, [&](const input::Resolver &r) { return r.value(control.id) != 0; });
}

// A key the program would take for a control that the player has given another.
bool Win16Bindings::isOverridden(uint32_t key, uint16_t mods) const {
    return std::ranges::any_of(_controls, [&](const Win16Control &c) { return isDefaultFor(c, key, mods); });
}

void Win16Bindings::event(const Event &event, bool plain, uint64_t now) {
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
            for (const Win16Control &c : _controls)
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
        if (isButton && std::ranges::find(_controls, buttonOf(event.button), &Win16Control::button) != _controls.end())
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

void Win16Bindings::update(const GamepadState *pad, bool plain, uint64_t now) {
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
// the program has had time to see them.
void Win16Bindings::look(bool plain, uint64_t now) {
    for (const Win16Control &c : _controls) {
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

void Win16Bindings::release() {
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

void Win16Bindings::send(const Win16Control &control, bool down) {
    if (control.button >= 0)
        button(control.button, down);
    else
        sendKey(control.key, down);
}

// The program is to have Shift and Ctrl as the last control pressed needs them,
// whatever the player holds to press it.
void Win16Bindings::setModifiers(bool inShortcut) {
    uint16_t wanted = _modifiers;
    for (const Held &h : _held)
        if (h.control->button < 0)
            wanted = h.control->modifiers;
    for (const Modifier &m : kModifiers)
        if ((wanted ^ _sentModifiers) & m.bit)
            sendKey(m.key, wanted & m.bit, inShortcut);
    _sentModifiers = wanted;
}

void Win16Bindings::sendKey(uint32_t key, bool down, bool inShortcut) const {
    uint32_t virtualKey = 0;
    uint32_t scanCode = 0;
    if (windowsKey(key, virtualKey, scanCode))
        this->key(uint8_t(virtualKey), uint8_t(scanCode), down, inShortcut);
}

} // namespace reluva::x86

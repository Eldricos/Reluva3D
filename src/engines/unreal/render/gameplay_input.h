// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/input_actions.h"
#include <algorithm>
#include <cmath>

namespace reluva::unreal {

/** Explicit gameplay overrides; native defaults remain owned by the view. */
class GameplayInput {
public:
    void configure(const std::vector<input::Action> &actions, const std::map<std::string, std::string> &settings) {
        clear();
        _overrides.clear();
        _reserved.clear();
        std::vector<input::Action> selected;
        for (auto action : actions) {
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it == settings.end())
                continue;
            _overrides.insert(action.id);
            const auto tokens = input::bindings(it->second);
            _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            action.exclusive = true;
            selected.push_back(std::move(action));
        }
        _resolver.configure(selected, settings);
        _resolver.setContext("gameplay");
    }
    void clear() {
        _resolver.clear();
        _held.clear();
        _pulses.clear();
        _armed = false;
    }
    /** Context transitions retain physical state but discard output and pulses. */
    void suspend() {
        _resolver.beginFrame();
        _held.clear();
        _pulses.clear();
        _armed = false;
    }
    /** Console-owned presses and repeats must not seed a gameplay binding. */
    void event(const Event &ev, bool consoleConsumed = false) {
        if (ev.type == EventType::kKeyDown && (consoleConsumed || ev.repeat))
            return;
        _resolver.event(ev);
        if (ev.type == EventType::kFocusLost || ev.type == EventType::kJoyRemoved)
            suspend();
    }
    // Dispatch exec-style actions at event time and after polled samples.
    // Latch a digital press for the next simulation tick even if released.
    template<class Press>
    void capture(Press press) {
        for (const auto &id : {std::string("jump"), std::string("fire"), std::string("duck")}) {
            if (!overrides(id))
                continue;
            const bool down = amount(id, false) != 0;
            if (pressed(id, down)) {
                _pulses.insert(id);
                if (id != "duck")
                    press(id);
            }
        }
    }
    bool digital(const std::string &id, bool native) const { return amount(id, native) != 0 || _pulses.count(id); }
    template<class Press>
    void consumeWheel(Press press) {
        _resolver.clearWheel();
        capture(press);
    }
    void controller(int player, const GamepadState *pad) { _resolver.controller(player, pad); }
    void aliases(input::BindingAliases aliases) {
        _aliases = aliases;
        _resolver.setBindingAliases(std::move(aliases));
    }
    void beginFrame() {
        _resolver.beginFrame();
        _pulses.clear();
        for (auto it = _held.begin(); it != _held.end();) {
            if (_resolver.value(*it) == 0)
                it = _held.erase(it);
            else
                ++it;
        }
    }
    void rearm() {
        if (_armed)
            return;
        for (const auto &id : _overrides)
            if (std::abs(_resolver.value(id)) >= .05f)
                return;
        _armed = true;
    }
    bool overrides(const std::string &id) const { return _overrides.count(id) != 0; }
    float amount(const std::string &id, bool native) const {
        return overrides(id) ? (_armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f) : float(native);
    }
    bool pressed(const std::string &id, bool down) {
        if (!overrides(id))
            return false;
        if (!down) {
            _held.erase(id);
            return false;
        }
        return _held.insert(id).second;
    }
    bool reservesKey(uint32_t key) const { return input::reservesNativeKey(_reserved, key); }
    /** Whether an explicit mapping holds a button, by any name the event aliases give it (a pad's for a joybutton). */
    bool reservesButton(const std::string &token) const {
        return input::reservesNativeBinding(_reserved, token, _aliases);
    }
    float nativeMotion(char axis, float delta) const { return input::unreservedMouseMotion(_reserved, axis, delta); }

private:
    input::Resolver _resolver;
    std::set<std::string> _overrides;
    std::set<std::string> _held;
    std::set<std::string> _pulses;
    std::vector<std::string> _reserved;
    input::BindingAliases _aliases;
    bool _armed = false;
};
} // namespace reluva::unreal

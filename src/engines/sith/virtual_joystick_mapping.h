// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace reluva::sith {
// These actions describe the emulated device, not guessed bindings in the
// retail program. Its Setup controls remain the authority on game actions.
inline std::vector<input::Action> joystickActions() {
    std::vector<input::Action> actions;
    for (int player = 0; player < 2; ++player) {
        const std::string context = player ? "joystick2" : "joystick1";
        const std::string axis = player ? "axis2:" : "axis:";
        const std::string pad = player ? "pad2:" : "pad:";
        const char *axisNames[] = {"Left Stick X",  "Left Stick Y",         "Right Stick X",
                                   "Right Stick Y", "Brake / Left Trigger", "Accelerator / Right Trigger"};
        for (int i = 0; i < 6; ++i)
            actions.push_back({"axis" + std::to_string(i), axisNames[i], context, {axis + std::to_string(i)}, true});
        const char *names[] = {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",
                               "GamepadBack",     "GamepadGuide",     "GamepadStart",    "GamepadL3",
                               "GamepadR3",       "GamepadL1",        "GamepadR1",       "GamepadDpadUp",
                               "GamepadDpadDown", "GamepadDpadLeft",  "GamepadDpadRight"};
        for (int i = 0; i < kPadButtons; ++i) {
            if (i == kPadGuide)
                continue; // WINMM has no equivalent
            actions.push_back({"button" + std::to_string(i), names[i], context, {pad + names[i]}, false});
        }
    }
    for (auto &action : actions)
        action.conflictContext = "virtual-joysticks";
    return actions;
}

class VirtualJoystickMapping {
public:
    explicit VirtualJoystickMapping(const std::map<std::string, std::string> &settings) {
        std::vector<input::Action> overrides;
        std::map<std::string, std::string> values;
        for (auto action : joystickActions()) {
            const auto key = "binding." + action.context + "." + action.id;
            const auto it = settings.find(key);
            if (it == settings.end())
                continue;
            const int player = action.context == "joystick2" ? 1 : 0;
            _ids[player].push_back(action.id);
            const auto tokens = input::bindings(it->second);
            _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            action.id = action.context + "." + action.id;
            action.context = "virtual-joysticks";
            action.exclusive = true;
            values["binding." + action.context + "." + action.id] = it->second;
            overrides.push_back(std::move(action));
        }
        _resolver.configure(overrides, values);
        _resolver.setContext("virtual-joysticks");
    }

    /** Inputs bound elsewhere, kept from the game's joysticks in play. */
    void reserve(const std::vector<std::string> &tokens) {
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }

    void event(const Event &ev) {
        if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
            _focused = ev.type == EventType::kFocusGained;
            _resolver.clear();
            _armed = false;
            return;
        }
        if (_focused) {
            _resolver.event(ev);
            if (ev.type == EventType::kJoyRemoved) {
                _resolver.beginFrame();
                _armed = false;
            }
        }
    }

    void setGameplay(bool gameplay) {
        if (_gameplay != gameplay) {
            _gameplay = gameplay;
            _armed = false;
            // Retain held events to detect controls carried across the
            // transition; discard transient mouse and wheel movement.
            _resolver.beginFrame();
        }
    }

    template<class Receiver>
    void sample(System &sys, Receiver &player, bool enabled) {
        std::array<GamepadState, 2> pads{};
        std::array<bool, 2> connected{};
        for (int i = 0; i < 2; ++i)
            connected[i] = enabled && sys.readGamepad(i, pads[i]);
        input::BindingAliases aliases;
        if (sys.normalizedJoystickEvents())
            for (int i = 0; i < 2; ++i)
                input::addNormalizedEventAliases(aliases, i);
        _resolver.setBindingAliases(aliases);
        for (int j = 0; j < 2; ++j)
            _resolver.controller(j, connected[j] ? &pads[j] : nullptr);
        if (!enabled) {
            _resolver.beginFrame();
            _armed = false;
        }
        if (enabled && _focused && _gameplay && !_armed) {
            bool neutral = true;
            for (int i = 0; i < 2; ++i)
                for (const auto &id : _ids[i])
                    neutral &= std::abs(_resolver.value(std::string(i ? "joystick2." : "joystick1.") + id)) < .05f;
            _armed = neutral;
        }
        for (int i = 0; i < 2; ++i) {
            GamepadState mapped = pads[i];
            // Keep the native device attached while unfocused, but neutral.
            // Without a physical device, keyboard-only virtual joysticks are
            // not silently advertised to the retail game's setup.
            if (!_focused) {
                mapped.buttons = 0;
                for (float &axis : mapped.axes)
                    axis = 0;
            } else if (_gameplay && connected[i]) {
                // Mask native sources before writing explicit virtual outputs.
                // The resolver still sees the original, unmasked samples.
                input::maskReservedController(mapped, _reserved, aliases, 0x3f, ~0u, i);
                for (const auto &id : _ids[i]) {
                    const float value =
                        _armed ? _resolver.value(std::string(i ? "joystick2." : "joystick1.") + id) : 0.0f;
                    if (id.starts_with("axis")) {
                        const int axis = id.back() - '0';
                        mapped.axes[axis] = std::clamp(value, axis >= 4 ? 0.0f : -1.0f, 1.0f);
                    } else {
                        const int button = std::stoi(id.substr(6));
                        if (value != 0)
                            mapped.buttons |= 1u << button;
                        else
                            mapped.buttons &= ~(1u << button);
                    }
                }
            }
            player.gamepad(i, connected[i] ? &mapped : nullptr);
        }
        _resolver.beginFrame();
    }

private:
    input::Resolver _resolver;
    std::vector<std::string> _ids[2];
    std::vector<std::string> _reserved;
    bool _focused = true;
    bool _gameplay = false;
    bool _armed = false;
};

} // namespace reluva::sith

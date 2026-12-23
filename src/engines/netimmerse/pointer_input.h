// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace reluva::netimmerse {
// Map to the host's documented input interface, rather than guessing
// mission-specific commands or changing the original executable.
inline std::vector<input::Action> pointerActions() {
    return {{"pointer_left", "Pointer Left", "pointer", {"axis:0-"}, true},
            {"pointer_right", "Pointer Right", "pointer", {"axis:0+"}, true},
            {"pointer_up", "Pointer Up", "pointer", {"axis:1-"}, true},
            {"pointer_down", "Pointer Down", "pointer", {"axis:1+"}, true},
            {"left_click", "Left Mouse Button / Drag", "pointer", {"pad:GamepadFaceDown"}, false},
            {"right_click", "Right Mouse Button", "pointer", {"pad:GamepadFaceRight"}, false},
            {"middle_click", "Middle Mouse Button", "pointer", {}, false},
            {"wheel_up", "Mouse Wheel Up", "pointer", {"pad:GamepadDpadUp"}, false},
            {"wheel_down", "Mouse Wheel Down", "pointer", {"pad:GamepadDpadDown"}, false},
            {"enter", "Enter", "pointer", {"pad:GamepadStart"}, false},
            {"escape", "Escape", "pointer", {"pad:GamepadBack"}, false},
            {"space", "Space", "pointer", {"pad:GamepadFaceLeft"}, false},
            {"tab", "Tab", "pointer", {"pad:GamepadFaceUp"}, false}};
}

template<class Player>
class PointerInput {
public:
    explicit PointerInput(const std::map<std::string, std::string> &settings) {
        auto actions = pointerActions();
        for (auto &action : actions) {
            action.exclusive = true;
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it != settings.end()) {
                const auto tokens = input::bindings(it->second);
                _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            }
        }
        _resolver.configure(actions, settings);
        _resolver.setContext("pointer");
    }

    void event(Player &player, const Event &ev) {
        if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
            release(player);
            _focused = ev.type == EventType::kFocusGained;
            return;
        }
        if (!_focused)
            return;
        _resolver.event(ev);
        if (ev.type == EventType::kJoyRemoved) {
            _armed = false;
            _last = 0;
            syncDigital(player);
            player.input(ev);
            return;
        }
        // Reconcile digital outputs on every event, not only on the next
        // timed sample. A complete key or button tap can fit between ticks.
        struct Reconcile {
            PointerInput &owner;
            Player &player;
            bool wheel;
            ~Reconcile() {
                owner.syncDigital(player);
                if (wheel) {
                    owner._resolver.clearWheel();
                    owner.syncDigital(player);
                }
            }
        } reconcile{*this, player, ev.type == EventType::kMouseWheel};
        if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
            const int i = mouseIndex(ev.button);
            if (i >= 0) {
                const char *tokens[] = {"mouse:left", "mouse:right", "mouse:middle"};
                _nativeMouse[i] =
                    ev.type == EventType::kMouseDown && !input::reservesNativeBinding(_reserved, tokens[i], {});
                sendMouse(player, i);
                return;
            }
        }
        if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp) {
            const bool down = ev.type == EventType::kKeyDown;
            if (input::reservesNativeKey(_reserved, ev.key))
                return;
            if (down)
                _nativeKeys.insert(ev.key);
            else
                _nativeKeys.erase(ev.key);
            for (int i = 0; i < kKeys; ++i)
                if (ev.key == keyFor(i)) {
                    sendKey(player, i, ev.repeat);
                    return;
                }
        }
        if (ev.type == EventType::kMouseMove) {
            Event native = ev;
            native.moveX = input::unreservedMouseMotion(_reserved, 'x', ev.moveX);
            native.moveY = input::unreservedMouseMotion(_reserved, 'y', ev.moveY);
            if (native.moveX || native.moveY)
                player.input(native);
            return;
        }
        if (ev.type == EventType::kMouseWheel && ev.wheelY != 0 &&
            input::reservesNativeBinding(_reserved, ev.wheelY > 0 ? "wheel:up" : "wheel:down", {})) {
            return;
        }
        player.input(ev);
    }

    void update(System &sys, Player &player, uint64_t now) {
        const float dt = _last ? std::min(.05f, float(now - _last) / 1000.0f) : 0.0f;
        _last = now;
        if (!_focused)
            return;
        input::BindingAliases aliases;
        if (sys.normalizedJoystickEvents())
            for (int i = 0; i < 2; ++i)
                input::addNormalizedEventAliases(aliases, i);
        _resolver.setBindingAliases(aliases);
        for (int i = 0; i < 2; ++i) {
            GamepadState state;
            _resolver.controller(i, sys.readGamepad(i, state) ? &state : nullptr);
        }
        bool neutral = true;
        for (const auto &a : pointerActions())
            neutral &= std::abs(_resolver.value(a.id)) < .05f;
        if (!_armed)
            _armed = neutral;
        auto value = [&](const char *id) {
            return _armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f;
        };
        // Relative movement is integrated in real seconds, independent of
        // the interpreter's rendering rate. Native mouse movement is additive.
        Event move;
        move.type = EventType::kMouseMove;
        move.moveX = 480 * dt * (value("pointer_right") - value("pointer_left"));
        move.moveY = 480 * dt * (value("pointer_down") - value("pointer_up"));
        if (move.moveX || move.moveY)
            player.input(move);
        syncDigital(player);
        _resolver.beginFrame();
        syncDigital(player);
    }

    void release(Player &player) {
        _resolver.clear();
        _armed = false;
        _last = 0;
        for (int i = 0; i < 3; ++i) {
            _nativeMouse[i] = _mappedMouse[i] = false;
            sendMouse(player, i);
        }
        for (bool &mapped : _mappedKeys)
            mapped = false;
        for (uint32_t k : _nativeKeys) {
            if (isMappedKey(k))
                continue;
            Event ev;
            ev.type = EventType::kKeyUp;
            ev.key = k;
            player.input(ev);
        }
        _nativeKeys.clear();
        for (int i = 0; i < kKeys; ++i)
            sendKey(player, i, false);
        _wheelUp = _wheelDown = false;
    }

private:
    void syncDigital(Player &player) {
        auto value = [&](const char *id) { return _armed ? std::abs(_resolver.value(id)) : 0.0f; };
        const char *mouseIds[] = {"left_click", "right_click", "middle_click"};
        const char *keyIds[kKeys] = {"enter", "escape", "space", "tab"};
        for (int i = 0; i < 3; ++i) {
            _mappedMouse[i] = value(mouseIds[i]) != 0;
            sendMouse(player, i);
        }
        for (int i = 0; i < kKeys; ++i) {
            _mappedKeys[i] = value(keyIds[i]) != 0;
            sendKey(player, i, false);
        }
        const bool up = value("wheel_up") != 0;
        const bool down = value("wheel_down") != 0;
        const int wheel = int(up && !_wheelUp) - int(down && !_wheelDown);
        if (wheel) {
            Event ev;
            ev.type = EventType::kMouseWheel;
            ev.wheelY = wheel;
            player.input(ev);
        }
        _wheelUp = up;
        _wheelDown = down;
    }
    static int mouseIndex(MouseButton button) {
        return button == MouseButton::kLeft     ? 0
               : button == MouseButton::kRight  ? 1
               : button == MouseButton::kMiddle ? 2
                                                : -1;
    }
    // The keys the game answers in its screens and missions, in keyIds' order:
    // Tab is the next camera view (PE0300.DLL's key handler, 0x10028698).
    static constexpr int kKeys = 4;
    static uint32_t keyFor(int i) {
        static constexpr uint32_t kKeyCodes[kKeys] = {key::kReturn, key::kEscape, key::kSpace, key::kTab};
        return kKeyCodes[i];
    }
    static bool isMappedKey(uint32_t k) {
        for (int i = 0; i < kKeys; ++i)
            if (k == keyFor(i))
                return true;
        return false;
    }
    void sendMouse(Player &player, int i) {
        const bool down = _nativeMouse[i] || _mappedMouse[i];
        if (down == _sentMouse[i])
            return;
        Event ev;
        ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        ev.button = i == 0 ? MouseButton::kLeft : i == 1 ? MouseButton::kRight : MouseButton::kMiddle;
        player.input(ev);
        _sentMouse[i] = down;
    }
    void sendKey(Player &player, int i, bool repeat) {
        const bool down = _nativeKeys.count(keyFor(i)) || _mappedKeys[i];
        if (down == _sentKeys[i] && !(repeat && down))
            return;
        Event ev;
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = keyFor(i);
        ev.repeat = repeat;
        player.input(ev);
        _sentKeys[i] = down;
    }
    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::set<uint32_t> _nativeKeys;
    bool _nativeMouse[3] = {};
    bool _mappedMouse[3] = {};
    bool _sentMouse[3] = {};
    bool _mappedKeys[kKeys] = {};
    bool _sentKeys[kKeys] = {};
    bool _focused = true;
    bool _armed = false;
    bool _wheelUp = false;
    bool _wheelDown = false;
    uint64_t _last = 0;
};

} // namespace reluva::netimmerse

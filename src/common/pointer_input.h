// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::input {

/**
 * What a hosted game's pointer controls are: the actions Game Controls
 * lists, and the keys some of them press. The pointer's actions take the
 * ids `pointer_left`, `pointer_right`, `pointer_up` and `pointer_down`;
 * the buttons `left_click`, `right_click` and `middle_click`; the wheel
 * `wheel_up` and `wheel_down`. A game without one leaves it out of
 * `actions`.
 */
struct PointerLayout {
    /** Every action, as inputActions gives them, all in one context. */
    std::vector<Action> actions;
    /** The actions that press a key, by id, and the key each presses. */
    std::vector<std::pair<std::string, uint32_t>> keys;
    /**
     * Whether the game reads the pointer where it is (its mouseX and
     * mouseY, in the picture) rather than how far it moved (moveX, moveY,
     * as System::setRelativeMouse gives it).
     */
    bool absolute = false;
};

/**
 * Turns the window's input into a hosted game's, through the pointer
 * controls as the player has bound them. The mouse and keyboard still
 * work as themselves; a bound input moves the pointer, presses a button
 * or a key besides. An input the player has bound to an action is that
 * action's only.
 *
 * `Player` takes the game's input as `void input(const Event &)`.
 */
template<class Player>
class PointerInput {
public:
    /** @param settings the game's, as GameTarget::settings has them: its bindings. */
    PointerInput(PointerLayout layout, const std::map<std::string, std::string> &settings)
        : _layout(std::move(layout)), _mappedKeys(_layout.keys.size()), _sentKeys(_layout.keys.size()) {
        if (!_layout.actions.empty())
            _context = _layout.actions.front().context;
        auto actions = _layout.actions;
        for (auto &action : actions) {
            action.exclusive = true;
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it != settings.end()) {
                const auto tokens = input::bindings(it->second);
                _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            }
        }
        _resolver.configure(actions, settings);
        _resolver.setContext(_context);
    }

    /**
     * The picture's size, for an absolute pointer: a bound input moves it
     * no further than its edges.
     */
    void setBounds(int width, int height) {
        _width = width;
        _height = height;
        _x = std::clamp(_x, 0.0f, float(std::max(0, _width - 1)));
        _y = std::clamp(_y, 0.0f, float(std::max(0, _height - 1)));
    }

    /** An event from the window. */
    void event(Player &player, const Event &ev) {
        if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
            release(player);
            _focused = ev.type == EventType::kFocusGained;
            return;
        }
        if (!_focused)
            return;
        if (_layout.absolute &&
            (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp)) {
            _x = float(ev.mouseX);
            _y = float(ev.mouseY);
        }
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
            for (size_t i = 0; i < _layout.keys.size(); ++i)
                if (ev.key == _layout.keys[i].second) {
                    sendKey(player, i, ev.repeat);
                    return;
                }
        }
        if (ev.type == EventType::kMouseMove) {
            if (_layout.absolute) {
                player.input(ev);
                return;
            }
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

    /**
     * Each tick: the controllers read, and the pointer moved for the time
     * since the last.
     * @param now in milliseconds.
     */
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
        // Nothing bound counts until all are let go, as a stick held as the
        // game starts would otherwise push the pointer at once.
        bool neutral = true;
        for (const auto &a : _layout.actions)
            neutral &= std::abs(_resolver.value(a.id)) < .05f;
        if (!_armed)
            _armed = neutral;
        auto value = [&](const char *id) {
            return _armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f;
        };
        // Moved in real seconds, whatever the game's frame rate.
        const float dx = kSpeed * dt * (value("pointer_right") - value("pointer_left"));
        const float dy = kSpeed * dt * (value("pointer_down") - value("pointer_up"));
        if (_layout.absolute) {
            const int oldX = int(_x);
            const int oldY = int(_y);
            _x = std::clamp(_x + dx, 0.0f, float(std::max(0, _width - 1)));
            _y = std::clamp(_y + dy, 0.0f, float(std::max(0, _height - 1)));
            if (int(_x) != oldX || int(_y) != oldY) {
                Event move = pointerEvent(EventType::kMouseMove);
                player.input(move);
                sys.warpMouse(int(_x), int(_y));
            }
        } else if (dx || dy) {
            Event move;
            move.type = EventType::kMouseMove;
            move.moveX = dx;
            move.moveY = dy;
            player.input(move);
        }
        syncDigital(player);
        _resolver.beginFrame();
        syncDigital(player);
    }

    /** Lets go of everything held, as before a pause; the next tick starts afresh. */
    void release(Player &player) {
        _resolver.clear();
        _armed = false;
        _last = 0;
        for (int i = 0; i < 3; ++i) {
            _nativeMouse[i] = _mappedMouse[i] = false;
            sendMouse(player, i);
        }
        for (size_t i = 0; i < _layout.keys.size(); ++i)
            _mappedKeys[i] = false;
        for (uint32_t k : _nativeKeys) {
            if (mappedKey(k))
                continue;
            Event ev;
            ev.type = EventType::kKeyUp;
            ev.key = k;
            player.input(ev);
        }
        _nativeKeys.clear();
        for (size_t i = 0; i < _layout.keys.size(); ++i)
            sendKey(player, i, false);
        _wheelUp = _wheelDown = false;
    }

private:
    // Across a 640-wide picture in about a second and a third at full tilt.
    static constexpr float kSpeed = 480; // pixels a second

    void syncDigital(Player &player) {
        auto value = [&](const std::string &id) { return _armed ? std::abs(_resolver.value(id)) : 0.0f; };
        const char *mouseIds[] = {"left_click", "right_click", "middle_click"};
        // A button, then the key at its index, in turn, so a button and a
        // key pressed together reach the game in a fixed order.
        for (size_t i = 0; i < std::max<size_t>(3, _layout.keys.size()); ++i) {
            if (i < 3) {
                _mappedMouse[i] = value(mouseIds[i]) != 0;
                sendMouse(player, int(i));
            }
            if (i < _layout.keys.size()) {
                _mappedKeys[i] = value(_layout.keys[i].first) != 0;
                sendKey(player, i, false);
            }
        }
        const bool up = value("wheel_up") != 0;
        const bool down = value("wheel_down") != 0;
        const int wheel = int(up && !_wheelUp) - int(down && !_wheelDown);
        if (wheel) {
            Event ev = pointerEvent(EventType::kMouseWheel);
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
    bool mappedKey(uint32_t key) const {
        for (const auto &[id, k] : _layout.keys)
            if (k == key)
                return true;
        return false;
    }
    // An absolute pointer's events say where it is; a relative one's don't.
    Event pointerEvent(EventType type) const {
        Event ev;
        ev.type = type;
        if (_layout.absolute) {
            ev.mouseX = int(_x);
            ev.mouseY = int(_y);
        }
        return ev;
    }
    void sendMouse(Player &player, int i) {
        const bool down = _nativeMouse[i] || _mappedMouse[i];
        if (down == _sentMouse[i])
            return;
        Event ev = pointerEvent(down ? EventType::kMouseDown : EventType::kMouseUp);
        ev.button = i == 0 ? MouseButton::kLeft : i == 1 ? MouseButton::kRight : MouseButton::kMiddle;
        if (_layout.absolute)
            ev.clicks = 1;
        player.input(ev);
        _sentMouse[i] = down;
    }
    void sendKey(Player &player, size_t i, bool repeat) {
        const uint32_t key = _layout.keys[i].second;
        const bool down = _nativeKeys.count(key) || _mappedKeys[i];
        if (down == bool(_sentKeys[i]) && !(repeat && down))
            return;
        Event ev;
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = key;
        ev.repeat = repeat;
        player.input(ev);
        _sentKeys[i] = down;
    }

    PointerLayout _layout;
    std::string _context;
    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::set<uint32_t> _nativeKeys;
    bool _nativeMouse[3] = {};
    bool _mappedMouse[3] = {};
    bool _sentMouse[3] = {};
    std::vector<char> _mappedKeys; // by _layout.keys
    std::vector<char> _sentKeys;
    bool _focused = true;
    bool _armed = false;
    bool _wheelUp = false;
    bool _wheelDown = false;
    uint64_t _last = 0;
    int _width = 640; // the picture, for an absolute pointer
    int _height = 480;
    float _x = 0; // an absolute pointer, in the picture
    float _y = 0;
};

} // namespace reluva::input

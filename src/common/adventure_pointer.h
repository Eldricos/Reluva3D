// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::input {

/** The commands a game takes besides the pointer, its left button, Escape and Enter. */
enum class PointerCommands {
    kBasic,      ///< None: Clue's board and menus.
    kHarbinger,  ///< The right button, and M for the deck map.
    kGenerations ///< The right and middle buttons, the wheel, Space and Tab.
};

/** Controller pointer and key adapter for native adventure-platform event loops.
 * Native events remain authoritative; mapped outputs are additional sources.
 * The game continues to interpret its own scene, menu and combat commands.
 */
class AdventurePointer {
public:
    /** Common declarations, plus commands supported by the particular game. */
    static std::vector<Action> actions(PointerCommands commands) {
        std::vector<Action> result = {{"pointer_left", "Pointer Left", "interface", {"axis:0-"}, true},
                                      {"pointer_right", "Pointer Right", "interface", {"axis:0+"}, true},
                                      {"pointer_up", "Pointer Up", "interface", {"axis:1-"}, true},
                                      {"pointer_down", "Pointer Down", "interface", {"axis:1+"}, true},
                                      {"left_click", "Left Mouse Button", "interface", {"pad:GamepadFaceDown"}, false}};
        if (commands != PointerCommands::kBasic)
            result.push_back({"right_click", "Right Mouse Button", "interface", {"pad:GamepadFaceRight"}, false});
        result.push_back({"escape", "Escape", "interface", {"pad:GamepadBack"}, false});
        result.push_back({"enter", "Enter", "interface", {"pad:GamepadStart"}, false});
        if (commands == PointerCommands::kGenerations) {
            result.push_back({"middle_click", "Middle Mouse Button", "interface", {}, false});
            result.push_back({"wheel_up", "Wheel Up", "interface", {"pad:GamepadDpadUp"}, false});
            result.push_back({"wheel_down", "Wheel Down", "interface", {"pad:GamepadDpadDown"}, false});
            result.push_back({"space", "Space", "interface", {"pad:GamepadFaceLeft"}, false});
            result.push_back({"tab", "Tab / Next Target", "interface", {}, false});
        } else if (commands == PointerCommands::kHarbinger) {
            result.push_back({"deck_map", "Deck Map (M)", "interface", {"pad:GamepadFaceUp"}, false});
        }
        return result;
    }

    /** Configure the adapter only for actual game launches, not viewers/tests.
     * `own` are commands only this game has, in the same context as the rest:
     * takeCommands() says when they're given.
     */
    void configure(PointerCommands commands, const std::map<std::string, std::string> &settings,
                   const std::vector<Action> &own = {}) {
        _commands = commands;
        _actions = actions(commands);
        _ownHeld.clear();
        for (const Action &action : own) {
            _actions.push_back(action);
            _ownHeld[action.id] = false;
        }
        _reserved.clear();
        for (auto &action : _actions) {
            action.exclusive = true;
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it != settings.end()) {
                const auto tokens = bindings(it->second);
                _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            }
        }
        _resolver.configure(_actions, settings);
        _resolver.setContext("interface");
        _enabled = true;
    }

    /** Text-entry fields still accept native keys, but never map typed letters to actions. */
    void textInput(bool on) {
        if (_text == on)
            return;
        _text = on;
        for (int i = 0; i < 5; ++i) {
            _held[i] = false;
            sendKey(i);
        }
        _resolver.beginFrame();
        _armed = false;
        _last = 0;
        syncDigital();
    }

    /** Return native and mapped events through a single queue. */
    bool poll(System &sys, Event &out, int width, int height) {
        if (!_enabled)
            return sys.pollEvent(out);
        Event ev;
        // Deliver queued output before reading another native event. A
        // later focus notification must not erase an earlier release or
        // bypass the game's opportunity to change its input context.
        while (_pending.empty() && sys.pollEvent(ev)) {
            if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
                _pending.clear();
                _pending.push_back(ev);
                release();
                _focused = ev.type == EventType::kFocusGained;
                continue;
            }
            if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                _pending.clear();
                out = ev;
                return true;
            }
            if (!_focused)
                continue;
            if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown ||
                ev.type == EventType::kMouseUp) {
                _virtualPointer = false;
                _x = float(ev.mouseX);
                _y = float(ev.mouseY);
                _positionKnown = true;
            }
            _resolver.event(ev);
            if (ev.type == EventType::kJoyRemoved) {
                _armed = false;
                _last = 0;
            }
            // Every consumed event must reconcile mapped digital state,
            // including events that are reserved from the native path.
            struct Reconcile {
                AdventurePointer &owner;
                bool wheel;
                ~Reconcile() {
                    owner.syncDigital();
                    if (wheel) {
                        owner._resolver.clearWheel();
                        owner.syncDigital();
                    }
                }
            } reconcile{*this, ev.type == EventType::kMouseWheel};
            // Native mouse clicks and mapped clicks share held state. Do
            // not release a button while another source still holds it.
            if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
                const int i = buttonIndex(ev.button);
                if (i >= 0) {
                    const char *tokens[] = {"mouse:left", "mouse:right", "mouse:middle"};
                    _native[i] = ev.type == EventType::kMouseDown && !reservesNativeBinding(_reserved, tokens[i], {});
                    sendButton(i);
                    continue;
                }
            }
            if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp) {
                const bool down = ev.type == EventType::kKeyDown;
                const int i = keyIndex(ev.key);
                const bool reserved = !_text && reservesNativeKey(_reserved, ev.key);
                if (i >= 0) {
                    _nativeKeys[i] = down && !reserved;
                    sendKey(i, &ev);
                    continue;
                }
                if (reserved)
                    continue;
            }
            if (ev.type == EventType::kMouseWheel && ev.wheelY != 0 &&
                reservesNativeBinding(_reserved, ev.wheelY > 0 ? "wheel:up" : "wheel:down", {}))
                continue;
            // Absolute pointer coordinates remain native for picking.
            _pending.push_back(ev);
        }
        if (_pending.empty() && _focused && width > 0 && height > 0)
            sample(sys, width, height);
        if (_pending.empty())
            return false;
        out = _pending.front();
        _pending.pop_front();
        return true;
    }

    /** The game's own commands given since this was last asked, by their ids; to ask after poll(). */
    std::vector<std::string> takeCommands() { return std::exchange(_given, {}); }

    /** Coordinates of the last mapped pointer event, in game pixels. */
    bool virtualPointer() const { return _virtualPointer; }
    /** Draw the controller marker directly into a presentation copy, never game state.
     * For indexed frames the caller supplies a contrasting palette index.
     */
    void drawMarker(Surface &frame, uint8_t light = 255, uint8_t dark = 0) const {
        if (!_virtualPointer || !_focused)
            return;
        for (int y = 0; y < 13; ++y)
            for (int x = 0; x <= y / 2; ++x) {
                const int px = int(_x) + x;
                const int py = int(_y) + y;
                if (px < 0 || py < 0 || px >= frame.w || py >= frame.h)
                    continue;
                const bool edge = x == 0 || x == y / 2 || y == 12;
                if (frame.format == PixelFormat::kCLUT8)
                    frame.row(py)[px] = edge ? dark : light;
                else if (frame.format == PixelFormat::kRGBA32) {
                    uint8_t *p = frame.row(py) + px * 4;
                    p[0] = p[1] = p[2] = edge ? 0 : 255;
                    p[3] = 255;
                }
            }
    }

private:
    static int buttonIndex(MouseButton b) {
        return b == MouseButton::kLeft ? 0 : b == MouseButton::kRight ? 1 : b == MouseButton::kMiddle ? 2 : -1;
    }
    static uint32_t keyFor(int i) {
        const uint32_t keys[] = {key::kEscape, key::kReturn, key::kSpace, key::kTab, 'm'};
        return keys[i];
    }
    int keyIndex(uint32_t key) const {
        for (int i = 0; i < 5; ++i)
            if (keyFor(i) == key && (i < 2 || (_commands == PointerCommands::kGenerations ? i < 4
                                               : _commands == PointerCommands::kHarbinger ? i == 4
                                                                                          : false)))
                return i;
        return -1;
    }
    void sendKey(int i, const Event *native = nullptr) {
        const bool down = _nativeKeys[i] || _held[i];
        const bool repeat = native && native->type == EventType::kKeyDown && native->repeat && _nativeKeys[i];
        if (down == _sentKeys[i] && !repeat)
            return;
        Event ev = native ? *native : pointer(down ? EventType::kKeyDown : EventType::kKeyUp);
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = keyFor(i);
        ev.repeat = repeat;
        _pending.push_back(ev);
        _sentKeys[i] = down;
    }
    Event pointer(EventType type) const {
        Event e;
        e.type = type;
        e.mouseX = int(_x);
        e.mouseY = int(_y);
        return e;
    }
    void sendButton(int i) {
        const bool down = _native[i] || _mapped[i];
        if (down == _sent[i])
            return;
        Event e = pointer(down ? EventType::kMouseDown : EventType::kMouseUp);
        e.button = i == 0 ? MouseButton::kLeft : i == 1 ? MouseButton::kRight : MouseButton::kMiddle;
        e.clicks = 1;
        _pending.push_back(e);
        _sent[i] = down;
    }
    void release() {
        _resolver.clear();
        _armed = false;
        _last = 0;
        for (int i = 0; i < 3; ++i) {
            _native[i] = _mapped[i] = false;
            sendButton(i);
        }
        for (int i = 0; i < 5; ++i) {
            _nativeKeys[i] = _held[i] = false;
            sendKey(i);
        }
        _wheelUp = _wheelDown = false;
        for (auto &[id, held] : _ownHeld)
            held = false;
        _given.clear();
    }
    void syncDigital() {
        auto value = [&](const char *id) { return _armed && !_text ? std::abs(_resolver.value(id)) : 0.0f; };
        const char *buttons[] = {"left_click", "right_click", "middle_click"};
        const int buttonCount = _commands == PointerCommands::kGenerations ? 3
                                : _commands == PointerCommands::kHarbinger ? 2
                                                                           : 1;
        for (int i = 0; i < buttonCount; ++i) {
            const bool down = value(buttons[i]) != 0;
            if (down && !_mapped[i])
                _virtualPointer = true;
            _mapped[i] = down;
            sendButton(i);
        }
        const char *ids[] = {"escape", "enter", "space", "tab", "deck_map"};
        for (int i = 0; i < 5; ++i) {
            _held[i] = !_text && value(ids[i]) != 0;
            sendKey(i);
        }
        for (auto &[id, held] : _ownHeld) {
            const bool down = value(id.c_str()) != 0;
            if (down && !held)
                _given.push_back(id);
            held = down;
        }
        if (_commands == PointerCommands::kGenerations) {
            const bool up = value("wheel_up") != 0;
            const bool down = value("wheel_down") != 0;
            const int wheel = int(up && !_wheelUp) - int(down && !_wheelDown);
            if (wheel) {
                Event e = pointer(EventType::kMouseWheel);
                e.wheelY = wheel;
                _pending.push_back(e);
            }
            _wheelUp = up;
            _wheelDown = down;
        }
    }
    void sample(System &sys, int width, int height) {
        const uint64_t now = sys.getMillis();
        if (_last == now && _last != 0)
            return;
        const float dt = _last ? std::min(.05f, float(now - _last) / 1000.0f) : 0;
        _last = now;
        BindingAliases aliases;
        if (sys.normalizedJoystickEvents())
            for (int i = 0; i < 2; ++i)
                addNormalizedEventAliases(aliases, i);
        _resolver.setBindingAliases(aliases);
        for (int i = 0; i < 2; ++i) {
            GamepadState pad;
            _resolver.controller(i, sys.readGamepad(i, pad) ? &pad : nullptr);
        }
        bool neutral = true;
        for (const auto &a : _actions)
            neutral &= std::abs(_resolver.value(a.id)) < .05f;
        if (!_armed && !_text)
            _armed = neutral;
        auto value = [&](const char *id) {
            return _armed && !_text ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f;
        };
        if (!_positionKnown) {
            _x = width / 2.0f;
            _y = height / 2.0f;
            _positionKnown = true;
        }
        const float dx = 420 * dt * (value("pointer_right") - value("pointer_left"));
        const float dy = 420 * dt * (value("pointer_down") - value("pointer_up"));
        if ((dx || dy) && !_native[0] && !_native[1] && !_native[2]) {
            _x = std::clamp(_x + dx, 0.0f, float(width - 1));
            _y = std::clamp(_y + dy, 0.0f, float(height - 1));
            _virtualPointer = true;
            _pending.push_back(pointer(EventType::kMouseMove));
        }
        syncDigital();
        _resolver.beginFrame();
        syncDigital();
    }

    Resolver _resolver;
    std::vector<Action> _actions;
    std::vector<std::string> _reserved;
    std::deque<Event> _pending;
    std::map<std::string, bool> _ownHeld; // the game's own commands, and whether each is held
    std::vector<std::string> _given;
    bool _enabled = false;
    PointerCommands _commands = PointerCommands::kBasic;
    bool _focused = true;
    bool _text = false;
    bool _armed = false;
    bool _positionKnown = false;
    bool _virtualPointer = false;
    bool _native[3] = {};
    bool _mapped[3] = {};
    bool _sent[3] = {};
    bool _held[5] = {};
    bool _nativeKeys[5] = {};
    bool _sentKeys[5] = {};
    bool _wheelUp = false;
    bool _wheelDown = false;
    float _x = 0;
    float _y = 0;
    uint64_t _last = 0;
};

} // namespace reluva::input

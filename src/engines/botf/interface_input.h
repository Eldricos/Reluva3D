// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/input_actions.h"
#include "common/system.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>

namespace reluva::botf {
// These are interface actions, not commands for unimplemented strategy play.
inline std::vector<input::Action> interfaceActions() {
    return {{"left", "Pointer Left", "interface", {"axis:0-"}, true},
            {"right", "Pointer Right", "interface", {"axis:0+"}, true},
            {"up", "Pointer Up", "interface", {"axis:1-"}, true},
            {"down", "Pointer Down", "interface", {"axis:1+"}, true},
            {"select", "Select / Drag", "interface", {"pad:GamepadFaceDown"}, false},
            {"accept", "Accept Dialog", "interface", {"pad:GamepadStart"}, false},
            {"cancel", "Cancel Dialog", "interface", {"pad:GamepadFaceRight"}, false},
            {"next_field", "Next Text Field", "interface", {"pad:GamepadR1"}, false},
            {"game_menu", "Game Menu", "interface", {"pad:GamepadFaceUp"}, false}};
}

class InterfaceInput {
public:
    explicit InterfaceInput(const std::map<std::string, std::string> &settings) {
        auto actions = interfaceActions();
        for (auto &action : actions) {
            action.exclusive = true;
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it != settings.end()) {
                const auto tokens = input::bindings(it->second);
                _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            }
        }
        _resolver.configure(actions, settings);
        _resolver.setContext("interface");
    }

    // Native pointer coordinates always take precedence when the mouse moves.
    void event(const Event &ev, bool textEntry) {
        // Quarantine typed keys until their physical release, while keeping
        // controller navigation available in text-capable dialogs.
        if (ev.type == EventType::kKeyDown && textEntry) {
            _typedKeys.insert(ev.key);
            Event release = ev;
            release.type = EventType::kKeyUp;
            _resolver.event(release);
        } else if (ev.type == EventType::kKeyDown && _typedKeys.count(ev.key)) {
            // A repeat after leaving a text field is not a new press.
        } else {
            if (ev.type == EventType::kKeyUp)
                _typedKeys.erase(ev.key);
            _resolver.event(ev);
        }
        if (ev.type == EventType::kJoyRemoved || ev.type == EventType::kFocusLost) {
            _armed = false;
            _last = 0;
        }
        if (ev.type == EventType::kFocusLost)
            _typedKeys.clear();
        if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
            _x = std::clamp(float(ev.mouseX), 0.0f, float(800 - 1));
            _y = std::clamp(float(ev.mouseY), 0.0f, float(600 - 1));
            _virtualPointer = false;
        }
    }

    bool reserves(const Event &ev, bool textEntry) const {
        if (!textEntry && (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp))
            return ev.key != key::kEscape && (_typedKeys.count(ev.key) || input::reservesNativeKey(_reserved, ev.key));
        if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
            const char *token = ev.button == MouseButton::kLeft     ? "mouse:left"
                                : ev.button == MouseButton::kRight  ? "mouse:right"
                                : ev.button == MouseButton::kMiddle ? "mouse:middle"
                                                                    : "";
            return input::reservesNativeBinding(_reserved, token, {});
        }
        if (ev.type == EventType::kMouseWheel && ev.wheelY != 0)
            return input::reservesNativeBinding(_reserved, ev.wheelY > 0 ? "wheel:up" : "wheel:down", {});
        return false;
    }

    void reset(bool preserveHeld = false) {
        if (preserveHeld)
            _resolver.beginFrame();
        else {
            _resolver.clear();
            _typedKeys.clear();
        }
        _armed = false;
        _heldSelect = false;
        for (bool &held : _heldKeys)
            held = false;
        _last = 0;
    }

    void sample(System &sys, std::deque<Event> &events, bool dialog, bool fields, bool nativeDown) {
        const uint64_t now = sys.getMillis();
        const float dt = _last ? std::min(.05f, float(now - _last) / 1000.0f) : 0;
        _last = now;
        input::BindingAliases aliases;
        if (sys.normalizedJoystickEvents())
            for (int player = 0; player < 2; ++player)
                input::addNormalizedEventAliases(aliases, player);
        _resolver.setBindingAliases(aliases);
        for (int player = 0; player < 2; ++player) {
            GamepadState pad;
            _resolver.controller(player, sys.readGamepad(player, pad) ? &pad : nullptr);
        }
        bool neutral = true;
        for (const auto &a : interfaceActions())
            neutral &= std::abs(_resolver.value(a.id)) < .05f;
        if (!_armed)
            _armed = neutral;
        auto value = [&](const char *id) {
            return _armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f;
        };
        const float dx = 500 * dt * (value("right") - value("left"));
        const float dy = 500 * dt * (value("down") - value("up"));
        if ((dx || dy) && !nativeDown) {
            _virtualPointer = true;
            _x = std::clamp(_x + dx, 0.0f, float(800 - 1));
            _y = std::clamp(_y + dy, 0.0f, float(600 - 1));
            events.push_back(pointerEvent(EventType::kMouseMove));
        }
        syncDigital(events, dialog, fields, nativeDown);
        _resolver.beginFrame();
        syncDigital(events, dialog, fields, nativeDown);
    }

    // Reconcile each incoming event before the backend can deliver the next.
    void eventOutputs(const Event &ev, std::deque<Event> &events, bool dialog, bool fields, bool nativeDown) {
        syncDigital(events, dialog, fields, nativeDown);
        if (ev.type == EventType::kMouseWheel) {
            _resolver.clearWheel();
            syncDigital(events, dialog, fields, nativeDown);
        }
    }

    /**
     * Whether the galaxy or the system screen is shown, where Game Menu is
     * the game's right click; the other screens take any button as a click.
     */
    void setGameScreen(bool shown) { _gameScreen = shown; }
    bool virtualPointer() const { return _virtualPointer; }
    bool heldSelect() const { return _heldSelect; }
    // Draw onto a presentation copy so moving the marker cannot damage the
    // cached menu or leave trails. The system cursor is hidden in this mode.
    void drawPointer(Surface &screen) const {
        for (int y = 0; y < 15; ++y)
            for (int x = 0; x <= y / 2; ++x) {
                const int px = int(_x) + x;
                const int py = int(_y) + y;
                if (px >= screen.w || py >= screen.h)
                    continue;
                uint8_t *p = screen.row(py) + 4 * px;
                const uint8_t c = (x == 0 || x == y / 2 || y == 14) ? 0 : 255;
                p[0] = p[1] = p[2] = c;
                p[3] = 255;
            }
    }

private:
    void syncDigital(std::deque<Event> &events, bool dialog, bool fields, bool nativeDown) {
        auto value = [&](const char *id) { return _armed ? std::abs(_resolver.value(id)) : 0.0f; };
        const bool select = value("select") != 0;
        if (!nativeDown && select != _heldSelect) {
            _virtualPointer = true;
            Event ev = pointerEvent(select ? EventType::kMouseDown : EventType::kMouseUp);
            ev.button = MouseButton::kLeft;
            ev.clicks = 1;
            events.push_back(ev);
            _heldSelect = select;
        }
        const char *ids[] = {"accept", "cancel", "next_field"};
        const uint32_t keys[] = {key::kReturn, key::kEscape, key::kTab};
        for (int i = 0; i < 3; ++i) {
            const bool down = value(ids[i]) != 0;
            if (down && !_heldKeys[i] && !nativeDown && !_heldSelect && ((i < 2 && dialog) || (i == 2 && fields))) {
                Event ev;
                ev.type = EventType::kKeyDown;
                ev.key = keys[i];
                events.push_back(ev);
            }
            _heldKeys[i] = down;
        }
        const bool menu = value("game_menu") != 0;
        if (menu && !_heldKeys[3] && !nativeDown && !_heldSelect && _gameScreen)
            for (const EventType type : {EventType::kMouseDown, EventType::kMouseUp}) {
                Event ev = pointerEvent(type);
                ev.button = MouseButton::kRight;
                ev.clicks = 1;
                events.push_back(ev);
            }
        _heldKeys[3] = menu;
    }

    Event pointerEvent(EventType type) const {
        Event ev;
        ev.type = type;
        ev.mouseX = int(_x);
        ev.mouseY = int(_y);
        return ev;
    }
    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    float _x = 800 / 2.0f;
    float _y = 600 / 2.0f;
    bool _virtualPointer = false;
    bool _armed = false;
    std::set<uint32_t> _typedKeys;
    bool _heldSelect = false;
    bool _gameScreen = false;
    bool _heldKeys[4] = {}; // accept, cancel, next_field, game_menu
    uint64_t _last = 0;
};

} // namespace reluva::botf

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/controls.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>

namespace reluva::ishell {

namespace {

const char *const kContext = "play";

// A stick held right over crosses the screen in about a second and a half.
constexpr float kStickSpeed = 420;
constexpr float kDeadZone = 0.1f;

// The digital actions; those with a character type it.
enum Digital { kClick, kMenu, kAccept, kQuickSave, kZoomIn, kZoomOut };
struct DigitalAction {
    const char *id;
    char character;
};
constexpr DigitalAction kDigitals[] = {
    {"click", 0},   {"menu", char(key::kEscape)}, {"accept", char(key::kReturn)}, {"quick_save", 's'}, {"zoom_in", 0},
    {"zoom_out", 0}};

} // namespace

std::vector<input::Action> playActions() {
    // Its documents ask for Esc, Return and S (and X and Q, which do as Esc); the zoom keys are QuickTime VR's.
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+"}, true},
            {"click", "Click, or Hold to Look Around", kContext, {"mouse:left", "pad:GamepadFaceDown"}},
            {"menu", "Main Menu, or Skip", kContext, {"key:Escape", "pad:GamepadStart"}},
            {"accept", "Accept a Name", kContext, {"key:Enter"}},
            {"quick_save", "Save Game", kContext, {"key:S", "pad:GamepadBack"}},
            {"zoom_in", "Zoom In", kContext, {"key:LeftShift", "key:RightShift", "pad:GamepadR1"}},
            {"zoom_out", "Zoom Out", kContext, {"key:LeftCtrl", "key:RightCtrl", "pad:GamepadL1"}}};
}

Controls::Controls(const std::map<std::string, std::string> &settings, int width, int height)
    : _width(width), _height(height), _x(float(width) / 2), _y(float(height) / 2) {
    const std::vector<input::Action> actions = playActions();
    for (const input::Action &action : actions) {
        const auto it = settings.find("binding." + action.context + "." + action.id);
        const std::vector<std::string> tokens =
            it != settings.end() ? input::bindings(it->second) : action.defaultBindings;
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
}

void Controls::event(const Event &ev) {
    _resolver.event(ev);
    if (ev.type == EventType::kTextInput) {
        // A letter the code page hasn't got is left out.
        for (const char c : text::typedLetters(ev.text, _codePage)) {
            const auto letter = uint8_t(c);
            if (letter < ' ' || letter == 0x7f)
                continue;
            // One bound to an action is that action's, not a letter, unless a field is typed in.
            if (_typing || letter >= 0x80 || !input::reservesNativeKey(_reserved, uint32_t(std::tolower(letter))))
                _keys += c;
        }
    }
    if (ev.type == EventType::kKeyDown && !input::reservesNativeKey(_reserved, ev.key) &&
        (ev.key == key::kBackspace || (_typing && ev.key == key::kReturn)))
        _keys += char(ev.key);
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        if (input::unreservedMouseMotion(_reserved, 'x', 1) != 0)
            _x = std::clamp(float(ev.mouseX), 0.0f, float(_width - 1));
        if (input::unreservedMouseMotion(_reserved, 'y', 1) != 0)
            _y = std::clamp(float(ev.mouseY), 0.0f, float(_height - 1));
    }
    sample();
}

void Controls::step(const std::array<const GamepadState *, 2> &pads, float seconds) {
    for (int player = 0; player < 2; player++)
        _resolver.controller(player, pads[size_t(player)]);
    sample();
    const auto amount = [&](const char *id) {
        const float v = std::min(std::abs(_resolver.value(id)), 1.0f);
        return v < kDeadZone ? 0.0f : v;
    };
    _x += kStickSpeed * seconds * (amount("pointer_right") - amount("pointer_left"));
    _y += kStickSpeed * seconds * (amount("pointer_down") - amount("pointer_up"));
    _x = std::clamp(_x, 0.0f, float(_width - 1));
    _y = std::clamp(_y, 0.0f, float(_height - 1));
    // The mouse's movement and the wheel are a turn's alone.
    _resolver.beginFrame();
    sample();
}

void Controls::sample() {
    for (size_t n = 0; n < std::size(kDigitals); n++) {
        const bool held = _resolver.value(kDigitals[n].id) != 0;
        if (held == _held[n])
            continue;
        _held[n] = held;
        if (n == kClick)
            _clicks.push_back(held);
        // In a field, the letter comes as text; what else is bound to it would type one unasked.
        else if (held && kDigitals[n].character && (!_typing || n != kQuickSave))
            _keys += kDigitals[n].character;
    }
}

std::vector<bool> Controls::takeClicks() {
    std::vector<bool> clicks;
    clicks.swap(_clicks);
    return clicks;
}

std::string Controls::takeKeys() {
    std::string keys;
    keys.swap(_keys);
    return keys;
}

int Controls::zoom() const {
    return int(_held[kZoomIn]) - int(_held[kZoomOut]);
}

} // namespace reluva::ishell

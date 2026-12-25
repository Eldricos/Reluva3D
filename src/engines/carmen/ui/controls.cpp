// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/ui/controls.h"

#include "engines/carmen/render/canvas.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::carmen {

namespace {

const char *const kContext = "play";

// A stick held right over moves the pointer this many pixels a second: across the screen in a second and a third.
constexpr float kStickSpeed = 240;
constexpr float kDeadZone = 0.15f;

// A held key comes again as the PC's own keyboard has it at first: after half a second, then 11 times a second.
constexpr uint64_t kFirstRepeat = 500;
constexpr uint64_t kNextRepeat = 92;

// The actions that give an input each.
constexpr std::array<std::pair<const char *, Input>, 14> kDigital = {{{"choose", Input::kChoose},
                                                                      {"cancel", Input::kCancel},
                                                                      {"button_left", Input::kLeft},
                                                                      {"button_right", Input::kRight},
                                                                      {"button_up", Input::kUp},
                                                                      {"button_down", Input::kDown},
                                                                      {"next_button", Input::kNext},
                                                                      {"page_up", Input::kPageUp},
                                                                      {"page_down", Input::kPageDown},
                                                                      {"delete", Input::kDelete},
                                                                      {"keyboard_mode", Input::kMode},
                                                                      {"version", Input::kVersion},
                                                                      {"sound", Input::kSound},
                                                                      {"quit", Input::kQuit}}};

// The mouse's buttons don't, so what chooses doesn't either, whatever it's bound to.
bool repeats(Input input) {
    return input >= Input::kLeft && input <= Input::kPageDown;
}

bool isModifier(uint32_t key) {
    return key >= key::kLShift && key <= key::kRAlt;
}

} // namespace

std::vector<input::Action> playActions() {
    // By 0857:0930, 0349:0006 and, for the roster, 0349:0aeb; the mouse's buttons are Enter and Esc by 0857:2e35.
    return {
        {"pointer_left", "Pointer Left", kContext, {"axis:0-"}, true},
        {"pointer_right", "Pointer Right", kContext, {"axis:0+"}, true},
        {"pointer_up", "Pointer Up", kContext, {"axis:1-"}, true},
        {"pointer_down", "Pointer Down", kContext, {"axis:1+"}, true},
        {"choose", "Choose", kContext, {"mouse:left", "key:Enter", "key:KeypadEnter", "pad:GamepadFaceDown"}},
        {"cancel", "Cancel", kContext, {"mouse:right", "key:Escape", "pad:GamepadFaceRight"}},
        {"button_left", "Button to the Left", kContext, {"key:LeftArrow", "key:Keypad4", "pad:GamepadDpadLeft"}},
        {"button_right", "Button to the Right", kContext, {"key:RightArrow", "key:Keypad6", "pad:GamepadDpadRight"}},
        {"button_up", "Button Above", kContext, {"key:UpArrow", "key:Keypad8", "pad:GamepadDpadUp"}},
        {"button_down", "Button Below", kContext, {"key:DownArrow", "key:Keypad2", "pad:GamepadDpadDown"}},
        {"next_button", "Next Button", kContext, {"key:Space", "pad:GamepadR1"}},
        {"page_up", "Roster's Page Before", kContext, {"key:PageUp", "key:Keypad9"}},
        {"page_down", "Roster's Next Page", kContext, {"key:PageDown", "key:Keypad3"}},
        {"delete", "Delete from the Roster", kContext, {"key:Delete", "key:KeypadDecimal"}},
        {"keyboard_mode", "Mouse or Keyboard Mode", kContext, {"key:Tab"}},
        {"version", "Show the Version", kContext, {"key:Ctrl+V"}},
        {"sound", "Sound On or Off", kContext, {"key:Ctrl+S"}},
        {"quit", "Quit", kContext, {"key:Ctrl+Q"}}};
}

// The pointer starts in the middle (1771:0000 and 0857:08ba).
Controls::Controls(const std::map<std::string, std::string> &settings) : _x(kScreenWidth / 2), _y(kScreenHeight / 2) {
    const std::vector<input::Action> actions = playActions();
    for (const input::Action &action : actions) {
        const auto bound = settings.find(input::bindingKey(action));
        const std::vector<std::string> tokens =
            bound == settings.end() ? action.defaultBindings : input::bindings(bound->second);
        _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
    }
    _resolver.configure(actions, settings);
    _resolver.setContext(kContext);
}

void Controls::movePointer(Point to) {
    _x = float(std::clamp(to.x, 0, kScreenWidth - 1));
    _y = float(std::clamp(to.y, 0, kScreenHeight - 1));
}

Input Controls::take() {
    if (_inputs.empty())
        return Input::kNone;
    const Input input = _inputs.front();
    _inputs.pop_front();
    return input;
}

void Controls::gather(System &sys) {
    const uint64_t now = sys.getMillis();
    bool changed = false;
    Event ev;
    while (sys.pollEvent(ev)) {
        changed = true;
        const size_t before = _inputs.size();
        if (_typing && typing(ev))
            continue;
        event(ev);
        sample(now); // each event by itself, so that a press let go of at once isn't missed
        if (!_typing && ev.type == EventType::kKeyDown && !ev.repeat && !isModifier(ev.key) && _inputs.size() == before)
            _inputs.push_back(Input::kOther);
    }
    for (int player = 0; player < 2; ++player) {
        GamepadState pad;
        const bool there = sys.readGamepad(player, pad);
        _resolver.controller(player, there ? &pad : nullptr);
        changed = changed || there;
    }
    // A stick held through a long pause, such as a window dragged about, moves the pointer no further than through a
    // short one.
    constexpr uint64_t kLongest = 100;
    const float seconds = float(std::min(now - _last, kLongest)) / 1000;
    _last = now;
    // Looking up what every action is bound to takes about a millisecond, so not if none of it can have changed.
    if (!changed && !_active)
        return;
    const bool steered = steer(seconds);
    sample(now);
    _active = changed || steered || std::ranges::count(_held, true) > 0;
    _resolver.beginFrame();
}

void Controls::type(bool on) {
    _typing = on;
    _typed.clear();
}

// Takes what types, and gives whether it did.
bool Controls::typing(const Event &ev) {
    constexpr uint32_t kFirstLetter = 0x20;
    constexpr uint32_t kLastLetter = 0x7e;
    if (ev.type == EventType::kTextInput) {
        _typed += ev.text;
        return true;
    }
    if (ev.type != EventType::kKeyDown)
        return false;
    switch (ev.key) {
    case key::kBackspace:
    case key::kDelete:
        _typed += '\b';
        return true;
    case key::kReturn:
    case key::kKpEnter:
    case key::kEscape:
        if (!ev.repeat)
            _typed += ev.key == key::kEscape ? '\x1b' : '\r';
        return true;
    default:
        // A letter's own event follows; with Ctrl it types nothing, and may be a control.
        return ev.key >= kFirstLetter && ev.key <= kLastLetter && !(ev.mods & (keymod::kCtrl | keymod::kAlt));
    }
}

void Controls::event(const Event &ev) {
    switch (ev.type) {
    case EventType::kQuit:
    case EventType::kReturnToLauncher:
        _leaving = true;
        break;
    case EventType::kMouseMove:
        // The mouse's own movement counts, unless it's bound to something else.
        if (input::unreservedMouseMotion(_reserved, 'x', ev.moveX) == ev.moveX &&
            input::unreservedMouseMotion(_reserved, 'y', ev.moveY) == ev.moveY)
            movePointer({ev.mouseX, ev.mouseY});
        break;
    default:
        break;
    }
    _resolver.event(ev);
}

bool Controls::steer(float seconds) {
    bool steered = false;
    const auto push = [&](const char *id) {
        const float amount = std::min(std::abs(_resolver.value(id)), 1.0f);
        steered = steered || amount >= kDeadZone;
        return amount < kDeadZone ? 0.0f : amount * kStickSpeed * seconds;
    };
    _x = std::clamp(_x + push("pointer_right") - push("pointer_left"), 0.0f, float(kScreenWidth - 1));
    _y = std::clamp(_y + push("pointer_down") - push("pointer_up"), 0.0f, float(kScreenHeight - 1));
    return steered;
}

void Controls::sample(uint64_t now) {
    for (const auto &[id, input] : kDigital) {
        const bool held = _resolver.value(id) != 0;
        bool &was = _held[size_t(input)];
        uint64_t &repeatAt = _repeatAt[size_t(input)];
        if (held && !was) {
            _inputs.push_back(input);
            repeatAt = now + kFirstRepeat;
        } else if (held && repeats(input) && now >= repeatAt) {
            _inputs.push_back(input);
            repeatAt = now + kNextRepeat;
        }
        was = held;
    }
}

} // namespace reluva::carmen

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/keyboard.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::keen {

namespace {

// How long to sleep at most between looks at the keys.
constexpr uint64_t kNap = 5;

// The characters of a US keyboard's rows, each from its first key's scan code.
struct Row {
    uint8_t first;
    std::string_view characters;
};
constexpr std::array<Row, 5> kRows = {{{0x02, "1234567890-=\b\t"},
                                       {0x10, "qwertyuiop[]\r"},
                                       {0x1e, "asdfghjkl;'`"},
                                       {0x2b, "\\zxcvbnm,./"},
                                       {0x39, " "}}};

struct Place {
    uint32_t key;
    uint8_t scanCode;
};
constexpr std::array<Place, 35> kPlaces = {{{key::kEscape, scan::kEscape},
                                            {key::kLCtrl, scan::kCtrl},
                                            {key::kRCtrl, scan::kCtrl},
                                            {key::kLAlt, scan::kAlt},
                                            {key::kRAlt, scan::kAlt},
                                            {key::kLShift, scan::kLeftShift},
                                            {key::kRShift, scan::kRightShift},
                                            {key::kUp, scan::kUp},
                                            {key::kDown, scan::kDown},
                                            {key::kLeft, scan::kLeft},
                                            {key::kRight, scan::kRight},
                                            {key::kHome, scan::kHome},
                                            {key::kEnd, scan::kEnd},
                                            {key::kPageUp, scan::kPageUp},
                                            {key::kPageDown, scan::kPageDown},
                                            {key::kInsert, 0x52},
                                            {key::kDelete, scan::kDelete},
                                            {key::kKp0, 0x52},
                                            {key::kKp0 + 1, scan::kEnd},
                                            {key::kKp0 + 2, scan::kDown},
                                            {key::kKp0 + 3, scan::kPageDown},
                                            {key::kKp0 + 4, scan::kLeft},
                                            {key::kKp0 + 5, 0x4c},
                                            {key::kKp0 + 6, scan::kRight},
                                            {key::kKp0 + 7, scan::kHome},
                                            {key::kKp0 + 8, scan::kUp},
                                            {key::kKp0 + 9, scan::kPageUp},
                                            {key::kKpPeriod, scan::kDelete},
                                            {key::kKpEnter, scan::kEnter},
                                            {key::kKpPlus, 0x4e},
                                            {key::kKpMinus, 0x4a},
                                            {key::kKpMultiply, 0x37},
                                            {key::kKpDivide, 0x35},
                                            {key::kF1 + 10, 0x57},
                                            {key::kF1 + 11, 0x58}}};

} // namespace

std::vector<input::Action> actionsOf(const std::vector<ControlKey> &controls) {
    std::vector<input::Action> actions;
    actions.reserve(controls.size());
    for (const ControlKey &control : controls)
        actions.push_back(control.action);
    return actions;
}

Keyboard::Keyboard(System &system, const std::vector<ControlKey> &controls,
                   const std::map<std::string, std::string> &settings, std::function<bool(bool)> quit)
    : _sys(system), _quit(std::move(quit)) {
    for (const auto &[action, scanCode] : controls) {
        const auto it = settings.find("binding." + action.context + "." + action.id);
        const std::vector<std::string> tokens =
            it == settings.end() ? action.defaultBindings : input::bindings(it->second);
        _bound.insert(_bound.end(), tokens.begin(), tokens.end());
        _actions.push_back({action.id, scanCode});
    }
    _resolver.configure(actionsOf(controls), settings);
    if (!controls.empty())
        _resolver.setContext(controls[0].action.context);
}

void Keyboard::poll() {
    _resolver.beginFrame();
    Event event;
    while (_sys.pollEvent(event)) {
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
            if (_quit(event.type == EventType::kReturnToLauncher))
                throw GameLeft{};
            continue;
        }
        if (event.type == EventType::kFocusLost) {
            _held = {};
            for (ActionState &action : _actions)
                action.until = 0;
        }
        _resolver.event(event);
        const bool isKey = event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
        if (isKey)
            keyEvent(event);
        // At each, for one let go at once.
        readActions(isKey && _typing, event.type == EventType::kMouseWheel || event.type == EventType::kMouseMove);
    }
    readPads();
    if (std::ranges::any_of(_actions, [](const ActionState &action) { return action.until != 0; }))
        readActions(false);
}

void Keyboard::keyEvent(const Event &event) {
    const uint8_t code = scanCode(event.key);
    const bool down = event.type == EventType::kKeyDown;
    if (!code)
        return;
    // One that's bound does what it's bound to; so does one whose own use an
    // action has taken over.
    const bool taken = input::reservesNativeKey(_bound, event.key) ||
                       std::ranges::find(_actions, code, &ActionState::scanCode) != _actions.end();
    if (!down || _typing || !taken)
        press(code, down);
}

void Keyboard::press(uint8_t code, bool down) {
    _held[code] = down;
    if (down)
        _last = code | 0x80;
}

// No more often than the monitor shows a picture: working out what a pad
// means takes longer than all else that's done at each look.
void Keyboard::readPads() {
    constexpr uint64_t kPicture = 14; // milliseconds
    const uint64_t now = _sys.getMillis();
    if (now < _nextPads)
        return;
    _nextPads = now + kPicture;
    bool any = false;
    for (size_t player = 0; player < _hasPad.size(); ++player) {
        GamepadState pad;
        const bool has = _sys.readGamepad(int(player), pad);
        any = any || has || _hasPad[player];
        _hasPad[player] = has;
        _resolver.controller(int(player), has ? &pad : nullptr);
    }
    if (any)
        readActions(false);
}

void Keyboard::readActions(bool typed, bool turned) {
    constexpr uint64_t kTurn = 80; // milliseconds: longer than a step, so that one sees it
    const uint64_t now = _sys.getMillis();
    for (ActionState &action : _actions) {
        const bool on = _resolver.value(action.id) != 0;
        if (on && turned)
            action.until = now + kTurn;
        else if (now >= action.until)
            action.until = 0;
        const bool down = on || action.until != 0;
        if (action.scanCode && down != action.down && !typed)
            press(action.scanCode, down);
        action.down = down;
    }
}

bool Keyboard::acting(std::string_view action) const {
    const auto found = std::ranges::find(_actions, action, &ActionState::id);
    return !_typing && found != _actions.end() && found->down;
}

void Keyboard::waitUntil(uint64_t ms) {
    while (true) {
        poll();
        const uint64_t now = _sys.getMillis();
        if (now >= ms)
            return;
        _sys.delayMillis(uint32_t(std::min(ms - now, kNap)));
    }
}

char Keyboard::waiting() const {
    return _last & 0x80 ? keyCharacter(_last & 0x7f) : '\0';
}

void Keyboard::clear() {
    _held = {};
    _last = 0;
}

uint8_t scanCode(uint32_t key) {
    if (key >= key::kF1 && key < key::kF1 + 10)
        return uint8_t(scan::kF1 + (key - key::kF1));
    if (const auto it = std::ranges::find(kPlaces, key, &Place::key); it != kPlaces.end())
        return it->scanCode;
    for (const Row &row : kRows)
        if (const size_t at = key < 128 ? row.characters.find(char(key)) : std::string_view::npos;
            at != std::string_view::npos)
            return uint8_t(row.first + at);
    return 0;
}

char keyCharacter(uint8_t code) {
    switch (code) {
    case scan::kEscape:
        return key::kEscape;
    case 0x37:
        return '*';
    case 0x4a:
        return '-';
    case 0x4e:
        return '+';
    default:
        break;
    }
    for (const Row &row : kRows)
        if (code >= row.first && code < row.first + row.characters.size())
            return row.characters[size_t(code - row.first)];
    return code >= scan::kHome && code <= 0x53 ? '\1' : '\0';
}

} // namespace reluva::keen

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/host/command_keys.h"

#include "engines/stacademy/game/controls.h"
#include "engines/stacademy/host/player.h"

#include <algorithm>
#include <string_view>

namespace reluva::stacademy {

namespace {

constexpr const char *kContext = "bridge";

// The modifiers in a binding ("key:Ctrl+Shift+A").
uint16_t modifiersOf(std::string_view token) {
    uint16_t mods = 0;
    if (token.starts_with("key:"))
        for (const auto &[name, bit] : {std::pair<std::string_view, uint16_t>{"Ctrl+", keymod::kCtrl},
                                        {"Shift+", keymod::kShift},
                                        {"Alt+", keymod::kAlt}})
            if (token.find(name) != std::string_view::npos)
                mods |= bit;
    return mods;
}

bool isModifier(uint32_t key) {
    return key == key::kLShift || key == key::kRShift || key == key::kLCtrl || key == key::kRCtrl ||
           key == key::kLAlt || key == key::kRAlt;
}

} // namespace

// Alt and Ctrl fire, and mustn't stop the other keys from working while
// they're held; only a binding that has them tells them apart. Shift is
// always part of a key, as it is in the game.
CommandKeys::CommandKeys(const std::map<std::string, std::string> &settings) : _modifiers(keymod::kShift) {
    std::map<std::string, std::string> values;
    for (input::Action &action : bridgeActions()) {
        const std::string key = input::bindingKey(action);
        const auto it = settings.find(key);
        if (it == settings.end())
            continue;
        for (const std::string &token : input::bindings(it->second)) {
            _reserved.push_back(token);
            _modifiers |= modifiersOf(token);
        }
        values[key] = it->second;
        _actions.push_back(std::move(action));
    }
    _resolver.configure(_actions, values);
    _resolver.setContext(kContext);
}

std::set<int> CommandKeys::taken() const {
    std::set<int> numbers;
    for (const input::Action &action : _actions)
        numbers.insert(commandNamed(action.id)->number);
    return numbers;
}

void CommandKeys::give(Player &player) {
    if (!player.inPlay()) {
        _edges.clear();
        return;
    }
    const std::set<std::string> pressed = _edges.observe(_resolver, _actions);
    // One held since before play began waits to be let go.
    if (!_edges.armed()) {
        _edges.rearmIfNeutral();
        return;
    }
    std::set<int> held;
    const bool submenu = player.submenuOpen();
    for (const input::Action &action : _actions) {
        const Command &command = *commandNamed(action.id);
        if (command.held || (command.repeats && !submenu)) {
            if (_resolver.value(action.id) != 0)
                held.insert(command.number);
        } else if (pressed.count(action.id)) {
            player.press(command.number, command.keys.empty() ? -1 : typedCode(command.keys.front()));
        }
    }
    player.hold(held);
}

bool CommandKeys::withheld(Event &event, bool submenu) const {
    switch (event.type) {
    case EventType::kKeyDown:
        // A menu of the bridge's has keys of its own.
        if (submenu)
            return false;
        return std::any_of(_reserved.begin(), _reserved.end(), [&](const std::string &token) {
            return input::reservesNativeKey({token}, event.key) &&
                   (isModifier(event.key) || modifiersOf(token) == (event.mods & _modifiers));
        });
    case EventType::kMouseDown: {
        const char *button = event.button == MouseButton::kLeft    ? "mouse:left"
                             : event.button == MouseButton::kRight ? "mouse:right"
                                                                   : "mouse:middle";
        return input::reservesNativeBinding(_reserved, button, {});
    }
    case EventType::kMouseMove:
        event.moveX = input::unreservedMouseMotion(_reserved, 'x', event.moveX);
        event.moveY = input::unreservedMouseMotion(_reserved, 'y', event.moveY);
        return false;
    default:
        return false; // a release always goes: the game may have had the press
    }
}

bool CommandKeys::event(Event &event, Player &player) {
    if (_actions.empty())
        return false;
    Event seen = event;
    seen.mods = uint16_t(event.mods & _modifiers);
    _resolver.event(seen);
    give(player);
    if (event.type == EventType::kMouseWheel) {
        _resolver.clearWheel();
        give(player);
    }
    return player.inPlay() && withheld(event, player.submenuOpen());
}

void CommandKeys::controller(int index, GamepadState *state, Player &player) {
    if (_actions.empty())
        return;
    _resolver.controller(index, state);
    if (state && player.inPlay())
        input::maskReservedController(*state, _reserved, {}, 0x3f, ~0u, index);
}

void CommandKeys::clear() {
    _resolver.clear();
    _edges.clear();
}

void CommandKeys::update(Player &player) {
    if (_actions.empty())
        return;
    give(player);
    _resolver.beginFrame();
}

} // namespace reluva::stacademy

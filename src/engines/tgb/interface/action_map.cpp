// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/action_map.h"

#include "common/events.h"
#include "common/fs.h"
#include "engines/tgb/script/objects.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <utility>

namespace reluva::tgb {

namespace {

const char *const kGlobal = "GlobalActionMap";

struct KeyName {
    std::string_view name;
    uint32_t key;
};

constexpr KeyName kKeyNames[] = {{"backspace", key::kBackspace},
                                 {"tab", key::kTab},
                                 {"enter", key::kReturn},
                                 {"return", key::kReturn},
                                 {"escape", key::kEscape},
                                 {"space", key::kSpace},
                                 {"delete", key::kDelete},
                                 {"insert", key::kInsert},
                                 {"home", key::kHome},
                                 {"end", key::kEnd},
                                 {"pageup", key::kPageUp},
                                 {"pagedown", key::kPageDown},
                                 {"up", key::kUp},
                                 {"down", key::kDown},
                                 {"left", key::kLeft},
                                 {"right", key::kRight},
                                 {"tilde", '`'},
                                 {"minus", '-'},
                                 {"equals", '='},
                                 {"lbracket", '['},
                                 {"rbracket", ']'},
                                 {"backslash", '\\'},
                                 {"semicolon", ';'},
                                 {"apostrophe", '\''},
                                 {"comma", ','},
                                 {"period", '.'},
                                 {"slash", '/'},
                                 {"numpadenter", key::kKpEnter},
                                 {"numpadadd", key::kKpPlus},
                                 {"numpadminus", key::kKpMinus},
                                 {"numpadmult", key::kKpMultiply},
                                 {"numpaddivide", key::kKpDivide},
                                 {"numpaddecimal", key::kKpPeriod}};

uint32_t keyNamed(const std::string &name) {
    if (name.size() == 1)
        return uint8_t(name[0]);
    for (const KeyName &known : kKeyNames)
        if (known.name == name)
            return known.key;
    const int number = name.size() > 1 && name[0] == 'f' ? textInteger(name.substr(1)) : 0;
    if (number >= 1 && number <= 12)
        return key::kF1 + uint32_t(number) - 1;
    constexpr std::string_view kKeypad = "numpad";
    if (name.size() == kKeypad.size() + 1 && name.compare(0, kKeypad.size(), kKeypad) == 0 && name.back() >= '0' &&
        name.back() <= '9')
        return key::kKp0 + uint32_t(name.back() - '0');
    return 0;
}

uint16_t modifierNamed(const std::string &name) {
    if (name == "shift")
        return keymod::kShift;
    if (name == "ctrl")
        return keymod::kCtrl;
    return name == "alt" ? keymod::kAlt : 0;
}

} // namespace

bool KeyChord::matches(uint32_t pressed, uint16_t held) const {
    return key == pressed && modifiers == (held & (keymod::kShift | keymod::kCtrl | keymod::kAlt));
}

std::optional<KeyChord> parseKeys(std::string_view text) {
    KeyChord keys;
    size_t at = 0;
    while (at < text.size()) {
        // The program takes "ctrl-a" and "ctrl a" for the same.
        size_t end = text.find_first_of(" -", at);
        if (end == at && text[at] == ' ') {
            at++;
            continue;
        }
        if (end == std::string_view::npos || end == at)
            end = text.size();
        const std::string word = fs::toLower(text.substr(at, end - at));
        if (const uint16_t modifier = modifierNamed(word))
            keys.modifiers |= modifier;
        else
            keys.key = keyNamed(word);
        at = end + 1;
    }
    return keys.key ? std::optional<KeyChord>(keys) : std::nullopt;
}

void ActionMap::onRemove(Machine &machine) {
    machine.callMethod(*this, "onRemove", {});
    _actions.clear();
}

void ActionMap::bind(Action action) {
    unbind(action.keys);
    _actions.push_back(std::move(action));
}

void ActionMap::unbind(const KeyChord &keys) {
    _actions.erase(
        std::remove_if(_actions.begin(), _actions.end(), [&](const Action &action) { return action.keys == keys; }),
        _actions.end());
}

const ActionMap::Action *ActionMap::find(uint32_t key, uint16_t modifiers) const {
    for (const Action &action : _actions)
        if (action.keys.matches(key, modifiers))
            return &action;
    return nullptr;
}

ActionMaps::ActionMaps(Machine &machine) : _machine(machine) {
    machine.addClass("ActionMap", "SimObject", [](Name name) { return std::make_unique<ActionMap>(name); });
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(ActionMap &, const Arguments &)> &run) {
        machine.addMethod("ActionMap", name, least, most, [run](Machine &, Object &object, const Arguments &a) {
            auto *const map = dynamic_cast<ActionMap *>(&object);
            return map ? run(*map, a) : Answer();
        });
    };
    // Only keys are bound: the scripts bind nothing of the mouse or a joystick.
    const auto keysOf = [](const Arguments &a) {
        return fs::toLower(a[0]).compare(0, 8, "keyboard") == 0 ? parseKeys(a[1]) : std::nullopt;
    };
    add("bind", 3, 3, [keysOf](ActionMap &map, const Arguments &a) -> Answer {
        const std::optional<KeyChord> keys = keysOf(a);
        if (keys)
            map.bind({*keys, a[2], "", ""});
        return keys.has_value();
    });
    add("bindCmd", 4, 4, [keysOf](ActionMap &map, const Arguments &a) -> Answer {
        const std::optional<KeyChord> keys = keysOf(a);
        if (keys)
            map.bind({*keys, "", a[2], a[3]});
        return keys.has_value();
    });
    add("unbind", 2, 2, [keysOf](ActionMap &map, const Arguments &a) -> Answer {
        const std::optional<KeyChord> keys = keysOf(a);
        if (keys)
            map.unbind(*keys);
        return keys.has_value();
    });
    add("push", 0, 0, [this](ActionMap &map, const Arguments &) -> Answer {
        push(map);
        return {};
    });
    add("pop", 0, 0, [this](ActionMap &map, const Arguments &) -> Answer {
        pop(map);
        return {};
    });
    const Name className = machine.names().add("ActionMap");
    _global = machine.objects().add(std::make_unique<ActionMap>(className), machine.names().add(kGlobal),
                                    &machine.space("ActionMap"));
}

void ActionMaps::push(ActionMap &map) {
    pop(map);
    _pushed.push_back(map.id());
}

void ActionMaps::pop(ActionMap &map) {
    _pushed.erase(std::remove(_pushed.begin(), _pushed.end(), map.id()), _pushed.end());
}

ActionMap *ActionMaps::find(uint32_t id) const {
    return dynamic_cast<ActionMap *>(_machine.objects().find(id));
}

bool ActionMaps::act(const ActionMap *map, uint32_t key, uint16_t modifiers, bool isDown) {
    const auto held = std::find_if(_held.begin(), _held.end(), [&](const Held &one) { return one.key == key; });
    ActionMap::Action action;
    if (isDown) {
        const ActionMap::Action *const found = map ? map->find(key, modifiers) : nullptr;
        if (!found)
            return false;
        action = *found;
        if (held == _held.end())
            _held.push_back({key, action});
    } else {
        if (held == _held.end())
            return false;
        action = held->action;
        _held.erase(held);
    }
    if (!action.function.empty())
        _machine.call(action.function, {isDown ? "1" : "0"});
    else if (const std::string &command = isDown ? action.downCommand : action.upCommand; !command.empty())
        _machine.evaluate(command);
    return true;
}

bool ActionMaps::onGlobalKey(uint32_t key, uint16_t modifiers, bool isDown) {
    return act(find(_global), key, modifiers, isDown);
}

bool ActionMaps::onKey(uint32_t key, uint16_t modifiers, bool isDown) {
    const std::vector<uint32_t> pushed = _pushed;
    for (size_t n = pushed.size(); n-- > 0;)
        if (act(find(pushed[n]), key, modifiers, isDown))
            return true;
    return false;
}

} // namespace reluva::tgb

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/script/machine.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tgb {

/** A key, and the modifiers that go with it. */
struct KeyChord {
    uint32_t key = 0;
    uint16_t modifiers = 0; ///< keymod bits.
    /** Either side's modifier will do. */
    bool matches(uint32_t pressed, uint16_t held) const;
    bool operator==(const KeyChord &) const = default;
};

/** Keys as the scripts write them: "alt enter", "ctrl p", "tilde". Nothing for a name that isn't one. */
std::optional<KeyChord> parseKeys(std::string_view text);

/** ActionMap: what some keys do. */
class ActionMap : public Object {
public:
    using Object::Object;
    void onRemove(Machine &machine) override;

    struct Action {
        KeyChord keys;
        std::string function; ///< Called with 1 as the key goes down, and 0 as it comes up. Or these run instead:
        std::string downCommand;
        std::string upCommand;
    };
    /** In place of what the keys did. */
    void bind(Action action);
    void unbind(const KeyChord &keys);
    const Action *find(uint32_t key, uint16_t modifiers) const;

private:
    std::vector<Action> _actions;
};

/** The maps that count now: the program's own, and those that scripts have pushed, the last first. */
class ActionMaps {
public:
    explicit ActionMaps(Machine &machine);

    void push(ActionMap &map);
    void pop(ActionMap &map);
    /** A key that the program's own map has. False if it hasn't. */
    bool onGlobalKey(uint32_t key, uint16_t modifiers, bool isDown);
    /** A key that one of the pushed maps has. */
    bool onKey(uint32_t key, uint16_t modifiers, bool isDown);

private:
    ActionMap *find(uint32_t id) const;
    bool act(const ActionMap *map, uint32_t key, uint16_t modifiers, bool isDown);

    Machine &_machine;
    uint32_t _global = 0;
    std::vector<uint32_t> _pushed;
    // A key let go does what the same key did when it was pressed, wherever the player is by then.
    struct Held {
        uint32_t key;
        ActionMap::Action action;
    };
    std::vector<Held> _held;
};

} // namespace reluva::tgb

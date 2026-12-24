// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::input {

/**
 * A hosted game's keyboard actions pressed from a mouse or controller
 * input the launcher binds them to, for a game whose own controls hold
 * only keys: while such an input is held in play, the game's own key for
 * the action is pressed for it, and it doesn't reach the game as itself.
 * Keys are the game's own codes (scan codes, virtual keys), as
 * NativeKeyTranslation's are.
 */
class NativeActionKeys {
public:
    /** A key press or release to give the game: its code. */
    using Send = std::function<void(int key, bool down)>;

    /**
     * Each action's launcher binding in `settings` (`binding.keyboard.<id>`),
     * its inputs other than keys; the keys go through NativeKeyTranslation.
     */
    void configure(const std::vector<Action> &actions, const std::map<std::string, std::string> &settings);
    bool active() const { return !_ids.empty(); }
    /** The mouse and controller inputs bound: the game doesn't get them in play. */
    const std::vector<std::string> &reserved() const { return _reserved; }
    /** The game's keys for each action, by action id; the first is the one pressed. */
    void setNative(std::map<std::string, std::vector<int>> keys) { _native = std::move(keys); }
    /** In play, or in the game's menus, where its pointer has the mouse. */
    void setGameplay(bool gameplay, const Send &send);
    void event(const Event &event, const Send &send);
    /**
     * Holds back from the game the mouse's buttons, wheel and movement that
     * are bound, in play: the movement along a bound axis is taken out of
     * `event`.
     * @return whether the rest of the event is held back too
     */
    bool withhold(Event &event) const;
    /** A controller's state (null when none), before update. */
    void controller(int player, const GamepadState *state) { _resolver.controller(player, state); }
    /** Presses and releases the game's keys for the actions, once a frame. */
    void update(const Send &send);

private:
    void releaseAll(const Send &send);

    Resolver _resolver;
    std::vector<std::string> _ids;
    std::vector<std::string> _reserved;
    std::map<std::string, std::vector<int>> _native;
    // The key pressed for each action held.
    std::map<std::string, int> _held;
    bool _gameplay = false;
    bool _focused = true;
    // An input held as play starts doesn't press its action until let go.
    bool _armed = false;
};

} // namespace reluva::input

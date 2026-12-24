// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <deque>
#include <map>
#include <string>
#include <vector>

namespace reluva::tpw {

/**
 * The keys the park reads, as Game Controls lists them
 * (docs/engines/tpw/games/simcoaster/systems/controls.md).
 */
std::vector<input::Action> parkActions();

/**
 * The park's events, with the player's bindings applied: an input bound
 * to an action presses and lets go of the game's own key for it, and the
 * keys, buttons and wheel turns bound, and the game's own keys for the
 * actions, don't reach the park as themselves. The mouse's pointer and
 * everything not bound pass as they come.
 */
class ParkControls {
public:
    /** With the bindings kept in the settings given, or the defaults where there are none. */
    explicit ParkControls(const std::map<std::string, std::string> &settings);

    /**
     * The park's next event, in place of System::pollEvent. Between frames
     * (once it has given false) it reads the controllers.
     */
    bool poll(System &sys, Event &ev);
    /** While a name is typed, keys reach the park as they are, and the actions are let go. */
    void setTyping(bool on);

private:
    /** Whether the park mustn't see `ev` as itself. */
    bool withheld(const Event &ev) const;
    /** Queues the game's key pressed or let go for each action whose state changed. */
    void sample();

    std::vector<input::Action> _actions;
    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::vector<bool> _held;
    std::deque<Event> _queued;
    bool _typing = false;
    bool _frameStarted = false;
};

} // namespace reluva::tpw

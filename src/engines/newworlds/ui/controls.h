// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::newworlds {

/**
 * Game Controls' actions: every key, mouse button and wheel turn the game
 * reads, by the context it reads them in ("menus" the front end, "movies",
 * "briefing" a mission's run around play: its loading, briefing and
 * report; "play"). Each action's defaults are the inputs the game reads
 * for it itself; an action with none (Ctrl held with a mouse button) has
 * no input Game Controls can name for it, and is the game's until bound.
 */
std::vector<input::Action> controlActions();

/**
 * The player's bindings put in front of the game's own input handling.
 * The game reads its keys and buttons as events, so an action bound to
 * another input sends the game the event it reads for that action (its
 * first default: a key with its modifiers, a mouse button at the pointer,
 * a turn of the wheel), and the inputs it no longer has, or another
 * action now has, are held back from the game. An action left as it is
 * changes nothing: with every action at its defaults, the events pass as
 * they come.
 */
class Controls {
public:
    /** From the game's settings (binding.<context>.<id>). */
    void configure(const std::map<std::string, std::string> &settings);
    /** Whether any action is bound to other inputs than its defaults. */
    bool active() const { return !_moved.empty(); }
    /**
     * The context the game is reading now; the actions held in the last
     * one are let go (their release events into `out`).
     */
    void setContext(const std::string &context, std::vector<Event> &out);
    /**
     * An event from the system: what the game gets for it, into `out`, in
     * order (the event itself, nothing, or the events of the actions it
     * moved). Mouse events give the pointer's place for the buttons sent.
     */
    void event(const Event &ev, uint64_t nowMs, std::vector<Event> &out);
    /** The first controller's sample (null: none) for this frame, and what it sends. */
    void poll(const GamepadState *pad, uint64_t nowMs, std::vector<Event> &out);

private:
    struct Moved {
        const input::Action *action = nullptr;
        Event down; // the event the game reads for it
        bool held = false;
        uint64_t pressedMs = 0; // when it was last pressed (a mouse button's double click)
    };
    void edges(uint64_t nowMs, std::vector<Event> &out);
    void release(Moved &m, std::vector<Event> &out) const;
    std::set<std::string> heldBack() const;

    std::vector<input::Action> _actions;
    std::vector<Moved> _moved;
    input::Resolver _input;   // the moved actions' new inputs, the game's own left out
    input::Resolver _blocked; // the inputs held back from the game, one action each ("b0" ...)
    size_t _heldBack = 0;
    std::string _context;
    std::set<uint32_t> _blockedKeys; // pressed and held back: their releases are too
    std::set<int> _blockedButtons;
    int _mouseX = 0;
    int _mouseY = 0;
};

} // namespace reluva::newworlds

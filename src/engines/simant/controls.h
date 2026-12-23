// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::simant {

struct Control;

/** The game's controls as Game Controls lists them (docs/engines/simant/systems/controls.md). */
const std::vector<input::Action> &actions();

/**
 * Turns the player's input into what the game's own program reads: its keys
 * and the mouse's buttons, for whatever they've bound to each control.
 */
class Controls {
public:
    /** @param settings The game's, with the bindings changed. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    // Where it goes: a key as Win16User::key takes it; a button, 0 left, 1 right, 2 middle.
    std::function<void(uint8_t virtualKey, uint8_t scanCode, bool down, bool inShortcut)> key;
    std::function<void(int button, bool down)> button;

    /**
     * Takes a key's, a mouse button's or the wheel's event.
     * @param plain Whether keys and buttons are to go as they are, as while text is typed.
     */
    void event(const Event &event, bool plain, uint64_t now);
    /** Once for each look at the input, after its events; `pad` is null if there's none. */
    void update(const GamepadState *pad, bool plain, uint64_t now);
    /** Lets everything go. */
    void release();

private:
    struct Held {
        const Control *control = nullptr;
        uint64_t since = 0;
        uint64_t repeatAt = 0;
        bool wanted = true; // the player still holds it
    };

    void look(bool plain, uint64_t now);
    bool isOn(const Control &control) const;
    bool isOverridden(uint32_t key, uint16_t mods) const;
    void send(const Control &control, bool down);
    void setModifiers(bool inShortcut = false);
    void sendKey(uint32_t key, bool down, bool inShortcut = false) const;

    std::vector<input::Resolver> _resolvers; // one for each context
    std::vector<Held> _held;
    // Controls bound to what's still held of a key with Shift, Ctrl or Alt:
    // letting go of that one first doesn't press them.
    std::set<const Control *> _leftOver;
    std::set<uint32_t> _plainKeys; // sent as they are, and still down
    std::set<int> _plainButtons;
    uint16_t _modifiers = 0;     // held by the player
    uint16_t _sentModifiers = 0; // as the game has them
};

} // namespace reluva::simant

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

namespace reluva::x86 {

/** A control of a game, and the key or mouse button of its own program that it is. */
struct Win16Control {
    const char *context; ///< Its heading in Game Controls.
    const char *id;      ///< Its own, whatever its heading.
    const char *label;
    std::vector<std::string> defaults; ///< The first is `key` with its modifiers, or `button`.
    uint32_t key = 0;                  ///< events.h's.
    uint16_t modifiers = 0;
    int button = -1;      ///< Or a mouse button: 0 left, 1 right, 2 middle.
    bool repeats = false; ///< While it's held, as a keyboard repeats a key.
};

/** A game's controls as Game Controls lists them. */
std::vector<input::Action> win16Actions(const std::vector<Win16Control> &controls);

/**
 * Turns the player's input into what a hosted 16-bit program reads: its own
 * keys and the mouse's buttons, for whatever the player has bound to each
 * control (docs/common/x86/win16-host.md).
 */
class Win16Bindings {
public:
    /**
     * @param controls The game's; they have to outlive this.
     * @param settings The game's, with the bindings changed.
     */
    Win16Bindings(const std::vector<Win16Control> &controls, const std::map<std::string, std::string> &settings);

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
        const Win16Control *control = nullptr;
        uint64_t since = 0;
        uint64_t repeatAt = 0;
        bool wanted = true; // the player still holds it
    };

    void look(bool plain, uint64_t now);
    bool isOn(const Win16Control &control) const;
    bool isOverridden(uint32_t key, uint16_t mods) const;
    void send(const Win16Control &control, bool down);
    void setModifiers(bool inShortcut = false);
    void sendKey(uint32_t key, bool down, bool inShortcut = false) const;

    const std::vector<Win16Control> &_controls;
    std::vector<input::Resolver> _resolvers; // one for each context
    std::vector<Held> _held;
    // Controls bound to what's still held of a key with Shift, Ctrl or Alt:
    // letting go of that one first doesn't press them.
    std::set<const Win16Control *> _leftOver;
    std::set<uint32_t> _plainKeys; // sent as they are, and still down
    std::set<int> _plainButtons;
    uint16_t _modifiers = 0;     // held by the player
    uint16_t _sentModifiers = 0; // as the program has them
};

} // namespace reluva::x86

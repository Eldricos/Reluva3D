// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/config.h"
#include "common/events.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::stawayteam {

/**
 * What a game action is bound to, as the program keeps it (0x484f00): a
 * key by its PC scan code (an extended key's with 0x100), a key held with
 * it, the joystick's buttons (bit n its button n from 0, 24 to 27 the
 * hat's directions, 28 to 31 the stick's), and the mouse's (bits 1, 2 and
 * 4 its buttons, 8 the wheel down, 16 up).
 */
struct Binding {
    int key = 0;
    int modifier = 0;
    int joystick = 0;
    int mouse = 0;

    bool operator==(const Binding &) const = default;
};

/** One of the game's actions, as the program registers it (0x5bd649...). */
struct Action {
    int id;
    const char *category;
    const char *name;
    Binding defaults;
};

/** The game's actions, in the program's order: their categories in the order they first come. */
const std::vector<Action> &gameActions();

/** What the player's keyboard layout calls the key at a scan code's place; empty if not known. */
using KeyLabels = std::function<std::string(int scanCode)>;

/**
 * A scan code's name: the system's own, from `systemNames`, where it gives
 * one, as the game's from Windows; else Windows' name for it on a US
 * keyboard ("Num +", "Left"), but what `labels` calls a key that types
 * something ("A" where a French keyboard has it); empty if it has none.
 */
std::string keyName(int scanCode, const KeyLabels &labels = {}, const KeyLabels &systemNames = {});

/** The scan code of one of Reluva's key codes (common/events.h), as if typed on a US keyboard; 0 if it has none. */
int scanCode(uint32_t key);

/** The scan code of a key event's key, by its place on the keyboard where that's known; 0 if it has none. */
int scanCode(const Event &ev);

/** The place (Event::place) of the key with a scan code; 0 if it has none. */
uint16_t keyPlace(int scanCode);

/**
 * Whether the keyboard screen refuses a key, kept for the program
 * (0x63b6e8): the Windows keys, F1 and F8-F12, and 1-6.
 */
bool reservedKey(int scanCode);

/**
 * The player's controls: each action's binding, kept with the game's
 * options, and how the mouse's buttons are used
 * (docs/engines/stawayteam/systems/menus.md#the-keyboard-screen).
 */
class Controls {
public:
    Controls();

    /** Reads the bindings from `file`; those it hasn't got keep their defaults. */
    void load(const Config &file);
    /** Writes them into `file`. */
    void save(Config &file) const;

    const Binding &binding(size_t action) const { return _bindings[action]; }
    /** Sets `action`'s whole binding, taking it from no other. */
    void set(size_t action, const Binding &binding) { _bindings[action] = binding; }
    /**
     * Binds `action` to `key` (a scan code) held with `modifier` (0: none);
     * any other action bound to the same keys loses them.
     * @return The names of the actions that lost them.
     */
    std::vector<std::string> bindKey(size_t action, int key, int modifier);
    /**
     * Binds `action` to the joystick's button `button` (as Event::joyButton,
     * from 0); any other action bound to it loses it.
     * @return The names of the actions that lost it.
     */
    std::vector<std::string> bindJoystick(size_t action, int button);
    /** Takes `action`'s key away, keeping its mouse's and joystick's. */
    void clearKey(size_t action);
    /** Every action's default binding back (RESET). */
    void reset();
    /** A binding as the keyboard screen shows it ("], Wheel Down"). */
    std::string text(size_t action, const KeyLabels &labels = {}, const KeyLabels &systemNames = {}) const;

    /**
     * Whether the launcher has `action`, read from what Game Controls binds
     * it to (LauncherBindings), so its binding here does nothing. Not saved.
     */
    bool launcherOwned(size_t action) const { return action < _launcher.size() && _launcher[action]; }
    void setLauncherOwned(size_t action, bool owned);

    /** The mouse's scheme: 0, or 1 with its buttons reversed (the "Control Scheme" option). */
    int scheme = 0;

private:
    std::vector<Binding> _bindings;
    std::vector<bool> _launcher;
};

/**
 * The joystick's stick and hat as the program has them (0x4e11b0): more
 * of its buttons, numbered after its 24 own. Event::joyButton 24 to 27 the
 * hat's left, right, up and down; 28 to 31 the stick's ("Hat Left"...,
 * "Left"..., 0x4e14a0). A stick's held one way while it's past a fifth
 * of its travel that way; one that hasn't moved by more than 0.35 for 30
 * seconds is taken as let go, as it is from the start till it first moves
 * so (0x4e12d5, 0x4e1357).
 */
class JoystickDirections {
public:
    /**
     * The joystick's stick or hat moved (Event kJoyAxis, kJoyHat) at
     * `nowMs`, or it's gone (kJoyRemoved).
     * @return Its directions pressed and let go since, as kJoyButtonDown and kJoyButtonUp.
     */
    std::vector<Event> handle(const Event &ev, uint64_t nowMs);
    /** As handle, for the time passing: a stick still for 30 seconds let go. */
    std::vector<Event> update(uint64_t nowMs);

    static constexpr int kFirstButton = 24; // the hat's left, as Event::joyButton

private:
    std::vector<Event> changes(uint64_t nowMs);

    float _x = 0.0f;
    float _y = 0.0f;
    uint8_t _hat = 0;
    uint32_t _held = 0; // the directions pressed, from the hat's left
    bool _started = false;
    float _stillX = 0.0f; // where it was as it last moved
    float _stillY = 0.0f;
    uint64_t _stillAt = 0;
};

} // namespace reluva::stawayteam

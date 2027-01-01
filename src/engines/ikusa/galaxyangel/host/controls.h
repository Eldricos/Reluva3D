// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/** The game's controls as Game Controls lists them (docs/engines/ikusa/games/galaxyangel/systems/controls.md). */
const std::vector<input::Action> &actions();

/**
 * Turns the player's input into what the game's program reads, its keys and
 * the mouse, for whatever they've bound to each control. A control is the
 * story's, a battle's, or works everywhere.
 */
class Controls {
public:
    /** @param settings The game's, with the bindings changed. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    // Where it goes: a key (events.h's); a button, 0 left, 1 right, 2 middle; the pointer, in the game's picture; and the wheel.
    std::function<void(uint32_t key, bool down)> key;
    std::function<void(int button, bool down)> button;
    std::function<void(int x, int y)> pointer;
    std::function<void(int notches)> wheel;

    /** Which of the two the game shows; what's held for the other is let go. */
    void setBattle(bool battle);
    /** A key's or the mouse's event, or the window's losing or getting back focus, which lets everything go. */
    void event(const Event &event);
    /** Where the pointer is now: the game moves it itself, to a button chosen by key. */
    void pointerIsAt(int x, int y);
    /**
     * Once for each look at the input, after its events.
     * @param pad The controller, null if there's none.
     */
    void update(const GamepadState *pad, int width, int height, uint64_t now);
    /** Lets everything go. */
    void release();

private:
    // The contexts of the actions.
    enum Part : uint8_t { kGame, kStory, kBattle, kPartCount };

    static Part partOf(const char *context);
    bool isShown(Part part) const { return part == kGame || (part == kBattle) == _battle; }
    bool isTaken(const Event &event) const;
    void look();
    void press(size_t control, bool down);
    void sendKey(uint32_t gameKey, bool down);
    void sendButton(size_t gameButton, bool down);
    void movePointer(int width, int height, uint64_t now);

    std::array<input::Resolver, kPartCount> _resolvers;
    std::vector<std::vector<std::string>> _bound; // by control: what it's bound to
    std::vector<bool> _isChanged;                 // and whether the player chose that
    std::vector<bool> _held;
    std::map<uint32_t, int> _keys; // the game's keys that are down, by how many hold each
    std::array<int, 3> _buttons{}; // and its mouse's buttons
    std::set<uint32_t> _plainKeys; // sent as they are, and still down
    std::array<bool, 3> _plainButtons{};
    bool _battle = false;
    float _x = 0;
    float _y = 0;
    uint64_t _last = 0;
};

} // namespace reluva::ikusa::galaxyangel

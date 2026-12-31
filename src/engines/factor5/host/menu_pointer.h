// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <optional>

namespace reluva::factor5 {

/**
 * Brings the pointer of the game's menus to the player's. The game reads
 * only how far the mouse moved, from wherever it had put its own pointer
 * itself, so each movement given is what's still between the two
 * (docs/engines/factor5/games/rogue/systems/controls.md).
 */
class MenuPointer {
public:
    /** The player's pointer has come to a place on the game's screen. */
    void moveTo(int x, int y);
    /** The game has shown a frame, and so has read the mouse as often as it does. */
    void frameShown();
    /**
     * How far to move the mouse now, for a game whose pointer is at `at`:
     * nothing once it's there, until the player's moves again, so that the
     * game can put it elsewhere.
     */
    std::array<int, 2> movement(std::array<int, 2> at);
    /** Forgets where the player's is: the menus are gone. */
    void reset();

private:
    std::optional<std::array<int, 2>> _target;
    std::array<int, 2> _at{};    // the game's, when last looked at
    std::array<int, 2> _given{}; // movement since, which it hasn't shown yet
    int _frames = 0;             // shown since, with the game's still there
    int _tries = 0;
};

} // namespace reluva::factor5

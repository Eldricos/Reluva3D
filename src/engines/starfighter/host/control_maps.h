// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>

namespace reluva::x86 {
class Win32Process;
}

namespace reluva::starfighter {

/**
 * Which of the game's controller maps (its `.ctrl` files) is in force: the
 * way to tell flight from a menu. The game's library is made to note it.
 */
class ControlMaps {
public:
    /**
     * Has the library in memory note each map it puts in force; before it runs.
     * @param base Where `LECGame.dll` is loaded.
     * @return False, changing nothing, if it isn't the one known.
     */
    bool watch(x86::Win32Process &process, uint32_t base);
    /** The map's name in lower case, without its extension; empty before the first. */
    std::string current() const;
    /** Whether that's a pilot's map, or the credits', which the player's own keys work. */
    bool flight() const;

private:
    x86::Win32Process *_process = nullptr;
    uint32_t _noted = 0; // the address of two: the map in force, the mapper that has them all
};

} // namespace reluva::starfighter

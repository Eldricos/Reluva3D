// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/** The number of the screen the program shows (0x405bd0), 0 before its first. */
uint32_t screenShown(const x86::Cpu &cpu);

/**
 * Plays Galaxy Angel by itself: from what the program keeps in its memory
 * (docs/engines/ikusa/games/galaxyangel/systems/running.md), it clicks the
 * story on, picks its answers and the map's rooms, and goes from screen to
 * screen. In a battle it has the five pilots make their special attacks and go
 * for repairs, and leaves the rest to them. It saves the game between its
 * parts, and after a game over loads that, to order more.
 * What it reaches is printed, a line each.
 */
class AutoPlayer {
public:
    struct Press {
        int x = 0; ///< in the game's picture
        int y = 0;
        std::string key = {}; ///< pressed instead of the mouse's button, if any
        int button = 0;       ///< the mouse's: 1 for its right one
        uint64_t frames = 3;  ///< held for
    };

    /**
     * @param seed What its answers and rooms are picked by.
     * @param load Whether it goes on with the first saved game, rather than starting a new one.
     */
    AutoPlayer(x86::Cpu &cpu, uint32_t seed, bool load) : _cpu(cpu), _generator(seed), _load(load) {}

    /** What to press once `frame`, now shown, is seen, if anything. Each frame has to be asked about, from 1. */
    std::optional<Press> next(uint64_t frame);

private:
    struct Button {
        uint32_t number = 0;
        Press middle;
    };

    uint32_t read(uint32_t address) const;
    // A row of buttons' that can be clicked.
    std::vector<Button> buttons(uint32_t row) const;
    std::optional<Press> story(uint64_t frame, uint32_t screen);
    std::optional<Press> map(uint64_t frame, uint32_t screen);
    uint32_t objectOf(uint32_t battle, uint32_t at) const;
    // Of those in sight, the one of that rank by how near an object they are, or in their own order with none.
    std::optional<Press> enemy(uint32_t battle, uint32_t near, size_t rank) const;
    std::optional<Press> battle(uint64_t frame, uint32_t screen);
    const Button &pick(const std::vector<Button> &from);

    x86::Cpu &_cpu;
    std::mt19937 _generator;
    bool _load;
    uint64_t _due = 0;   // the next press's first frame
    size_t _orders = 0;  // given in this round of them
    bool _given = false; // whether the last order was
    uint32_t _kind = 0;
    bool _saved = false; // since the page between parts came up
    unsigned _lost = 0;  // how many times this battle's been lost
    std::string _script;
    uint32_t _scene = 0;
};

} // namespace reluva::ikusa::galaxyangel

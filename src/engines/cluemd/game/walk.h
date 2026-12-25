// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/chance.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::cluemd {

/**
 * The way across the board of whose turn it is: the places already walked
 * to, and those chosen but not walked to yet. No place comes twice in it.
 */
class Walk {
public:
    Walk() = default;
    /** One already begun: its places, how many of them walked to, and what the dice have left. */
    Walk(std::vector<uint8_t> places, size_t walked, Dice dice);

    /** From where they are, with what the dice show. */
    void begin(uint8_t place, Dice dice);
    /** No more steps this turn, and nothing to show of those there were. */
    void end();

    /** The places in order, from where the turn began. */
    const std::vector<uint8_t> &places() const { return _places; }
    /** How many steps of it have been walked: that place is where they are. */
    size_t walked() const { return _walked; }
    uint8_t last() const { return _places.back(); }
    bool passes(uint8_t place) const;
    /** Whether some of it is still to be walked. */
    bool pending() const { return _walked + 1 < _places.size(); }

    /** What the dice have left for choosing steps. */
    Dice dice() const { return _dice; }
    /** How many steps are left to walk, the chosen ones too. */
    int steps() const { return _steps; }

    /** Chooses a step, which takes one from the dice; they have to have one. */
    void add(uint8_t place);
    /** Takes the last step back, which has to be pending. */
    void takeBack();
    /** Walks the next step, which has to be pending: the place it's to. */
    uint8_t step();

private:
    std::vector<uint8_t> _places = {0};
    size_t _walked = 0;
    Dice _dice;
    int _steps = 0;
};

} // namespace reluva::cluemd

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where the words that episode 3 alone has are among its program's data.

#include <array>
#include <cstdint>

namespace reluva::keen::vorticons::episode3::words {

// Lines that follow one another are given by their first.
constexpr uint16_t kOrdering = 0x33ce;
constexpr uint16_t kPressA = 0x37a8;
constexpr uint16_t kKey = 0x37bb;
constexpr uint16_t kTheEnd = 0x2ce7;
constexpr uint16_t kBeforeCursor = 0x2cfd;

/** Lines that are shown together. */
struct Lines {
    uint16_t at;
    int count;
};

/** What Keen thinks at his ship; one of them each time. */
constexpr std::array<Lines, 4> kAtShip = {{{0x35e4, 4}, {0x3658, 3}, {0x36b6, 4}, {0x3731, 4}}};

/** What the Vorticons say at the end, and Keen after them. */
///@{
constexpr std::array<Lines, 3> kThanks = {{{0x2b4d, 4}, {0x2beb, 3}, {0x2c62, 3}}};
constexpr Lines kThankYou = {0x2cce, 1};
///@}

/** What's said at Mortimer's: in a window so wide, and how long it's left there. */
struct Speech {
    Lines lines;
    int width;
    bool his; ///< Mortimer's, further up.
    int frames;
};
constexpr std::array<Speech, 9> kTalk = {{{{0x286d, 1}, 5, false, 0xb4},
                                          {{0x2873, 1}, 0xc, false, 0xb4},
                                          {{0x2880, 1}, 0x12, false, 0xf0},
                                          {{0x2893, 5}, 0x26, false, 0xf0},
                                          {{0x2956, 5}, 0x26, false, 0xf0},
                                          {{0x29fa, 2}, 0x1f, false, 0xb4},
                                          {{0x2a3a, 4}, 0x23, true, 0xb4},
                                          {{0x2ac2, 1}, 0x22, false, 0xb4},
                                          {{0x2ae5, 3}, 0x26, true, 0xf0}}};

} // namespace reluva::keen::vorticons::episode3::words

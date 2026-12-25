// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where the words that episode 1 alone has are among its program's data.

#include <array>
#include <cstdint>

namespace reluva::keen::vorticons::episode1::words {

// Lines that follow one another are given by their first.
constexpr uint16_t kReturns = 0x2bd4;
constexpr uint16_t kHome = 0x2c6d;
constexpr uint16_t kParentsLook = 0x2cab;
constexpr uint16_t kParentsFind = 0x2ce0;
constexpr uint16_t kParentsShout = 0x2cf7;
constexpr uint16_t kKeep = 0x2d30;
constexpr uint16_t kTalkLater = 0x2d4c;
constexpr uint16_t kGoodnight = 0x2d92;
constexpr uint16_t kGoodnightToo = 0x2da6;
constexpr uint16_t kNoSleep = 0x2db7;
constexpr uint16_t kToBeContinued = 0x2e22;
constexpr uint16_t kOrdering = 0x32dc;
constexpr uint16_t kMissingParts = 0x354b;
constexpr uint16_t kGetThem = 0x3572;
constexpr uint16_t kKey = 0x3590;

/** What a level's statue says: lines one after another. */
struct Message {
    int level;
    uint16_t at;
    int lines;
};
constexpr std::array<Message, 7> kMessages = {{{2, 0x2030, 7},
                                               {6, 0x20ca, 7},
                                               {9, 0x2164, 7},
                                               {10, 0x21fe, 7},
                                               {11, 0x2298, 4},
                                               {12, 0x22f0, 7},
                                               {15, 0x238b, 7}}};

} // namespace reluva::keen::vorticons::episode1::words

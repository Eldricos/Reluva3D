// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where the words that episode 2 alone has are among its program's data.

#include <array>
#include <cstdint>

namespace reluva::keen::vorticons::episode2::words {

// Lines that follow one another are given by their first.
constexpr uint16_t kHeadsHome = 0x2a21;
constexpr uint16_t kLimpsBack = 0x2ad3;
constexpr uint16_t kWakeUp = 0x2b77;
constexpr uint16_t kWonderful = 0x2bb3;
constexpr uint16_t kBreakfast = 0x2c49;
constexpr uint16_t kOkMom = 0x2ca9;
constexpr uint16_t kToBeContinued = 0x2cb4;
constexpr uint16_t kYouSaved = 0x2ec3;
constexpr uint16_t kNoCities = 0x2ece;
constexpr uint16_t kCities = 0x2ed9;
constexpr uint16_t kCity = 0x2ee2;
constexpr uint16_t kOrdering = 0x335a;

/** The cities in the status window, in the order of Progress::cities. */
constexpr std::array<uint16_t, 8> kCityNames = {0x222b, 0x2232, 0x2238, 0x223f, 0x2248, 0x224e, 0x2253, 0x225a};

/** What a level's statue says: lines one after another. */
struct Message {
    int level;
    uint16_t at;
    int lines;
};
constexpr std::array<Message, 2> kMessages = {{{8, 0x284c, 8}, {10, 0x290c, 11}}};

} // namespace reluva::keen::vorticons::episode2::words

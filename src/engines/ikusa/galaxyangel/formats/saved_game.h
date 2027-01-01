// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <vector>

// Galaxy Angel's saved games (docs/engines/ikusa/games/galaxyangel/formats/saves.md).

namespace reluva::ikusa::galaxyangel {

/** How far a game has got: what gaNN.sav, 01 on, holds. A new one is as the game starts. */
struct SavedGame {
    /** One of the pilots, in the order of her numbers. */
    using Pilot = std::array<int32_t, 12>;

    std::array<uint16_t, 8> savedAt = {1970, 1, 4, 1}; ///< as Windows' SYSTEMTIME: year, month, weekday, day...
    int32_t chapter = 1;                               ///< w098: also the number of its map's table
    int32_t part = 1;                                  ///< w102: the part of it, which the saved games' list names
    int32_t scene = 1;                                 ///< w101: goes on with this one
    std::array<int32_t, 2> unknownPlace{};
    int32_t w100 = 0;
    int32_t w099 = 0;
    std::array<uint8_t, 256> flags{}; ///< flg0000 to flg2047, a bit each, the lowest first
    std::array<uint8_t, 10> bits2{};  ///< the b2 variables, two bits each
    std::array<uint8_t, 20> bits4{};  ///< the b4 ones, four
    std::array<uint8_t, 40> bits8{};  ///< the b8 ones, eight
    std::array<int32_t, 10> w004{};   ///< w004 to w013
    std::array<int32_t, 10> w014{};   ///< w014 to w023
    int32_t unknown198 = 0;           ///< named by where the program keeps it
    std::vector<uint8_t> block19c;    ///< the same
    std::vector<uint8_t> block1b0;    ///< the same
    std::array<int32_t, 2> unknown1c4 = {1, 0};
    uint8_t day = 0; ///< the story's clock
    uint8_t hour = 0;
    uint8_t minute = 0;
    std::array<int32_t, 23> w024{}; ///< w024 to w026, then others
    std::vector<Pilot> pilots;

    bool flag(size_t number) const { return number / 8 < flags.size() && flags[number / 8] >> number % 8 & 1; }
};

/** A saved game's file, as it is on disk. */
///@{
Error readSavedGame(const std::vector<uint8_t> &file, SavedGame &out);
std::vector<uint8_t> writeSavedGame(const SavedGame &game);
///@}

} // namespace reluva::ikusa::galaxyangel

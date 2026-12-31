// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/player/player.h"

#include <vector>

namespace reluva::director::battlegammon {

/**
 * What the game's score has wrong. The scripts count a side's films from the
 * member in channel 82 or 83, the first of them. On the spaceship's boards
 * channel 83 has the second, so each of the crystals' films would be the one
 * after what is meant, and the last wouldn't be there
 * (docs/engines/director/games/battlegammon/systems/movies.md).
 */
inline std::vector<Correction> corrections() {
    constexpr int kWhiteFilms = 83;
    constexpr int kCrystals = 11;
    return {{kWhiteFilms, {kCrystals, 2}, {kCrystals, 1}}, {kWhiteFilms, {kCrystals, 12}, {kCrystals, 11}}};
}

} // namespace reluva::director::battlegammon

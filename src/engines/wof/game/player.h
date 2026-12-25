// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <string>

namespace reluva::wof {

/** One of the three seats. */
struct Player {
    std::string name;
    bool computer = false;
    int score = 0; // this round's, in dollars
    int total = 0; // of the rounds they've won
    int freeSpins = 0;
};

using Players = std::array<Player, 3>;

} // namespace reluva::wof

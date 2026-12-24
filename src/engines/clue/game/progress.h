// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/clue/game/board.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::clue {

class Game;
struct CaseRecord;
struct Player;

/** The parts of a game that achievements are judged by. */
struct Progress {
    const Game &game;
    const std::array<Player, kSuspectCount> &players;
    const CaseRecord &record;
    /** Whether it's played over a network. */
    bool network = false;
};

/**
 * What achievements are judged by: what each fact is and where it comes from is in
 * docs/engines/clue/systems/achievements.md.
 */
///@{
std::vector<std::string> progressFacts();
/**
 * Nothing in a game of more than one person, at this machine or over a network: what one of them holds, another
 * could be told.
 */
std::optional<int64_t> progressFact(const Progress &progress, const std::string &name);
///@}

} // namespace reluva::clue

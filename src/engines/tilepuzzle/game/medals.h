// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"

#include <cstdint>

namespace reluva::tilepuzzle {

/** What a level is beaten for in few moves, from the least on. */
enum class Medal : uint8_t { kNone, kBronze, kSilver, kGold };

/** The medal's name, "Gold"; empty for none. */
const char *medalName(Medal medal);

/**
 * The most moves for each of a level's medals: those it gives, or else from
 * its solution, which gets the gold. All 0 if it has neither. It plays the
 * solution: keep what it says rather than asking again.
 */
MedalMoves medalMoves(const Level &level);

/** What a win in that many moves is worth. */
Medal medalFor(const MedalMoves &most, int moves);

} // namespace reluva::tilepuzzle

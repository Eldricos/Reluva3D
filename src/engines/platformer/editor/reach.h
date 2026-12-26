// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/tileset.h"

#include <string>
#include <utility>
#include <vector>

namespace reluva::platformer {

/** How long each of the editor's Reach paths is played for, in ticks: two seconds. */
constexpr int kReachTicks = 120;

/** How the player goes, for a Reach path. */
enum class ReachMove {
    kJumpHeld,   // jump held throughout
    kJumpTapped, // jump pressed for one tick
    kPogoHigh,   // on the pogo stick, bouncing with jump held
};

/** One way the player can go from a spot: a move, its side, and where the feet were each tick. */
struct ReachPath {
    ReachMove move = ReachMove::kJumpHeld;
    int dir = 1;                           // -1 left, 1 right: held throughout
    std::vector<std::pair<int, int>> feet; // the world's units, a tick apart; the first where the move began
    bool died = false;                     // ended by a hazard, an enemy, a dart or a beam, or a fall out
};

/**
 * Where the player can get to from the tile (tx, ty), worked out by playing
 * the game's own World with the game's numbers, at Normal: standing there
 * (after falling to a floor, if the tile has none), each ReachMove each way
 * for kReachTicks, or until the player dies. The level's objects play
 * along from where the level places them, as at its start: platforms carry
 * and lifts rise, enemies, darts and zapper beams kill, an enemy that
 * Stomp is on bounces the pogo stick, and plates, keys and doors work.
 * None on a world map, or when the player falls out or dies from there
 * before standing.
 * @param file The level's file, which seeds the random numbers as play's.
 */
std::vector<ReachPath> reachPaths(const Level &level, const std::string &file, const TileSet &tiles,
                                  const Project &project, int tx, int ty, int ticks = kReachTicks);

} // namespace reluva::platformer

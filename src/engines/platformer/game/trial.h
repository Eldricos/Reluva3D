// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/game/world.h"

#include <cstdint>

namespace reluva::platformer {

/**
 * A way the player goes in a trial, a copy of a World played on to see
 * where it leads: the editor's Reach and the engine's own demo player.
 */
enum class TrialMove : uint8_t {
    kJumpHeld,   // jump held throughout
    kJumpTapped, // jump pressed for one tick
    kPogoHigh,   // on the pogo stick, bouncing with jump held
    kWalk,       // walking, nothing else
    kStand,      // nothing pressed
};

/**
 * The controls for a move's tick `tick` (from 0, its first), the way
 * `dir` held throughout: -1 left, 1 right, 0 neither.
 */
Controls trialControls(TrialMove move, int dir, int tick);

/** Whether a trial is over: the level's play ended, or the player dead. */
bool trialEnded(const World &world);

} // namespace reluva::platformer

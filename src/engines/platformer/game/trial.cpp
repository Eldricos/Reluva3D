// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/game/trial.h"

namespace reluva::platformer {

Controls trialControls(TrialMove move, int dir, int tick) {
    Controls in;
    if (move == TrialMove::kStand)
        return in;
    in.right = dir > 0;
    in.left = dir < 0;
    switch (move) {
    case TrialMove::kJumpHeld:
        in.jump = true;
        break;
    case TrialMove::kJumpTapped:
        in.jump = tick == 0;
        break;
    case TrialMove::kPogoHigh:
        // Jump pressed with it would be a jump: the stick first, then jump held for the high bounces.
        in.pogo = true;
        in.jump = tick > 0;
        break;
    case TrialMove::kWalk:
    case TrialMove::kStand:
        break;
    }
    return in;
}

bool trialEnded(const World &world) {
    return world.outcome() != Outcome::kPlaying || world.player().state == PlayerState::kDead;
}

} // namespace reluva::platformer

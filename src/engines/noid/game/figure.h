// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Who is in the building: the player, the Noids and their rockets
// (docs/engines/noid/systems/noids.md).

#pragma once

#include "engines/noid/formats/program.h"

namespace reluva::noid {

/**
 * The rows of the program's tables of animations: facing right; the one
 * after faces left. The first are the player's and the Noids' alike.
 */
enum FigureAnimation {
    kStanding = 0,
    kRunning = 2,
    kWalking = 4,
    kJumping = 6,
    kRolling = 8,
    kKnockedDown = 10,   ///< The player.
    kPouncing = 10,      ///< A Noid, on them.
    kBlownUp = 12,       ///< The player.
    kFiring = 12,        ///< A Noid.
    kFalling = 14,       ///< The player, through a trap door.
    kFlying = 14,        ///< A rocket.
    kUnlocking = 16,     ///< The player.
    kArmedStanding = 16, ///< A Noid with a launcher.
    kTurningAway = 18,   ///< The player, from a wall with nothing on it to use.
    kArmedWalking = 18,  ///< A Noid with a launcher.
    kSoaked = 20,        ///< The player, by a water balloon.
    kSwooping = 20,      ///< The plane.
    kDropping = 22,      ///< A water balloon, whichever way it's thrown.
    kSplash = 23,        ///< The same as it bursts.
};

/** Someone in the building: where they are, and what they're doing (56 bytes from DS:78ac, and 20 times from DS:7432). */
struct Figure {
    int x = 0; ///< The sprite's left, and y its top.
    int y = 0;
    int vx = 0; ///< In pixels a frame, as vy.
    int vy = 0;
    int facing = 1; ///< 1 right, -1 left.
    int storey = 1; ///< 1 to 3 from the bottom.
    int animation = kStanding;
    int step = 0;   ///< In the animation, from 1.
    int sprite = 0; ///< What the step shows.
    int drop = 0;   ///< How far below the others' tops a lower sprite's is, so that all stand on the floor.

    /** The row for the way they face. */
    int facingRow(FigureAnimation animation) const { return animation + (facing == 1 ? 0 : 1); }
    /** Whether they're at that, either way. */
    bool is(FigureAnimation what) const { return (animation & ~1) == what; }

    /** Goes up and down as a jump does by its steps (06d2:0309). */
    void riseAndFall() {
        constexpr int kSpeed = 9;
        if (step <= 2)
            vy = -kSpeed;
        else if (step == 7)
            vy = kSpeed;
        else if (step == 3 || step == 9)
            vy = 0;
    }

    /** Where they were on the screen as the frame began, to be drawn over. */
    struct Area {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
    };
    Area drawn;
};

/** A Noid or a rocket, or room for one. */
struct Noid : Figure {
    bool here = false;
    NoidKind kind = NoidKind::kWalking;
    int turns = 0; ///< How often it still turns round after a player it has jumped past.

    /** Whether it's what they throw: a rocket or a water balloon. */
    bool thrown() const { return kind == NoidKind::kRocket || kind == NoidKind::kBalloon; }
};

} // namespace reluva::noid

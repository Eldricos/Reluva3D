// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The player's controls while driving: docs/engines/testdrive/systems/controls.md.

#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/player_input.h"

#include <vector>

namespace reluva::testdrive {

/**
 * Makes a step's Controls of what the player does. The original learns only
 * of keys typed; here a direction counts for as long as it's held, as does
 * the button that moves the gear lever, and anything else for one step.
 */
class DrivingKeys {
public:
    /** An act begins, or a key with none goes down. A letter with Ctrl is one that does nothing here. */
    void press(const Input &input);
    /** An act ends. */
    void release(Act act);
    /** All end, and what was pressed is forgotten. */
    void releaseAll();

    /**
     * For the next step. What was pressed counts even if it's over since the last one.
     * @param turn Which way a wheel is to steer, right 1 and left -1, if nothing else does.
     */
    Controls controls(int turn = 0) const;
    /** That step is done. */
    void endStep();

    /** Whether the original would take it for a key typed, other than a direction. */
    static bool isTyped(const Input &input);

private:
    int direction(int turn) const;

    std::vector<Act> _held;  ///< The directions, and the lever's button, that are down.
    std::vector<Act> _count; ///< Those, and any that have been since the last step.
    Controls _typed;         ///< By the last other key since then.
};

} // namespace reluva::testdrive

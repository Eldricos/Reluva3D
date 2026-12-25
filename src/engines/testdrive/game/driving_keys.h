// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The keyboard while driving: docs/engines/testdrive/systems/controls.md.

#include "engines/testdrive/game/driving.h"

#include <cstdint>
#include <vector>

namespace reluva::testdrive {

/**
 * Makes a step's Controls of the keys. The original learns only of keys
 * typed; here a direction counts for as long as it's held, and any other
 * key for one step.
 */
class DrivingKeys {
public:
    /** A key (common/events.h) goes down, or up. A letter with Ctrl is one that does nothing here. */
    ///@{
    void press(uint32_t key, bool withControl = false);
    void release(uint32_t key);
    ///@}
    /** A key is still down: this counts only for a direction held since before the drive. */
    void repeat(uint32_t key);
    /** All go up, and what was pressed is forgotten. */
    void releaseAll();

    /** For the next step. A key counts even if it's gone up again since the last one. */
    Controls controls() const;
    /** That step is done. */
    void endStep();

    /** Whether the original would take it for a key typed, other than a direction. */
    static bool isTyped(uint32_t key);

private:
    int direction() const;

    std::vector<uint32_t> _held;  ///< The directions that are down.
    std::vector<uint32_t> _count; ///< Those, and any that have been since the last step.
    Controls _typed;              ///< By the last other key since then.
};

} // namespace reluva::testdrive

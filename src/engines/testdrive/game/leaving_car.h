// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game/display.h"
#include "graphics/draw.h"

#include <cstddef>
#include <vector>

namespace reluva::testdrive {

/** A car that stands still while its window closes, and then drives off to the left. */
struct LeavingCar {
    const Shape *car = nullptr;
    /** What's drawn on it in turn. */
    ///@{
    std::vector<const Shape *> frontWheel;
    std::vector<const Shape *> rearWheel;
    std::vector<const Shape *> window;
    ///@}
    size_t leavesAfter = 0; ///< It drives off once so many of `window` have been drawn, and goes on with the rest.
    int ticksBefore = 0;    ///< From each of those to the next.
    int ticksAfter = 0;     ///< And of the rest.
    int ticksWithout = 0;   ///< From one place to the next, when there are none left.
    Rect part;              ///< Of the screen, where it is.
    bool isWiped = false;   ///< What it leaves behind is; else the last of its tail stays at the left edge.
};

/**
 * Shows it leave, over what's on the screen.
 * @param isEndedByKey Whether a key typed ends it, and is given back.
 */
DosKey driveOff(Display &display, const LeavingCar &leaving, bool isEndedByKey);

} // namespace reluva::testdrive

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/game/dashboard.h"
#include "engines/carmen/game/screen.h"

namespace reluva::carmen {

/** The machine that catches the thief, in the Chronoskimmer's view, once they've been found. */
class CaptureRobot {
public:
    /** Has everything ready for a thief. @param woman Whether they are one. */
    CaptureRobot(Dashboard &dashboard, bool woman);

    /** Chases the thief, and gets hold of them. */
    void capture();
    /** Leaves, with the thief or without. */
    ///@{
    void takeAway();
    /** @param warranted Whether there was a warrant, though not for this one. */
    void letGo(bool warranted);
    ///@}

private:
    void play(Arrest part, const PictureBank &pictures);
    /** Draws one of the thief's pictures that isn't in an animation. */
    void drawThief(Canvas &canvas, int picture) const;
    void drawSpot(Canvas &canvas) const;
    /** Lowers its ray over the thief, a row at a time. */
    void lowerRay();
    /** Shows it with the thief, and nothing else. */
    void showCaught();
    void flyOff();

    Dashboard &_dashboard;
    PictureBank _flying; // the robot far off
    PictureBank _near;   // and close by
    PictureBank _thief;
};

} // namespace reluva::carmen

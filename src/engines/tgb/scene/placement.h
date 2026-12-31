// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/painter.h"
#include "graphics/draw.h"

// Where things are in a room, and where that is on the screen
// (docs/engines/tgb/games/majestymanor/systems/rooms.md, Drawing).

namespace reluva::tgb {

/** A place in a room, or a size, in the room's units. Down is up in number. */
struct Spot {
    float x = 0;
    float y = 0;
};

/** How a picture lies in a room. */
struct Placement {
    Spot middle;
    Spot size;
    float degrees = 0; ///< Clockwise.
    bool flipX = false;
    bool flipY = false;

    /** A place on it, from -1 to 1 across and down as outlines are, to the room's. */
    Spot toRoom(Spot own) const;
};

/** What a window shows of a room. */
struct Camera {
    Spot middle;
    Spot size{100, 75};

    Spot toScreen(const Rect &window, Spot room) const;
    Spot toRoom(const Rect &window, Point screen) const;
    /** Where a picture is drawn. */
    Quad toScreen(const Rect &window, const Placement &placement) const;
};

} // namespace reluva::tgb

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"

namespace reluva {

/** A rectangle in pixels, fractions allowed. */
struct PictureRect {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;

    bool operator==(const PictureRect &) const = default;
};

/**
 * Where a game's picture goes in the window: the part of it shown, and
 * the window's pixels it covers, the one mapped straight onto the other.
 * Both are cut to the window, so the source is the part to draw.
 */
struct PictureLayout {
    PictureRect source; ///< in the picture's pixels
    PictureRect dest;   ///< in the window's pixels, whole ones

    /** Nothing to draw: no picture, or no window. */
    bool empty() const { return source.w <= 0 || source.h <= 0 || dest.w <= 0 || dest.h <= 0; }
    /** The window's pixels across one of the picture's. */
    float scaleX() const { return empty() ? 1 : dest.w / source.w; }
    /** The window's pixels down one of the picture's. */
    float scaleY() const { return empty() ? 1 : dest.h / source.h; }
    /** A point in the window as one in the picture; one beyond its edges isn't brought in. */
    void toPicture(float x, float y, float &px, float &py) const;
    /** A point in the picture as one in the window. */
    void toWindow(float px, float py, float &x, float &y) const;
};

/**
 * Whether a 4:3 tube showed a picture of this size across its whole face,
 * its pixels not square (320x200, 640x350, 720x400 and the like).
 */
bool tubeMode(int width, int height);

/**
 * The shape, across over down, the whole picture is shown at.
 * @param gameAspect what the game said (System::setDisplayAspect); 0: nothing
 */
float pictureAspect(int width, int height, DisplayOptions::Aspect aspect, float gameAspect = 0);

/**
 * Lays a width x height picture out in a window of windowW x windowH
 * pixels, by the options' fit, whole multiples, aspect, overscan and
 * zoom.
 */
PictureLayout layoutPicture(int width, int height, int windowW, int windowH, const DisplayOptions &options,
                            float gameAspect = 0);

/**
 * The window's size for `scale` times the picture (window_scale): what's
 * left of it after the overscan cut, each of its pixels `scale` of the
 * window's on its shorter side and as its shape says on the other (the
 * nearest whole multiple, with Whole::kBoth): 320x200 at 4:3 twice is
 * 640x480.
 */
void scaledWindowSize(int width, int height, int scale, const DisplayOptions &options, float gameAspect, int &windowW,
                      int &windowH);

} // namespace reluva

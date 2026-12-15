// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Drawing a panorama as game.exe does: a cube of 24 textured quads seen
// through OpenGL's perspective. See docs/engines/phoenixvr/games/shmummy/systems/panorama.md.

#include "common/types.h"
#include "image/image.h"

namespace reluva::phoenixvr {

/**
 * Where a panorama is looked at from, in radians, as the game keeps it
 * (0x43a94e). Yaw 0 faces the first face and grows turning right; pitch
 * π/2 is level, 0 straight down and π straight up; `fov` is the zoom, 85°
 * at first, the vertical angle shown being 0.84 times it.
 */
struct ViewAngles {
    float yaw = 0;
    float pitch = 1.5707964f;
    float roll = 0;
    float fov = 1.4835299f;
};

/**
 * Draws a panorama's strip (decodeVrPicture's, 256 x 6144) into an RGBA32
 * surface, filling it, as the game draws its cube (0x443cf0, 0x443f97):
 * each tile filtered linearly within itself, its edges clamped.
 */
void drawPanorama(const image::Image &strip, const ViewAngles &view, Surface &out);

/**
 * The direction through the point (x, y) of a `width` x `height` view, as a
 * yaw from 0 to 2π and a pitch from 0 (down) to π (up), the view's terms.
 */
void viewDirection(const ViewAngles &view, int width, int height, float x, float y, float &yaw, float &pitch);

/**
 * Where the direction (yaw, pitch) appears in a `width` x `height` view:
 * viewDirection's inverse, as 0x44b3d0 has it.
 * @return false, leaving x and y alone, when it's behind the eye.
 */
bool screenPoint(const ViewAngles &view, int width, int height, float yaw, float pitch, float &x, float &y);

} // namespace reluva::phoenixvr

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's 16-bit colour: how its pictures come to 5-6-5 and how they're
// blended there. See docs/engines/phoenixvr/games/shmummy/systems/colour.md.

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <vector>

namespace reluva::phoenixvr {

/** The colours the game is drawn in. */
enum class ColourDepth {
    kHigh, ///< 16-bit 5-6-5, each picture taken there as game.exe does for a 16-bit display
    kTrue, ///< the pictures' own 24 bits
};

/** A 5-6-5 colour as RGBA's first three bytes, each channel's bits repeated into its low ones. */
void store565(uint8_t *rgb, uint16_t colour);

/** The 5-6-5 colour of an RGBA pixel store565 wrote. */
uint16_t load565(const uint8_t *rgb);

/**
 * Takes a picture read from a TGA to 5-6-5 as game.exe does for a 16-bit
 * display (0x458630); its alpha is kept. Its pixels are then store565's.
 */
void reduceTga(image::Image &picture);

/** Decodes a picture file the game reads (its TGAs), in `colour`: reduceTga's in kHigh. */
Error decodePicture(const std::vector<uint8_t> &data, image::Image &out, ColourDepth colour);

/**
 * A pixel blended over the screen's by its alpha, 1 to 254, as the
 * software drawer does (0x442c80): in kHigh, each 5-6-5 channel the
 * picture's times the alpha over 256 plus the screen's times 255 less it
 * over 256; in kTrue the same on 8-bit channels.
 */
void blendPixel(uint8_t *screen, const uint8_t *picture, int alpha, ColourDepth colour);

} // namespace reluva::phoenixvr

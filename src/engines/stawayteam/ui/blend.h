// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "image/image.h"

#include <cstdint>

namespace reluva::stawayteam {

/**
 * Moves an RGB pixel toward `toward` by `alpha` (0-255) as the program's
 * 16-bit blends do: in 5, 6 and 5 bits, green by alpha / 4 64ths and red
 * and blue by half that 32nds, each rounded down.
 */
void blend16(uint8_t *pixel, const uint8_t *toward, int alpha);

/**
 * image::blit as the program draws a picture: a pixel whose alpha is
 * between 0 and 255 moved toward by it with blend16, one of 255 put in
 * whole. Made see-through by `opacity`, it's image::blit's.
 */
void blit16(Surface &dst, const image::Image &img, int x, int y, int opacity = 255);

} // namespace reluva::stawayteam

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/screen.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** Puts one of the original's pixels on a screen, as large as it is there; past its edges, nothing. */
void putPixel(Surface &screen, int scale, int x, int y, uint8_t color);

/**
 * Puts a picture as large as the original's screen in the middle of one.
 * @param sides The colour beside it, where the screen is wider.
 */
void putInMiddle(const std::vector<uint8_t> &pixels, const ScreenSize &size, uint8_t sides, Surface &screen);

} // namespace reluva::jedi

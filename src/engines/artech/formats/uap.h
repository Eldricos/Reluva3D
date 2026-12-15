// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Artech's UAP sprites: 8-bit pictures with a palette of their own, partly
// see-through. See docs/engines/artech/games/wof2003/formats/uap.md.

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <vector>

namespace reluva::artech {

/** A decoded sprite. */
struct Sprite {
    // Where it goes on the game's 800x600 screen, its top-left corner.
    int x = 0;
    int y = 0;
    // 4 and 6 have an alpha in each colour and index 0 left clear; 5 is
    // opaque. What else sets them apart isn't known.
    uint32_t kind = 0;
    image::Image image;
};

/**
 * Decodes a UAP sprite, replacing what `out` held.
 * @return An error if the data is cut short, of a kind not seen, or a pixel
 *         names a colour the palette hasn't.
 */
Error decodeUap(const std::vector<uint8_t> &data, Sprite &out);

} // namespace reluva::artech

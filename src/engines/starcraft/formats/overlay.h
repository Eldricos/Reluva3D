// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::starcraft {

/**
 * Where other pictures sit on a unit's, for each of its frames: a .lo?
 * file (docs/engines/starcraft/formats/overlay.md).
 */
struct Overlay {
    /** From the middle of the unit's picture, in pixels. */
    struct Point {
        int8_t x = 0;
        int8_t y = 0;
        /** Whether the frame has nothing at this place. */
        bool none() const { return x == 127 && y == 127; }
    };

    std::vector<std::vector<Point>> frames; ///< Each with as many places as the others.

    Error open(std::span<const uint8_t> data);
};

} // namespace reluva::starcraft

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva {

/** A picture's size in square pixels, before it's scaled into the window. */
struct ShownSize {
    int width = 0;
    int height = 0;
    /** Equal when both sides are. */
    bool operator==(const ShownSize &) const = default;
};

/**
 * The size that gives a picture its screen's shape (System::setScreenShape;
 * docs/common/graphics/screen-shape.md): one side as it is and the other
 * longer, so nothing of it is lost. A shape of 0 or less leaves it as it is.
 */
constexpr ShownSize shownSize(int width, int height, int shapeWidth, int shapeHeight) {
    if (width <= 0 || height <= 0 || shapeWidth <= 0 || shapeHeight <= 0)
        return {width, height};
    const int64_t across = int64_t(width) * shapeHeight;
    const int64_t down = int64_t(height) * shapeWidth;
    if (across >= down)
        return {width, int((across + shapeWidth / 2) / shapeWidth)};
    return {int((down + shapeHeight / 2) / shapeHeight), height};
}

} // namespace reluva

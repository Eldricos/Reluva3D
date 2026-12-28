// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/draw.h"

#include <vector>

namespace reluva {

/**
 * Any set of pixels, as rectangles that don't overlap: what of a window is
 * in sight, or has to be drawn again.
 */
class Area {
public:
    /** No pixels, or a rectangle's. */
    ///@{
    Area() = default;
    explicit Area(const Rect &r);
    ///@}

    /** Whether there are none. */
    bool isEmpty() const { return _rects.empty(); }
    /** The rectangles, in no order that means anything. */
    const std::vector<Rect> &rects() const { return _rects; }
    /** The smallest rectangle around all of it; all zeros around nothing. */
    Rect bounds() const;
    /** Whether the pixel is in it. */
    bool contains(int x, int y) const;
    /** Whether it shares a pixel with `r`. */
    bool intersects(const Rect &r) const;

    /** Puts pixels in, or takes them out. */
    ///@{
    void add(const Rect &r);
    void add(const Area &a);
    void subtract(const Rect &r);
    void subtract(const Area &a);
    ///@}
    /** Keeps only the pixels in the other too. */
    ///@{
    void clip(const Rect &r);
    void clip(const Area &a);
    ///@}
    /** Moves it by (dx, dy). */
    void translate(int dx, int dy);

private:
    std::vector<Rect> _rects;
};

} // namespace reluva

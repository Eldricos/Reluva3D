// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/world/view.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** A corner of a polygon, in the view until it's put on the screen. */
struct PolygonCornerNumbers {
    /** The numbers a corner has. On the screen kX and kY are whole pixels, counted as such. */
    enum { kX, kY, kZ, kU, kV, kLight, kNumbers };
};
template<typename Number>
struct PolygonCornerOf : PolygonCornerNumbers {
    std::array<Number, kNumbers> at{};

    /** Of kX or kY on the screen. */
    int pixel(size_t which) const { return int(at[which]); }
};

/** How a polygon is coloured in. */
struct PolygonLook {
    const Picture *texture = nullptr; // for want of one, `color`
    uint8_t color = 0;
    bool isLitByCorner = false;
    const uint8_t *shades = nullptr; // when it isn't
};

/** Cuts a polygon to what's in view; fewer than 3 corners when nothing is (0x5f934, 0x6052c, 0x61574, 0x62488). */
template<typename Number>
std::vector<PolygonCornerOf<Number>> cutToView(const ViewOf<Number> &view,
                                               std::vector<PolygonCornerOf<Number>> corners);

/** Puts its corners on the screen (0x898f8). */
template<typename Number>
void putOnScreen(const ViewOf<Number> &view, std::vector<PolygonCornerOf<Number>> &corners);

/** Goes along a polygon's edges, one way round from one corner to another, a pixel at a time. */
template<typename Number>
class EdgeWalk {
public:
    using PolygonCorner = PolygonCornerOf<Number>;

    /**
     * @param along Which way its steps go: PolygonCorner::kX or kY.
     * @param last The last corner to come to.
     * @param direction 1 for the next corner in their order, -1 for the one before.
     * @param edge The end of the screen, whose pixel is also drawn.
     * @param divides Whether slopes are divided out one by one; they are otherwise by way of 1 / length.
     */
    EdgeWalk(const std::vector<PolygonCorner> &corners, int along, size_t last, int direction, int edge, bool divides)
        : _corners(corners), _along(along), _last(last), _direction(direction), _edge(edge), _divides(divides) {}

    /** To the first pixel of the first edge with any from this corner on; false if there's none. */
    bool start(size_t corner);
    /** A pixel on; false past the last corner. */
    bool step();
    /** Whether the next step is onto another edge. */
    bool turns() const { return _left <= 1; }

    /** Where it is now, all with their fractions but kX and kY, which are whole. */
    PolygonCorner now;

private:
    const std::vector<PolygonCorner> &_corners;
    int _along;
    size_t _last;
    int _direction;
    int _edge;
    bool _divides;
    int _left = 0; // pixels on this edge
    size_t _next = 0;
    Number _across = 0; // the other of kX and kY, with its fraction
    PolygonCorner _slope;
};

} // namespace reluva::jedi

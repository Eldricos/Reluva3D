// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/draw.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <utility>
#include <vector>

/**
 * GDI's shapes, worked out as the pixels they cover, whatever is drawn on:
 * for Windows metafiles and GDI's stand-ins
 * (docs/common/graphics/shapes.md).
 */
namespace reluva::shapes {

/** Takes the pixels from (x0, y) up to, not including, (x1, y). */
using SpanSink = std::function<void(int y, int x0, int x1)>;

/**
 * Pixels gathered row by row, each counted once however often it's added,
 * so that a raster operation such as XOR takes each one once.
 */
class Region {
public:
    /** Only pixels inside `clip` are kept. */
    explicit Region(const Rect &clip) : _clip(clip) {}
    /** Adds the pixels from (x0, y) up to, not including, (x1, y). */
    void add(int y, int x0, int x1);
    /** Gives every pixel not in `except`, top row first, each row from the left. */
    void emit(const SpanSink &sink, const Region *except = nullptr) const;
    /** What's kept. */
    const Rect &clip() const { return _clip; }

private:
    // Row `y`'s spans from the left, none touching the next.
    std::vector<std::pair<int, int>> merged(int y) const;

    Rect _clip;
    std::map<int, std::vector<std::pair<int, int>>> _rows;
};

/** GDI's pen styles, by its numbers. */
enum class PenStyle { kSolid, kDash, kDot, kDashDot, kDashDotDot, kNull, kInsideFrame };

/** The most points a shape made here has, and the furthest a coordinate may be from 0. */
///@{
constexpr int kMaxCurvePoints = 4096;
constexpr int kMaxCoordinate = 1 << 20;
///@}

/**
 * The outline through `points`, joined back to the first if `closed`. A pen
 * one pixel wide leaves out an open outline's last point, as LineTo does;
 * a wider one has round ends and corners. Only the narrow one has dashes.
 */
void stroke(std::span<const Point> points, bool closed, int width, PenStyle style, Region &out);

/**
 * The inside of one or more closed polygons, `counts` the points of each in
 * turn. Pixels on a left or top edge are inside, on a right or bottom one
 * not.
 * @param winding Fill all that's wound around, not every other part.
 */
void fill(std::span<const Point> points, std::span<const int> counts, bool winding, Region &out);

/** The points around the ellipse filling `bounds`, or a rectangle with corners rounded by an ellipse of that size. */
///@{
std::vector<Point> ellipse(const Rect &bounds);
std::vector<Point> roundRect(const Rect &bounds, int cornerWidth, int cornerHeight);
///@}
/**
 * The points of that ellipse's arc, anticlockwise from where the line from
 * its centre to `from` crosses it to where the line to `to` does.
 */
std::vector<Point> arc(const Rect &bounds, Point from, Point to);

/** A hatch brush's 8 rows, a pixel a bit, the leftmost the highest: GDI's HS_ styles 0 to 5; empty for others. */
std::array<uint8_t, 8> hatch(int style);

/**
 * A ternary raster operation on whole pixel values.
 * @param op The code's third byte: a truth table indexed by pattern 4,
 *           source 2 and destination 1 (0xcc copies the source).
 */
uint32_t rasterOp3(uint8_t op, uint32_t pattern, uint32_t source, uint32_t destination);
/** What a ternary operation takes into account. */
///@{
constexpr bool usesPattern(uint8_t op) {
    return (op >> 4) != (op & 0xf);
}
constexpr bool usesSource(uint8_t op) {
    return ((op >> 2) & 0x33) != (op & 0x33);
}
///@}
/** The ternary operation that does what SetROP2's mode (1 to 16) does with a pen or brush as the pattern. */
uint8_t rasterOpOf(int rop2);

} // namespace reluva::shapes

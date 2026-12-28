// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/shapes.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace reluva::shapes {

namespace {

// Dashes and gaps in turn, in pixels.
std::span<const int> dashes(PenStyle style) {
    static constexpr int kDash[] = {18, 6};
    static constexpr int kDot[] = {3, 3};
    static constexpr int kDashDot[] = {9, 6, 3, 6};
    static constexpr int kDashDotDot[] = {9, 3, 3, 3, 3, 3};
    switch (style) {
    case PenStyle::kDash:
        return kDash;
    case PenStyle::kDot:
        return kDot;
    case PenStyle::kDashDot:
        return kDashDot;
    case PenStyle::kDashDotDot:
        return kDashDotDot;
    default:
        return {};
    }
}

Point bounded(Point p) {
    return {std::clamp(p.x, -kMaxCoordinate, kMaxCoordinate), std::clamp(p.y, -kMaxCoordinate, kMaxCoordinate)};
}

struct Dasher {
    std::span<const int> pattern;
    size_t part = 0;
    int used = 0;

    // Whether the next pixel along the line is drawn.
    bool next() {
        if (pattern.empty())
            return true;
        const bool on = part % 2 == 0;
        if (++used >= pattern[part]) {
            used = 0;
            part = (part + 1) % pattern.size();
        }
        return on;
    }
};

void thinLine(Point a, Point b, Dasher &dasher, Region &out) {
    a = bounded(a);
    b = bounded(b);
    const int dx = std::abs(b.x - a.x);
    const int dy = std::abs(b.y - a.y);
    const int stepX = b.x < a.x ? -1 : 1;
    const int stepY = b.y < a.y ? -1 : 1;
    const int steps = std::max(dx, dy);
    for (int i = 0; i < steps; ++i) {
        // Along the longer axis a pixel at a time, the other rounded to the nearest.
        const int x = a.x + stepX * int((int64_t(2) * i * dx + steps) / (int64_t(2) * steps));
        const int y = a.y + stepY * int((int64_t(2) * i * dy + steps) / (int64_t(2) * steps));
        if (dasher.next())
            out.add(y, x, x + 1);
    }
}

// The disc a wide pen's tip is, and the band between two of them.
void wideSegment(Point a, Point b, int width, Region &out) {
    a = bounded(a);
    b = bounded(b);
    const double r = width / 2.0;
    const Rect &clip = out.clip();
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double length2 = dx * dx + dy * dy;
    const int top = std::max(clip.top, int(std::floor(std::min(a.y, b.y) - r)));
    const int bottom = std::min(clip.bottom, int(std::ceil(std::max(a.y, b.y) + r)) + 1);
    const int left = std::max(clip.left, int(std::floor(std::min(a.x, b.x) - r)));
    const int right = std::min(clip.right, int(std::ceil(std::max(a.x, b.x) + r)) + 1);
    // An even width has no pixel in its middle: it lies half a pixel up and left.
    const double shift = width % 2 ? 0 : 0.5;
    for (int y = top; y < bottom; ++y) {
        int first = right;
        int last = left - 1;
        for (int x = left; x < right; ++x) {
            const double px = x + shift - a.x;
            const double py = y + shift - a.y;
            const double t = length2 > 0 ? std::clamp((px * dx + py * dy) / length2, 0.0, 1.0) : 0;
            const double ex = px - t * dx;
            const double ey = py - t * dy;
            if (ex * ex + ey * ey < r * r) {
                first = std::min(first, x);
                last = x;
            }
        }
        out.add(y, first, last + 1);
    }
}

struct Ellipse {
    double cx;
    double cy;
    double rx;
    double ry;

    explicit Ellipse(const Rect &b)
        : cx((b.left + b.right - 1) / 2.0), cy((b.top + b.bottom - 1) / 2.0), rx(std::max(0, b.width() - 1) / 2.0),
          ry(std::max(0, b.height() - 1) / 2.0) {}
    Point at(double angle) const {
        return {int(std::lround(cx + rx * maths::cos(angle))), int(std::lround(cy - ry * maths::sin(angle)))};
    }
    // The angle of the ellipse's point on the line to `p` (not the line's own angle, but for a circle).
    double angleTo(Point p) const {
        return maths::atan2((cy - p.y) * std::max(rx, 0.5), (p.x - cx) * std::max(ry, 0.5));
    }
};

int curvePoints(const Rect &b) {
    return std::clamp((std::abs(b.width()) + std::abs(b.height())) * 2, 16, kMaxCurvePoints);
}

Rect sorted(Rect r) {
    if (r.left > r.right)
        std::swap(r.left, r.right);
    if (r.top > r.bottom)
        std::swap(r.top, r.bottom);
    const Point a = bounded({r.left, r.top});
    const Point b = bounded({r.right, r.bottom});
    return {a.x, a.y, b.x, b.y};
}

void append(std::vector<Point> &points, Point p) {
    if (points.empty() || points.back() != p)
        points.push_back(p);
}

} // namespace

void Region::add(int y, int x0, int x1) {
    x0 = std::max(x0, _clip.left);
    x1 = std::min(x1, _clip.right);
    if (y < _clip.top || y >= _clip.bottom || x0 >= x1)
        return;
    auto &row = _rows[y];
    if (!row.empty() && x0 >= row.back().first && x0 <= row.back().second)
        row.back().second = std::max(row.back().second, x1);
    else
        row.emplace_back(x0, x1);
}

std::vector<std::pair<int, int>> Region::merged(int y) const {
    std::vector<std::pair<int, int>> out;
    const auto found = _rows.find(y);
    if (found == _rows.end())
        return out;
    auto spans = found->second;
    std::sort(spans.begin(), spans.end());
    for (const auto &[x0, x1] : spans) {
        if (!out.empty() && x0 <= out.back().second)
            out.back().second = std::max(out.back().second, x1);
        else
            out.emplace_back(x0, x1);
    }
    return out;
}

void Region::emit(const SpanSink &sink, const Region *except) const {
    for (const auto &entry : _rows) {
        const int y = entry.first;
        const auto holes = except ? except->merged(y) : std::vector<std::pair<int, int>>{};
        for (const auto &[x0, x1] : merged(y)) {
            int from = x0;
            for (const auto &[hole0, hole1] : holes) {
                if (hole1 <= from || hole0 >= x1)
                    continue;
                if (hole0 > from)
                    sink(y, from, hole0);
                from = hole1;
            }
            if (from < x1)
                sink(y, from, x1);
        }
    }
}

void stroke(std::span<const Point> points, bool closed, int width, PenStyle style, Region &out) {
    if (style == PenStyle::kNull || points.empty())
        return;
    const size_t segments = points.size() - (closed ? 0 : 1);
    Dasher dasher{dashes(style)};
    for (size_t i = 0; i < segments; ++i) {
        const Point a = points[i];
        const Point b = points[(i + 1) % points.size()];
        if (width <= 1)
            thinLine(a, b, dasher, out);
        else
            wideSegment(a, b, width, out);
    }
}

void fill(std::span<const Point> points, std::span<const int> counts, bool winding, Region &out) {
    struct Edge {
        Point top;
        Point bottom;
        int direction;
    };
    std::vector<Edge> edges;
    int top = out.clip().bottom;
    int bottom = out.clip().top;
    size_t start = 0;
    for (const int count : counts) {
        if (count < 0 || size_t(count) > points.size() - start)
            return;
        for (int i = 0; i < count; ++i) {
            const Point a = bounded(points[start + size_t(i)]);
            const Point b = bounded(points[start + size_t((i + 1) % count)]);
            if (a.y == b.y)
                continue;
            edges.push_back(a.y < b.y ? Edge{a, b, 1} : Edge{b, a, -1});
            top = std::min(top, std::min(a.y, b.y));
            bottom = std::max(bottom, std::max(a.y, b.y));
        }
        start += size_t(count);
    }
    std::vector<std::pair<int, int>> crossings; // x, direction
    for (int y = std::max(top, out.clip().top); y < std::min(bottom, out.clip().bottom); ++y) {
        crossings.clear();
        for (const Edge &e : edges) {
            if (y < e.top.y || y >= e.bottom.y)
                continue;
            // The first whole x at or right of the edge.
            const int64_t height = e.bottom.y - e.top.y;
            const int64_t across = int64_t(e.bottom.x - e.top.x) * (y - e.top.y);
            const int64_t x = across >= 0 ? (across + height - 1) / height : -(-across / height);
            crossings.emplace_back(e.top.x + int(x), e.direction);
        }
        std::sort(crossings.begin(), crossings.end());
        int inside = 0;
        for (size_t i = 0; i + 1 < crossings.size(); ++i) {
            inside += winding ? crossings[i].second : 1;
            if (winding ? inside != 0 : inside % 2 != 0)
                out.add(y, crossings[i].first, crossings[i + 1].first);
        }
    }
}

std::vector<Point> ellipse(const Rect &bounds) {
    const Rect b = sorted(bounds);
    const Ellipse e(b);
    const int count = curvePoints(b);
    std::vector<Point> points;
    for (int i = 0; i < count; ++i)
        append(points, e.at(2 * std::numbers::pi * i / count));
    return points;
}

std::vector<Point> roundRect(const Rect &bounds, int cornerWidth, int cornerHeight) {
    const Rect b = sorted(bounds);
    const int w = std::min(std::abs(cornerWidth), b.width());
    const int h = std::min(std::abs(cornerHeight), b.height());
    const Rect corners[4] = {{b.right - w, b.top, b.right, b.top + h},
                             {b.left, b.top, b.left + w, b.top + h},
                             {b.left, b.bottom - h, b.left + w, b.bottom},
                             {b.right - w, b.bottom - h, b.right, b.bottom}};
    const int count = curvePoints({0, 0, w, h}) / 4;
    std::vector<Point> points;
    for (int corner = 0; corner < 4; ++corner) {
        const Ellipse e(corners[corner]);
        for (int i = 0; i <= count; ++i)
            append(points, e.at(std::numbers::pi / 2 * (corner + double(i) / count)));
    }
    return points;
}

std::vector<Point> arc(const Rect &bounds, Point from, Point to) {
    const Rect b = sorted(bounds);
    const Ellipse e(b);
    const double start = e.angleTo(from);
    double end = e.angleTo(to);
    if (end <= start) // the same line twice is the whole ellipse
        end += 2 * std::numbers::pi;
    const int count = curvePoints(b);
    std::vector<Point> points;
    for (int i = 0; i <= count; ++i)
        append(points, e.at(start + (end - start) * i / count));
    return points;
}

std::array<uint8_t, 8> hatch(int style) {
    switch (style) {
    case 0: // HS_HORIZONTAL
        return {0, 0, 0, 0xff, 0, 0, 0, 0};
    case 1: // HS_VERTICAL
        return {0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08};
    case 2: // HS_FDIAGONAL, down to the right
        return {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};
    case 3: // HS_BDIAGONAL, up to the right
        return {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80};
    case 4: // HS_CROSS
        return {0x08, 0x08, 0x08, 0xff, 0x08, 0x08, 0x08, 0x08};
    case 5: // HS_DIAGCROSS
        return {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81};
    default:
        return {};
    }
}

uint32_t rasterOp3(uint8_t op, uint32_t pattern, uint32_t source, uint32_t destination) {
    uint32_t result = 0;
    for (int i = 0; i < 8; ++i)
        if (op >> i & 1)
            result |= (i & 4 ? pattern : ~pattern) & (i & 2 ? source : ~source) & (i & 1 ? destination : ~destination);
    return result;
}

uint8_t rasterOpOf(int rop2) {
    // A mode less one is its own truth table, indexed by pen 2 and screen 1;
    // the pen is the ternary table's pattern.
    const int table = std::clamp(rop2, 1, 16) - 1;
    const int screenOnly = table & 3;
    const int pen = table >> 2;
    return uint8_t(screenOnly | screenOnly << 2 | pen << 4 | pen << 6);
}

} // namespace reluva::shapes

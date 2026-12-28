// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The contours' edges are split where they meet, those with the inside on
// one side only are kept, and followed round into loops. Each outer loop
// takes in its holes by bridges, and has its ears cut off. All of it is
// Reluva's own, and slow for thousands of points, which programs' polygons
// (letters, floors) don't have.

#include "emulation/x86/opengl/polygon_regions.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>

namespace reluva::x86::gl {

namespace {

// Twice the area of a triangle, positive if it's anticlockwise.
double area(const PlanePoint &a, const PlanePoint &b, const PlanePoint &c) {
    return (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
}

double loopArea(const std::vector<PlanePoint> &p, const std::vector<uint32_t> &loop) {
    double sum = 0;
    for (size_t i = 0; i < loop.size(); ++i) {
        const PlanePoint &a = p[loop[i]];
        const PlanePoint &b = p[loop[(i + 1) % loop.size()]];
        sum += a.x * b.y - b.x * a.y;
    }
    return sum / 2;
}

bool holds(const std::vector<PlanePoint> &p, const std::vector<uint32_t> &loop, const PlanePoint &at) {
    bool in = false;
    for (size_t i = 0; i < loop.size(); ++i) {
        const PlanePoint &a = p[loop[i]];
        const PlanePoint &b = p[loop[(i + 1) % loop.size()]];
        if ((a.y <= at.y) != (b.y <= at.y) && at.x < a.x + (at.y - a.y) / (b.y - a.y) * (b.x - a.x))
            in = !in;
    }
    return in;
}

// Whether a-b and c-d cross, apart from at an end they share.
bool cross(const std::vector<PlanePoint> &p, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    if (a == c || a == d || b == c || b == d)
        return false;
    const double c1 = area(p[a], p[b], p[c]);
    const double d1 = area(p[a], p[b], p[d]);
    const double a1 = area(p[c], p[d], p[a]);
    const double b1 = area(p[c], p[d], p[b]);
    return ((c1 <= 0 && d1 >= 0) || (c1 >= 0 && d1 <= 0)) && ((a1 <= 0 && b1 >= 0) || (a1 >= 0 && b1 <= 0));
}

// Whether `to` is on the inner side of corner i of a loop.
bool opensTo(const std::vector<PlanePoint> &p, const std::vector<uint32_t> &loop, size_t i, const PlanePoint &to) {
    const PlanePoint &before = p[loop[(i + loop.size() - 1) % loop.size()]];
    const PlanePoint &at = p[loop[i]];
    const PlanePoint &after = p[loop[(i + 1) % loop.size()]];
    const bool left = area(before, at, to) > 0;
    const bool right = area(at, after, to) > 0;
    return area(before, at, after) >= 0 ? left && right : left || right;
}

// A hole put in the loop round it after place `to`, from its own place
// `from`: there and back, or, if it touches the loop there, just round it.
void join(std::vector<uint32_t> &loop, size_t to, const std::vector<uint32_t> &hole, size_t from) {
    const bool touches = loop[to] == hole[from];
    std::vector<uint32_t> way;
    for (size_t i = touches ? 1 : 0; i <= hole.size(); ++i)
        way.push_back(hole[(from + i) % hole.size()]);
    if (!touches)
        way.push_back(loop[to]);
    loop.insert(loop.begin() + long(to) + 1, way.begin(), way.end());
}

// Joins a hole that touches the loop, if it does.
bool joinTouching(const std::vector<PlanePoint> &p, std::vector<uint32_t> &loop, const std::vector<uint32_t> &hole) {
    for (size_t k = 0; k < hole.size(); ++k)
        for (size_t i = 0; i < loop.size(); ++i)
            if (loop[i] == hole[k] && opensTo(p, loop, i, p[hole[(k + 1) % hole.size()]])) {
                join(loop, i, hole, k);
                return true;
            }
    return false;
}

// Joins one that doesn't, by the shortest way from its right end that's clear.
void bridge(const std::vector<PlanePoint> &p, std::vector<uint32_t> &loop, const std::vector<uint32_t> &hole,
            const std::vector<std::vector<uint32_t>> &others) {
    const auto start =
        size_t(std::max_element(hole.begin(), hole.end(), [&](uint32_t a, uint32_t b) { return p[a].x < p[b].x; }) -
               hole.begin());
    const uint32_t from = hole[start];
    std::vector<size_t> order(loop.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    const auto distance = [&](size_t i) { return maths::hypot(p[loop[i]].x - p[from].x, p[loop[i]].y - p[from].y); };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return distance(a) < distance(b); });
    const auto blocked = [&](uint32_t to, const std::vector<uint32_t> &by) {
        for (size_t i = 0; i < by.size(); ++i)
            if (cross(p, from, to, by[i], by[(i + 1) % by.size()]))
                return true;
        return false;
    };
    size_t to = order[0];
    for (const size_t i : order) {
        if (!opensTo(p, loop, i, p[from]) || blocked(loop[i], loop) || blocked(loop[i], hole))
            continue;
        if (std::any_of(others.begin(), others.end(),
                        [&](const std::vector<uint32_t> &other) { return blocked(loop[i], other); }))
            continue;
        to = i;
        break;
    }
    join(loop, to, hole, start);
}

// The corner of a loop to cut off: one whose triangle holds no other. A
// place on a triangle's edge is in it, give or take `slack` in twice an area,
// since rounding puts it on either side; failing those, the exact ones,
// then the flattest corner.
size_t earOf(const std::vector<PlanePoint> &points, const std::vector<uint32_t> &loop, double slack) {
    const size_t n = loop.size();
    size_t flattest = 0;
    double least = -1;
    for (const double give : {slack, 0.0})
        for (size_t i = 0; i < n; ++i) {
            const PlanePoint &a = points[loop[(i + n - 1) % n]];
            const PlanePoint &b = points[loop[i]];
            const PlanePoint &c = points[loop[(i + 1) % n]];
            const double size = area(a, b, c);
            if (least < 0 || std::fabs(size) < least) {
                least = std::fabs(size);
                flattest = i;
            }
            if (size <= 0)
                continue;
            const bool clear = std::none_of(loop.begin(), loop.end(), [&](uint32_t k) {
                const PlanePoint &p = points[k];
                const auto at = [&p](const PlanePoint &q) { return p.x == q.x && p.y == q.y; };
                return !at(a) && !at(b) && !at(c) && area(a, b, p) >= -give && area(b, c, p) >= -give &&
                       area(c, a, p) >= -give;
            });
            if (clear)
                return i;
        }
    return flattest;
}

} // namespace

bool PolygonRegions::build(std::vector<PlanePoint> points, const std::vector<std::vector<uint32_t>> &contours,
                           const std::function<bool(int)> &inside, const Crossing &crossing) {
    _points = std::move(points);
    _edges.clear();
    _loops.clear();
    // Points at one place are one.
    _same.clear();
    std::map<std::pair<double, double>, uint32_t> places;
    for (uint32_t i = 0; i < _points.size(); ++i)
        _same.push_back(places.emplace(std::pair(_points[i].x, _points[i].y), i).first->second);
    for (const std::vector<uint32_t> &c : contours)
        for (size_t i = 0; i < c.size(); ++i) {
            const uint32_t a = merged(c[i]);
            const uint32_t b = merged(c[(i + 1) % c.size()]);
            if (a != b)
                _edges.push_back({a, b, 1});
        }
    if (!split(crossing))
        return false;
    trace(inside);
    return true;
}

// Edges cut where another's end is on them, or where they cross, until
// they only meet at their ends.
bool PolygonRegions::split(const Crossing &crossing) {
    double extent = 0;
    for (const PlanePoint &p : _points)
        extent = std::max({extent, std::fabs(p.x), std::fabs(p.y)});
    const double close = extent * 1e-9;
    // Whether a point is between an edge's ends, going along it; and on it.
    const auto between = [&](const Edge &e, uint32_t point) {
        if (point == e.from || point == e.to)
            return false;
        const PlanePoint &a = _points[e.from];
        const PlanePoint &b = _points[e.to];
        const PlanePoint &p = _points[point];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double along = (p.x - a.x) * dx + (p.y - a.y) * dy;
        return along > 0 && along < dx * dx + dy * dy;
    };
    const auto on = [&](const Edge &e, uint32_t point) {
        const PlanePoint &a = _points[e.from];
        const PlanePoint &b = _points[e.to];
        return between(e, point) && std::fabs(area(a, b, _points[point])) <= close * maths::hypot(b.x - a.x, b.y - a.y);
    };
    // Cuts edge i at a point; the new half goes last.
    const auto cut = [&](size_t i, uint32_t point) {
        _edges.push_back({point, _edges[i].to, _edges[i].winding});
        _edges[i].to = point;
    };
    for (size_t i = 0; i < _edges.size(); ++i)
        for (size_t j = 0; j < i; ++j) {
            for (const auto &[edge, other] : {std::pair(i, j), {j, i}})
                for (const uint32_t end : {_edges[other].from, _edges[other].to})
                    if (on(_edges[edge], end))
                        cut(edge, end);
            const Edge a = _edges[i];
            const Edge b = _edges[j];
            if (a.from == b.from || a.from == b.to || a.to == b.from || a.to == b.to)
                continue;
            const PlanePoint &p = _points[a.from];
            const PlanePoint &q = _points[a.to];
            const double c1 = area(p, q, _points[b.from]);
            const double d1 = area(p, q, _points[b.to]);
            const double a1 = area(_points[b.from], _points[b.to], p);
            const double b1 = area(_points[b.from], _points[b.to], q);
            if ((c1 < 0) == (d1 < 0) || (a1 < 0) == (b1 < 0) || c1 == d1 || a1 == b1)
                continue;
            const double t = a1 / (a1 - b1);
            const double u = c1 / (c1 - d1);
            const PlanePoint at{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t};
            // A point that's there already, as where three edges cross, or
            // rounding would make ever more of them.
            // The edges' own ends first: cut there an edge is no shorter.
            const auto isNear = [&](uint32_t k) {
                return maths::hypot(_points[k].x - at.x, _points[k].y - at.y) <= 4 * close;
            };
            uint32_t point = 0;
            const uint32_t ends[] = {a.from, a.to, b.from, b.to};
            if (const auto *const end = std::find_if(std::begin(ends), std::end(ends), isNear); end != std::end(ends))
                point = *end;
            else
                while (point < _points.size() && !isNear(point))
                    ++point;
            if (point < _points.size()) {
                point = merged(point);
            } else {
                if (!crossing)
                    return false;
                point = crossing(a.from, a.to, t, b.from, b.to, u);
                _points.resize(std::max(_points.size(), size_t(point) + 1));
                _points[point] = at;
                _same.resize(_points.size());
                _same[point] = point;
            }
            if (between(a, point))
                cut(i, point);
            if (between(b, point))
                cut(j, point);
        }
    // Those that lie along one another are one, wound as they all are.
    std::map<std::pair<uint32_t, uint32_t>, int> sums;
    for (const Edge &e : _edges)
        sums[std::minmax(e.from, e.to)] += e.from < e.to ? e.winding : -e.winding;
    _edges.clear();
    for (const auto &[ends, winding] : sums)
        _edges.push_back({ends.first, ends.second, winding});
    return true;
}

// The winding number just right of an edge's middle: how the others that a
// line from there to the right meets go by. Seen turned a quarter round if
// the edge is flat.
int PolygonRegions::windingBeside(const Edge &edge) const {
    const PlanePoint &a = _points[edge.from];
    const PlanePoint &b = _points[edge.to];
    const bool turned = std::fabs(b.y - a.y) < std::fabs(b.x - a.x);
    const auto seen = [turned](const PlanePoint &p) { return turned ? PlanePoint{p.y, -p.x} : p; };
    const PlanePoint from = seen(a);
    const PlanePoint to = seen(b);
    const PlanePoint at{(from.x + to.x) / 2, (from.y + to.y) / 2};
    int winding = 0;
    for (const Edge &e : _edges) {
        if (&e == &edge)
            continue;
        const PlanePoint p = seen(_points[e.from]);
        const PlanePoint q = seen(_points[e.to]);
        if ((p.y <= at.y) == (q.y <= at.y) || p.x + (at.y - p.y) / (q.y - p.y) * (q.x - p.x) <= at.x)
            continue;
        winding += p.y < q.y ? e.winding : -e.winding;
    }
    return winding;
}

void PolygonRegions::trace(const std::function<bool(int)> &inside) {
    // The boundary's edges, each with the inside on its left.
    std::multimap<uint32_t, uint32_t> next;
    for (const Edge &e : _edges) {
        const PlanePoint &a = _points[e.from];
        const PlanePoint &b = _points[e.to];
        const bool turned = std::fabs(b.y - a.y) < std::fabs(b.x - a.x);
        const bool up = turned ? -b.x > -a.x : b.y > a.y;
        const int right = windingBeside(e);
        const bool rightIn = inside(right);
        const bool leftIn = inside(right + (up ? e.winding : -e.winding));
        if (rightIn == leftIn)
            continue;
        if (leftIn == up)
            next.emplace(e.from, e.to);
        else
            next.emplace(e.to, e.from);
    }
    while (!next.empty()) {
        std::vector<uint32_t> loop;
        auto step = next.begin();
        const uint32_t first = step->first;
        uint32_t from = first;
        while (true) {
            const uint32_t to = step->second;
            loop.push_back(from);
            next.erase(step);
            if (to == first)
                break;
            // Of several ways on, the first clockwise from the way back, which
            // keeps to the same part of the inside.
            const auto [begin, end] = next.equal_range(to);
            if (begin == end)
                break;
            const PlanePoint &at = _points[to];
            const double back = maths::atan2(_points[from].y - at.y, _points[from].x - at.x);
            double best = 10;
            for (auto it = begin; it != end; ++it) {
                double turn = back - maths::atan2(_points[it->second].y - at.y, _points[it->second].x - at.x);
                while (turn <= 0)
                    turn += 2 * 3.14159265358979323846;
                if (turn < best)
                    best = turn, step = it;
            }
            from = to;
        }
        if (loop.size() > 2)
            _loops.push_back(std::move(loop));
    }
}

std::vector<PolygonRegions::Triangle> PolygonRegions::triangles() const {
    std::set<std::pair<uint32_t, uint32_t>> boundary;
    std::vector<std::vector<uint32_t>> outer;
    std::vector<std::vector<uint32_t>> holes;
    for (const std::vector<uint32_t> &loop : _loops) {
        for (size_t i = 0; i < loop.size(); ++i)
            boundary.emplace(loop[i], loop[(i + 1) % loop.size()]);
        (loopArea(_points, loop) > 0 ? outer : holes).push_back(loop);
    }
    // Each hole is the smallest loop's that it's in.
    std::vector<std::vector<std::vector<uint32_t>>> within(outer.size());
    for (const std::vector<uint32_t> &hole : holes) {
        // Not a corner, which may be on the loop round it.
        const PlanePoint &first = _points[hole[0]];
        const PlanePoint &second = _points[hole[1]];
        const PlanePoint middle{(first.x + second.x) / 2, (first.y + second.y) / 2};
        std::optional<size_t> best;
        for (size_t i = 0; i < outer.size(); ++i)
            if (holds(_points, outer[i], middle) &&
                (!best || loopArea(_points, outer[i]) < loopArea(_points, outer[*best])))
                best = i;
        if (best)
            within[*best].push_back(hole);
    }
    std::vector<Triangle> out;
    for (size_t o = 0; o < outer.size(); ++o) {
        std::vector<uint32_t> &loop = outer[o];
        // From the right: nothing's then in the way of each but what's done.
        const auto reach = [&](const std::vector<uint32_t> &hole) {
            double most = _points[hole[0]].x;
            for (const uint32_t p : hole)
                most = std::max(most, _points[p].x);
            return most;
        };
        std::vector<std::vector<uint32_t>> &left = within[o];
        std::stable_sort(left.begin(), left.end(), [&](const auto &a, const auto &b) { return reach(a) < reach(b); });
        while (!left.empty()) {
            const auto touching = std::find_if(left.begin(), left.end(), [&](const std::vector<uint32_t> &hole) {
                return joinTouching(_points, loop, hole);
            });
            if (touching != left.end()) {
                left.erase(touching);
                continue;
            }
            const std::vector<uint32_t> hole = std::move(left.back());
            left.pop_back();
            bridge(_points, loop, hole, left);
        }
        double slack = 0;
        for (const uint32_t k : loop)
            slack = std::max({slack, _points[k].x * _points[k].x, _points[k].y * _points[k].y});
        slack *= 1e-12;
        while (loop.size() > 2) {
            const size_t n = loop.size();
            const size_t ear = earOf(_points, loop, slack);
            const std::array<uint32_t, 3> corner{loop[(ear + n - 1) % n], loop[ear], loop[(ear + 1) % n]};
            if (area(_points[corner[0]], _points[corner[1]], _points[corner[2]]) > 0)
                out.push_back(
                    {corner,
                     {boundary.count({corner[0], corner[1]}) != 0, boundary.count({corner[1], corner[2]}) != 0,
                      boundary.count({corner[2], corner[0]}) != 0}});
            loop.erase(loop.begin() + long(ear));
        }
    }
    return out;
}

} // namespace reluva::x86::gl

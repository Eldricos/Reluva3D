// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/edit_ops.h"

#include "engines/strata/content/textures.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/game/things.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>

namespace reluva::strata::edit {

namespace {

// Whether a-b and c-d cross at a point inside both (not at an end, and
// not lying along each other).
bool properlyCross(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    const float d1 = cross(b - a, c - a);
    const float d2 = cross(b - a, d - a);
    const float d3 = cross(d - c, a - c);
    const float d4 = cross(d - c, b - c);
    const float eps = 1e-3f * std::max(1.0f, length(b - a) * length(d - c));
    return ((d1 > eps && d2 < -eps) || (d1 < -eps && d2 > eps)) && ((d3 > eps && d4 < -eps) || (d3 < -eps && d4 > eps));
}

int findWall(const Level &level, int a, int b) {
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if ((w.v1 == a && w.v2 == b) || (w.v1 == b && w.v2 == a))
            return int(i);
    }
    return kNone;
}

// Puts sector `from`'s walls and things on `to`, removing `from`.
void renumberSectorsAfterRemoving(Level &level, int removed) {
    for (Wall &w : level.walls) {
        if (w.front > removed)
            --w.front;
        if (w.back > removed)
            --w.back;
    }
    level.sectors.erase(level.sectors.begin() + removed);
}

// Erases `walls`, giving each wall's number after: the others keep their order.
std::vector<int> eraseWalls(Level &level, const std::vector<int> &walls) {
    std::vector<int> where(level.walls.size(), 0);
    for (int w : walls)
        where[size_t(w)] = kNone;
    size_t n = 0;
    for (size_t i = 0; i < where.size(); ++i)
        if (where[i] != kNone) {
            level.walls[n] = level.walls[i];
            where[i] = int(n++);
        }
    level.walls.resize(n);
    return where;
}

// Numbers still to be done, moved as `where` says, kNone for those gone.
void follow(std::vector<int> &numbers, const std::vector<int> &where) {
    for (int &n : numbers)
        n = n >= 0 && size_t(n) < where.size() ? where[size_t(n)] : kNone;
}

// removeUnusedVertices(), giving each vertex's number after; given `only`, of the vertices it marks.
std::vector<int> sweepVertices(Level &level, const std::vector<char> *only = nullptr) {
    std::vector<int> remap(level.vertices.size(), kNone);
    for (const Wall &w : level.walls) {
        remap[size_t(w.v1)] = 0;
        remap[size_t(w.v2)] = 0;
    }
    std::vector<Vec2> kept;
    for (size_t i = 0; i < level.vertices.size(); ++i)
        if (remap[i] == 0 || (only && !(*only)[i])) {
            remap[i] = int(kept.size());
            kept.push_back(level.vertices[i]);
        }
    for (Wall &w : level.walls) {
        w.v1 = remap[size_t(w.v1)];
        w.v2 = remap[size_t(w.v2)];
    }
    level.vertices = std::move(kept);
    return remap;
}

// Vertices by squares of the map, to find those near a point or a wall without looking at every one.
class VertexGrid {
public:
    VertexGrid(const Level &level, std::vector<int> vertices) : _vertices(std::move(vertices)) {
        for (int v : _vertices) {
            const Vec2 p = level.vertices[size_t(v)];
            _squares[key(square(p.x), square(p.y))].push_back(v);
        }
    }

    // Those in the squares the box around `a` and `b`, `margin` out, overlaps, each once: some further off too.
    void near(Vec2 a, Vec2 b, float margin, std::vector<int> &out) const {
        const int x0 = square(std::min(a.x, b.x) - margin);
        const int x1 = square(std::max(a.x, b.x) + margin);
        const int y0 = square(std::min(a.y, b.y) - margin);
        const int y1 = square(std::max(a.y, b.y) + margin);
        // Over more squares than there are vertices (a long slanting wall), every vertex is quicker.
        if ((int64_t(x1) - x0 + 1) * (int64_t(y1) - y0 + 1) > int64_t(_vertices.size())) {
            out = _vertices;
            return;
        }
        out.clear();
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (const auto it = _squares.find(key(x, y)); it != _squares.end())
                    out.insert(out.end(), it->second.begin(), it->second.end());
    }

private:
    static constexpr float kSize = 64;     // map units
    static constexpr int kLimit = 1 << 20; // squares from 0 each way, far past the map's edge

    static int square(float c) {
        const float f = std::floor(c / kSize);
        return f >= float(kLimit) ? kLimit : f >= float(-kLimit) ? int(f) : -kLimit;
    }
    static int64_t key(int x, int y) { return (int64_t(x) + kLimit) * (int64_t(2) * kLimit + 1) + y + kLimit; }

    std::vector<int> _vertices;
    std::unordered_map<int64_t, std::vector<int>> _squares;
};

// The sector a point is in, as Level::sectorAt() finds it with no hint: looked for only among the sectors whose
// bounds take in the point's square of the map.
class SectorFinder {
public:
    explicit SectorFinder(const Level &level) : _level(level), _box(level.bounds()) {
        if (_box.empty())
            return;
        _w = square(_box.max.x - _box.min.x) + 1;
        _h = square(_box.max.y - _box.min.y) + 1;
        _squares.resize(size_t(_w) * size_t(_h));
        for (size_t s = 0; s < level.sectors.size(); ++s) {
            const Box &b = level.sectors[s].bounds;
            if (b.empty())
                continue;
            for (int y = square(b.min.y - _box.min.y); y <= square(b.max.y - _box.min.y); ++y)
                for (int x = square(b.min.x - _box.min.x); x <= square(b.max.x - _box.min.x); ++x)
                    _squares[size_t(y) * size_t(_w) + size_t(x)].push_back(int(s));
        }
    }

    int at(Vec2 p) const {
        if (_squares.empty() || !_box.contains(p))
            return kNone;
        const size_t i = size_t(square(p.y - _box.min.y)) * size_t(_w) + size_t(square(p.x - _box.min.x));
        for (int s : _squares[i])
            if (_level.insideSector(s, p))
                return s;
        return kNone;
    }

private:
    static constexpr float kSize = 256; // map units

    // From the box's corner; a corner past the map's edge (an editor's slip) shares the last squares.
    static int square(float d) { return int(std::clamp(d, 0.0f, 2 * kMaxCoordinate) / kSize); }

    const Level &_level;
    Box _box;
    int _w = 0;
    int _h = 0;
    std::vector<std::vector<int>> _squares;
};

// Segment a-b cut to the part inside `box`, `margin` out; false if none of it is.
bool clipToBox(Vec2 &a, Vec2 &b, const Box &box, float margin) {
    const Vec2 d = b - a;
    float t0 = 0;
    float t1 = 1;
    // Where the segment is on the inside of one edge: p t <= q.
    const auto edge = [&t0, &t1](float p, float q) {
        if (p == 0)
            return q >= 0;
        const float t = q / p;
        if (p < 0)
            t0 = std::max(t0, t);
        else
            t1 = std::min(t1, t);
        return t0 <= t1;
    };
    if (!edge(-d.x, a.x - box.min.x + margin) || !edge(d.x, box.max.x + margin - a.x) ||
        !edge(-d.y, a.y - box.min.y + margin) || !edge(d.y, box.max.y + margin - a.y))
        return false;
    const Vec2 from = a;
    a = from + d * t0;
    b = from + d * t1;
    return true;
}

} // namespace

std::vector<int> splitInHalf(Level &level, const std::vector<int> &walls) {
    std::vector<int> made;
    for (int i : walls) {
        if (i < 0 || size_t(i) >= level.walls.size())
            continue;
        const Vec2 a = level.start(level.walls[size_t(i)]);
        const Vec2 b = level.end(level.walls[size_t(i)]);
        // Splitting adds walls at the end, so the others keep their numbers.
        if (length(b - a) >= 2 * kMerge)
            made.push_back(splitWall(level, i, (a + b) * 0.5f));
    }
    return made;
}

float polygonArea(const std::vector<Vec2> &points) {
    float area = 0;
    for (size_t i = 0; i < points.size(); ++i)
        area += cross(points[i], points[(i + 1) % points.size()]);
    return area / 2;
}

bool insidePolygon(const std::vector<Vec2> &points, Vec2 p) {
    bool inside = false;
    for (size_t i = 0; i < points.size(); ++i) {
        const Vec2 a = points[i];
        const Vec2 b = points[(i + 1) % points.size()];
        if ((a.y > p.y) != (b.y > p.y) && a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y) > p.x)
            inside = !inside;
    }
    return inside;
}

namespace {

// splitWall() at a vertex there already: the second half is added at the end.
void splitWallAt(Level &level, int wall, int vertex) {
    const Vec2 p = level.vertices[size_t(vertex)];
    Wall second = level.walls[size_t(wall)];
    Wall &first = level.walls[size_t(wall)];
    const float firstLength = length(p - level.vertices[size_t(first.v1)]);
    const float secondLength = length(level.vertices[size_t(first.v2)] - p);
    first.v2 = vertex;
    second.v1 = vertex;
    // The textures carry on across the split as they were.
    second.frontSide.offsetX += firstLength;
    first.backSide.offsetX += secondLength;
    level.walls.push_back(second);
}

} // namespace

int splitWall(Level &level, int wall, Vec2 p) {
    const int nv = int(level.vertices.size());
    level.vertices.push_back(p);
    splitWallAt(level, wall, nv);
    return nv;
}

int addVertex(Level &level, Vec2 p) {
    for (size_t i = 0; i < level.vertices.size(); ++i)
        if (length(level.vertices[i] - p) < kMerge)
            return int(i);
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        float along;
        const Vec2 on = closestOnSegment(p, level.start(w), level.end(w), &along);
        if (length(on - p) < kMerge && along > 0 && along < 1)
            return splitWall(level, int(i), on);
    }
    level.vertices.push_back(p);
    return int(level.vertices.size()) - 1;
}

void fillOpeningTextures(Level &level, int wall, int upper, int lower) {
    Wall &w = level.walls[size_t(wall)];
    if (!w.twoSided() || w.front == w.back)
        return;
    const Sector &f = level.sectors[size_t(w.front)];
    const Sector &b = level.sectors[size_t(w.back)];
    auto fill = [&](Side &side, const Sector &own, const Sector &other) {
        if (other.ceilZ < own.ceilZ && side.upper == kNone)
            side.upper = upper;
        if (other.floorZ > own.floorZ && side.lower == kNone)
            side.lower = lower;
    };
    fill(w.frontSide, f, b);
    fill(w.backSide, b, f);
}

int drawSector(Level &level, const std::vector<Vec2> &points, const SectorStyle &style, std::string &error) {
    // Corners at the same place are one.
    std::vector<Vec2> pts;
    for (const Vec2 &p : points)
        if (pts.empty() || length(pts.back() - p) >= kMerge)
            pts.push_back(p);
    while (pts.size() > 1 && length(pts.back() - pts.front()) < kMerge)
        pts.pop_back();
    if (pts.size() < 3) {
        error = "A sector needs at least three corners.";
        return kNone;
    }
    if (polygonArea(pts) < 0)
        std::reverse(pts.begin(), pts.end());
    if (polygonArea(pts) < 4) {
        error = "That sector would be too small.";
        return kNone;
    }
    const size_t n = pts.size();
    for (size_t i = 0; i < n; ++i)
        for (size_t j = i + 1; j < n; ++j) {
            if (j == i + 1 || (i == 0 && j == n - 1))
                continue;
            if (segmentsCross(pts[i], pts[(i + 1) % n], pts[j], pts[(j + 1) % n])) {
                error = "The sector's sides cross each other.";
                return kNone;
            }
        }
    for (size_t i = 0; i < n; ++i)
        for (const Wall &w : level.walls)
            if (properlyCross(pts[i], pts[(i + 1) % n], level.start(w), level.end(w))) {
                error = "The sector's sides cross a wall: split the wall where they meet first.";
                return kNone;
            }

    // Everything about the map as it was, before it changes.
    level.rebuild();
    struct Edge {
        Vec2 a;
        Vec2 b;
        int outside; // the sector beyond it
    };
    std::vector<Edge> edges;
    int enclosing = kNone;
    for (size_t i = 0; i < n; ++i) {
        const Vec2 a = pts[i];
        const Vec2 b = pts[(i + 1) % n];
        std::vector<std::pair<float, Vec2>> on{{0.0f, a}, {1.0f, b}};
        for (const Vec2 &v : level.vertices) {
            float along;
            const Vec2 c = closestOnSegment(v, a, b, &along);
            if (length(c - v) < kMerge && along > 0 && along < 1 && length(v - a) >= kMerge && length(v - b) >= kMerge)
                on.emplace_back(along, v);
        }
        std::stable_sort(on.begin(), on.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
        for (size_t k = 0; k + 1 < on.size(); ++k) {
            const Vec2 sa = on[k].second;
            const Vec2 sb = on[k + 1].second;
            if (length(sb - sa) < kMerge)
                continue;
            const Vec2 mid = (sa + sb) * 0.5f;
            const Vec2 normal = normalized(Vec2{sb.y - sa.y, sa.x - sb.x}); // to the right: outside
            // Looked for nearer than any other wall can be, so an edge drawn close to one finds the sector between.
            const float off = kMerge * 0.5f;
            edges.push_back({sa, sb, level.sectorAt(mid + normal * off)});
            if (enclosing == kNone)
                enclosing = level.sectorAt(mid - normal * off);
        }
    }
    std::vector<int> inside;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Vec2 mid = (level.start(w) + level.end(w)) * 0.5f;
        bool onEdge = false;
        for (size_t k = 0; k < n && !onEdge; ++k)
            onEdge = distanceToSegment(mid, pts[k], pts[(k + 1) % n]) < kMerge;
        if (!onEdge && insidePolygon(pts, mid))
            inside.push_back(int(i));
    }

    const int ns = int(level.sectors.size());
    level.sectors.push_back(style.sector);
    level.sectors.back().walls.clear();
    std::vector<int> touched;
    for (const Edge &e : edges) {
        const int va = addVertex(level, e.a);
        const int vb = addVertex(level, e.b);
        if (va == vb)
            continue;
        const int existing = findWall(level, va, vb);
        if (existing != kNone) {
            Wall &w = level.walls[size_t(existing)];
            if (w.v1 == va) {
                // Its front was on this side: the new sector takes it.
                w.front = ns;
            } else if (w.back == kNone) {
                w.back = ns;
                w.backSide = Side();
                w.frontSide.middle = kNone;
            } else {
                w.back = ns;
            }
            touched.push_back(existing);
            continue;
        }
        Wall w;
        w.v1 = va;
        w.v2 = vb;
        w.front = ns;
        w.back = e.outside;
        if (e.outside == kNone)
            w.frontSide.middle = style.wall;
        level.walls.push_back(w);
        touched.push_back(int(level.walls.size()) - 1);
    }
    // Walls the new sector surrounds open onto it where they faced the
    // space it fills.
    for (int wi : inside) {
        Wall &w = level.walls[size_t(wi)];
        const Vec2 a = level.start(w);
        const Vec2 b = level.end(w);
        const Vec2 mid = (a + b) * 0.5f;
        const Vec2 normal = normalized(Vec2{b.y - a.y, a.x - b.x});
        if (w.back == enclosing && insidePolygon(pts, mid + normal * 1.0f)) {
            if (w.back == kNone) {
                w.backSide = Side();
                w.frontSide.middle = kNone;
            }
            w.back = ns;
        } else if (w.front == enclosing && enclosing != kNone && insidePolygon(pts, mid - normal * 1.0f)) {
            w.front = ns;
        }
        touched.push_back(wi);
    }
    for (int wi : touched)
        fillOpeningTextures(level, wi, style.upper, style.lower);
    level.rebuild();
    return ns;
}

int drawRectangle(Level &level, Vec2 a, Vec2 b, const SectorStyle &style, std::string &error) {
    const float x0 = std::min(a.x, b.x);
    const float x1 = std::max(a.x, b.x);
    const float y0 = std::min(a.y, b.y);
    const float y1 = std::max(a.y, b.y);
    return drawSector(level, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, style, error);
}

void removeUnusedVertices(Level &level) {
    sweepVertices(level);
}

namespace {

// A wall seen going from vertex `a` to its other end, whichever way it runs: the sectors either side, the sides
// facing them, and whether each side was a solid wall's.
struct Facing {
    int left = kNone;
    int right = kNone;
    Side leftSide;
    Side rightSide;
    bool leftSolid = false;
    bool rightSolid = false;
};

Facing facingFrom(const Wall &w, int a) {
    const bool solid = !w.twoSided();
    if (w.v1 == a)
        return {w.front, w.back, w.frontSide, w.backSide, solid, false};
    return {w.back, w.front, w.backSide, w.frontSide, false, solid};
}

// A solid wall's side made an opening's: its texture shows above and below, where the sector beyond needs it.
void openSide(Side &side, const Sector &own, const Sector &other) {
    if (other.ceilZ < own.ceilZ && side.upper == kNone)
        side.upper = side.middle;
    if (other.floorZ > own.floorZ && side.lower == kNone)
        side.lower = side.middle;
    side.middle = kNone;
}

// Walls `keep` and `other`, between the same two vertices, made one in `keep`: 0 if they can't be (two sectors on
// the same side, drawn over each other), 1 if `other` is to go, 2 if both are.
int mergePair(Level &level, int keep, int other, Joined &joined) {
    Wall &k = level.walls[size_t(keep)];
    const Wall &o = level.walls[size_t(other)];
    const Facing p = facingFrom(k, k.v1);
    const Facing q = facingFrom(o, k.v1);
    if (p.left == q.left && p.right == q.right) {
        ++joined.removed;
        return 1;
    }
    // Between the two is a sector of no area, or nothing: what's either side of the pair is what's left.
    Facing out;
    Side gap[2];
    if (p.right == q.left) {
        out = {p.left, q.right, p.leftSide, q.rightSide, p.leftSolid, q.rightSolid};
        gap[0] = p.rightSide;
        gap[1] = q.leftSide;
    } else if (q.right == p.left) {
        out = {q.left, p.right, q.leftSide, p.rightSide, q.leftSolid, p.rightSolid};
        gap[0] = q.rightSide;
        gap[1] = p.leftSide;
    } else {
        return 0;
    }
    if (out.left == out.right) {
        joined.removed += 2;
        return 2;
    }
    if (!k.special) {
        k.special = o.special;
        k.tag = o.tag;
    }
    if (out.left != kNone && out.right != kNone) {
        const Sector &l = level.sectors[size_t(out.left)];
        const Sector &r = level.sectors[size_t(out.right)];
        if (out.leftSolid)
            openSide(out.leftSide, l, r);
        if (out.rightSolid)
            openSide(out.rightSide, r, l);
        k.front = out.left;
        k.back = out.right;
        k.frontSide = out.leftSide;
        k.backSide = out.rightSide;
        ++joined.openings;
        return 1;
    }
    // A sector on one side only: a solid wall facing it, its texture the gone sector's wall's if it had none.
    const bool onLeft = out.left != kNone;
    Side side = onLeft ? out.leftSide : out.rightSide;
    for (int t : {gap[0].middle, gap[1].middle, side.lower, side.upper})
        if (side.middle == kNone)
            side.middle = t;
    if (!onLeft)
        std::swap(k.v1, k.v2);
    k.front = onLeft ? out.left : out.right;
    k.back = kNone;
    k.frontSide = side;
    k.backSide = Side();
    ++joined.removed;
    return 1;
}

std::vector<int> wallsPerSector(const Level &level) {
    std::vector<int> count(level.sectors.size(), 0);
    for (const Wall &w : level.walls)
        for (int s : {w.front, w.back})
            if (s >= 0 && size_t(s) < count.size())
                ++count[size_t(s)];
    return count;
}

} // namespace

Joined joinMoved(Level &level, const std::vector<int> &moved) {
    Joined joined;
    const size_t nv = level.vertices.size();
    std::vector<char> isMoved(nv, 0);
    for (int v : moved)
        if (v >= 0 && size_t(v) < nv)
            isMoved[size_t(v)] = 1;
    std::vector<char> used(nv, 0);
    for (const Wall &w : level.walls)
        used[size_t(w.v1)] = used[size_t(w.v2)] = 1;
    // Only what moved is joined, with what it touches: walls elsewhere are left as they are, joined or not.
    const std::vector<char> usedBefore = used;
    if (std::none_of(moved.begin(), moved.end(), [&](int v) { return v >= 0 && size_t(v) < nv && used[size_t(v)]; }))
        return joined;
    const std::vector<int> wallsBefore = wallsPerSector(level);

    // Vertices onto vertices: each merged into `into`, followed to the end of the chain.
    std::vector<int> into(nv);
    std::vector<int> usedList;
    for (size_t v = 0; v < nv; ++v) {
        into[v] = int(v);
        if (used[v])
            usedList.push_back(int(v));
    }
    const VertexGrid usedGrid(level, std::move(usedList));
    std::vector<int> near;
    for (size_t v = 0; v < nv; ++v) {
        if (!isMoved[v] || !used[v] || into[v] != int(v))
            continue;
        // The nearest; of those as near, the lowest numbered, whatever order the grid gives them in.
        int best = kNone;
        float bestD = kMerge;
        usedGrid.near(level.vertices[v], level.vertices[v], kMerge, near);
        for (int o : near) {
            if (o == int(v) || into[size_t(o)] != o)
                continue;
            const float d = length(level.vertices[size_t(o)] - level.vertices[v]);
            if (d < bestD || (best != kNone && d == bestD && o < best)) {
                bestD = d;
                best = o;
            }
        }
        if (best == kNone)
            continue;
        const int keep = isMoved[size_t(best)] ? std::min(int(v), best) : best;
        into[size_t(keep == best ? int(v) : best)] = keep;
        isMoved[size_t(keep)] = 1;
        ++joined.vertices;
    }
    const auto root = [&into](int v) {
        while (into[size_t(v)] != v)
            v = into[size_t(v)];
        return v;
    };
    std::fill(used.begin(), used.end(), 0);
    for (Wall &w : level.walls) {
        w.v1 = root(w.v1);
        w.v2 = root(w.v2);
        used[size_t(w.v1)] = used[size_t(w.v2)] = 1;
    }

    // Walls split at the vertices on them: any vertex on a wall that moved, a moved one on any wall.
    std::vector<int> all;
    std::vector<int> movedOnly;
    for (size_t v = 0; v < nv; ++v)
        if (used[v]) {
            all.push_back(int(v));
            if (isMoved[v])
                movedOnly.push_back(int(v));
        }
    std::vector<char> touched;
    for (const Wall &w : level.walls)
        touched.push_back(isMoved[size_t(w.v1)] || isMoved[size_t(w.v2)]);
    const VertexGrid allGrid(level, std::move(all));
    const VertexGrid movedGrid(level, std::move(movedOnly));
    // Splitting adds the second half at the end, where this loop comes to it too.
    for (size_t wi = 0; wi < level.walls.size(); ++wi) {
        for (bool again = true; again;) {
            again = false;
            const Wall w = level.walls[wi];
            if (w.v1 == w.v2)
                break;
            const Vec2 a = level.start(w);
            const Vec2 b = level.end(w);
            Box box;
            box.add(a);
            box.add(b);
            // At the lowest numbered vertex on it first, whatever order the grid gives them in.
            int at = kNone;
            (touched[wi] ? allGrid : movedGrid).near(a, b, kMerge, near);
            for (int v : near) {
                const Vec2 p = level.vertices[size_t(v)];
                if (v == w.v1 || v == w.v2 || (at != kNone && v > at) || !box.contains(p, kMerge) ||
                    length(p - a) < kMerge || length(p - b) < kMerge || distanceToSegment(p, a, b) >= kMerge)
                    continue;
                at = v;
            }
            if (at == kNone)
                break;
            splitWallAt(level, int(wi), at);
            const char moves = touched[wi];
            touched.push_back(moves);
            ++joined.splits;
            again = true;
        }
    }

    // Walls of no length go; two between the same vertices become one, or none. Of the walls the move changed:
    // those that moved, the halves of those split, and those a vertex merged onto another ends.
    std::vector<char> changed(level.walls.size(), 0);
    for (size_t wi = 0; wi < level.walls.size(); ++wi) {
        const Wall &w = level.walls[wi];
        changed[wi] = touched[wi] || isMoved[size_t(w.v1)] || isMoved[size_t(w.v2)];
    }
    std::vector<char> erased(level.walls.size(), 0);
    std::map<std::pair<int, int>, std::vector<int>> between;
    for (size_t wi = 0; wi < level.walls.size(); ++wi) {
        const Wall &w = level.walls[wi];
        if (w.v1 != w.v2)
            between[{std::min(w.v1, w.v2), std::max(w.v1, w.v2)}].push_back(int(wi));
        else if (changed[wi]) {
            erased[wi] = 1;
            ++joined.removed;
        }
    }
    for (const auto &[ends, list] : between)
        for (size_t x = 0; x < list.size(); ++x)
            for (size_t y = x + 1; y < list.size() && !erased[size_t(list[x])]; ++y) {
                if (erased[size_t(list[y])] || (!changed[size_t(list[x])] && !changed[size_t(list[y])]))
                    continue;
                const int merged = mergePair(level, list[x], list[y], joined);
                if (merged >= 1)
                    erased[size_t(list[y])] = 1;
                if (merged == 2)
                    erased[size_t(list[x])] = 1;
            }
    if (!joined.any())
        return joined;
    std::vector<int> gone;
    for (size_t wi = 0; wi < erased.size(); ++wi)
        if (erased[wi])
            gone.push_back(int(wi));
    eraseWalls(level, gone);

    // A sector that lost every wall had no area left.
    const std::vector<int> wallsAfter = wallsPerSector(level);
    for (int s = int(level.sectors.size()) - 1; s >= 0; --s)
        if (wallsBefore[size_t(s)] > 0 && wallsAfter[size_t(s)] == 0) {
            renumberSectorsAfterRemoving(level, s);
            joined.goneSectors.insert(joined.goneSectors.begin(), s);
        }
    sweepVertices(level, &usedBefore);
    level.rebuild();
    return joined;
}

namespace {

// What a tag names: sectors, a teleport destination, a message (from 1), or an episode's floor (from 1).
enum class TagOf { kSectors, kDestination, kMessage, kFloor };

TagOf wallTag(const Wall &w) {
    const Special &sp = w.special;
    if (sp && sp.action == Action::kTeleport)
        return TagOf::kDestination;
    if (sp && sp.action == Action::kMessage)
        return TagOf::kMessage;
    if (sp && sp.action == Action::kTravel)
        return TagOf::kFloor;
    return TagOf::kSectors;
}

// A thing's tag names its message for a terminal or a character, else its teleporters for a destination; kSectors for the rest:
// a monster's names the walls its death sets off, which act with that tag on what their action does.
TagOf thingTag(const Thing &t, const ThingCatalog &things) {
    const int def = things.find(t.type);
    if (def != kNone && showsMessage(things[def].kind))
        return TagOf::kMessage;
    if (def != kNone && things[def].kind == ThingKind::kTeleportDest)
        return TagOf::kDestination;
    return TagOf::kSectors;
}

// A message tag through `to` (from the old number less one); one naming no message shows none.
int messageTag(int tag, const std::vector<int> &to) {
    return tag >= 1 && size_t(tag) <= to.size() ? to[size_t(tag) - 1] : 0;
}

// Of a sector's, a wall's or a thing's: one past it is a tag nothing in `l` has.
int highestTag(const Level &l) {
    int top = 0;
    for (const Sector &s : l.sectors)
        top = std::max(top, s.tag);
    for (const Wall &w : l.walls)
        top = std::max(top, w.tag);
    for (const Thing &t : l.things)
        top = std::max(top, t.tag);
    return top;
}

bool killedWall(const Wall &w) {
    return w.special && w.special.trigger == Trigger::kKilled;
}

// Wall `w`, renumbered from tag `was`: if its monsters' deaths set it off, they're to follow it, as its tag names
// them too. Where walls with one tag are renumbered apart, the first decides; one left with tag 0 takes none.
void noteKilled(const Wall &w, int was, std::map<int, int> &killedTo) {
    if (killedWall(w) && w.tag != 0)
        killedTo.try_emplace(was, w.tag);
}

// Gives a monster the tag noteKilled() saw the walls its death sets off take; false if it saw none.
bool followKilled(Thing &t, const ThingCatalog &things, const std::map<int, int> &killedTo) {
    const auto it = killedTo.find(t.tag);
    if (thingTag(t, things) != TagOf::kSectors || it == killedTo.end())
        return false;
    t.tag = it->second;
    return true;
}

// Whether `p` lies inside one of `piece`'s sectors (as `sectors` finds them), further than kMerge from its walls.
bool covered(const Level &piece, const SectorFinder &sectors, Vec2 p, std::vector<int> &near) {
    if (!piece.bounds().contains(p))
        return false;
    piece.wallsNear(p, kMerge, near);
    for (int wi : near) {
        const Wall &w = piece.walls[size_t(wi)];
        if (distanceToSegment(p, piece.start(w), piece.end(w)) < kMerge)
            return false;
    }
    return sectors.at(p) != kNone;
}

} // namespace

void removeMessage(Level &level, size_t index, const ThingCatalog &things) {
    if (index >= level.info.messages.size())
        return;
    level.info.messages.erase(level.info.messages.begin() + std::ptrdiff_t(index));
    const int gone = int(index) + 1;
    const auto renumber = [gone](int &tag) {
        if (tag == gone)
            tag = 0;
        else if (tag > gone)
            --tag;
    };
    const int top = highestTag(level);
    std::map<int, int> killedTo;
    bool onto = false;
    for (Wall &w : level.walls) {
        const int was = w.tag;
        if (wallTag(w) == TagOf::kMessage)
            renumber(w.tag);
        noteKilled(w, was, killedTo);
        onto = onto || (killedWall(w) && w.tag == gone && was != gone);
    }
    // Monsters left on the number removed, no killed wall keeping it, would join the group of a killed message wall
    // moving onto it: they take a number no tag has, together.
    for (Thing &t : level.things) {
        const TagOf kind = thingTag(t, things);
        if (kind == TagOf::kMessage)
            renumber(t.tag);
        else if (!followKilled(t, things, killedTo) && kind == TagOf::kSectors && onto && t.tag == gone)
            t.tag = top + 1;
    }
}

Level copySectors(const Level &level, const std::vector<int> &sectors, const ThingCatalog &things, int wall) {
    Level out;
    std::vector<int> sectorTo(level.sectors.size(), kNone);
    for (int s : sectors)
        if (s >= 0 && size_t(s) < level.sectors.size())
            sectorTo[size_t(s)] = 0;
    for (size_t s = 0; s < level.sectors.size(); ++s)
        if (sectorTo[s] == 0) {
            sectorTo[s] = int(out.sectors.size());
            out.sectors.push_back(level.sectors[s]);
        }
    const auto copied = [&sectorTo](int s) {
        return s >= 0 && size_t(s) < sectorTo.size() ? sectorTo[size_t(s)] : kNone;
    };
    std::vector<int> vertexTo(level.vertices.size(), kNone);
    const auto vertex = [&](int v) {
        if (vertexTo[size_t(v)] == kNone) {
            vertexTo[size_t(v)] = int(out.vertices.size());
            out.vertices.push_back(level.vertices[size_t(v)]);
        }
        return vertexTo[size_t(v)];
    };
    for (const Wall &w : level.walls) {
        const int front = copied(w.front);
        const int back = copied(w.back);
        if (front == kNone && back == kNone)
            continue;
        Wall c = w;
        if (front == kNone) {
            // Only its back is copied: turned round, so its front is the copy's.
            std::swap(c.v1, c.v2);
            c.frontSide = w.backSide;
        }
        c.front = front == kNone ? back : front;
        c.back = front == kNone ? kNone : back;
        if (c.back == kNone) {
            c.backSide = Side();
            if (c.frontSide.middle == kNone)
                c.frontSide.middle = wall;
        }
        c.v1 = vertex(c.v1);
        c.v2 = vertex(c.v2);
        out.walls.push_back(c);
    }
    for (const Thing &t : level.things)
        if (copied(level.sectorAt(t.pos)) != kNone)
            out.things.push_back(t);

    // The messages shown, in the map's order, renumbered.
    std::vector<int> messageTo(level.info.messages.size(), 0);
    for (const Wall &w : out.walls)
        if (wallTag(w) == TagOf::kMessage && w.tag >= 1 && size_t(w.tag) <= messageTo.size())
            messageTo[size_t(w.tag) - 1] = 1;
    for (const Thing &t : out.things)
        if (thingTag(t, things) == TagOf::kMessage && t.tag >= 1 && size_t(t.tag) <= messageTo.size())
            messageTo[size_t(t.tag) - 1] = 1;
    for (size_t m = 0; m < messageTo.size(); ++m)
        if (messageTo[m]) {
            out.info.messages.push_back(level.info.messages[m]);
            messageTo[m] = int(out.info.messages.size());
        }
    std::map<int, int> killedTo;
    for (Wall &w : out.walls) {
        const int was = w.tag;
        if (wallTag(w) == TagOf::kMessage)
            w.tag = messageTag(w.tag, messageTo);
        noteKilled(w, was, killedTo);
    }
    for (Thing &t : out.things)
        if (thingTag(t, things) == TagOf::kMessage)
            t.tag = messageTag(t.tag, messageTo);
        else
            followKilled(t, things, killedTo);
    out.rebuild();
    return out;
}

std::vector<int> pasteSectors(Level &level, const Level &piece, Vec2 offset, const ThingCatalog &things,
                              std::string &error, Joined *joined) {
    if (piece.sectors.empty()) {
        error = "There's nothing to paste.";
        return {};
    }
    Level moved = piece;
    for (Vec2 &v : moved.vertices)
        v += offset;
    for (Thing &t : moved.things)
        t.pos += offset;
    moved.rebuild();
    level.rebuild();
    // Each pasted wall compared only with the map's walls in the squares of its grid the wall passes through.
    std::vector<int> near;
    for (const Wall &p : moved.walls) {
        Vec2 a = moved.start(p);
        Vec2 b = moved.end(p);
        // Within the map's grid, where wallsAlong() goes the whole way.
        if (!clipToBox(a, b, level.bounds(), 1))
            continue;
        level.wallsAlong(a, b, near);
        for (int wi : near) {
            const Wall &w = level.walls[size_t(wi)];
            if (properlyCross(moved.start(p), moved.end(p), level.start(w), level.end(w))) {
                error = "The pasted sectors would cross a wall.";
                return {};
            }
        }
    }
    const SectorFinder movedSectors(moved);
    for (const Wall &w : level.walls)
        for (Vec2 p : {level.start(w), level.end(w), (level.start(w) + level.end(w)) * 0.5f})
            if (covered(moved, movedSectors, p, near)) {
                error = "The pasted sectors would cover a wall.";
                return {};
            }
    // A wall can go in and out of the piece through its corners, its ends and middle outside: the join would split
    // it at those corners, so each part between them is tested too. By wall, how far along it each corner is.
    std::vector<std::pair<int, float>> cuts;
    for (const Vec2 &p : moved.vertices) {
        level.wallsNear(p, kMerge, near);
        for (int wi : near) {
            const Wall &w = level.walls[size_t(wi)];
            const Vec2 a = level.start(w);
            const Vec2 b = level.end(w);
            float along;
            if (length(p - a) >= kMerge && length(p - b) >= kMerge &&
                length(closestOnSegment(p, a, b, &along) - p) < kMerge)
                cuts.emplace_back(wi, along);
        }
    }
    std::stable_sort(cuts.begin(), cuts.end(), [](const auto &x, const auto &y) {
        return x.first != y.first ? x.first < y.first : x.second < y.second;
    });
    for (size_t i = 0; i < cuts.size();) {
        const int wi = cuts[i].first;
        const Vec2 a = level.start(level.walls[size_t(wi)]);
        const Vec2 b = level.end(level.walls[size_t(wi)]);
        for (float from = 0;; ++i) {
            const bool more = i < cuts.size() && cuts[i].first == wi;
            const float to = more ? cuts[i].second : 1;
            if (covered(moved, movedSectors, a + (b - a) * ((from + to) / 2), near)) {
                error = "The pasted sectors would cover a wall.";
                return {};
            }
            if (!more)
                break;
            from = to;
        }
    }

    Level work = level;
    const int v0 = int(work.vertices.size());
    const int s0 = int(work.sectors.size());
    const size_t w0 = work.walls.size();
    // New tags count on from the highest of any kind, the piece's too, so none can be taken for another's nor
    // for one the piece keeps (a switch naming a sector not copied).
    int top = std::max(highestTag(work), highestTag(moved));
    std::vector<int> messageTo;
    for (const std::string &m : moved.info.messages) {
        const auto same = std::find(work.info.messages.begin(), work.info.messages.end(), m);
        // Numbered before it's added: adding can move the messages, leaving `same` pointing at nothing.
        messageTo.push_back(int(same - work.info.messages.begin()) + 1);
        if (same == work.info.messages.end())
            work.info.messages.push_back(m);
    }
    // A message wall set off by its monsters' deaths has the message's number as their tag too: where that's
    // already a group's (the map's own, the room copied pasted back; or another pasted with the same text), it
    // shows another message with the text, or the text added as often as it takes, at a number no group has, so
    // the groups stay apart. New tags count on past it.
    std::set<int> groups;
    for (const Wall &w : work.walls)
        if (killedWall(w))
            groups.insert(w.tag);
    for (const Thing &t : work.things)
        if (thingTag(t, things) == TagOf::kSectors)
            groups.insert(t.tag);
    std::vector<char> killedShows(messageTo.size(), 0);
    for (const Wall &w : moved.walls)
        if (killedWall(w) && wallTag(w) == TagOf::kMessage && w.tag >= 1 && size_t(w.tag) <= messageTo.size())
            killedShows[size_t(w.tag) - 1] = 1;
    std::vector<int> killedMessageTo = messageTo;
    for (size_t m = 0; m < killedShows.size(); ++m) {
        if (!killedShows[m])
            continue;
        int &to = killedMessageTo[m];
        const std::string &text = moved.info.messages[m];
        for (size_t i = 0; groups.contains(to) && i < work.info.messages.size(); ++i)
            if (work.info.messages[i] == text)
                to = int(i) + 1;
        while (groups.contains(to)) {
            work.info.messages.push_back(text);
            to = int(work.info.messages.size());
        }
        groups.insert(to);
        top = std::max(top, to);
    }
    // A sector and a destination with the same tag keep sharing one, as a monster whose death sets off walls
    // naming either can have only one.
    std::map<int, int> sectorTags;
    std::map<int, int> destinationTags;
    for (const Sector &s : moved.sectors)
        if (s.tag != 0 && !sectorTags.contains(s.tag))
            sectorTags[s.tag] = ++top;
    for (const Thing &t : moved.things)
        if (t.tag != 0 && thingTag(t, things) == TagOf::kDestination && !destinationTags.contains(t.tag)) {
            const auto shared = sectorTags.find(t.tag);
            destinationTags[t.tag] = shared != sectorTags.end() ? shared->second : ++top;
        }
    const auto retag = [](int tag, const std::map<int, int> &to) {
        const auto it = to.find(tag);
        return it == to.end() ? tag : it->second;
    };

    work.vertices.insert(work.vertices.end(), moved.vertices.begin(), moved.vertices.end());
    for (Sector s : moved.sectors) {
        s.tag = retag(s.tag, sectorTags);
        work.sectors.push_back(s);
    }
    std::map<int, int> killedTo;
    for (Wall w : moved.walls) {
        w.v1 += v0;
        w.v2 += v0;
        w.front += s0;
        if (w.back != kNone)
            w.back += s0;
        const int was = w.tag;
        switch (wallTag(w)) {
        case TagOf::kSectors:
            w.tag = retag(w.tag, sectorTags);
            break;
        case TagOf::kDestination:
            w.tag = retag(w.tag, destinationTags);
            break;
        case TagOf::kMessage:
            w.tag = messageTag(w.tag, killedWall(w) ? killedMessageTo : messageTo);
            break;
        case TagOf::kFloor:
            break;
        }
        noteKilled(w, was, killedTo);
        work.walls.push_back(w);
    }
    for (Thing t : moved.things) {
        const TagOf kind = thingTag(t, things);
        if (kind == TagOf::kMessage)
            t.tag = messageTag(t.tag, messageTo);
        else if (kind == TagOf::kDestination)
            t.tag = retag(t.tag, destinationTags);
        else if (!followKilled(t, things, killedTo))
            t.tag = retag(t.tag, sectorTags);
        work.things.push_back(t);
    }

    // Over a sector, a solid wall opens onto it, as a platform drawn in it does: found by the point just inside
    // the wall, so one lying along the sector's own side opens too, and the join then takes that side's place.
    const SectorFinder levelSectors(level);
    for (size_t i = w0; i < work.walls.size(); ++i) {
        Wall &w = work.walls[i];
        if (w.twoSided())
            continue;
        const Vec2 a = work.start(w);
        const Vec2 b = work.end(w);
        const Vec2 inside = (a + b) * 0.5f + normalized(Vec2{a.y - b.y, b.x - a.x});
        const int under = levelSectors.at(inside);
        if (under == kNone)
            continue;
        w.back = under;
        w.backSide = Side();
        w.backSide.middle = w.frontSide.middle;
        openSide(w.backSide, work.sectors[size_t(under)], work.sectors[size_t(w.front)]);
        openSide(w.frontSide, work.sectors[size_t(w.front)], work.sectors[size_t(under)]);
    }
    work.rebuild();
    std::vector<int> added(moved.vertices.size());
    for (size_t v = 0; v < added.size(); ++v)
        added[v] = v0 + int(v);
    const Joined join = joinMoved(work, added);
    std::vector<int> made;
    for (int s = s0; s < s0 + int(moved.sectors.size()); ++s) {
        const auto &gone = join.goneSectors;
        if (std::find(gone.begin(), gone.end(), s) == gone.end())
            made.push_back(s - int(std::count_if(gone.begin(), gone.end(), [s](int g) { return g < s; })));
    }
    if (!join.goneSectors.empty() && join.goneSectors.front() < s0) {
        error = "The pasted sectors would cover a sector.";
        return {};
    }
    if (made.empty()) {
        error = "The pasted sectors have no area.";
        return {};
    }
    level = std::move(work);
    if (joined)
        *joined = join;
    return made;
}

void deleteSector(Level &level, int sector, int wall) {
    std::vector<int> gone;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        Wall &w = level.walls[i];
        if (w.front == sector && (w.back == kNone || w.back == sector)) {
            gone.push_back(int(i));
        } else if (w.front == sector) {
            std::swap(w.v1, w.v2);
            w.front = w.back;
            w.frontSide = w.backSide;
            w.back = kNone;
            w.backSide = Side();
            if (w.frontSide.middle == kNone)
                w.frontSide.middle = wall;
        } else if (w.back == sector) {
            w.back = kNone;
            w.backSide = Side();
            if (w.frontSide.middle == kNone)
                w.frontSide.middle = wall;
        }
    }
    eraseWalls(level, gone);
    renumberSectorsAfterRemoving(level, sector);
    removeUnusedVertices(level);
    level.rebuild();
}

namespace {

// deleteWall(), giving in `where` each wall's number after, kNone for those gone.
bool deleteWallFollowed(Level &level, int wall, std::string &error, std::vector<int> &where) {
    const Wall w = level.walls[size_t(wall)];
    if (!w.twoSided()) {
        error = "A solid wall can't be deleted: its sector would be left open. Delete the sector instead.";
        return false;
    }
    if (w.front == w.back) {
        where = eraseWalls(level, {wall});
        removeUnusedVertices(level);
        level.rebuild();
        return true;
    }
    // The lower numbered of the two sectors takes in the other, keeping its own settings.
    const int keep = std::min(w.front, w.back);
    const int gone = std::max(w.front, w.back);
    std::vector<int> internal;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        Wall &x = level.walls[i];
        if (x.front == gone)
            x.front = keep;
        if (x.back == gone)
            x.back = keep;
        if (x.front == keep && x.back == keep && x.frontSide.middle == kNone && x.backSide.middle == kNone)
            internal.push_back(int(i));
    }
    where = eraseWalls(level, internal);
    renumberSectorsAfterRemoving(level, gone);
    removeUnusedVertices(level);
    level.rebuild();
    return true;
}

// deleteVertex(), giving in `where` each vertex's number after, kNone for those gone.
bool deleteVertexFollowed(Level &level, int vertex, std::string &error, std::vector<int> &where) {
    int into = kNone;
    int outOf = kNone;
    int count = 0;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.v2 == vertex) {
            into = int(i);
            ++count;
        }
        if (w.v1 == vertex) {
            outOf = int(i);
            ++count;
        }
    }
    if (count == 0) {
        where = sweepVertices(level);
        level.rebuild();
        return true;
    }
    if (count != 2 || into == kNone || outOf == kNone) {
        error = "Only a vertex where two walls meet end to end can be deleted.";
        return false;
    }
    Wall &a = level.walls[size_t(into)];
    const Wall &b = level.walls[size_t(outOf)];
    if (a.front != b.front || a.back != b.back) {
        error = "The walls meeting there have different sectors on their sides.";
        return false;
    }
    a.v2 = b.v2;
    eraseWalls(level, {outOf});
    where = sweepVertices(level);
    level.rebuild();
    return true;
}

// Each of `numbers` deleted by `remove`, followed through the renumbering each delete makes.
template<class Remove>
int deleteEach(std::vector<int> numbers, size_t count, Remove remove) {
    for (int &n : numbers)
        if (n < 0 || size_t(n) >= count)
            n = kNone;
    int failed = 0;
    // By number, as follow() changes those after.
    for (size_t i = 0; i < numbers.size(); ++i) {
        // Gone already: an opening an earlier delete merged away, or a vertex it left unused.
        if (numbers[i] == kNone)
            continue;
        std::vector<int> where;
        if (remove(numbers[i], where))
            follow(numbers, where);
        else
            ++failed;
    }
    return failed;
}

} // namespace

bool deleteWall(Level &level, int wall, std::string &error) {
    std::vector<int> where;
    return deleteWallFollowed(level, wall, error, where);
}

bool deleteVertex(Level &level, int vertex, std::string &error) {
    std::vector<int> where;
    return deleteVertexFollowed(level, vertex, error, where);
}

int deleteWalls(Level &level, const std::vector<int> &walls, std::string &error) {
    return deleteEach(walls, level.walls.size(),
                      [&](int wall, std::vector<int> &where) { return deleteWallFollowed(level, wall, error, where); });
}

int deleteVertices(Level &level, const std::vector<int> &vertices, std::string &error) {
    return deleteEach(vertices, level.vertices.size(), [&](int vertex, std::vector<int> &where) {
        return deleteVertexFollowed(level, vertex, error, where);
    });
}

void flipWall(Level &level, int wall) {
    Wall &w = level.walls[size_t(wall)];
    if (!w.twoSided())
        return;
    std::swap(w.v1, w.v2);
    std::swap(w.front, w.back);
    std::swap(w.frontSide, w.backSide);
    level.rebuild();
}

void setAction(Special &special, Action action) {
    special.action = action;
    if (action == Action::kNone || action == Action::kScroll) {
        special.trigger = Trigger::kNone;
        special.key = KeyColor::kNone;
    } else if (special.trigger == Trigger::kNone) {
        special.trigger = defaultTrigger(action);
    }
    if (!takesSpeed(action))
        special.speed = 0;
    if (!takesWait(action))
        special.wait = 0;
    if (!validMoveTo(action, special.to)) {
        special.to = MoveTo::kOwn;
        special.by = 0;
    }
}

void makeDoor(Level &level, int sector, const TextureSet &textures, int key) {
    static const char *kTextures[] = {"DOOR", "DOOR_RED", "DOOR_BLUE", "DOOR_YELLOW"};
    key = std::clamp(key, 0, 3);
    Sector &s = level.sectors[size_t(sector)];
    s.ceilZ = s.floorZ;
    s.ceilTex = textures.find("CEIL_METAL");
    const int door = textures.find(kTextures[key]);
    const int track = textures.find("DOOR_TRACK");
    const Special special{Trigger::kUseRepeat, Action::kDoor, KeyColor(key)};
    for (int wi : s.walls) {
        Wall &w = level.walls[size_t(wi)];
        if (w.twoSided() && w.front != w.back) {
            Side &outer = w.front == sector ? w.backSide : w.frontSide;
            outer.upper = door;
            outer.offsetY = 0;
            w.special = special;
            w.tag = 0;
            w.flags &= ~wallflag::kUpperUnpegged;
        } else if (!w.twoSided()) {
            w.frontSide.middle = track;
            w.flags |= wallflag::kLowerUnpegged;
        }
    }
}

void makeLift(Level &level, int sector, const TextureSet &textures) {
    int tag = 1;
    for (const Sector &s : level.sectors)
        tag = std::max(tag, s.tag + 1);
    Sector &s = level.sectors[size_t(sector)];
    s.tag = tag;
    const int metal = textures.find("SUPPORT");
    const Special special{Trigger::kUseRepeat, Action::kLift};
    for (int wi : s.walls) {
        Wall &w = level.walls[size_t(wi)];
        if (!w.twoSided() || w.front == w.back)
            continue;
        Side &outer = w.front == sector ? w.backSide : w.frontSide;
        outer.lower = metal;
        w.special = special;
        w.tag = tag;
    }
}

std::vector<int> buildStairs(Level &level, const std::vector<int> &sectors, float step, int upper, int lower,
                             std::string &error) {
    if (sectors.size() < 2) {
        error = "Select the stairs' sectors, the bottom one first.";
        return {};
    }
    if (step == 0 || std::fabs(step) > rules::kStepHeight) {
        error = "A step has to be more than 0 and at most " + std::to_string(int(rules::kStepHeight)) + " high.";
        return {};
    }
    const auto opensOnto = [&](int a, int b) {
        return std::any_of(level.walls.begin(), level.walls.end(), [&](const Wall &w) {
            return w.twoSided() && ((w.front == a && w.back == b) || (w.front == b && w.back == a));
        });
    };
    std::vector<int> flight{sectors[0]};
    std::vector<int> left(sectors.begin() + 1, sectors.end());
    while (!left.empty()) {
        const auto next = std::find_if(left.begin(), left.end(), [&](int s) { return opensOnto(flight.back(), s); });
        if (next == left.end()) {
            error = "Sector " + std::to_string(left.front()) +
                    " has no opening onto the stairs: select the sectors in a row, the bottom one first.";
            return {};
        }
        flight.push_back(*next);
        left.erase(next);
    }
    const float bottom = level.sectors[size_t(flight[0])].floorZ;
    for (size_t i = 1; i < flight.size(); ++i) {
        Sector &s = level.sectors[size_t(flight[i])];
        s.floorZ = bottom + step * float(i);
        s.ceilZ = std::max(s.ceilZ, s.floorZ + rules::kPlayerHeight);
    }
    const std::set<int> on(flight.begin(), flight.end());
    for (size_t w = 0; w < level.walls.size(); ++w)
        if (on.contains(level.walls[w].front) || on.contains(level.walls[w].back))
            fillOpeningTextures(level, int(w), upper, lower);
    level.rebuild();
    return flight;
}

int joinSectors(Level &level, const std::vector<int> &sectors, std::string &error) {
    std::set<int> others(sectors.begin(), sectors.end());
    if (others.size() < 2) {
        error = "Select the sectors to join.";
        return kNone;
    }
    const int keep = sectors[0];
    others.erase(keep);
    std::vector<int> internal;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        Wall &w = level.walls[i];
        if (others.contains(w.front))
            w.front = keep;
        if (others.contains(w.back))
            w.back = keep;
        if (w.front == keep && w.back == keep && w.frontSide.middle == kNone && w.backSide.middle == kNone)
            internal.push_back(int(i));
    }
    eraseWalls(level, internal);
    int kept = keep;
    for (auto it = others.rbegin(); it != others.rend(); ++it) {
        renumberSectorsAfterRemoving(level, *it);
        if (*it < kept)
            --kept;
    }
    removeUnusedVertices(level);
    level.rebuild();
    return kept;
}

namespace {

// The walls of `sector` as edges with it on their left: each wall's index and its two ends in that order.
struct Edge {
    int wall;
    int from;
    int to;
};

std::vector<Edge> edgesOf(const Level &level, int sector) {
    std::vector<Edge> out;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.front == sector)
            out.push_back({int(i), w.v1, w.v2});
        if (w.back == sector)
            out.push_back({int(i), w.v2, w.v1});
    }
    return out;
}

// From `at`, come from `from`, the edge turning furthest left: so the walk keeps to one piece of the sector.
const Edge *leftmost(const Level &level, const std::vector<Edge> &edges, int from, int at, const Edge *came) {
    const Vec2 back = level.vertices[size_t(from)] - level.vertices[size_t(at)];
    const float backAngle = angleOf(back);
    const Edge *best = nullptr;
    float bestTurn = 0;
    for (const Edge &e : edges) {
        if (e.from != at || &e == came)
            continue;
        // Clockwise from the way back, in (0, 2 pi]: the least is the furthest left.
        float turn = backAngle - angleOf(level.vertices[size_t(e.to)] - level.vertices[size_t(at)]);
        while (turn <= 0)
            turn += 2 * kPi;
        while (turn > 2 * kPi)
            turn -= 2 * kPi;
        if (!best || turn < bestTurn) {
            best = &e;
            bestTurn = turn;
        }
    }
    return best;
}

} // namespace

int splitSector(Level &level, Vec2 a, Vec2 b, std::string &error) {
    if (length(b - a) < 1) {
        error = "Draw the cut from one wall to another.";
        return kNone;
    }
    for (const Wall &w : level.walls)
        if (properlyCross(a, b, level.start(w), level.end(w))) {
            error = "The cut crosses a wall: it has to go from wall to wall inside one sector.";
            return kNone;
        }
    for (const Vec2 &v : level.vertices) {
        float along = 0;
        const Vec2 on = closestOnSegment(v, a, b, &along);
        if (length(on - v) < kMerge && length(v - a) >= kMerge && length(v - b) >= kMerge) {
            error = "The cut goes over a corner: cut to the corner, then from it.";
            return kNone;
        }
    }
    const int sector = level.sectorAt((a + b) * 0.5f);
    if (sector == kNone) {
        error = "The cut has to be inside a sector.";
        return kNone;
    }
    // On the sector's walls, by a point the sector's wall goes through.
    const auto onSector = [&](Vec2 p) {
        return std::any_of(level.walls.begin(), level.walls.end(), [&](const Wall &w) {
            return (w.front == sector || w.back == sector) &&
                   distanceToSegment(p, level.start(w), level.end(w)) < kMerge;
        });
    };
    if (!onSector(a) || !onSector(b)) {
        error = "Both ends of the cut have to be on the sector's walls.";
        return kNone;
    }
    const Level before = level;
    const int va = addVertex(level, a);
    const int vb = addVertex(level, b);
    if (va == vb || findWall(level, va, vb) != kNone) {
        level = before;
        error = "There's a wall there already.";
        return kNone;
    }
    // From b, keeping the sector on the left, round to a: that and the cut close the new sector's part.
    const std::vector<Edge> edges = edgesOf(level, sector);
    std::vector<const Edge *> chain;
    int from = va;
    int at = vb;
    const Edge *came = nullptr;
    while (at != va) {
        const Edge *next = leftmost(level, edges, from, at, came);
        if (!next || chain.size() > edges.size()) {
            level = before;
            error = "The cut has to go from the sector's outer wall to its outer wall, not to a pillar inside it.";
            return kNone;
        }
        chain.push_back(next);
        from = next->from;
        at = next->to;
        came = next;
    }
    std::vector<Vec2> part{level.vertices[size_t(va)]};
    for (const Edge *e : chain)
        part.push_back(level.vertices[size_t(e->from)]);
    if (polygonArea(part) < 4) {
        level = before;
        error = "That would leave too small a sector.";
        return kNone;
    }
    const int made = int(level.sectors.size());
    level.sectors.push_back(level.sectors[size_t(sector)]);
    std::set<int> moved;
    for (const Edge *e : chain) {
        Wall &w = level.walls[size_t(e->wall)];
        // Its side with the sector on the left as walked: the front, if it runs the walk's way.
        (w.v1 == e->from && w.front == sector ? w.front : w.back) = made;
        moved.insert(e->wall);
    }
    // The holes in the new part go with it.
    for (const Edge &e : edges) {
        if (moved.contains(e.wall))
            continue;
        const Vec2 mid = (level.vertices[size_t(e.from)] + level.vertices[size_t(e.to)]) * 0.5f;
        if (insidePolygon(part, mid)) {
            Wall &w = level.walls[size_t(e.wall)];
            (w.v1 == e.from && w.front == sector ? w.front : w.back) = made;
        }
    }
    Wall cut;
    cut.v1 = va;
    cut.v2 = vb;
    cut.front = made;
    cut.back = sector;
    level.walls.push_back(cut);
    level.rebuild();
    return made;
}

} // namespace reluva::strata::edit

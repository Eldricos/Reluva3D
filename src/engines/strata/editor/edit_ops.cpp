// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/edit_ops.h"

#include "engines/strata/content/textures.h"
#include "engines/strata/game/things.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <map>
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
std::vector<int> eraseWalls(Level &level, std::vector<int> walls) {
    std::vector<int> where(level.walls.size(), 0);
    for (int w : walls)
        where[size_t(w)] = kNone;
    int n = 0;
    for (int &w : where)
        if (w != kNone)
            w = n++;
    std::stable_sort(walls.begin(), walls.end(), [](int a, int b) { return a > b; });
    walls.erase(std::unique(walls.begin(), walls.end()), walls.end());
    for (int w : walls)
        level.walls.erase(level.walls.begin() + w);
    return where;
}

// Numbers still to be done, moved as `where` says, kNone for those gone.
void follow(std::vector<int> &numbers, const std::vector<int> &where) {
    for (int &n : numbers)
        n = n >= 0 && size_t(n) < where.size() ? where[size_t(n)] : kNone;
}

// removeUnusedVertices(), giving each vertex's number after.
std::vector<int> sweepVertices(Level &level) {
    std::vector<int> remap(level.vertices.size(), kNone);
    for (const Wall &w : level.walls) {
        remap[size_t(w.v1)] = 0;
        remap[size_t(w.v2)] = 0;
    }
    std::vector<Vec2> kept;
    for (size_t i = 0; i < level.vertices.size(); ++i)
        if (remap[i] == 0) {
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
    for (Thing &t : level.things) {
        const int def = things.find(t.type);
        if (def >= 0 && things[def].kind == ThingKind::kTerminal)
            renumber(t.tag);
    }
    for (Wall &w : level.walls)
        if (const LineSpecial *sp = lineSpecial(w.special); sp && sp->action == Action::kMessage)
            renumber(w.tag);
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
            edges.push_back({sa, sb, level.sectorAt(mid + normal * 1.0f)});
            if (enclosing == kNone)
                enclosing = level.sectorAt(mid - normal * 1.0f);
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
    if (k.special == 0) {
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
    const std::vector<int> wallsBefore = wallsPerSector(level);

    // Vertices onto vertices: each merged into `into`, followed to the end of the chain.
    std::vector<int> into(nv);
    for (size_t v = 0; v < nv; ++v)
        into[v] = int(v);
    for (size_t v = 0; v < nv; ++v) {
        if (!isMoved[v] || !used[v] || into[v] != int(v))
            continue;
        int best = kNone;
        float bestD = kMerge;
        for (size_t o = 0; o < nv; ++o) {
            if (o == v || !used[o] || into[o] != int(o))
                continue;
            const float d = length(level.vertices[o] - level.vertices[v]);
            if (d < bestD) {
                bestD = d;
                best = int(o);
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
            for (int v : touched[wi] ? all : movedOnly) {
                const Vec2 p = level.vertices[size_t(v)];
                if (v == w.v1 || v == w.v2 || !box.contains(p, kMerge) || length(p - a) < kMerge ||
                    length(p - b) < kMerge || distanceToSegment(p, a, b) >= kMerge)
                    continue;
                splitWallAt(level, int(wi), v);
                const char moves = touched[wi];
                touched.push_back(moves);
                ++joined.splits;
                again = true;
                break;
            }
        }
    }

    // Walls of no length go; two between the same vertices become one, or none.
    std::vector<char> erased(level.walls.size(), 0);
    std::map<std::pair<int, int>, std::vector<int>> between;
    for (size_t wi = 0; wi < level.walls.size(); ++wi) {
        const Wall &w = level.walls[wi];
        if (w.v1 == w.v2) {
            erased[wi] = 1;
            ++joined.removed;
        } else {
            between[{std::min(w.v1, w.v2), std::max(w.v1, w.v2)}].push_back(int(wi));
        }
    }
    for (const auto &[ends, list] : between)
        for (size_t x = 0; x < list.size(); ++x)
            for (size_t y = x + 1; y < list.size() && !erased[size_t(list[x])]; ++y) {
                if (erased[size_t(list[y])])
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
    sweepVertices(level);
    level.rebuild();
    return joined;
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

void makeDoor(Level &level, int sector, const TextureSet &textures, int key) {
    static const char *kTextures[] = {"DOOR", "DOOR_RED", "DOOR_BLUE", "DOOR_YELLOW"};
    static const char *kSpecials[] = {"door", "door_red", "door_blue", "door_yellow"};
    key = std::clamp(key, 0, 3);
    Sector &s = level.sectors[size_t(sector)];
    s.ceilZ = s.floorZ;
    s.ceilTex = textures.find("CEIL_METAL");
    const int door = textures.find(kTextures[key]);
    const int track = textures.find("DOOR_TRACK");
    const int special = lineSpecialId(kSpecials[key]);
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
    const int special = lineSpecialId("lift");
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

} // namespace reluva::strata::edit

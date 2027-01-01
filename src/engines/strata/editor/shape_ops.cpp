// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/shape_ops.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace reluva::strata::edit {

namespace {

// The cosine and sine of a turn: exact for a whole number of right angles, so a grid stays one.
void turning(float degrees, float &c, float &s) {
    const float quarters = degrees / 90;
    if (quarters == std::floor(quarters)) {
        const int q = ((int(quarters) % 4) + 4) % 4;
        const float cs[4] = {1, 0, -1, 0};
        c = cs[q];
        s = cs[(q + 3) % 4];
        return;
    }
    const float radians = degrees * std::numbers::pi_v<float> / 180;
    c = maths::cos(radians);
    s = maths::sin(radians);
}

bool inside(Vec2 p) {
    return std::fabs(p.x) <= kMaxCoordinate && std::fabs(p.y) <= kMaxCoordinate;
}

bool scaleFits(const Reshape &r, std::string &error) {
    if (r.scale >= kMinScale && r.scale <= kMaxScale)
        return true;
    error = "The scale has to be from 1/16 to 16.";
    return false;
}

} // namespace

Vec2 reshaped(Vec2 p, Vec2 about, const Reshape &r) {
    Vec2 d = p - about;
    if (r.mirror)
        d.x = -d.x;
    float c = 1;
    float s = 0;
    turning(r.turn, c, s);
    const Vec2 turned{d.x * c - d.y * s, d.x * s + d.y * c};
    return about + turned * r.scale;
}

float reshapedAngle(float degrees, const Reshape &r) {
    float a = r.mirror ? 180 - degrees : degrees;
    a = std::fmod(a + r.turn, 360.0f);
    return a < 0 ? a + 360 : a;
}

Vec2 middleOnGrid(const Box &box, int grid) {
    const Vec2 m = (box.min + box.max) * 0.5f;
    const float g = float(std::max(1, grid));
    return {std::floor(m.x / g + 0.5f) * g, std::floor(m.y / g + 0.5f) * g};
}

std::vector<int> reshapeSectors(Level &level, const std::vector<int> &sectors, Vec2 about, const Reshape &r,
                                std::string &error) {
    if (!scaleFits(r, error))
        return {};
    const std::set<int> chosen(sectors.begin(), sectors.end());
    std::set<int> vertices;
    for (int s : chosen)
        for (int w : level.sectors[size_t(s)].walls) {
            vertices.insert(level.walls[size_t(w)].v1);
            vertices.insert(level.walls[size_t(w)].v2);
        }
    if (vertices.empty()) {
        error = "Select sectors to turn, mirror or scale.";
        return {};
    }
    std::vector<int> things;
    for (size_t i = 0; i < level.things.size(); ++i)
        if (chosen.contains(level.sectorAt(level.things[i].pos)))
            things.push_back(int(i));
    for (int v : vertices)
        if (!inside(reshaped(level.vertices[size_t(v)], about, r))) {
            error = "That would go past the map's edge.";
            return {};
        }
    for (int v : vertices)
        level.vertices[size_t(v)] = reshaped(level.vertices[size_t(v)], about, r);
    for (int t : things) {
        Thing &th = level.things[size_t(t)];
        th.pos = reshaped(th.pos, about, r);
        th.angle = reshapedAngle(th.angle, r);
    }
    // Mirrored, a wall's sectors change sides of it: turned end for end, they're back where its sides are. That's
    // any wall both of whose ends moved, a sector's not given among them.
    if (r.mirror)
        for (Wall &wall : level.walls)
            if (vertices.contains(wall.v1) && vertices.contains(wall.v2))
                std::swap(wall.v1, wall.v2);
    level.rebuild();
    return {vertices.begin(), vertices.end()};
}

bool reshapeThings(Level &level, const std::vector<int> &things, Vec2 about, const Reshape &r, std::string &error) {
    if (!scaleFits(r, error))
        return false;
    for (int t : things) {
        const Vec2 to = reshaped(level.things[size_t(t)].pos, about, r);
        if (!inside(to) || level.sectorAt(to) == kNone) {
            error = "That would put a thing outside every sector.";
            return false;
        }
    }
    for (int t : things) {
        Thing &th = level.things[size_t(t)];
        th.pos = reshaped(th.pos, about, r);
        th.angle = reshapedAngle(th.angle, r);
    }
    return true;
}

bool gradient(Level &level, const std::vector<int> &sectors, Graded what, std::string &error) {
    if (sectors.size() < 3) {
        error = "Select three sectors or more, first and last those to go from and to.";
        return false;
    }
    const auto value = [&](int s) -> float {
        const Sector &x = level.sectors[size_t(s)];
        return what == Graded::kLight ? float(x.light) : what == Graded::kFloor ? x.floorZ : x.ceilZ;
    };
    const float from = value(sectors.front());
    const float to = value(sectors.back());
    std::vector<float> values;
    for (size_t i = 0; i < sectors.size(); ++i)
        values.push_back(std::floor(from + (to - from) * float(i) / float(sectors.size() - 1) + 0.5f));
    for (size_t i = 0; i < sectors.size(); ++i) {
        const Sector &x = level.sectors[size_t(sectors[i])];
        const bool crossed = what == Graded::kFloor     ? values[i] > x.ceilZ
                             : what == Graded::kCeiling ? values[i] < x.floorZ
                                                        : false;
        if (crossed) {
            error = "Sector " + std::to_string(sectors[i]) + "'s floor would be above its ceiling.";
            return false;
        }
    }
    for (size_t i = 0; i < sectors.size(); ++i) {
        Sector &x = level.sectors[size_t(sectors[i])];
        if (what == Graded::kLight)
            x.light = std::clamp(int(values[i]), 0, 255);
        else
            (what == Graded::kFloor ? x.floorZ : x.ceilZ) = values[i];
    }
    return true;
}

std::vector<int> thingsLike(const Level &level, int thing, Same same) {
    const Thing &a = level.things[size_t(thing)];
    std::vector<int> out;
    for (size_t i = 0; i < level.things.size(); ++i) {
        const Thing &b = level.things[i];
        if (same == Same::kTag ? b.tag == a.tag : b.type == a.type)
            out.push_back(int(i));
    }
    return out;
}

std::vector<int> wallsLike(const Level &level, int wall, Same same) {
    const Wall &a = level.walls[size_t(wall)];
    const auto look = [](const Side &x, const Side &y) {
        return x.upper == y.upper && x.middle == y.middle && x.lower == y.lower;
    };
    std::vector<int> out;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &b = level.walls[i];
        const bool like = same == Same::kTag       ? b.tag == a.tag
                          : same == Same::kSpecial ? b.special.action == a.special.action
                                                   : look(a.frontSide, b.frontSide) && look(a.backSide, b.backSide);
        if (like)
            out.push_back(int(i));
    }
    return out;
}

std::vector<int> sectorsLike(const Level &level, int sector, Same same) {
    const Sector &a = level.sectors[size_t(sector)];
    std::vector<int> out;
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Sector &b = level.sectors[i];
        bool like = false;
        switch (same) {
        case Same::kTag:
            like = b.tag == a.tag;
            break;
        case Same::kLight:
            like = b.light == a.light && b.lightFx == a.lightFx && b.tint == a.tint;
            break;
        case Same::kHeights:
            like = b.floorZ == a.floorZ && b.ceilZ == a.ceilZ;
            break;
        default:
            like = b.floorTex == a.floorTex && b.ceilTex == a.ceilTex;
            break;
        }
        if (like)
            out.push_back(int(i));
    }
    return out;
}

Tagged withTag(const Level &level, int tag) {
    Tagged out;
    for (size_t i = 0; i < level.sectors.size(); ++i)
        if (level.sectors[i].tag == tag)
            out.sectors.push_back(int(i));
    for (size_t i = 0; i < level.walls.size(); ++i)
        if (level.walls[i].tag == tag)
            out.walls.push_back(int(i));
    for (size_t i = 0; i < level.things.size(); ++i)
        if (level.things[i].tag == tag)
            out.things.push_back(int(i));
    return out;
}

} // namespace reluva::strata::edit

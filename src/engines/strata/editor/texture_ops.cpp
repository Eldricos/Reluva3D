// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/texture_ops.h"

#include "engines/strata/content/textures.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata::edit {

namespace {

// Whether a wall has a back side of its own: a wall inside one sector is
// drawn by its front from both sides.
bool hasBack(const Wall &w) {
    return w.twoSided() && w.front != w.back;
}

bool valid(const Level &level, SideRef s) {
    return s.wall >= 0 && size_t(s.wall) < level.walls.size() && (!s.back || hasBack(level.walls[size_t(s.wall)]));
}

Side &sideOf(Level &level, SideRef s) {
    Wall &w = level.walls[size_t(s.wall)];
    return s.back ? w.backSide : w.frontSide;
}

const Side &sideOf(const Level &level, SideRef s) {
    const Wall &w = level.walls[size_t(s.wall)];
    return s.back ? w.backSide : w.frontSide;
}

int &partOf(Side &side, Part part) {
    return part == Part::kUpper ? side.upper : part == Part::kLower ? side.lower : side.middle;
}

int partOf(const Side &side, Part part) {
    return part == Part::kUpper ? side.upper : part == Part::kLower ? side.lower : side.middle;
}

// A side's ends the way its texture runs: the renderer counts a front's
// texels from v1, a back's from v2.
int startOf(const Level &level, SideRef s) {
    const Wall &w = level.walls[size_t(s.wall)];
    return s.back ? w.v2 : w.v1;
}

int endOf(const Level &level, SideRef s) {
    const Wall &w = level.walls[size_t(s.wall)];
    return s.back ? w.v1 : w.v2;
}

Vec2 runOf(const Level &level, SideRef s) {
    return level.vertices[size_t(endOf(level, s))] - level.vertices[size_t(startOf(level, s))];
}

int sectorOf(const Level &level, SideRef s) {
    const Wall &w = level.walls[size_t(s.wall)];
    return s.back ? w.back : w.front;
}

bool sectorValid(const Level &level, int s) {
    return s >= 0 && size_t(s) < level.sectors.size();
}

// The parts the renderer draws (Renderer::render): only a solid wall's middle, or that of a wall inside one
// sector; an opening's upper where the ceiling beyond is lower, unless both are the sky, its lower where the
// floor beyond is higher, and its grate.
std::vector<Part> shownParts(const Level &level, SideRef s, const TextureSet &textures) {
    const Wall &w = level.walls[size_t(s.wall)];
    if (!hasBack(w))
        return {Part::kMiddle};
    if (!sectorValid(level, w.front) || !sectorValid(level, w.back))
        return {};
    const Sector &own = level.sectors[size_t(sectorOf(level, s))];
    const Sector &other = level.sectors[size_t(s.back ? w.front : w.back)];
    std::vector<Part> parts;
    if (other.ceilZ < own.ceilZ && (own.ceilTex != textures.sky() || other.ceilTex != textures.sky()))
        parts.push_back(Part::kUpper);
    if (other.floorZ > own.floorZ)
        parts.push_back(Part::kLower);
    parts.push_back(Part::kMiddle);
    return parts;
}

// The part of a side showing `texture`: `prefer` if that one does.
std::optional<Part> partShowing(const Level &level, SideRef s, int texture, Part prefer, const TextureSet &textures) {
    const Side &side = sideOf(level, s);
    const std::vector<Part> parts = shownParts(level, s, textures);
    if (std::find(parts.begin(), parts.end(), prefer) != parts.end() && partOf(side, prefer) == texture)
        return prefer;
    for (Part p : parts)
        if (partOf(side, p) == texture)
            return p;
    return std::nullopt;
}

// `v` brought into 0 to `size`, as the renderer wraps a texture's texels.
float wrapped(float v, int size) {
    if (size <= 0)
        return v;
    const float s = float(size);
    const float r = v - std::floor(v / s) * s;
    return r >= s ? 0 : r;
}

// The height of a texture's top row on a part, before its offset up, as
// the renderer hangs it (Renderer::render): rows line up on two parts when
// this less their offsets up is the same, give or take the texture's height.
float textureTop(const Level &level, SideRef s, Part part, int height) {
    const Wall &w = level.walls[size_t(s.wall)];
    const Sector &own = level.sectors[size_t(sectorOf(level, s))];
    const float h = float(height);
    if (!w.twoSided())
        return (w.flags & wallflag::kLowerUnpegged) ? own.floorZ + h : own.ceilZ;
    if (w.front == w.back)
        return std::min(own.ceilZ, own.floorZ + h);
    const Sector &other = level.sectors[size_t(s.back ? w.front : w.back)];
    switch (part) {
    case Part::kUpper:
        return (w.flags & wallflag::kUpperUnpegged) ? own.ceilZ : other.ceilZ + h;
    case Part::kLower:
        return (w.flags & wallflag::kLowerUnpegged) ? own.ceilZ : other.floorZ;
    case Part::kMiddle:
        break;
    }
    return (w.flags & wallflag::kLowerUnpegged) ? std::max(own.floorZ, other.floorZ) + h
                                                : std::min(own.ceilZ, other.ceilZ);
}

} // namespace

std::optional<Part> shownPart(const Level &level, SideRef side, const TextureSet &textures) {
    if (!valid(level, side))
        return std::nullopt;
    const Side &s = sideOf(level, side);
    for (Part p : shownParts(level, side, textures))
        if (partOf(s, p) != kNone)
            return p;
    return std::nullopt;
}

std::vector<SideRef> alignAcross(Level &level, SideRef from, Part part, const TextureSet &textures, bool matchY,
                                 const std::set<int> &only) {
    if (!valid(level, from) || !sectorValid(level, sectorOf(level, from)))
        return {};
    const int texture = partOf(sideOf(level, from), part);
    if (texture == kNone || texture >= textures.size())
        return {};
    const Texture &tex = textures[texture];

    // The sides showing the texture, by the vertices they start and end at.
    std::vector<std::vector<SideRef>> startsAt(level.vertices.size());
    std::vector<std::vector<SideRef>> endsAt(level.vertices.size());
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if ((!only.empty() && !only.contains(int(i))) || !sectorValid(level, w.front) ||
            (w.twoSided() && !sectorValid(level, w.back)))
            continue;
        for (const bool back : {false, true}) {
            const SideRef s{int(i), back};
            if (!valid(level, s) || !partShowing(level, s, texture, Part::kMiddle, textures))
                continue;
            startsAt[size_t(startOf(level, s))].push_back(s);
            endsAt[size_t(endOf(level, s))].push_back(s);
        }
    }

    std::vector<SideRef> reached{from};
    std::set<int> done{from.wall}; // a wall's other side is never next: that would turn back round its end
    const float anchor = textureTop(level, from, part, tex.height) - sideOf(level, from).offsetY;
    // The side going on from `at` among `candidates`: the straightest, then one of the same sector.
    const auto next = [&](SideRef at, const std::vector<SideRef> &candidates) {
        const Vec2 run = normalized(runOf(level, at));
        SideRef best;
        float bestStraight = 0;
        for (const SideRef &c : candidates) {
            if (done.contains(c.wall))
                continue;
            const float straight = dot(run, normalized(runOf(level, c)));
            const bool sameSector = sectorOf(level, c) == sectorOf(level, at);
            const bool better =
                best.wall == kNone || straight > bestStraight + 1e-4f ||
                (straight > bestStraight - 1e-4f && sameSector && sectorOf(level, best) != sectorOf(level, at));
            if (better) {
                best = c;
                bestStraight = straight;
            }
        }
        return best;
    };
    const auto place = [&](SideRef s, float offsetX, Part &shown) {
        Side &side = sideOf(level, s);
        side.offsetX = wrapped(offsetX, tex.width);
        shown = partShowing(level, s, texture, shown, textures).value_or(shown);
        if (matchY)
            side.offsetY = wrapped(textureTop(level, s, shown, tex.height) - anchor, tex.height);
        done.insert(s.wall);
        reached.push_back(s);
    };
    // On from its end, each side taking the texture on from the one before; then back from its start.
    SideRef at = from;
    Part shown = part;
    for (SideRef s = next(at, startsAt[size_t(endOf(level, at))]); s.wall != kNone;
         s = next(at, startsAt[size_t(endOf(level, at))])) {
        place(s, sideOf(level, at).offsetX + length(runOf(level, at)), shown);
        at = s;
    }
    at = from;
    shown = part;
    for (SideRef s = next(at, endsAt[size_t(startOf(level, at))]); s.wall != kNone;
         s = next(at, endsAt[size_t(startOf(level, at))])) {
        place(s, sideOf(level, at).offsetX - length(runOf(level, s)), shown);
        at = s;
    }
    return reached;
}

Replaced replaceTexture(Level &level, int from, int to, const TextureScope &scope) {
    Replaced count;
    if (from == kNone || to == kNone || from == to)
        return count;
    const auto swap = [from, to](Side &side) {
        bool any = false;
        for (Part p : {Part::kUpper, Part::kMiddle, Part::kLower})
            if (int &t = partOf(side, p); t == from) {
                t = to;
                any = true;
            }
        return any;
    };
    for (size_t i = 0; i < level.walls.size(); ++i) {
        Wall &w = level.walls[i];
        const bool whole = scope.wholeMap || scope.walls.contains(int(i));
        bool any = false;
        if (whole || scope.sectors.contains(w.front))
            any |= swap(w.frontSide);
        if (hasBack(w) && (whole || scope.sectors.contains(w.back)))
            any |= swap(w.backSide);
        if (whole && w.brokenTex == from) {
            w.brokenTex = to;
            any = true;
        }
        count.walls += any ? 1 : 0;
    }
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        if (!scope.wholeMap && !scope.sectors.contains(int(i)))
            continue;
        Sector &s = level.sectors[i];
        const bool water = (s.flags & sectorflag::kWater) && s.waterTex == from;
        const bool any = s.floorTex == from || s.ceilTex == from || water;
        if (s.floorTex == from)
            s.floorTex = to;
        if (s.ceilTex == from)
            s.ceilTex = to;
        if (water)
            s.waterTex = to;
        count.sectors += any ? 1 : 0;
    }
    return count;
}

std::vector<int> wallsUsing(const Level &level, int texture) {
    std::vector<int> found;
    if (texture == kNone)
        return found;
    const auto has = [texture](const Side &s) {
        return s.upper == texture || s.middle == texture || s.lower == texture;
    };
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (has(w.frontSide) || (hasBack(w) && has(w.backSide)) || w.brokenTex == texture)
            found.push_back(int(i));
    }
    return found;
}

std::vector<int> sectorsUsing(const Level &level, int texture) {
    std::vector<int> found;
    if (texture == kNone)
        return found;
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Sector &s = level.sectors[i];
        if (s.floorTex == texture || s.ceilTex == texture || ((s.flags & sectorflag::kWater) && s.waterTex == texture))
            found.push_back(int(i));
    }
    return found;
}

void pasteWall(Wall &to, const Wall &from, bool everything) {
    const auto unlessNone = [](int &part, int texture) {
        if (texture != kNone)
            part = texture;
    };
    const auto offsets = [](Side &side, const Side &like) {
        side.offsetX = like.offsetX;
        side.offsetY = like.offsetY;
    };
    const Side &f = from.frontSide;
    if (!to.twoSided()) {
        // The wall above or below an opening's gap, never its grate: a solid wall's middle is never see-through.
        unlessNone(to.frontSide.middle, !from.twoSided() ? f.middle : f.upper != kNone ? f.upper : f.lower);
        offsets(to.frontSide, f);
    } else if (!from.twoSided()) {
        // The opening's grate, if any, stays: a solid wall's texture isn't one.
        for (Side *side : {&to.frontSide, &to.backSide}) {
            unlessNone(side->upper, f.middle);
            unlessNone(side->lower, f.middle);
            offsets(*side, f);
        }
    } else {
        const bool inside = to.front == to.back; // its grate is all it shows: never taken away
        const auto side = [&](Side &s, const Side &like) {
            unlessNone(s.upper, like.upper);
            unlessNone(s.lower, like.lower);
            if (inside)
                unlessNone(s.middle, like.middle);
            else
                s.middle = like.middle;
            offsets(s, like);
        };
        side(to.frontSide, f);
        side(to.backSide, hasBack(from) ? from.backSide : f);
    }
    if (everything) {
        to.flags = from.flags;
        to.special = from.special;
        to.tag = from.tag;
        to.strength = from.strength;
        to.brokenTex = from.brokenTex;
    }
}

void pasteSector(Sector &to, const Sector &from, bool everything) {
    if (from.floorTex != kNone)
        to.floorTex = from.floorTex;
    if (from.ceilTex != kNone)
        to.ceilTex = from.ceilTex;
    if (!everything)
        return;
    to.floorZ = from.floorZ;
    to.ceilZ = from.ceilZ;
    to.light = from.light;
    to.tint = from.tint;
    to.fog = from.fog;
    to.lightFx = from.lightFx;
    to.damage = from.damage;
    to.flags = from.flags;
    to.tag = from.tag;
}

} // namespace reluva::strata::edit

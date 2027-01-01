// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/checks.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/strata/app/content.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/edit_ops.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"
#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/pack.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <utility>

namespace reluva::strata {

namespace {

// Specials that act on the sectors tagged as they are, or with tag 0 on the sector across.
bool actsOnSectors(Action a) {
    switch (a) {
    case Action::kDoor:
    case Action::kDoorOpen:
    case Action::kDoorClose:
    case Action::kLift:
    case Action::kFloorRaise:
    case Action::kFloorLower:
    case Action::kCrusher:
    case Action::kLightsOn:
    case Action::kLightsOff:
    case Action::kCeilingRaise:
    case Action::kCeilingLower:
    case Action::kStairs:
    case Action::kLiftEndless:
    case Action::kLiftStop:
    case Action::kCrusherStop:
    case Action::kElevator:
        return true;
    default:
        return false;
    }
}

Vec2 middle(const Level &level, const Wall &w) {
    return (level.start(w) + level.end(w)) * 0.5f;
}

Vec2 centre(const Sector &s) {
    return (s.bounds.min + s.bounds.max) * 0.5f;
}

// Shorter, a wall has no length: the walls' check says so, and the others leave it out.
constexpr float kNoLength = 0.01f;

using Pair = std::pair<int, int>; // two walls or two vertices, the lower number first

Pair pairOf(int a, int b) {
    return {std::min(a, b), std::max(a, b)};
}

// Where sector `s` has an odd number of its walls, so isn't closed; kNone if it's closed. A wall with it on
// both sides is inside it, so takes no part.
int looseEnd(const Level &level, int s) {
    std::map<int, int> ends;
    for (int wi : level.sectors[size_t(s)].walls) {
        const Wall &w = level.walls[size_t(wi)];
        if (w.front == s && w.back == s)
            continue;
        ++ends[w.v1];
        ++ends[w.v2];
    }
    for (const auto &[v, n] : ends)
        if (n % 2 != 0)
            return v;
    return kNone;
}

// How far `p` is to the left of the line through `a` and `b`, going from a to b; negative on the right.
float leftOf(Vec2 p, Vec2 a, Vec2 b) {
    return cross(b - a, p - a) / length(b - a);
}

// Walls that cross, or lie along each other: either way the sectors beside them overlap. Each pair is
// found once, through the wall grid, so a wall costs as much in a big map as in a small one. The pairs
// lying along each other go in `along`, and the sectors beside any of them are marked in `tangled`.
void checkCrossings(const Level &level, std::vector<Problem> &out, std::set<Pair> &along, std::vector<bool> &tangled) {
    std::vector<int> near;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Vec2 a = level.start(w);
        const Vec2 b = level.end(w);
        if (length(b - a) < kNoLength)
            continue;
        level.wallsAlong(a, b, near);
        for (int j : near) {
            if (j <= int(i))
                continue;
            const Wall &o = level.walls[size_t(j)];
            const Vec2 c = level.start(o);
            const Vec2 d = level.end(o);
            if (length(d - c) < kNoLength)
                continue;
            // Along each other: the shorter's ends within kMerge of the longer's line, sharing more than kMerge of it.
            const bool firstLonger = length(b - a) >= length(d - c);
            const Vec2 p = firstLonger ? a : c;
            const Vec2 q = firstLonger ? b : d;
            const Vec2 r = firstLonger ? c : a;
            const Vec2 s = firstLonger ? d : b;
            std::string what;
            Vec2 at;
            if (std::fabs(leftOf(r, p, q)) < edit::kMerge && std::fabs(leftOf(s, p, q)) < edit::kMerge) {
                const float len = length(q - p);
                const Vec2 dir = (q - p) * (1 / len);
                const float t0 = dot(r - p, dir);
                const float t1 = dot(s - p, dir);
                const float from = std::max(0.0f, std::min(t0, t1));
                const float to = std::min(len, std::max(t0, t1));
                if (to - from <= edit::kMerge)
                    continue;
                along.insert(pairOf(int(i), j));
                what = " lie along each other, where one wall should be.";
                at = p + dir * ((from + to) / 2);
            } else {
                const float sc = leftOf(c, a, b);
                const float sd = leftOf(d, a, b);
                const float sa = leftOf(a, c, d);
                const float sb = leftOf(b, c, d);
                if (!(sc * sd < 0 && sa * sb < 0))
                    continue;
                // An end within kMerge of the other wall is a vertex on it, which checkVertices() says.
                if (distanceToSegment(c, a, b) < edit::kMerge || distanceToSegment(d, a, b) < edit::kMerge ||
                    distanceToSegment(a, c, d) < edit::kMerge || distanceToSegment(b, c, d) < edit::kMerge)
                    continue;
                what = " cross, so the sectors beside them overlap.";
                at = a + (b - a) * (sa / (sa - sb));
            }
            for (int sector : {w.front, w.back, o.front, o.back})
                if (sector >= 0 && size_t(sector) < tangled.size())
                    tangled[size_t(sector)] = true;
            out.push_back({Problem::Severity::kError, Problem::Where::kWall, int(i), at,
                           "Walls " + std::to_string(i) + " and " + std::to_string(j) + what});
        }
    }
}

// Vertices that should be joined to what's there: another in the same place (within kMerge, as the
// editor joins them), or a wall going past without being split there. Unused vertices are left out.
void checkVertices(const Level &level, const std::set<Pair> &along, std::vector<Problem> &out) {
    std::vector<std::vector<int>> wallsAt(level.vertices.size());
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        wallsAt[size_t(w.v1)].push_back(int(i));
        if (w.v2 != w.v1)
            wallsAt[size_t(w.v2)].push_back(int(i));
    }
    std::set<Pair> close;
    std::vector<int> near;
    for (size_t v = 0; v < level.vertices.size(); ++v) {
        if (wallsAt[v].empty())
            continue;
        const Vec2 p = level.vertices[v];
        // A vertex near this one is the end of a wall whose grid cells take it in.
        level.wallsNear(p, edit::kMerge, near);
        for (int wi : near) {
            const Wall &w = level.walls[size_t(wi)];
            if (w.v1 == int(v) || w.v2 == int(v))
                continue;
            int other = kNone;
            for (int e : {w.v1, w.v2})
                if (length(level.vertices[size_t(e)] - p) < edit::kMerge)
                    other = e;
            if (other != kNone) {
                if (close.insert(pairOf(int(v), other)).second)
                    out.push_back({Problem::Severity::kWarning, Problem::Where::kVertex, int(v), p,
                                   "Vertices " + std::to_string(std::min(int(v), other)) + " and " +
                                       std::to_string(std::max(int(v), other)) +
                                       " are in the same place but not joined: drag one onto the other to join them."});
                continue;
            }
            if (distanceToSegment(p, level.start(w), level.end(w)) >= edit::kMerge)
                continue;
            // One of its walls lying along this one is checkCrossings()'s error already.
            if (std::any_of(wallsAt[v].begin(), wallsAt[v].end(), [&](int x) { return along.contains(pairOf(x, wi)); }))
                continue;
            out.push_back({Problem::Severity::kWarning, Problem::Where::kVertex, int(v), p,
                           "Vertex " + std::to_string(v) + " is on wall " + std::to_string(wi) +
                               ", which isn't split there, so the walls at it aren't joined to that wall."});
        }
    }
}

// The sectors holding `p`, counted as Level::insideSector() counts them, by the walls the line east of
// it crosses: through the wall grid, so it costs a row of cells rather than every sector.
void sectorsAt(const Level &level, Vec2 p, std::vector<int> &near, std::vector<int> &out) {
    out.clear();
    level.wallsAlong(p, {level.bounds().max.x + 1, p.y}, near);
    for (int wi : near) {
        const Wall &w = level.walls[size_t(wi)];
        const Vec2 a = level.start(w);
        const Vec2 b = level.end(w);
        if (w.front == w.back || (a.y > p.y) == (b.y > p.y) || a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y) <= p.x)
            continue;
        for (int s : {w.front, w.back}) {
            if (s == kNone)
                continue;
            const auto it = std::find(out.begin(), out.end(), s);
            if (it == out.end())
                out.push_back(s);
            else
                out.erase(it);
        }
    }
}

// Walls whose sectors aren't on the sides level.h says: the front on the left going from v1 to v2, and
// on the right the back, or for a solid wall no sector at all. Inside means nothing for the sectors in
// `skip`: open ones, and those with walls crossing.
void checkSides(const Level &level, const std::vector<bool> &skip, std::vector<Problem> &out) {
    const auto valid = [&](int s) { return s >= 0 && size_t(s) < level.sectors.size(); };
    std::vector<int> near;
    std::vector<int> holding;
    std::set<Pair> over; // sectors on others, front sector first, said once each
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Vec2 a = level.start(w);
        const Vec2 b = level.end(w);
        const float len = length(b - a);
        if (!valid(w.front) || skip[size_t(w.front)] || len < kNoLength)
            continue;
        // Close enough beside its middle that no other wall comes between, unless it's within kMerge.
        const float off = std::min(edit::kMerge / 2, len / 4);
        const Vec2 middle = (a + b) * 0.5f;
        const Vec2 left = Vec2{a.y - b.y, b.x - a.x} * (off / len);
        const std::string name = "Wall " + std::to_string(i);
        const std::string way = " going from vertex " + std::to_string(w.v1) + " to " + std::to_string(w.v2) + ".";
        if (!level.insideSector(w.front, middle + left)) {
            out.push_back({Problem::Severity::kError, Problem::Where::kWall, int(i), middle,
                           name + "'s front sector, " + std::to_string(w.front) + ", isn't on its left" + way});
        } else if (valid(w.back)) {
            if (!skip[size_t(w.back)] && !level.insideSector(w.back, middle - left))
                out.push_back({Problem::Severity::kError, Problem::Where::kWall, int(i), middle,
                               name + "'s back sector, " + std::to_string(w.back) + ", isn't on its right" + way});
        } else {
            // A sector behind a solid wall doesn't have it, so doesn't draw it: one sector lies on another.
            sectorsAt(level, middle - left, near, holding);
            for (int x : holding)
                if (x != w.front && valid(x) && !skip[size_t(x)] && over.insert({w.front, x}).second) {
                    out.push_back({Problem::Severity::kError, Problem::Where::kWall, int(i), middle,
                                   name + " is solid, but sector " + std::to_string(x) + " is behind it: sector " +
                                       std::to_string(w.front) + " lies on it rather than being cut out of it."});
                    break;
                }
        }
    }
}

// The checks of how the map's shapes fit together.
void checkGeometry(const Level &level, std::vector<Problem> &out) {
    std::set<Pair> along;
    std::vector<bool> skip(level.sectors.size(), false);
    checkCrossings(level, out, along, skip);
    checkVertices(level, along, out);
    for (size_t s = 0; s < level.sectors.size(); ++s)
        if (looseEnd(level, int(s)) != kNone)
            skip[s] = true;
    checkSides(level, skip, out);
}

// A height in map units, written short: 32, or 32.5.
std::string units(float v) {
    char text[32];
    std::snprintf(text, sizeof text, "%g", double(v));
    return text;
}

// Whether a special raises or lowers the floors or ceilings it acts on, rather than their lights.
bool moves(Action a) {
    return actsOnSectors(a) && a != Action::kLightsOn && a != Action::kLightsOff;
}

bool isDoor(Action a) {
    return a == Action::kDoor || a == Action::kDoorOpen || a == Action::kDoorClose;
}

// Openings too low for the player to get through, and steps too high to climb where nothing else leads
// up, as a player walking from the start finds them. Doors, lifts and the like are one or the other
// until they move, so the openings of a sector a special moves, and a wall whose special moves the
// sector across it, are left out, and count as a way through.
void checkHeights(const Level &level, std::vector<Problem> &out) {
    // A wall with a side in no sector is said to be wrong elsewhere, and leads nowhere.
    const auto valid = [&](int s) { return s >= 0 && size_t(s) < level.sectors.size(); };
    const auto between = [&](const Wall &w) {
        return w.twoSided() && w.front != w.back && valid(w.front) && valid(w.back);
    };
    // Checked, so a wall let through with a side in no sector throws, as strata.unit.checks' "no front" sees,
    // rather than reading past the sectors unseen.
    const auto gap = [&](const Wall &w) {
        const Sector &f = level.sectors.at(size_t(w.front));
        const Sector &b = level.sectors.at(size_t(w.back));
        return std::min(f.ceilZ, b.ceilZ) - std::max(f.floorZ, b.floorZ);
    };
    std::vector<bool> moving(level.walls.size(), false);
    std::vector<bool> moved(level.sectors.size(), false);
    std::vector<bool> reached(level.sectors.size(), false);
    std::vector<int> queue;
    const auto reach = [&](int s) {
        if (!reached[size_t(s)]) {
            reached[size_t(s)] = true;
            queue.push_back(s);
        }
    };
    // Found moving partway through the walk, a sector is a way on from the sectors beside it already reached.
    const auto move = [&](int s) {
        if (moved[size_t(s)])
            return;
        moved[size_t(s)] = true;
        for (int wi : level.sectors[size_t(s)].walls) {
            const Wall &w = level.walls[size_t(wi)];
            if (!between(w))
                continue;
            moving[size_t(wi)] = true;
            if (!(w.flags & wallflag::kImpassable) && (reached[size_t(w.front)] || reached[size_t(w.back)])) {
                reach(w.front);
                reach(w.back);
            }
        }
    };

    // With no tag, a door works the closed sector beside it, as World::doorBeyond() picks it; a lift, floor
    // or crusher works the sector across from where it's set off, which the walk finds.
    std::set<int> tags;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Special &sp = w.special;
        if (!sp || !moves(sp.action))
            continue;
        if (w.tag != 0) {
            tags.insert(w.tag);
            continue;
        }
        moving[i] = true;
        if (isDoor(sp.action) && between(w))
            for (int s : {w.front, w.back})
                if (level.sectors[size_t(s)].ceilZ <= level.sectors[size_t(s)].floorZ)
                    move(s);
    }
    for (size_t s = 0; s < level.sectors.size(); ++s)
        if (tags.contains(level.sectors[s].tag))
            move(int(s));

    // Where the player can walk to from the first start, stepping up kStepHeight at most and down any
    // height, through openings the player fits, past what specials move, and by teleporters.
    int start = kNone;
    for (const Thing &t : level.things)
        if (t.type == "player1") {
            start = level.sectorAt(t.pos);
            break;
        }
    // A teleporter goes to the first destination with its tag, and nowhere if that's outside the map.
    std::map<int, int> destinations;
    for (const Thing &t : level.things)
        if (t.type == "teleport_dest")
            destinations.try_emplace(t.tag, level.sectorAt(t.pos));
    // Crouching, the player gets through an opening as low as rules::kCrouchHeight. Up a step, then, as high as
    // they step; a ladder's, from its foot, as high as it goes; and from water, a step above its surface, which
    // they swim up to and climb out from.
    const auto walkable = [&](size_t i, int from, int to) {
        const Wall &w = level.walls[i];
        if (!between(w) || (w.flags & wallflag::kImpassable))
            return false;
        const Sector &f = level.sectors[size_t(from)];
        const float reach = std::max(f.floorZ, f.water() ? f.waterZ : f.floorZ) + rules::kStepHeight;
        const bool ladder = (w.flags & wallflag::kLadder) && f.floorZ < level.sectors[size_t(to)].floorZ;
        return moving[i] || (gap(w) >= rules::kCrouchHeight && (level.sectors[size_t(to)].floorZ <= reach || ladder));
    };
    // A lift, floor or crusher with no tag that the player sets off.
    const auto worksAcross = [&](const Wall &w) {
        const Special &sp = w.special;
        return sp && moves(sp.action) && !isDoor(sp.action) && w.tag == 0 && between(w) &&
               sp.trigger != Trigger::kNone && sp.trigger != Trigger::kKilled;
    };
    // Whether such a special moves sector `s` from the heights the map gives it, as World::activate() and
    // startLift() decide: a lift used from on top finds nothing lower beside the room below.
    const auto shifts = [&](Action a, int s) {
        const Sector &sec = level.sectors[size_t(s)];
        // A stop moves nothing; these others go somewhere beside the map's heights whatever they are.
        if (a == Action::kLiftStop || a == Action::kCrusherStop)
            return false;
        if (a == Action::kCeilingRaise || a == Action::kCeilingLower || a == Action::kStairs ||
            a == Action::kLiftEndless || a == Action::kElevator)
            return true;
        if (a == Action::kCrusher)
            return sec.ceilZ > sec.floorZ + 8;
        if (a == Action::kFloorRaise)
            return level.nextHigherNeighbourFloor(s) > sec.floorZ;
        if (a == Action::kLift)
            return level.lowestNeighbourFloor(s) < sec.floorZ - 0.5f;
        return level.lowestNeighbourFloor(s) < sec.floorZ;
    };
    std::vector<bool> setOff(level.walls.size(), false);
    if (start != kNone)
        reach(start);
    for (size_t n = 0; n < queue.size(); ++n) {
        const int s = queue[n];
        for (int wi : level.sectors[size_t(s)].walls) {
            const Wall &w = level.walls[size_t(wi)];
            const Special &sp = w.special;
            if (sp && sp.action == Action::kTeleport)
                if (const auto d = destinations.find(w.tag); d != destinations.end() && d->second != kNone)
                    reach(d->second);
            // One that goes off once is used up the first time it moves something.
            if (worksAcross(w) && (repeats(sp.trigger) || !setOff[size_t(wi)]) && shifts(sp.action, w.other(s))) {
                setOff[size_t(wi)] = true;
                move(w.other(s));
            }
            if (walkable(size_t(wi), s, w.other(s)))
                reach(w.other(s));
        }
    }

    // The openings anything but a special's moving could let the player through.
    const auto opening = [&](size_t i) {
        const Wall &w = level.walls[i];
        return between(w) && !(w.flags & wallflag::kImpassable) && !moving[i];
    };
    for (size_t i = 0; i < level.walls.size(); ++i) {
        if (!opening(i))
            continue;
        const Wall &w = level.walls[i];
        const float step =
            std::fabs(level.sectors.at(size_t(w.front)).floorZ - level.sectors.at(size_t(w.back)).floorZ);
        // With a step too high as well, it's a window: the player can't reach it to try.
        if (gap(w) < rules::kCrouchHeight && step <= rules::kStepHeight)
            out.push_back({Problem::Severity::kWarning, Problem::Where::kWall, int(i), middle(level, w),
                           "Wall " + std::to_string(i) + "'s opening is " + units(std::max(0.0f, gap(w))) +
                               " high, too low for the player to get through even crouching (" +
                               units(rules::kCrouchHeight) + "): make it impassable if that's meant."});
    }
    if (start == kNone)
        return;

    // Reached on one side of an opening the player fits and not on the other, the step up is too high: said
    // once for each sector so cut off.
    std::set<int> said;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        if (!opening(i) || gap(level.walls[i]) < rules::kCrouchHeight)
            continue;
        const Wall &w = level.walls[i];
        for (const auto &[from, to] : {std::pair(w.front, w.back), std::pair(w.back, w.front)}) {
            if (!reached[size_t(from)] || reached[size_t(to)] || !said.insert(to).second)
                continue;
            const float step = level.sectors[size_t(to)].floorZ - level.sectors[size_t(from)].floorZ;
            out.push_back({Problem::Severity::kWarning, Problem::Where::kWall, int(i), middle(level, w),
                           "Sector " + std::to_string(to) + " is " + units(step) + " up from sector " +
                               std::to_string(from) + " at wall " + std::to_string(i) +
                               ", higher than the player can step (" + units(rules::kStepHeight) +
                               "), and nothing else leads up to it."});
        }
    }
}

// An error of the whole project, with nowhere on a map to go to.
Problem projectError(std::string text) {
    return {Problem::Severity::kError, Problem::Where::kMap, kNone, {}, std::move(text)};
}

// Whether the project has a map of this name, in any case, as Project::mapFile() finds it.
bool hasMap(const ProjectFacts &project, const std::string &name) {
    return std::any_of(project.maps.begin(), project.maps.end(),
                       [&](const std::string &m) { return text::equalsIgnoreCase(m, name); });
}

// Names that name nothing: textures no file provides, the sky, and with the project, the maps an exit
// goes to and the music; and a secret exit with nowhere of its own to go.
void checkNames(const Level &level, const TextureSet &textures, const ProjectFacts *project,
                std::vector<Problem> &out) {
    using S = Problem::Severity;
    using W = Problem::Where;
    const auto add = [&](S sev, W where, int index, Vec2 at, std::string text) {
        out.push_back({sev, where, index, at, std::move(text)});
    };

    // Each texture no file provides, once, where it's first used.
    struct Use {
        W where;
        int index;
        Vec2 at;
        int more = 0;
    };
    std::map<int, Use> uses;
    std::vector<int> order;
    const auto use = [&](int tex, W where, int index, Vec2 at) {
        if (tex < 0 || tex >= textures.size() || !textures[tex].missing)
            return;
        const auto [it, first] = uses.try_emplace(tex, Use{where, index, at});
        if (first)
            order.push_back(tex);
        else
            ++it->second.more;
    };
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Sector &s = level.sectors[i];
        use(s.floorTex, W::kSector, int(i), centre(s));
        use(s.ceilTex, W::kSector, int(i), centre(s));
        if (s.flags & sectorflag::kWater)
            use(s.waterTex, W::kSector, int(i), centre(s));
    }
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        // A solid wall's back is never drawn, and map files don't keep it.
        for (const Side *side : {&w.frontSide, w.twoSided() ? &w.backSide : nullptr})
            if (side)
                for (int tex : {side->upper, side->middle, side->lower})
                    use(tex, W::kWall, int(i), middle(level, w));
        use(w.brokenTex, W::kWall, int(i), middle(level, w));
    }
    for (int tex : order) {
        const Use &u = uses[tex];
        std::string where = (u.where == W::kWall ? "wall " : "sector ") + std::to_string(u.index);
        if (u.more)
            where += " and " + std::to_string(u.more) + (u.more == 1 ? " more place" : " more places");
        add(S::kError, u.where, u.index, u.at,
            "Texture " + textures.name(tex) + ", on " + where +
                ", is neither one of Strata's own nor a picture in textures/, so it shows as a warning pattern.");
    }

    const MapInfo &info = level.info;
    const int sky = textures.find(info.sky);
    if (sky == kNone || textures[sky].missing)
        add(S::kError, W::kMap, kNone, {},
            (info.sky.empty() ? std::string("The map names no sky")
                              : "The map's sky, " + info.sky + ", is no texture") +
                ", so SKY1 shows where its ceilings are the sky.");

    bool secretExit = false;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Special &sp = level.walls[i].special;
        if (!sp || sp.action != Action::kSecretExit)
            continue;
        secretExit = true;
        if (info.secretNext.empty())
            add(S::kWarning, W::kWall, int(i), middle(level, level.walls[i]),
                "Wall " + std::to_string(i) +
                    " is a secret exit, but the map has no secret next map, so it goes where the exit does.");
    }
    if (!secretExit && !info.secretNext.empty())
        add(S::kWarning, W::kMap, kNone, {},
            "The map's secret next map is " + info.secretNext + ", but the map has no secret exit to it.");

    if (!project)
        return;
    size_t mostFloors = 0;
    for (const Episode &e : project->episodes)
        mostFloors = std::max(mostFloors, e.floors.size());
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.special.action != Action::kTravel)
            continue;
        const std::string name = "Wall " + std::to_string(i);
        if (mostFloors == 0)
            add(S::kWarning, W::kWall, int(i), middle(level, w),
                name + " travels to a floor, but no episode has floors, so it goes nowhere.");
        else if (w.tag < 0 || size_t(w.tag) > mostFloors)
            add(S::kWarning, W::kWall, int(i), middle(level, w),
                name + " travels to floor " + std::to_string(w.tag) + ", but no episode has that many floors.");
    }
    // Play goes on to a map that doesn't load as if there were none: the episode's end.
    if (!info.next.empty() && !hasMap(*project, info.next))
        add(S::kError, W::kMap, kNone, {},
            "The map's next map, " + info.next + ", isn't in maps/, so its exit ends the episode.");
    if (!info.secretNext.empty() && !hasMap(*project, info.secretNext))
        add(S::kError, W::kMap, kNone, {},
            "The map's secret next map, " + info.secretNext + ", isn't in maps/, so its secret exit ends the episode.");
    if (!info.music.empty()) {
        const std::vector<std::string> own = builtInMusic();
        const bool found = std::find(own.begin(), own.end(), info.music) != own.end() ||
                           (!project->musicFolder.empty() && fs::findFile(project->musicFolder, info.music));
        if (!found)
            add(S::kError, W::kMap, kNone, {},
                "The map's music, " + info.music +
                    ", is neither one of Strata's own nor a file in music/, so the map is silent.");
    }
}

// Specials whose trigger, action and key can't all work together.
void checkCombinations(const Level &level, std::vector<Problem> &out) {
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Special &sp = w.special;
        if (!sp)
            continue;
        const std::string name = "Wall " + std::to_string(i) + " (" + specialLabel(sp) + ")";
        auto warn = [&](const std::string &text) {
            out.push_back({Problem::Severity::kWarning, Problem::Where::kWall, int(i), middle(level, w), name + text});
        };
        const bool walk = sp.trigger == Trigger::kWalkOnce || sp.trigger == Trigger::kWalkRepeat;
        if (sp.action == Action::kScroll) {
            if (sp.trigger != Trigger::kNone || sp.key != KeyColor::kNone)
                warn(" scrolls from the start: its trigger and key do nothing.");
        } else if (sp.trigger == Trigger::kNone) {
            warn(" has no trigger, so nothing sets it off.");
        } else if (walk && (!w.twoSided() || (w.flags & wallflag::kImpassable))) {
            warn(" is set off by walking over it, but nothing can cross it.");
        }
        if (sp.action == Action::kPush) {
            std::vector<int> corners;
            if (!level.freeBlock(int(i), corners)) {
                warn(" isn't on a block standing free in a sector, so there's nothing to push: draw a pillar, its "
                     "walls solid and their corners its own.");
            } else {
                const Vec2 along = level.end(w) - level.start(w);
                const Vec2 back = Vec2{along.y, -along.x} * (1.0f / length(along));
                const float most = sp.to == MoveTo::kBy && sp.by >= 1 ? sp.by : kPushDistance;
                const float slide = level.blockSlide(corners, back, most);
                if (slide <= 0)
                    warn(" is pushed against a wall: it can't move.");
                else if (slide < most - 0.5f)
                    warn(" meets a wall " + std::to_string(int(slide + 1)) + " units back, short of the " +
                         std::to_string(int(most)) + " it would go.");
            }
            if (sp.trigger != Trigger::kUseOnce && sp.trigger != Trigger::kUseRepeat)
                warn(" is pushed by using it: walked over or shot, it does nothing.");
        }
        if (sp.speed > 0 && !takesSpeed(sp.action))
            warn(" has a speed, but its action moves nothing.");
        if (sp.wait > 0 && !takesWait(sp.action))
            warn(" has a wait, but only a door or a lift waits.");
        if (sp.monsters && sp.trigger != Trigger::kNone && !monstersCan(sp, sp.trigger)) {
            if (sp.key != KeyColor::kNone)
                warn(" is for monsters too, but asks for a key, which monsters don't have.");
            else if (sp.action == Action::kExit || sp.action == Action::kSecretExit || sp.action == Action::kMessage ||
                     sp.action == Action::kTravel)
                warn(" is for monsters too, but an exit, a travel or a message is only the player's.");
            else
                warn(" is for monsters too, but monsters only walk over or into a special: not shoot it.");
        }
    }
}

// The walls set off when their tagged monsters die, at each skill only if a monster with the tag is on it.
void checkKilled(const Level &level, const ThingCatalog &things, std::vector<Problem> &out) {
    std::map<int, uint32_t> skills; // by tag: the thingflag skill bits its monsters are on
    for (const Thing &t : level.things)
        if (const int def = things.find(t.type); def != kNone && things[def].kind == ThingKind::kMonster && t.tag != 0)
            skills[t.tag] |= t.flags & thingflag::kAllSkills;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.special.trigger != Trigger::kKilled || !w.special)
            continue;
        const std::string name = "Wall " + std::to_string(i) + " (" + specialLabel(w.special) + ")";
        auto add = [&](Problem::Severity sev, const std::string &text) {
            out.push_back({sev, Problem::Where::kWall, int(i), middle(level, w), name + text});
        };
        const uint32_t on = skills[w.tag];
        if (w.tag == 0)
            add(Problem::Severity::kError, " is set off when its tagged monsters die, but has tag 0, so it never is.");
        else if (on == 0)
            add(Problem::Severity::kError,
                " is set off when the monsters with tag " + std::to_string(w.tag) + " die, but none has it.");
        else
            for (const auto &[bit, skill] :
                 {std::pair{thingflag::kEasy, "the easy skills"}, std::pair{thingflag::kMedium, "Standard issue"},
                  std::pair{thingflag::kHard, "the hard skills"}})
                if (!(on & bit))
                    add(Problem::Severity::kWarning, std::string(" never goes off on ") + skill +
                                                         ", where no monster has tag " + std::to_string(w.tag) + ".");
        if (w.special.key != KeyColor::kNone)
            add(Problem::Severity::kWarning, " has a key, but monsters dying set it off whoever holds what.");
    }
}

} // namespace

SkillTotals skillTotals(const Level &level, const ThingCatalog &things, int skill) {
    SkillTotals out;
    const int times = doublesAmmo(skill) ? 2 : 1;
    for (const Thing &t : level.things) {
        const int def = things.find(t.type);
        if (def == kNone || !(t.flags & skillFlag(skill)))
            continue;
        const ThingDef &d = things[def];
        if (d.kind == ThingKind::kMonster) {
            ++out.monsters;
            out.monsterHealth += d.health;
            continue;
        }
        if (d.kind != ThingKind::kPickup)
            continue;
        switch (d.pickup) {
        case Pickup::kHealth:
        case Pickup::kHealthBonus:
            out.health += d.amount;
            break;
        case Pickup::kArmor:
        case Pickup::kArmorBonus:
            out.armor += d.amount;
            break;
        case Pickup::kAmmo:
            if (d.sub >= 0 && d.sub < kAmmoTypes)
                out.ammo[size_t(d.sub)] += d.amount * times;
            break;
        case Pickup::kWeapon:
            if (const int ammo = things.weapon(d.sub).ammo; ammo >= 0 && ammo < kAmmoTypes)
                out.ammo[size_t(ammo)] += d.amount * times;
            break;
        default:
            break;
        }
    }
    return out;
}

TagLinks tagLinks(const Level &level, const ThingCatalog &things, Problem::Where where, int index) {
    TagLinks out;
    const auto monster = [&](const Thing &t) {
        const int def = things.find(t.type);
        return def != kNone && things[def].kind == ThingKind::kMonster;
    };
    // Whether wall `w`'s special reaches sector `s`, and thing `t`.
    const auto onSector = [&](const Wall &w, int s) {
        if (!w.special || !actsOnSectors(w.special.action))
            return false;
        if (w.tag == 0)
            return w.twoSided() && (w.front == s || w.back == s);
        return level.sectors[size_t(s)].tag == w.tag;
    };
    const auto onThing = [&](const Wall &w, const Thing &t) {
        if (!w.special || w.tag == 0 || t.tag != w.tag)
            return false;
        // Play teleports to a destination by its type, whatever things.ini makes of it (checkMap's rule).
        return (w.special.action == Action::kTeleport && t.type == "teleport_dest") ||
               (w.special.trigger == Trigger::kKilled && monster(t));
    };
    if (where == Problem::Where::kWall && index >= 0 && size_t(index) < level.walls.size()) {
        const Wall &w = level.walls[size_t(index)];
        for (size_t s = 0; s < level.sectors.size(); ++s)
            if (onSector(w, int(s)))
                out.sectors.push_back(int(s));
        for (size_t t = 0; t < level.things.size(); ++t)
            if (onThing(w, level.things[t]))
                out.things.push_back(int(t));
    } else if (where == Problem::Where::kSector && index >= 0 && size_t(index) < level.sectors.size()) {
        for (size_t i = 0; i < level.walls.size(); ++i)
            if (onSector(level.walls[i], index))
                out.walls.push_back(int(i));
    } else if (where == Problem::Where::kThing && index >= 0 && size_t(index) < level.things.size()) {
        for (size_t i = 0; i < level.walls.size(); ++i)
            if (onThing(level.walls[i], level.things[size_t(index)]))
                out.walls.push_back(int(i));
    }
    return out;
}

// Ladders with nothing to climb, and water that isn't there.
void checkLaddersAndWater(const Level &level, std::vector<Problem> &out) {
    using S = Problem::Severity;
    using W = Problem::Where;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (!(w.flags & wallflag::kLadder) || !w.twoSided() || w.front == w.back)
            continue;
        if (level.sectors[size_t(w.front)].floorZ == level.sectors[size_t(w.back)].floorZ)
            out.push_back({S::kWarning, W::kWall, int(i), middle(level, w),
                           "Wall " + std::to_string(i) +
                               " is a ladder, but the floors either side of it are level: there's nothing to climb."});
    }
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.strength <= 0)
            continue;
        const std::string name = "Wall " + std::to_string(i);
        if (!w.twoSided())
            out.push_back({S::kWarning, W::kWall, int(i), middle(level, w),
                           name + " is set to break, but it's solid: only an opening between two sectors breaks."});
        else if (w.frontSide.middle == kNone && w.backSide.middle == kNone)
            out.push_back({S::kWarning, W::kWall, int(i), middle(level, w),
                           name + " breaks, but it has no middle texture: it stops the player and shots unseen."});
    }
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Sector &s = level.sectors[i];
        if ((s.flags & sectorflag::kWater) && s.waterZ <= s.floorZ)
            out.push_back({S::kWarning, W::kSector, int(i), centre(s),
                           "Sector " + std::to_string(i) +
                               "'s water is at its floor or under it: it's dry until the floor goes down."});
    }
}

// The script's own problems, as play would find them; then its tags that nothing on the map has, so its
// handler can't be set off or its step does nothing, and the walls that would set off a handler it lacks.
void checkScript(const Level &level, const ThingCatalog &things, std::vector<Problem> &out) {
    using S = Problem::Severity;
    using W = Problem::Where;
    Script script;
    if (const auto e = compileScript(level.script, things, script)) {
        out.push_back({S::kError,
                       W::kMap,
                       kNone,
                       {},
                       "The script's line " + std::to_string(e->line) + ": " + e->message +
                           ". Play goes on without the script."});
        return;
    }
    for (const ScriptNote &n : scriptNotes(level, things, script)) {
        if (n.wall != kNone)
            out.push_back({S::kWarning, W::kWall, n.wall, middle(level, level.walls[size_t(n.wall)]), n.text});
        else
            out.push_back({S::kWarning,
                           W::kMap,
                           kNone,
                           {},
                           "The script's \"on\" at line " + std::to_string(n.handlerLine) + " " + n.text});
    }
}

std::vector<ScriptNote> scriptNotes(const Level &level, const ThingCatalog &things, const Script &script) {
    std::vector<ScriptNote> out;
    std::set<int> triggered;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        if (w.special.action != Action::kScript)
            continue;
        triggered.insert(w.tag);
        const bool handled = std::any_of(script.handlers.begin(), script.handlers.end(), [&](const ScriptHandler &h) {
            return h.event == ScriptEvent::kTrigger && h.arg == w.tag;
        });
        if (!handled)
            out.push_back({0, 0,
                           "Wall " + std::to_string(i) + " runs the script's \"on trigger " + std::to_string(w.tag) +
                               "\", which the script doesn't have.",
                           int(i)});
    }
    const auto sectorTagged = [&](int tag) {
        return std::any_of(level.sectors.begin(), level.sectors.end(), [&](const Sector &s) { return s.tag == tag; });
    };
    const auto monsterTagged = [&](int tag) {
        return std::any_of(level.things.begin(), level.things.end(), [&](const Thing &t) {
            const int def = things.find(t.type);
            return t.tag == tag && def >= 0 && things[def].kind == ThingKind::kMonster;
        });
    };
    const auto destination = [&](int tag) {
        return std::any_of(level.things.begin(), level.things.end(),
                           [&](const Thing &t) { return t.type == "teleport_dest" && t.tag == tag; });
    };
    for (const ScriptHandler &h : script.handlers) {
        const std::string tag = std::to_string(h.arg);
        if (h.event == ScriptEvent::kTrigger && !triggered.contains(h.arg))
            out.push_back(
                {h.line, h.line, "is for trigger " + tag + ", but no wall's Run Script special has that tag."});
        else if (h.event == ScriptEvent::kEnter && !sectorTagged(h.arg))
            out.push_back({h.line, h.line, "is for entering tag " + tag + ", but no sector has that tag."});
        else if (h.event == ScriptEvent::kKilled && !monsterTagged(h.arg))
            out.push_back({h.line, h.line, "is for tag " + tag + "'s monsters killed, but no monster has that tag."});
        for (const ScriptStep &s : h.steps) {
            const bool sectors = s.op == ScriptOp::kSpecial || s.op == ScriptOp::kLight;
            if ((sectors && !sectorTagged(s.tag)) || (s.op == ScriptOp::kSpawn && !destination(s.tag)))
                out.push_back(
                    {s.line, h.line,
                     std::string(sectors ? "works sectors tagged " : "spawns at teleport destinations tagged ") +
                         std::to_string(s.tag) + ", but there are none."});
        }
    }
    return out;
}

std::vector<Problem> checkMap(const Level &level, const TextureSet &textures, const ThingCatalog &things,
                              const ProjectFacts *project) {
    std::vector<Problem> out;
    auto add = [&](Problem::Severity sev, Problem::Where where, int index, Vec2 at, std::string text) {
        out.push_back({sev, where, index, at, std::move(text)});
    };
    using S = Problem::Severity;
    using W = Problem::Where;

    // Things.
    int starts = 0;
    std::array<int, kMaxPlayers> otherStarts{}; // by player, from 1: the first's are `starts`
    std::map<int, int> teleportTags;            // each tag's first destination, the one play goes to
    std::set<int> keysPlaced;
    for (size_t i = 0; i < level.things.size(); ++i) {
        const Thing &t = level.things[i];
        const int def = things.find(t.type);
        if (def == kNone) {
            add(S::kError, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " is a " + t.type + ", which isn't a kind of thing Strata knows.");
            continue;
        }
        const ThingDef &d = things[def];
        // Play starts the player and teleports by these types, whatever things.ini makes from them.
        const bool start = t.type == "player1";
        if (start)
            ++starts;
        for (int p = 1; p < kMaxPlayers; ++p)
            if (t.type == playerStartType(p))
                ++otherStarts[size_t(p)];
        if (t.type == "teleport_dest") {
            const auto [first, added] = teleportTags.try_emplace(t.tag, int(i));
            // Whatever its skills: play takes the first by the things' order alone.
            if (!added)
                add(S::kWarning, W::kThing, int(i), t.pos,
                    "Teleport destination " + std::to_string(i) + " has tag " + std::to_string(t.tag) +
                        ", as destination " + std::to_string(first->second) +
                        " before it has: teleporters go there, never here.");
        } else if (!isPlaceType(t.type) && (d.kind == ThingKind::kPlayerStart || d.kind == ThingKind::kTeleportDest))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " (" + d.label +
                    ") is made from a place, but play goes by the places' own types (player1 to player4, dm_start "
                    "and teleport_dest): it does nothing.");
        if (d.kind == ThingKind::kPickup && d.pickup == Pickup::kKey)
            keysPlaced.insert(d.sub);
        if (!(t.flags & thingflag::kAllSkills))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " (" + d.label + ") is on no skill level, so it never appears.");
        const int sector = level.sectorAt(t.pos);
        if (sector == kNone) {
            add(S::kError, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " (" + d.label + ") is outside the map.");
            continue;
        }
        if (d.kind == ThingKind::kMonster || start) {
            const Sector &s = level.sectors[size_t(sector)];
            if (s.ceilZ - s.floorZ < d.height)
                add(S::kWarning, W::kThing, int(i), t.pos,
                    "Thing " + std::to_string(i) + " (" + d.label + ") doesn't fit under its sector's ceiling.");
            std::vector<int> near;
            level.wallsNear(t.pos, d.radius, near);
            for (int wi : near) {
                const Wall &w = level.walls[size_t(wi)];
                if (w.twoSided() && !(w.flags & wallflag::kImpassable))
                    continue;
                if (distanceToSegment(t.pos, level.start(w), level.end(w)) < d.radius - 0.5f) {
                    add(S::kWarning, W::kThing, int(i), t.pos,
                        "Thing " + std::to_string(i) + " (" + d.label + ") is stuck in a wall, and can't move.");
                    break;
                }
            }
        }
        if (d.kind == ThingKind::kTerminal && (t.tag < 1 || size_t(t.tag) > level.info.messages.size()))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Terminal " + std::to_string(i) + " has tag " + std::to_string(t.tag) +
                    ", but the map has no message with that number: it shows a blank screen.");
        if (d.kind == ThingKind::kCharacter && (t.tag < 1 || size_t(t.tag) > level.info.messages.size()))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Character " + std::to_string(i) + " (" + d.label + ") has tag " + std::to_string(t.tag) +
                    ", but the map has no message with that number: it has nothing to say.");
        if (d.kind == ThingKind::kStation && !(d.pickup == Pickup::kHealth || d.pickup == Pickup::kAmmo))
            add(S::kWarning, W::kThing, int(i), t.pos,
                "Thing " + std::to_string(i) + " (" + d.label +
                    ") is a station that gives neither health nor ammunition: using it does nothing.");
    }
    if (starts == 0)
        add(S::kError, W::kMap, kNone, {}, "The map has no player start: place a Player 1 Start.");
    if (starts > 1)
        add(S::kWarning, W::kMap, kNone, {},
            "The map has " + std::to_string(starts) + " player starts: the player starts at the first.");
    for (int p = 1; p < kMaxPlayers; ++p)
        if (otherStarts[size_t(p)] > 1)
            add(S::kWarning, W::kMap, kNone, {},
                "The map has " + std::to_string(otherStarts[size_t(p)]) + " Player " + std::to_string(p + 1) +
                    " starts: player " + std::to_string(p + 1) + " starts at the first.");

    // Sectors.
    std::map<int, int> sectorTags;
    for (size_t i = 0; i < level.sectors.size(); ++i) {
        const Sector &s = level.sectors[i];
        if (s.tag != 0)
            ++sectorTags[s.tag];
        if (s.walls.empty()) {
            add(S::kError, W::kSector, int(i), {}, "Sector " + std::to_string(i) + " has no walls.");
            continue;
        }
        if (s.floorZ > s.ceilZ)
            add(S::kError, W::kSector, int(i), centre(s),
                "Sector " + std::to_string(i) + "'s floor is above its ceiling.");
        if (s.floorTex == kNone || s.ceilTex == kNone)
            add(S::kWarning, W::kSector, int(i), centre(s),
                "Sector " + std::to_string(i) + " has no floor or ceiling texture.");
        if ((s.flags & sectorflag::kCarry) && s.floorScroll.x == 0 && s.floorScroll.y == 0)
            add(S::kWarning, W::kSector, int(i), centre(s),
                "Sector " + std::to_string(i) + "'s floor carries things, but doesn't scroll: nothing moves.");
        if (const int v = looseEnd(level, int(i)); v != kNone)
            add(S::kError, W::kVertex, v, level.vertices[size_t(v)],
                "Sector " + std::to_string(i) + " isn't closed: it has a loose end at vertex " + std::to_string(v) +
                    ".");
    }

    // Walls.
    std::set<int> keyDoors;
    bool exit = false;
    for (size_t i = 0; i < level.walls.size(); ++i) {
        const Wall &w = level.walls[i];
        const Vec2 at = middle(level, w);
        const std::string name = "Wall " + std::to_string(i);
        if (length(level.end(w) - level.start(w)) < 0.01f) {
            add(S::kError, W::kWall, int(i), at, name + " has no length.");
            continue;
        }
        if (w.front == kNone) {
            add(S::kError, W::kWall, int(i), at, name + " has no sector in front of it.");
            continue;
        }
        if (!w.twoSided()) {
            if (w.frontSide.middle == kNone)
                add(S::kWarning, W::kWall, int(i), at, name + " has no texture.");
        } else {
            const Sector &f = level.sectors[size_t(w.front)];
            const Sector &b = level.sectors[size_t(w.back)];
            // Seen from above, water's surface is drawn as its floor: one higher than the floor beside it is a step.
            const auto drawnFloor = [](const Sector &s) { return s.water() ? s.waterZ : s.floorZ; };
            auto steps = [&](const Side &side, const Sector &near, const Sector &far, const char *which) {
                const bool sky = near.ceilTex == textures.sky() && far.ceilTex == textures.sky();
                if (drawnFloor(far) > drawnFloor(near) + 0.5f && side.lower == kNone)
                    add(S::kWarning, W::kWall, int(i), at,
                        name + "'s " + which + " side has a step up" +
                            (far.water() && far.waterZ > near.floorZ + 0.5f && far.floorZ <= near.floorZ + 0.5f
                                 ? " to the water's surface"
                                 : "") +
                            " with no lower texture.");
                if (far.ceilZ < near.ceilZ - 0.5f && side.upper == kNone && !sky)
                    add(S::kWarning, W::kWall, int(i), at,
                        name + "'s " + which + " side has a lower ceiling beyond with no upper texture.");
            };
            steps(w.frontSide, f, b, "front");
            steps(w.backSide, b, f, "back");
        }
        if (!w.special)
            continue;
        const Special *sp = &w.special;
        if (sp->action == Action::kExit || sp->action == Action::kSecretExit || sp->action == Action::kTravel)
            exit = true;
        if (sp->key != KeyColor::kNone)
            keyDoors.insert(int(sp->key));
        if (sp->action == Action::kTeleport) {
            if (w.tag == 0 || !teleportTags.contains(w.tag))
                add(S::kError, W::kWall, int(i), at,
                    name + " teleports to tag " + std::to_string(w.tag) + ", but no Teleport Destination has it.");
        } else if (actsOnSectors(sp->action)) {
            if (w.tag == 0 && !w.twoSided())
                add(S::kError, W::kWall, int(i), at,
                    name + " (" + specialLabel(*sp) +
                        ") has tag 0, so it acts on the sector across it, but it has none.");
            else if (w.tag != 0 && !sectorTags.contains(w.tag))
                add(S::kError, W::kWall, int(i), at,
                    name + " (" + specialLabel(*sp) + ") acts on tag " + std::to_string(w.tag) +
                        ", which no sector has.");
        } else if ((sp->action == Action::kMessage) && (w.tag < 1 || size_t(w.tag) > level.info.messages.size())) {
            add(S::kWarning, W::kWall, int(i), at,
                name + " shows message " + std::to_string(w.tag) + ", which the map doesn't have.");
        }
    }
    const char *keyNames[] = {"", "red", "blue", "yellow"};
    for (int k : keyDoors)
        if (!keysPlaced.contains(k))
            add(S::kWarning, W::kMap, kNone, {},
                std::string("The map has a ") + keyNames[k] + " key door but no " + keyNames[k] + " keycard.");
    if (!exit && level.info.next.empty())
        add(S::kWarning, W::kMap, kNone, {}, "The map has no exit.");
    else if (!exit)
        add(S::kWarning, W::kMap, kNone, {}, "The map has no exit, so " + level.info.next + " is never reached.");

    checkGeometry(level, out);
    checkHeights(level, out);
    checkNames(level, textures, project, out);
    checkCombinations(level, out);
    checkKilled(level, things, out);
    checkLaddersAndWater(level, out);
    checkScript(level, things, out);

    // Errors first, each kind in the order found.
    std::stable_sort(out.begin(), out.end(), [](const Problem &a, const Problem &b) {
        return a.severity == S::kError && b.severity != S::kError;
    });
    return out;
}

ProjectFacts projectFacts(const Project &project) {
    return {project.maps(), project.episodes, project.folder(kMusicFolder)};
}

std::vector<Problem> checkFrames(const ThingCatalog &things, const std::function<bool(std::string_view)> &has) {
    std::vector<Problem> out;
    std::set<std::string> said;
    const auto frame = [&](std::string_view name, const std::string &by) {
        if (!name.empty() && !has(name) && said.insert(text::toUpper(name)).second)
            out.push_back(projectError("Frame " + std::string(name) + ", shown by " + by +
                                       ", is neither one of Strata's own nor a picture in sprites/, so a warning "
                                       "picture shows instead."));
    };
    const std::vector<State> &states = things.states();
    for (const ThingDef &d : things.defs()) {
        frame(d.editorFrame, d.label);
        // Each of its runs of states, to where it stops or comes round again.
        for (int first : {d.spawn, d.see, d.melee, d.missile, d.pain, d.death}) {
            std::set<int> seen;
            for (int s = first; s >= 0 && size_t(s) < states.size() && seen.insert(s).second;
                 s = states[size_t(s)].next)
                frame(states[size_t(s)].frame, d.label);
        }
    }
    for (int w = 0; w < kWeapons; ++w)
        for (const std::string &f : things.weapon(w).frames)
            frame(f, "the " + things.weapon(w).name);
    return out;
}

std::vector<Problem> checkProject(const ProjectFacts &project, const ThingCatalog &things, const SpriteSet &sprites) {
    std::vector<Problem> out;
    for (size_t i = 0; i < project.episodes.size(); ++i) {
        const Episode &e = project.episodes[i];
        if (!hasMap(project, e.start))
            out.push_back(projectError("Episode " + std::to_string(i + 1) + ", " + e.title + ", starts at " + e.start +
                                       ", which isn't in maps/."));
        for (size_t f = 0; f < e.floors.size(); ++f)
            if (!hasMap(project, e.floors[f]))
                out.push_back(projectError("Episode " + std::to_string(i + 1) + "'s floor " + std::to_string(f + 1) +
                                           ", " + e.floors[f] + ", isn't in maps/, so it can't be travelled to."));
    }
    for (Problem &p : checkFrames(things, [&](std::string_view f) { return sprites.has(f); }))
        out.push_back(std::move(p));
    return out;
}

std::vector<Problem> checkMapInProject(const Level &level, const Content &content) {
    const ProjectFacts facts = projectFacts(content.project);
    std::vector<Problem> out = checkMap(level, content.textures, content.things, &facts);
    for (Problem &p : checkProject(facts, content.things, content.sprites))
        out.push_back(std::move(p));
    std::stable_sort(out.begin(), out.end(), [](const Problem &a, const Problem &b) {
        return a.severity == Problem::Severity::kError && b.severity != Problem::Severity::kError;
    });
    return out;
}

Error checkAll(const std::string &where, CheckReport &out) {
    out = {};
    // A packed project's files, unpacked for as long as the checks read them.
    UnpackedPack unpacked;
    Content content;
    std::vector<std::pair<std::string, Level>> demo;
    ProjectFacts facts;
    if (where == "demo") {
        // Its one episode starts at its first map, and its music is all Strata's own.
        demo = Demo::build(content.textures).maps;
        for (const auto &[name, level] : demo)
            facts.maps.push_back(name);
    } else {
        Project project;
        if (Error e = loadProject(where, project, unpacked))
            return e;
        content.load(project);
        facts = projectFacts(project);
    }

    for (const std::string &w : content.warnings)
        out.lines.push_back("warning: " + w);
    const auto say = [&](const std::string &before, const Problem &p) {
        const bool error = p.severity == Problem::Severity::kError;
        out.errors += error ? 1 : 0;
        out.lines.push_back(before + (error ? "error: " : "warning: ") + p.text);
    };
    for (const Problem &p : checkProject(facts, content.things, content.sprites))
        say("", p);
    const auto check = [&](const std::string &name, const Level &level) {
        const std::vector<Problem> problems = checkMap(level, content.textures, content.things, &facts);
        for (const Problem &p : problems)
            say(name + ": ", p);
        if (problems.empty())
            out.lines.push_back(name + ": no problems");
    };
    for (const auto &[name, level] : demo)
        check(name, level);
    if (where == "demo")
        return Error::success();
    for (const std::string &name : facts.maps) {
        Level level;
        if (Error e = loadMap(content.project.mapFile(name), content.textures, level)) {
            out.lines.push_back(name + ": error: " + e.message);
            ++out.errors;
            continue;
        }
        check(name, level);
    }
    return Error::success();
}

} // namespace reluva::strata

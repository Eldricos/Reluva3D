// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How things move: sliding along walls, stepping up, falling, and what
// the player sets off by crossing a wall.

#include "engines/strata/game/world.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata {

namespace {

bool blocksThings(const ThingDef &d, const Actor &a) {
    return (d.flags & defflag::kSolid) && !(a.flags & (actorflag::kCorpse | actorflag::kRemoved));
}

} // namespace

void World::heightsAt(const Actor &a, Vec2 pos, float &floorZ, float &ceilZ) const {
    const int s = _level.sectorAt(pos, a.sector);
    if (s == kNone) {
        floorZ = a.floorZ;
        ceilZ = a.ceilZ;
        return;
    }
    floorZ = _level.sectors[size_t(s)].floorZ;
    ceilZ = _level.sectors[size_t(s)].ceilZ;
    // Standing over an edge, the highest floor holds it up and the lowest ceiling stops it.
    const float radius = _catalog[a.def].radius;
    std::vector<int> near;
    _level.wallsNear(pos, radius, near);
    for (int wi : near) {
        const Wall &w = _level.walls[size_t(wi)];
        if (!w.twoSided() || distanceToSegment(pos, _level.start(w), _level.end(w)) >= radius)
            continue;
        for (int side : {w.front, w.back}) {
            floorZ = std::max(floorZ, _level.sectors[size_t(side)].floorZ);
            ceilZ = std::min(ceilZ, _level.sectors[size_t(side)].ceilZ);
        }
    }
}

bool World::wallBlocks(const Actor &a, const Wall &w, bool monster) const {
    if (!w.twoSided() || (w.flags & wallflag::kImpassable) || w.health > 0)
        return true;
    const ThingDef &d = _catalog[a.def];
    // Not only walking: a monster knocked back by a blast, or its corpse, is held too.
    if ((w.flags & wallflag::kBlockMonsters) && d.kind == ThingKind::kMonster)
        return true;
    const Sector &f = _level.sectors[size_t(w.front)];
    const Sector &b = _level.sectors[size_t(w.back)];
    const float bottom = std::max(f.floorZ, b.floorZ);
    const float top = std::min(f.ceilZ, b.ceilZ);
    const float height = heightOf(a);
    if (top - bottom < height || top < a.z + height)
        return true;
    const bool flying = (d.flags & defflag::kFlying) && !(a.flags & actorflag::kCorpse) && a.def != _defPlayer;
    if (bottom > a.z + (flying ? 0 : rules::kStepHeight))
        return true;
    // Walking monsters don't step off a ledge they couldn't climb back.
    if (monster && !flying && (a.flags & actorflag::kOnFloor) &&
        a.z - std::min(f.floorZ, b.floorZ) > rules::kStepHeight)
        return true;
    return false;
}

bool World::positionFits(int actor, Vec2 pos, float &floorZ, float &ceilZ, bool monster) const {
    const Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    if (_level.sectorAt(pos, a.sector) == kNone)
        return false;
    std::vector<int> near;
    _level.wallsNear(pos, d.radius, near);
    for (int wi : near) {
        const Wall &w = _level.walls[size_t(wi)];
        if (distanceToSegment(pos, _level.start(w), _level.end(w)) < d.radius - 0.01f && wallBlocks(a, w, monster))
            return false;
    }
    heightsAt(a, pos, floorZ, ceilZ);
    if (ceilZ - floorZ < heightOf(a))
        return false;
    if (monster) {
        for (size_t i = 0; i < _actors.size(); ++i) {
            const Actor &o = _actors[i];
            if (int(i) == actor || !blocksThings(_catalog[o.def], o))
                continue;
            const float reach = d.radius + _catalog[o.def].radius;
            const float now = length(o.pos - a.pos);
            const float then = length(o.pos - pos);
            if (then < reach && then < now)
                return false;
        }
    }
    return true;
}

bool World::tryMove(int actor, Vec2 to, bool monster) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    const Vec2 from = a.pos;
    Vec2 p = to;

    // Slides along whatever blocks: each wall too near pushes the place out to the radius.
    for (int pass = 0; pass < 4; ++pass) {
        _level.wallsNear(p, d.radius + 1, _near);
        bool pushed = false;
        for (int wi : _near) {
            const Wall &w = _level.walls[size_t(wi)];
            const Vec2 s = _level.start(w);
            const Vec2 e = _level.end(w);
            const Vec2 c = closestOnSegment(p, s, e);
            const Vec2 away = p - c;
            const float dist = length(away);
            if (dist >= d.radius || !wallBlocks(a, w, monster))
                continue;
            Vec2 n;
            if (dist > 1e-4f) {
                n = away * (1 / dist);
            } else {
                // Right on the wall: back the way it came.
                const Vec2 along = normalized(e - s);
                n = Vec2{-along.y, along.x};
                if (dot(n, from - s) < 0)
                    n = n * -1;
            }
            p = c + n * (d.radius + 0.001f);
            pushed = true;
        }
        if (!pushed)
            break;
    }
    if (!monster)
        for (size_t i = 0; i < _actors.size(); ++i) {
            const Actor &o = _actors[i];
            if (int(i) == actor || !blocksThings(_catalog[o.def], o))
                continue;
            const float reach = d.radius + _catalog[o.def].radius;
            const Vec2 off = p - o.pos;
            const float dist = length(off);
            if (dist < reach && dist < length(from - o.pos) + 0.01f)
                p = o.pos + (dist > 1e-4f ? off * (1 / dist) : Vec2{1, 0}) * reach;
        }

    float floorZ = 0;
    float ceilZ = 0;
    if (!positionFits(actor, p, floorZ, ceilZ, monster))
        return false;
    const bool flying = (d.flags & defflag::kFlying) && !isPlayer(actor);
    if (floorZ > a.z + (flying ? 0 : rules::kStepHeight) + 0.01f)
        return false;
    if (ceilZ < a.z + heightOf(a) - 0.01f && floorZ <= a.z)
        return false;

    if (isPlayer(actor) || monster) {
        const int teleports = _teleports;
        crossWalls(actor, from, p);
        if (_teleports != teleports)
            return true;
    }
    a.pos = p;
    a.floorZ = floorZ;
    a.ceilZ = ceilZ;
    const int sector = _level.sectorAt(p, a.sector);
    if (sector != a.sector) {
        a.sector = sector;
        if (isPlayer(actor))
            enterSector(actor, sector);
    }
    // A step up: the feet go up at once, the player's eye eases after them.
    if ((a.flags & actorflag::kOnFloor) && floorZ > a.z) {
        if (isPlayer(actor))
            _players[size_t(actor)].viewHeight -= floorZ - a.z;
        a.z = floorZ;
    }
    return length(p - from) > 1e-3f || length(to - from) < 1e-3f;
}

void World::moveActor(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    const float speed = length(a.vel);
    if (speed < 0.01f) {
        a.vel = {};
        return;
    }
    if (actor == 0 && noclip) {
        a.pos += a.vel;
        const int s = _level.sectorAt(a.pos, a.sector);
        if (s != kNone) {
            a.sector = s;
            a.floorZ = _level.sectors[size_t(s)].floorZ;
            a.ceilZ = _level.sectors[size_t(s)].ceilZ;
        }
    } else {
        const int steps = std::max(1, int(std::ceil(speed / (d.radius * 0.5f))));
        const Vec2 step = a.vel * (1.0f / float(steps));
        for (int i = 0; i < steps; ++i) {
            const Vec2 before = a.pos;
            const int teleports = _teleports;
            if (!tryMove(actor, a.pos + step, false)) {
                a.vel = {};
                break;
            }
            if (_teleports != teleports)
                break;
            // Slid: keep only the speed along the wall.
            const Vec2 moved = a.pos - before;
            if (length(moved) < length(step) * 0.999f && length(step) > 0) {
                const Vec2 dir = length(moved) > 1e-4f ? normalized(moved) : Vec2{};
                a.vel = dir * dot(a.vel, dir);
                break;
            }
        }
    }
    const bool grounded = (a.flags & actorflag::kOnFloor) || ((d.flags & defflag::kFlying) && !isPlayer(actor)) ||
                          (actor == 0 && noclip) ||
                          (isPlayer(actor) && (_players[size_t(actor)].climbing || _players[size_t(actor)].swimming));
    a.vel = a.vel * (grounded ? rules::kFriction : 0.99f);
    if (!isPlayer(actor) && grounded && (a.flags & actorflag::kCorpse))
        a.vel = a.vel * 0.85f;
}

void World::crossWalls(int actor, Vec2 from, Vec2 to) {
    _level.wallsAlong(from, to, _near);
    // A copy: activating may start movers, which don't change walls, but keep it simple to reason about.
    const std::vector<int> walls = _near;
    for (int wi : walls) {
        const Wall &w = _level.walls[size_t(wi)];
        const Special &sp = w.special;
        if (!sp || (sp.trigger != Trigger::kWalkOnce && sp.trigger != Trigger::kWalkRepeat))
            continue;
        const Vec2 s = _level.start(w);
        const Vec2 e = _level.end(w);
        if (!segmentsCross(from, to, s, e))
            continue;
        // Which side it came from: the front is on the left, looking from start to end.
        const int side = cross(e - s, from - s) > 0 ? w.front : w.back;
        if (!isPlayer(actor) && !monstersCan(sp, sp.trigger))
            continue;
        activate(wi, actor, sp.trigger, side);
    }
}

void World::carryOnFloors() {
    for (size_t i = 0; i < _actors.size(); ++i) {
        Actor &a = _actors[i];
        if ((a.flags & actorflag::kRemoved) || a.sector == kNone || !(a.flags & actorflag::kOnFloor))
            continue;
        const Sector &sec = _level.sectors[size_t(a.sector)];
        const ThingDef &d = _catalog[a.def];
        if (!(sec.flags & sectorflag::kCarry) || (d.flags & (defflag::kFixed | defflag::kHanging)) ||
            a.z > a.floorZ + 0.01f || (int(i) == 0 && noclip))
            continue;
        if ((d.flags & defflag::kFlying) && !(a.flags & actorflag::kCorpse) && !isPlayer(int(i)))
            continue;
        // Texels a second, which are map units; in steps of half a radius at most, so as not to pass through walls.
        const Vec2 by = sec.floorScroll * (1.0f / float(kTicRate));
        const float len = length(by);
        if (len < 1e-4f)
            continue;
        const int steps = std::max(1, int(std::ceil(len / std::max(1.0f, d.radius * 0.5f))));
        for (int s = 0; s < steps; ++s)
            if (!tryMove(int(i), a.pos + by * (1.0f / float(steps)), false))
                break;
    }
}

int World::ladderAt(const Actor &p, Vec2 forward, float &top, Vec2 &away) const {
    const float reach = _catalog[p.def].radius + rules::kLadderReach;
    std::vector<int> near;
    _level.wallsNear(p.pos, reach, near);
    for (int wi : near) {
        const Wall &w = _level.walls[size_t(wi)];
        if (!(w.flags & wallflag::kLadder))
            continue;
        const Vec2 s = _level.start(w);
        const Vec2 e = _level.end(w);
        if (distanceToSegment(p.pos, s, e) >= reach)
            continue;
        // The front is on the left, looking from its start to its end.
        const Vec2 along = normalized(e - s);
        const Vec2 toFront{-along.y, along.x};
        const bool onFront = cross(e - s, p.pos - s) > 0;
        bool fromFront = true;
        if (w.twoSided()) {
            const float frontFloor = _level.sectors[size_t(w.front)].floorZ;
            const float backFloor = _level.sectors[size_t(w.back)].floorZ;
            if (frontFloor == backFloor)
                continue;
            fromFront = frontFloor < backFloor;
            top = std::max(frontFloor, backFloor);
        } else {
            top = _level.sectors[size_t(w.front)].ceilZ;
        }
        if (onFront != fromFront || p.z >= top)
            continue;
        away = fromFront ? toFront : toFront * -1;
        // Facing it, give or take 60 degrees: a ladder beside or behind isn't held.
        if (dot(forward, away) > -0.5f)
            continue;
        return wi;
    }
    return kNone;
}

void World::zMovement(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    // A hanging thing keeps to its ceiling, however it moves, until it's dead and falls.
    if ((d.flags & defflag::kHanging) && !(a.flags & actorflag::kCorpse) && !isPlayer(actor)) {
        a.z = std::max(a.floorZ, a.ceilZ - d.height);
        a.velZ = 0;
        return;
    }
    const bool flying = (d.flags & defflag::kFlying) && !(a.flags & actorflag::kCorpse) && !isPlayer(actor);
    // A player on a ladder is held where they climb to: the climb sets velZ, which gravity leaves alone.
    const bool climbing = isPlayer(actor) && _players[size_t(actor)].climbing;
    const bool swimming = isPlayer(actor) && _players[size_t(actor)].swimming;
    if (climbing) {
        a.flags &= ~actorflag::kOnFloor;
    } else if (swimming) {
        // The water holds a swimmer up, nearly: one doing nothing sinks slowly.
        if (a.z > a.floorZ || a.velZ > 0) {
            a.flags &= ~actorflag::kOnFloor;
            a.velZ -= rules::kWaterSink;
        }
    } else if (!flying) {
        if (a.z > a.floorZ || a.velZ > 0) {
            a.flags &= ~actorflag::kOnFloor;
            a.velZ -= rules::kGravity;
        }
    } else if (a.target != kNone && d.kind == ThingKind::kMonster) {
        // A flyer keeps to its target's height, give or take, but rises over a floor ahead higher than it is.
        const Actor &t = _actors[size_t(a.target)];
        float want = t.z + _catalog[t.def].height * 0.5f - d.height * 0.5f;
        bool near = length(t.pos - a.pos) < 1024;
        if (a.moveDir < 8) {
            float aheadFloor = 0;
            float aheadCeil = 0;
            heightsAt(a, a.pos + direction(float(a.moveDir) * kPi / 4) * (d.radius + d.speed * 4), aheadFloor,
                      aheadCeil);
            if (aheadFloor > a.z && aheadFloor + 8 + d.height <= aheadCeil) {
                want = std::max(want, aheadFloor + 8);
                near = true;
            }
        }
        const float dz = want - a.z;
        if (near && std::fabs(dz) > 4)
            a.velZ = std::clamp(dz * 0.05f, -d.speed, d.speed);
        else
            a.velZ *= 0.9f;
    }
    a.z += a.velZ;
    if (a.z <= a.floorZ) {
        if (isPlayer(actor) && a.velZ < -6) {
            _players[size_t(actor)].viewHeight += a.velZ * 1.2f;
            sound(Sound::kOof, actor);
        }
        a.z = a.floorZ;
        if (a.velZ < 0)
            a.velZ = 0;
        a.flags |= actorflag::kOnFloor;
    } else if (!flying) {
        a.flags &= ~actorflag::kOnFloor;
    }
    const float height = heightOf(a);
    if (a.z + height > a.ceilZ) {
        a.z = std::max(a.floorZ, a.ceilZ - height);
        if (a.velZ > 0)
            a.velZ = 0;
    }
}

bool World::tryWalk(int actor) {
    Actor &a = _actors[size_t(actor)];
    if (a.moveDir >= 8 || a.target == kNone)
        return false;
    const ThingDef &d = _catalog[a.def];
    if (!(a.flags & actorflag::kOnFloor) && !(d.flags & defflag::kFlying))
        return false;
    const float speed = d.speed * (_skill >= kRelentless ? 1.3f : 1.0f);
    const Vec2 step = direction(float(a.moveDir) * kPi / 4) * speed;
    if (tryMove(actor, a.pos + step, true))
        return true;
    // A flyer under a floor it has room to rise above keeps on its way while it rises (zMovement).
    if (d.flags & defflag::kFlying) {
        float floorZ = 0;
        float ceilZ = 0;
        heightsAt(a, a.pos + direction(float(a.moveDir) * kPi / 4) * (d.radius + d.speed * 4), floorZ, ceilZ);
        if (floorZ > a.z && floorZ + 8 + d.height <= ceilZ && a.z + d.height < a.ceilZ)
            return false;
    }
    tryOpenDoor(actor);
    a.moveCount = 0;
    newChaseDir(actor);
    return false;
}

} // namespace reluva::strata

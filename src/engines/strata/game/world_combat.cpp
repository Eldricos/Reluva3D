// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Monsters' minds, and everything that hurts: sight, shots, projectiles,
// explosions.

#include "engines/strata/game/world.h"

#include "common/random.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <functional>
#include <queue>
#include <array>
#include <cmath>
#include <utility>

namespace reluva::strata {

namespace {

bool alive(const ThingDef &d, const Actor &a) {
    return (d.flags & defflag::kShootable) && !(a.flags & (actorflag::kCorpse | actorflag::kRemoved)) && a.health > 0;
}

bool isShot(Trigger t) {
    return t == Trigger::kShoot || t == Trigger::kShootRepeat;
}

} // namespace

bool World::lookForPlayer(int actor, bool allAround) {
    Actor &a = _actors[size_t(actor)];
    // The nearest player it sees: the first of the nearest, so the same each time.
    int found = kNone;
    float nearest = 0;
    for (int i = 0; i < players(); ++i) {
        const Actor &p = _actors[size_t(i)];
        if (p.health <= 0 || !sight(a, p))
            continue;
        const float distance = length(p.pos - a.pos);
        if (!allAround) {
            const float off = std::fabs(wrapAngle(angleOf(p.pos - a.pos) - a.angle));
            if (off > kPi / 2 && distance > rules::kMeleeRange)
                continue;
        }
        if (found == kNone || distance < nearest) {
            found = i;
            nearest = distance;
        }
    }
    if (found == kNone)
        return false;
    a.target = found;
    return true;
}

int World::nearestPlayer(int actor) const {
    const Actor &a = _actors[size_t(actor)];
    int found = kNone;
    float nearest = 0;
    for (int i = 0; i < players(); ++i) {
        const Actor &p = _actors[size_t(i)];
        const float distance = length(p.pos - a.pos);
        if (p.health > 0 && (found == kNone || distance < nearest)) {
            found = i;
            nearest = distance;
        }
    }
    return found;
}

void World::faceTarget(int actor) {
    Actor &a = _actors[size_t(actor)];
    if (a.target == kNone)
        return;
    const Actor &t = _actors[size_t(a.target)];
    a.angle = angleOf(t.pos - a.pos);
    if (shadowy(a.target)) {
        const float off = random::between(_rng, -0.25f, 0.25f);
        a.angle += off;
    }
}

bool World::placeTaken(int def, Vec2 pos) const {
    const float r = _catalog[def].radius;
    for (const Actor &a : _actors)
        if (!(a.flags & (actorflag::kRemoved | actorflag::kCorpse)) && (_catalog[a.def].flags & defflag::kSolid) &&
            length(a.pos - pos) < r + _catalog[a.def].radius)
            return true;
    return false;
}

bool World::shadowy(int actor) const {
    if (isPlayer(actor) && _players[size_t(actor)].cloakTics > 0)
        return true;
    return (_catalog[_actors[size_t(actor)].def].flags & defflag::kShadow) != 0;
}

bool World::checkMeleeRange(int actor) const {
    const Actor &a = _actors[size_t(actor)];
    if (a.target == kNone)
        return false;
    const Actor &t = _actors[size_t(a.target)];
    const float reach = rules::kMeleeRange - 20 + _catalog[t.def].radius;
    if (length(t.pos - a.pos) >= reach || std::fabs(t.z - a.z) > 48)
        return false;
    return sight(a, t);
}

bool World::checkMissileRange(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    const Actor &t = _actors[size_t(a.target)];
    if (!sight(a, t))
        return false;
    if (a.flags & actorflag::kJustHit) {
        a.flags &= ~actorflag::kJustHit;
        return true;
    }
    if (a.reaction > 0)
        return false;
    // The nearer, the likelier: a monster without claws shoots from nearer still.
    float distance = length(t.pos - a.pos) - 64;
    if (d.melee < 0)
        distance -= 128;
    distance = std::clamp(distance * 0.25f, 0.0f, d.flags & defflag::kBoss ? 120.0f : 200.0f);
    return float(random::below(_rng, 256)) >= distance;
}

void World::guard(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    const bool lost = a.target == kNone || !alive(_catalog[_actors[size_t(a.target)].def], _actors[size_t(a.target)]) ||
                      !sight(a, _actors[size_t(a.target)]);
    if (lost) {
        a.target = kNone;
        if (!lookForPlayer(actor, true))
            return;
        cry(d.sightSound, actor);
    }
    // It turns at a steady rate, so a player can get by one that's turned away.
    const float want = wrapAngle(angleOf(_actors[size_t(a.target)].pos - a.pos) - a.angle);
    a.angle = wrapAngle(a.angle + std::clamp(want, -rules::kTurretTurn, rules::kTurretTurn));
    if (std::fabs(want) <= rules::kTurretTurn && d.missile >= 0 && checkMissileRange(actor))
        setState(actor, d.missile);
}

void World::drip(int actor) {
    const Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    const int def = _catalog.find(d.projectile);
    if (def < 0)
        return;
    for (int i = 0; i < players(); ++i) {
        const Actor &p = _actors[size_t(i)];
        if (p.health <= 0 || length(p.pos - a.pos) > rules::kDripReach || p.z >= a.z || !sight(a, p))
            continue;
        const ThingDef &dd = _catalog[def];
        const int k = spawn(def, a.pos, a.z - dd.height, 0);
        Actor &drop = _actors[size_t(k)];
        // Owned by nothing: what it hurts turns on no one, as a damaging floor's hurt does.
        drop.velZ = -dd.speed;
        drop.flags &= ~actorflag::kOnFloor;
        soundAt(Sound::kSplash, a.pos);
        setState(actor, d.missile);
        return;
    }
}

void World::chase(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    if (a.moveDir < 8) {
        const float want = float(a.moveDir) * kPi / 4;
        a.angle = wrapAngle(a.angle + std::clamp(wrapAngle(want - a.angle), -kPi / 4, kPi / 4));
    }
    const bool lost = a.target == kNone || !alive(_catalog[_actors[size_t(a.target)].def], _actors[size_t(a.target)]);
    if (lost) {
        a.target = kNone;
        if (!lookForPlayer(actor, true))
            setState(actor, d.spawn);
        return;
    }
    // Going to a noise: there, or seeing what it's after, it's after that.
    if (a.hearing && (sight(a, _actors[size_t(a.target)]) || length(a.heard - a.pos) < d.radius + 32))
        a.hearing = false;
    // Gone after a monster that hurt it: back to a player once it's had its revenge, or tired of it.
    if (!isPlayer(a.target) && a.threshold == 0 && lookForPlayer(actor, true))
        return;
    if (a.flags & actorflag::kJustAttacked) {
        a.flags &= ~actorflag::kJustAttacked;
        if (_skill < kRelentless) {
            newChaseDir(actor);
            return;
        }
    }
    if (d.melee >= 0 && checkMeleeRange(actor)) {
        setState(actor, d.melee);
        return;
    }
    if (d.missile >= 0 && checkMissileRange(actor)) {
        setState(actor, d.missile);
        return;
    }
    if (--a.moveCount < 0 || a.moveDir >= 8)
        newChaseDir(actor);
    if (random::below(_rng, 256) < 3)
        cry(d.activeSound, actor);
}

void World::newChaseDir(int actor) {
    Actor &a = _actors[size_t(actor)];
    if (a.target == kNone) {
        a.moveDir = 8;
        return;
    }
    const ThingDef &d = _catalog[a.def];
    // Through the openings towards a target in another sector, rather than straight at it through walls.
    const Actor &t = _actors[size_t(a.target)];
    Vec2 goal = a.hearing ? a.heard : t.pos;
    const int goalSector = a.hearing ? _level.sectorAt(a.heard, a.sector) : t.sector;
    if (a.sector != kNone && goalSector != kNone && a.sector != goalSector)
        if (const int wi = nextOpening(a.sector, goalSector, (d.flags & defflag::kFlying) != 0); wi != kNone)
            goal = throughOpening(wi, a.sector, a.pos, d.radius);
    const float want = angleOf(goal - a.pos);
    // The eight ways, the nearest the target's first, shaken up a little so monsters don't march in step.
    std::array<std::pair<float, int>, 8> ways;
    for (int k = 0; k < 8; ++k) {
        const float jitter = random::between(_rng, 0.0f, 0.7f);
        ways[size_t(k)] = {std::fabs(wrapAngle(float(k) * kPi / 4 - want)) + jitter, k};
    }
    std::stable_sort(ways.begin(), ways.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
    const int back = a.moveDir < 8 ? (a.moveDir + 4) % 8 : -1;
    const float probe = std::max(d.radius, d.speed * 6);
    auto fits = [&](int k) {
        float floorZ = 0;
        float ceilZ = 0;
        const Vec2 to = a.pos + direction(float(k) * kPi / 4) * probe;
        const bool flying = d.flags & defflag::kFlying;
        return positionFits(actor, to, floorZ, ceilZ, true) && (flying || floorZ <= a.z + rules::kStepHeight) &&
               ceilZ >= a.z + d.height;
    };
    for (const auto &way : ways)
        if (way.second != back && fits(way.second)) {
            a.moveDir = way.second;
            a.moveCount = int(random::below(_rng, 16));
            return;
        }
    a.moveDir = back >= 0 && fits(back) ? back : 8;
    a.moveCount = int(random::below(_rng, 16));
}

int World::nextOpening(int from, int to, bool flying) {
    auto [it, made] = _routes.try_emplace({to, flying});
    std::vector<int> &next = it->second;
    if (made) {
        // Outward from the target, the fewest openings first, in the order the sectors list their walls: one
        // search serves every monster after a target in that sector.
        next.assign(_level.sectors.size(), kNone);
        std::vector<char> reached(_level.sectors.size(), 0);
        std::vector<int> queue{to};
        reached[size_t(to)] = 1;
        for (size_t head = 0; head < queue.size(); ++head) {
            const int s = queue[head];
            for (int wi : _level.sectors[size_t(s)].walls) {
                const Wall &w = _level.walls[size_t(wi)];
                if (!w.twoSided())
                    continue;
                const int n = w.other(s);
                if (reached[size_t(n)] || !routePasses(w, n, flying))
                    continue;
                reached[size_t(n)] = 1;
                next[size_t(n)] = wi;
                queue.push_back(n);
            }
        }
    }
    return next[size_t(from)];
}

Vec2 World::throughOpening(int wall, int from, Vec2 pos, float radius) const {
    const Wall &w = _level.walls[size_t(wall)];
    const Vec2 s = _level.start(w);
    const Vec2 e = _level.end(w);
    const float len = length(e - s);
    if (len < 1e-3f)
        return s;
    const Vec2 along = (e - s) * (1 / len);
    // The nearest point of the opening, kept a radius in from its ends so the monster fits through.
    const float inset = std::min(radius, len * 0.5f);
    const float t = std::clamp(dot(pos - s, along), inset, len - inset);
    // The front is on the left, going from start to end.
    const Vec2 left{-along.y, along.x};
    const Vec2 into = w.other(from) == w.front ? left : left * -1.0f;
    return s + along * t + into * (radius + 8);
}

void World::noiseAlert(int emitter, float reach) {
    const Actor &e = _actors[size_t(emitter)];
    if (e.sector == kNone)
        return;
    // The nearest way first, each sector's distance by the middles of the openings passed through.
    const size_t n = _level.sectors.size();
    std::vector<float> far(n, reach + 1);
    std::vector<Vec2> entered(n);
    std::vector<char> done(n, 0);
    using Way = std::pair<float, int>;
    std::priority_queue<Way, std::vector<Way>, std::greater<>> ways;
    far[size_t(e.sector)] = 0;
    entered[size_t(e.sector)] = e.pos;
    ways.emplace(0.0f, e.sector);
    while (!ways.empty()) {
        const int s = ways.top().second;
        ways.pop();
        if (done[size_t(s)])
            continue;
        done[size_t(s)] = 1;
        _noise[size_t(s)] = int(_time + 1);
        _noiseFrom[size_t(s)] = e.pos;
        _noiseBy[size_t(s)] = isPlayer(emitter) ? emitter : 0;
        for (int wi : _level.sectors[size_t(s)].walls) {
            const Wall &w = _level.walls[size_t(wi)];
            if (!w.twoSided() || (w.flags & wallflag::kBlockSound))
                continue;
            const int other = w.other(s);
            const Sector &a = _level.sectors[size_t(w.front)];
            const Sector &b = _level.sectors[size_t(w.back)];
            if (std::min(a.ceilZ, b.ceilZ) - std::max(a.floorZ, b.floorZ) <= 0 || done[size_t(other)])
                continue;
            const Vec2 mid = (_level.start(w) + _level.end(w)) * 0.5f;
            const float d = far[size_t(s)] + length(mid - entered[size_t(s)]);
            if (d <= reach && d < far[size_t(other)]) {
                far[size_t(other)] = d;
                entered[size_t(other)] = mid;
                ways.emplace(d, other);
            }
        }
    }
}

bool World::sightLine(Vec2 a, float za, Vec2 b, float zb) const {
    const float len = length(b - a);
    if (len < 1)
        return true;
    const Vec2 dir = (b - a) * (1 / len);
    _level.wallsAlong(a, b, _scratch);
    for (int wi : _scratch) {
        const Wall &w = _level.walls[size_t(wi)];
        float t = 0;
        float u = 0;
        if (!raySegment(a, dir, _level.start(w), _level.end(w), t, u) || t <= 0 || t >= len)
            continue;
        // A wall that breaks hides what's beyond it until it does, unless it's see-through: a window's glass.
        if (!w.twoSided() || (w.health > 0 && !(w.flags & wallflag::kTranslucent)))
            return false;
        const Sector &f = _level.sectors[size_t(w.front)];
        const Sector &k = _level.sectors[size_t(w.back)];
        const float z = za + (zb - za) * t / len;
        if (z < std::max(f.floorZ, k.floorZ) || z > std::min(f.ceilZ, k.ceilZ))
            return false;
    }
    return true;
}

bool World::sight(const Actor &from, const Actor &to) const {
    const float eye = from.z + heightOf(from) * 0.75f;
    const float h = heightOf(to);
    return sightLine(from.pos, eye, to.pos, to.z + h * 0.5f) || sightLine(from.pos, eye, to.pos, to.z + h * 0.9f);
}

World::Trace World::trace(int shooter, Vec2 from, float z, float angle, float slope, float range) const {
    Trace r;
    const Vec2 dir = direction(angle);
    const Vec2 to = from + dir * range;

    float actorT = range;
    int hitActor = kNone;
    for (size_t i = 0; i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        const ThingDef &d = _catalog[a.def];
        if (int(i) == shooter || !alive(d, a))
            continue;
        const Vec2 c = a.pos - from;
        const float along = dot(c, dir);
        const float perp2 = dot(c, c) - along * along;
        if (along <= 0 || perp2 > d.radius * d.radius)
            continue;
        const float t = std::max(0.0f, along - std::sqrt(d.radius * d.radius - perp2));
        const float zt = z + slope * t;
        if (t >= actorT || zt < a.z || zt > a.z + heightOf(a))
            continue;
        actorT = t;
        hitActor = int(i);
    }

    std::vector<std::pair<float, int>> crossings;
    _level.wallsAlong(from, to, _scratch);
    for (int wi : _scratch) {
        const Wall &w = _level.walls[size_t(wi)];
        float t = 0;
        float u = 0;
        if (raySegment(from, dir, _level.start(w), _level.end(w), t, u) && t > 0 && t <= range)
            crossings.emplace_back(t, wi);
    }
    std::stable_sort(crossings.begin(), crossings.end(),
                     [](const auto &x, const auto &y) { return x.first < y.first; });

    int sector = shooter != kNone ? _actors[size_t(shooter)].sector : _level.sectorAt(from);
    if (sector == kNone)
        sector = _level.sectorAt(from);
    if (sector == kNone) {
        r.sky = true;
        return r;
    }
    // Whether the shot leaves sector `s`'s floor or ceiling before `t`: if so it ends there.
    auto plane = [&](int s, float t) {
        const Sector &sec = _level.sectors[size_t(s)];
        const float zt = z + slope * t;
        float tp = -1;
        if (zt < sec.floorZ && slope < 0)
            tp = (sec.floorZ - z) / slope;
        else if (zt > sec.ceilZ && slope > 0)
            tp = (sec.ceilZ - z) / slope;
        if (tp < 0)
            return false;
        r.distance = tp;
        r.pos = from + dir * std::max(0.0f, tp - 2);
        r.z = z + slope * tp;
        r.sky = zt > sec.ceilZ && sec.ceilTex == _textures.sky();
        return true;
    };
    for (const auto &[t, wi] : crossings) {
        if (t > actorT)
            break;
        if (plane(sector, t))
            return r;
        const Wall &w = _level.walls[size_t(wi)];
        if (isShot(w.special.trigger) && r.shootWall == kNone) {
            r.shootWall = wi;
            r.shootSide = sector;
        }
        const float zt = z + slope * t;
        const Sector &here = _level.sectors[size_t(sector)];
        bool blocked = !w.twoSided();
        int other = kNone;
        if (!blocked) {
            other = w.other(sector);
            const Sector &f = _level.sectors[size_t(w.front)];
            const Sector &b = _level.sectors[size_t(w.back)];
            blocked = zt < std::max(f.floorZ, b.floorZ) || zt > std::min(f.ceilZ, b.ceilZ) || w.health > 0;
        }
        if (blocked) {
            r.wall = wi;
            r.wallFrom = sector;
            r.wallAt = from + dir * t;
            r.distance = t;
            r.pos = from + dir * std::max(0.0f, t - 4);
            r.z = zt;
            // Above a lower ceiling where both sides are open to the sky: into the sky.
            r.sky = other != kNone && here.ceilTex == _textures.sky() &&
                    _level.sectors[size_t(other)].ceilTex == _textures.sky() &&
                    zt > _level.sectors[size_t(other)].ceilZ;
            return r;
        }
        sector = other;
    }
    if (plane(sector, actorT))
        return r;
    if (hitActor != kNone) {
        r.actor = hitActor;
        r.distance = actorT;
        r.pos = from + dir * actorT;
        r.z = z + slope * actorT;
        return r;
    }
    r.distance = range;
    r.pos = to;
    r.sky = true;
    return r;
}

float World::aimSlope(int shooter, float angle, float range, int &victim) const {
    victim = kNone;
    const Actor &s = _actors[size_t(shooter)];
    const float eye = isPlayer(shooter) ? shotZ(s) : s.z + _catalog[s.def].height * 0.6f;
    // Players together aim past each other.
    const bool together = isPlayer(shooter) && _rules.mode == PlayMode::kCoop;
    for (float off : {0.0f, 0.08f, -0.08f}) {
        const Vec2 dir = direction(angle + off);
        float best = range;
        int found = kNone;
        for (size_t i = 0; i < _actors.size(); ++i) {
            const Actor &a = _actors[i];
            const ThingDef &d = _catalog[a.def];
            // Aim finds what to fight: a character shot is shot on purpose.
            if (int(i) == shooter || !alive(d, a) || d.kind == ThingKind::kCharacter || (together && isPlayer(int(i))))
                continue;
            const Vec2 c = a.pos - s.pos;
            const float along = dot(c, dir);
            if (along <= 0 || along > best || std::fabs(cross(dir, c)) > d.radius || !sight(s, a))
                continue;
            best = along;
            found = int(i);
        }
        if (found != kNone) {
            victim = found;
            const Actor &a = _actors[size_t(found)];
            return std::clamp((a.z + heightOf(a) * 0.5f - eye) / std::max(best, 1.0f), -1.2f, 1.2f);
        }
    }
    return 0;
}

void World::hitscan(int shooter, float angle, float slope, float range, int amount) {
    const Actor &s = _actors[size_t(shooter)];
    const float z = isPlayer(shooter) ? shotZ(s) : s.z + _catalog[s.def].height * 0.6f;
    const Trace t = trace(shooter, s.pos, z, angle, slope, range);
    if (isPlayer(shooter) && t.shootWall != kNone)
        activate(t.shootWall, shooter, Trigger::kShoot, t.shootSide);
    if (t.actor != kNone) {
        const bool bleeds = !(_catalog[_actors[size_t(t.actor)].def].flags & defflag::kNoBlood);
        damage(t.actor, shooter, shooter, amount);
        spawn(bleeds ? _defBlood : _defPuff, t.pos, t.z - 2, 0);
    } else if (!t.sky && t.distance < range) {
        spawn(_defPuff, t.pos, t.z - 2, 0);
        // A punch leaves no hole.
        if (t.wall != kNone && range > rules::kMeleeRange)
            mark(t.wall, t.wallFrom, t.wallAt, t.z, WallMark::kHole, rules::kHoleRadius);
        if (t.wall != kNone)
            damageWall(t.wall, amount);
    }
}

void World::damageWall(int wall, int amount) {
    Wall &w = _level.walls[size_t(wall)];
    if (w.health <= 0 || amount <= 0)
        return;
    w.health = std::max(0, w.health - amount);
    if (w.health > 0)
        return;
    // Broken: open, its middles what it breaks into, and sound passing through it now.
    w.frontSide.middle = w.brokenTex;
    w.backSide.middle = w.brokenTex;
    w.flags &= ~wallflag::kBlockSound;
    soundAt(Sound::kBreak, wallMiddle(wall));
}

Vec2 World::wallMiddle(int wall) const {
    const Wall &w = _level.walls[size_t(wall)];
    return (_level.start(w) + _level.end(w)) * 0.5f;
}

void World::mark(int wall, int from, Vec2 at, float z, WallMark::Kind kind, float radius) {
    const Wall &w = _level.walls[size_t(wall)];
    const Vec2 a = _level.start(w);
    const Vec2 b = _level.end(w);
    const float len = length(b - a);
    if (len <= 0 || from == kNone)
        return;
    WallMark m;
    m.wall = wall;
    m.back = w.twoSided() && from == w.back;
    m.kind = kind;
    m.radius = radius;
    m.along = std::clamp(dot(at - a, b - a) / len, 0.0f, len);
    if (!w.twoSided()) {
        m.part = WallMark::kMiddle;
        m.height = z - _level.sectors[size_t(w.front)].floorZ;
    } else {
        const Sector &here = _level.sectors[size_t(from)];
        const Sector &there = _level.sectors[size_t(w.other(from))];
        const float low = std::max(here.floorZ, there.floorZ);
        const float high = std::min(here.ceilZ, there.ceilZ);
        // Only a part on this side: a step up from here, or a lower ceiling beyond.
        if (there.floorZ > here.floorZ && z < low + radius) {
            m.part = WallMark::kLower;
            m.height = z - low;
        } else if (there.ceilZ < here.ceilZ && z > high - radius) {
            m.part = WallMark::kUpper;
            m.height = z - high;
        } else {
            return;
        }
    }
    // A seed no two marks share for a long while, whose bits all change from one to the next.
    m.seed = (_markCount++ + 1) * 2654435761u;
    if (_marks.size() >= size_t(rules::kMarksMost))
        _marks.erase(_marks.begin());
    _marks.push_back(m);
}

void World::scorch(Vec2 at, float z, float radius) {
    if (radius <= 0)
        return;
    _level.wallsNear(at, radius, _near);
    const std::vector<int> walls = _near;
    for (const int wi : walls) {
        const Wall &w = _level.walls[size_t(wi)];
        const Vec2 a = _level.start(w);
        const Vec2 b = _level.end(w);
        const float len2 = dot(b - a, b - a);
        if (len2 <= 0)
            continue;
        const Vec2 p = a + (b - a) * std::clamp(dot(at - a, b - a) / len2, 0.0f, 1.0f);
        const float d = length(p - at);
        // The farther the wall, the smaller its scorch, as a sphere's slice would be.
        const float across = std::sqrt(std::max(0.0f, radius * radius - d * d));
        if (across < 4)
            continue;
        const bool front = cross(b - a, at - a) > 0;
        if (!front && !w.twoSided())
            continue;
        // Not through another wall: seen from a unit short of the wall.
        const Vec2 near = d > 1 ? p + (at - p) * (1 / d) : at;
        if (!sightLine(at, z, near, z))
            continue;
        mark(wi, front ? w.front : w.back, p, z, WallMark::kScorch, across);
    }
}

void World::damage(int target, int inflictor, int source, int amount) {
    Actor &t = _actors[size_t(target)];
    const ThingDef &d = _catalog[t.def];
    if (!alive(d, t) || amount <= 0)
        return;
    if (isPlayer(target)) {
        PlayerState &ps = _players[size_t(target)];
        if ((god && target == 0) || ps.shieldTics > 0)
            return;
        if (_skill == kTrainee)
            amount = std::max(1, amount / 2);
        if (ps.armorClass > 0) {
            int saved = ps.armorClass == 1 ? amount / 3 : amount / 2;
            if (ps.armor <= saved) {
                saved = ps.armor;
                ps.armorClass = 0;
            }
            ps.armor -= saved;
            amount -= saved;
        }
        ps.damageFlash = std::min(ps.damageFlash + amount * 2, 90);
        if (source != kNone && source != target) {
            ps.attacker = source;
            ps.hurtAt = _time;
            ps.hurtFrom = _actors[size_t(source)].pos;
        }
    }
    if (inflictor != kNone && inflictor != target && !(d.flags & defflag::kFixed)) {
        const Vec2 push = t.pos - _actors[size_t(inflictor)].pos;
        if (length(push) > 0.01f)
            t.vel += normalized(push) * std::min(float(amount) * 1.1f / d.radius, 10.0f);
    }
    t.health -= amount;
    if (t.health <= 0) {
        kill(target, source);
        return;
    }
    if (isPlayer(target)) {
        sound(Sound::kPlayerPain, target);
        if (d.pain >= 0)
            setState(target, d.pain);
        return;
    }
    // A character hurt flinches every time, and goes back to standing: it fights no one.
    if (d.kind == ThingKind::kCharacter && d.pain >= 0)
        setState(target, d.pain);
    if (d.kind != ThingKind::kMonster)
        return;
    t.flags |= actorflag::kJustHit;
    t.reaction = 0;
    // A monster hurt by another kind turns on it for a while: infighting.
    if (source != kNone && source != target && t.threshold == 0 &&
        (isPlayer(source) || _actors[size_t(source)].def != t.def)) {
        t.target = source;
        t.threshold = isPlayer(source) ? 0 : 2 * kTicRate;
    }
    if (d.pain >= 0 && random::below(_rng, 256) < uint32_t(d.painChance)) {
        setState(target, d.pain);
    } else if (_catalog.states()[size_t(t.state)].act == Act::kLook) {
        if (t.target == kNone) {
            const int nearest = nearestPlayer(target);
            t.target = isPlayer(source) ? source : nearest != kNone ? nearest : 0;
        }
        cry(d.sightSound, target);
        setState(target, d.see);
    }
}

void World::kill(int target, int source) {
    Actor &t = _actors[size_t(target)];
    const ThingDef &d = _catalog[t.def];
    t.flags |= actorflag::kCorpse;
    t.target = source;
    // A kill is the player's who made it; alone, the player's whoever made it.
    if ((d.flags & defflag::kCountKill) && !(t.flags & actorflag::kCountedKill)) {
        t.flags |= actorflag::kCountedKill;
        ++_players[size_t(isPlayer(source) ? source : 0)].kills;
        // Points only for a kill of the player's own, not for one monsters made of each other.
        if (isPlayer(source) && d.points > 0 && !isPlayer(target))
            award(source, d.points);
    }
    if (isPlayer(target)) {
        PlayerState &ps = _players[size_t(target)];
        sound(Sound::kPlayerDeath, target);
        ps.deadTics = 0;
        ps.terminal = 0;
        ps.speaker = kNone;
        if (d.death >= 0)
            setState(target, d.death);
        if (_rules.mode == PlayMode::kSingle)
            return;
        // A death no other player caused is held against the one who died.
        const int by = isPlayer(source) ? source : target;
        ++_players[size_t(by)].frags[size_t(target)];
        if (by != target) {
            tell(by, "You fragged " + nameOf(target) + ".");
            tell(target, nameOf(by) + " fragged you.");
        }
        if (_rules.mode == PlayMode::kDeathmatch && _rules.fragLimit > 0 && frags(by) >= _rules.fragLimit)
            _exit = Exit::kNormal;
        return;
    }
    noteDeath(target);
    // One of the staff killed is held against whoever killed them.
    if (d.kind == ThingKind::kCharacter && isPlayer(source)) {
        ++_players[size_t(source)].harmed;
        award(source, rules::kHarmPoints);
        tell(source, "You killed one of the staff. That will be held against you.");
    }
    // Merciless: a monster comes back where the map put it, a while after, unless it's a boss.
    if (_skill >= kMerciless && d.kind == ThingKind::kMonster && !(d.flags & defflag::kBoss))
        _comebacks.push_back({t.def, t.home, t.homeAngle, t.tag, _time + rules::kRiseTics, target});
    // A character dead says no more.
    for (PlayerState &ps : _players)
        if (ps.speaker == target) {
            ps.terminal = 0;
            ps.speaker = kNone;
        }
    if (!d.drop.empty())
        if (const int drop = _catalog.find(d.drop); drop >= 0) {
            const int k = spawn(drop, t.pos, t.z + 8, 0);
            Actor &item = _actors[size_t(k)];
            item.flags |= actorflag::kDropped;
            item.velZ = 2;
        }
    if (d.death >= 0)
        setState(target, d.death);
    else
        remove(target);
}

void World::noteDeath(int actor) {
    const Actor &a = _actors[size_t(actor)];
    if (a.tag == 0 || _catalog[a.def].kind != ThingKind::kMonster)
        return;
    for (const Actor &o : _actors)
        if (o.tag == a.tag && !(o.flags & (actorflag::kCorpse | actorflag::kRemoved)) &&
            _catalog[o.def].kind == ThingKind::kMonster)
            return;
    _deaths.push_back(a.tag);
}

void World::splash(int center, int source, int radius, int amount) {
    if (radius <= 0)
        return;
    const Actor &c = _actors[size_t(center)];
    const Vec2 at = c.pos;
    const float z = c.z + 4;
    for (size_t i = 0; i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        const ThingDef &d = _catalog[a.def];
        if (int(i) == center || !alive(d, a))
            continue;
        if ((d.flags & defflag::kBoss) && source >= 0 && source < int(_actors.size()) &&
            _actors[size_t(source)].def == a.def)
            continue;
        const float across = std::max(0.0f, length(a.pos - at) - d.radius);
        const float height = heightOf(a);
        const float up = z < a.z ? a.z - z : z > a.z + height ? z - a.z - height : 0;
        const float distance = std::max(across, up);
        if (distance >= float(radius) || !sightLine(at, z, a.pos, a.z + height * 0.5f))
            continue;
        damage(int(i), center, source, int(float(amount) * (float(radius) - distance) / float(radius)));
    }
    // And the walls that break, within its reach, that it sees.
    _level.wallsNear(at, float(radius), _near);
    const std::vector<int> walls = _near;
    for (const int wi : walls) {
        const Wall &w = _level.walls[size_t(wi)];
        if (w.health <= 0)
            continue;
        const Vec2 a = _level.start(w);
        const Vec2 b = _level.end(w);
        const float len2 = dot(b - a, b - a);
        if (len2 <= 0)
            continue;
        const Vec2 p = a + (b - a) * std::clamp(dot(at - a, b - a) / len2, 0.0f, 1.0f);
        const float distance = length(p - at);
        const Vec2 near = distance > 1 ? p + (at - p) * (1 / distance) : at;
        if (distance >= float(radius) || !sightLine(at, z, near, z))
            continue;
        damageWall(wi, int(float(amount) * (float(radius) - distance) / float(radius)));
    }
}

int World::fireProjectile(int shooter, const std::string &projectile, float angle, float slope) {
    const int def = _catalog.find(projectile);
    if (def < 0)
        return kNone;
    const Actor &s = _actors[size_t(shooter)];
    const ThingDef &d = _catalog[def];
    // A player's from 9 below the shots' place: 32 up, standing.
    const float z = isPlayer(shooter) ? shotZ(s) - 3 : s.z + _catalog[s.def].height * 0.5f - d.height * 0.5f;
    const int i = spawn(def, s.pos, z, angle);
    Actor &p = _actors[size_t(i)];
    p.owner = shooter;
    p.target = _actors[size_t(shooter)].target;
    // Merciless's monsters' shots come half as fast again.
    const float speed = d.speed * (!isPlayer(shooter) && _skill >= kMerciless ? 1.5f : 1.0f);
    p.vel = direction(angle) * speed;
    p.velZ = slope * speed;
    p.flags &= ~actorflag::kOnFloor;
    sound(d.attackSound, shooter);
    // Half a step out at once, so one fired against a wall still hits it.
    tickProjectile(i);
    return i;
}

void World::explodeProjectile(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    a.vel = {};
    a.velZ = 0;
    a.flags |= actorflag::kCorpse;
    cry(d.deathSound, actor);
    if (d.death >= 0)
        setState(actor, d.death);
    else
        remove(actor);
}

void World::tickProjectile(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    const float speed = std::max(length(a.vel), std::fabs(a.velZ));
    const int steps = std::max(1, int(std::ceil(speed / 4)));
    const Vec2 step = a.vel * (1.0f / float(steps));
    const float stepZ = a.velZ / float(steps);
    const int sky = _textures.sky();
    for (int n = 0; n < steps; ++n) {
        const Vec2 from = a.pos;
        const Vec2 to = from + step;
        const float z = a.z + stepZ;
        _level.wallsAlong(from, to, _scratch);
        for (int wi : _scratch) {
            const Wall &w = _level.walls[size_t(wi)];
            if (!segmentsCross(from, to, _level.start(w), _level.end(w)))
                continue;
            if (w.twoSided()) {
                const Sector &f = _level.sectors[size_t(w.front)];
                const Sector &b = _level.sectors[size_t(w.back)];
                const float top = std::min(f.ceilZ, b.ceilZ);
                // Through the opening: unlike a hit-scan shot, a projectile sets off a shoot wall only by hitting it.
                if (z >= std::max(f.floorZ, b.floorZ) && z + d.height <= top && w.health <= 0)
                    continue;
                // Into the sky above a lower roof: gone, without a bang.
                if (z + d.height > top && f.ceilTex == sky && b.ceilTex == sky) {
                    remove(actor);
                    return;
                }
            }
            const Vec2 s = _level.start(w);
            const int side = cross(_level.end(w) - s, from - s) > 0 ? w.front : w.back;
            if (isPlayer(a.owner) && isShot(w.special.trigger))
                activate(wi, a.owner, Trigger::kShoot, side);
            // A shot that bursts leaves its blast's scorch; one that doesn't, a smaller one where it hit.
            if (d.splash <= 0)
                mark(wi, side, from, z + d.height * 0.5f, WallMark::kScorch, std::max(d.radius, 4.0f));
            if (w.health > 0) {
                const int hurt = random::between(_rng, d.damageMin, d.damageMax);
                damageWall(wi, hurt);
            }
            explodeProjectile(actor);
            return;
        }
        for (size_t i = 0; i < _actors.size(); ++i) {
            const Actor &o = _actors[i];
            const ThingDef &od = _catalog[o.def];
            if (int(i) == actor || int(i) == a.owner || !alive(od, o))
                continue;
            if (length(o.pos - to) >= d.radius + od.radius || z > o.z + heightOf(o) || z + d.height < o.z)
                continue;
            a.pos = from;
            const int hurt = random::between(_rng, d.damageMin, d.damageMax);
            damage(int(i), actor, a.owner, hurt);
            explodeProjectile(actor);
            return;
        }
        const int sector = _level.sectorAt(to, a.sector);
        if (sector == kNone) {
            explodeProjectile(actor);
            return;
        }
        a.pos = to;
        a.z = z;
        a.sector = sector;
        const Sector &sec = _level.sectors[size_t(sector)];
        if (a.z <= sec.floorZ) {
            a.z = sec.floorZ;
            explodeProjectile(actor);
            return;
        }
        if (a.z + d.height >= sec.ceilZ) {
            if (sec.ceilTex == sky) {
                remove(actor);
                return;
            }
            a.z = sec.ceilZ - d.height;
            explodeProjectile(actor);
            return;
        }
    }
}

} // namespace reluva::strata

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ladders and vines, clinging to walls, crates pushed and ropes swung on
// (docs/engines/platformer/systems/physics.md#ladders-and-vines).

#include "common/maths.h"
#include "engines/platformer/game/world.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace reluva::platformer {

namespace {

// The hands, below the top of the head, as a ledge's.
constexpr int kHands = 4 * kUnit;
// How far down into a ladder's top Down puts the feet, taking hold of it from above: as a pole's.
constexpr int kIntoTop = 4 * kUnit;
// Ticks a jump off a wall, and letting go of a rope, steer instead of the player.
constexpr int kKickTicks = 12;
constexpr int kRopeKickTicks = 20;
// How far from a rope the hands can be and take hold, and how near where it hangs they can climb.
constexpr int kRopeReach = 6 * kUnit;
constexpr int kRopeTop = 8 * kUnit;
// A rope swings no further than this either way from straight down: 70 degrees.
constexpr int kRopeMost = kRopeTurn * 70 / 360;
// A swing loses a 512th of its speed each tick, held; let go, a 64th, so that it soon hangs still again.
constexpr int kRopeDrag = 512;
constexpr int kRopeDragAlone = 64;
// The speed off a rope at most, across and up and down, in units a tick.
constexpr int kRopeFling = 96;
// The sine's steps round a turn, and how big it is at most.
constexpr int kSineSteps = 1024;
constexpr int kSineOne = 16384;
// A turn's parts in a radian: kRopeTurn / (2 pi), rounded.
constexpr int64_t kPerRadian = 166886;
// What a crate's fall comes to, as an enemy's.
constexpr int kGravity = 4;
constexpr int kMaxFall = 72;
constexpr int kStep = 6 * kUnit;

// Worked out once, with maths::sin, the same on every system: the simulation itself is whole numbers.
const std::array<int, kSineSteps> &sineTable() {
    static const std::array<int, kSineSteps> kTable = [] {
        std::array<int, kSineSteps> table{};
        for (int i = 0; i < kSineSteps; ++i)
            table[size_t(i)] = int(std::floor(maths::sin(6.283185307179586 * i / kSineSteps) * kSineOne + 0.5));
        return table;
    }();
    return kTable;
}

int sine(int angle) {
    return sineTable()[size_t((angle / (kRopeTurn / kSineSteps)) & (kSineSteps - 1))];
}

int cosine(int angle) {
    return sine(angle + kRopeTurn / 4);
}

// The player's feet with their hands at (x, y).
int feetFromHands(int y) {
    return y - kHands + kPlayerHeight;
}

} // namespace

void ropePoint(const Actor &rope, int along, int &x, int &y) {
    x = rope.homeX + int(int64_t(along) * sine(rope.value) / kSineOne);
    y = rope.homeY + int(int64_t(along) * cosine(rope.value) / kSineOne);
}

bool World::holdsClimb(int x, int y, TileKind kind) const {
    // A ladder by the middle of the body, or just above the feet, so that the whole of it is climbed; a vine by the
    // hands, since it hangs.
    const int column = x >> 8;
    if (kind == TileKind::kVine)
        return tileAt(column, (y - kPlayerHeight + kHands) >> 8).kind == TileKind::kVine;
    return tileAt(column, (y - kPlayerHeight / 2) >> 8).kind == TileKind::kLadder ||
           tileAt(column, (y - 1) >> 8).kind == TileKind::kLadder;
}

bool World::tryGrabClimb(bool below) {
    Player &p = me();
    if (below) {
        // Standing on a ladder's top, Down takes hold of it, into it.
        if (p.platform >= 0 || p.y % kTileUnits != 0 || tileAt(p.x >> 8, p.y >> 8).kind != TileKind::kLadder)
            return false;
        p.y += kIntoTop;
    } else if (!holdsClimb(p.x, p.y, TileKind::kLadder) && !holdsClimb(p.x, p.y, TileKind::kVine)) {
        return false;
    }
    p.vx = 0;
    p.vy = 0;
    p.jumpTicks = 0;
    p.kick = 0;
    p.platform = -1;
    p.state = PlayerState::kLadder;
    p.stateTicks = 0;
    return true;
}

void World::tickLadder(const Controls &in, int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    if (want != 0)
        p.dir = want;
    // What's held: a ladder's kept to while any of it is, so a vine beside one doesn't change it. With neither left
    // (a bridge's tiles gone), they fall.
    const TileKind kind = holdsClimb(p.x, p.y, TileKind::kLadder) ? TileKind::kLadder : TileKind::kVine;
    if (!holdsClimb(p.x, p.y, kind)) {
        p.vy = 0;
        p.state = PlayerState::kAir;
        return;
    }
    if (pressed(in.jump, was().jump)) {
        p.vy = -jumpSpeed();
        p.jumpTicks = t.jumpHold / 2;
        p.vx = want * walkSpeed();
        p.noGrab = 15;
        p.state = PlayerState::kAir;
        sound(Sfx::kJump);
        return;
    }
    if (wantsShot(in))
        shoot(in, true);
    if (p.shootTicks > 0)
        return;
    const int column = p.x >> 8;
    if (want != 0) {
        // Along to the next of it that way, if there's one, else off it, at a walk.
        int x = p.x;
        if (!holdsClimb(p.x + want * kTileUnits, p.y, kind)) {
            p.vx = want * walkSpeed();
            p.vy = 0;
            p.noGrab = 10;
            p.state = PlayerState::kAir;
            return;
        }
        moveAcross(x, p.y, kPlayerHalfWidth, kPlayerHeight, want * t.ladder, 0);
        p.x = x;
        ++p.walkTicks;
    }
    if (in.up && !in.down) {
        const int y = p.y - t.ladder;
        const int row = (p.y - 1) >> 8;
        const bool top = kind == TileKind::kLadder && tileAt(column, row).kind == TileKind::kLadder &&
                         tileAt(column, row - 1).kind != TileKind::kLadder && y <= row * kTileUnits;
        if (top) {
            // Up out of its top, they stand on it.
            int moved = p.y;
            if (!moveUp(p.x, moved, kPlayerHalfWidth, kPlayerHeight, row * kTileUnits - p.y)) {
                p.y = row * kTileUnits;
                p.stood = true;
                p.noGrab = 10;
                p.state = PlayerState::kGround;
                return;
            }
            p.y = moved;
        } else if (holdsClimb(p.x, y, kind)) {
            int moved = p.y;
            moveUp(p.x, moved, kPlayerHalfWidth, kPlayerHeight, -t.ladder);
            p.y = moved;
        }
        ++p.walkTicks;
    } else if (in.down && !in.up) {
        const int y = p.y + t.ladder;
        int platform = -1;
        const int floor = floorBetween(p.x, kPlayerHalfWidth, p.y, y, &platform, p.dropped);
        // Down onto ground, they stand; another ladder's top is climbed on through.
        if (floor >= 0 && (platform >= 0 || tileAt(column, floor >> 8).kind != TileKind::kLadder)) {
            p.y = floor;
            p.platform = platform;
            p.state = PlayerState::kGround;
            return;
        }
        p.y = y;
        if (!holdsClimb(p.x, p.y, kind)) {
            p.vy = 0;
            p.noGrab = 10;
            p.state = PlayerState::kAir;
        }
        ++p.walkTicks;
    }
}

bool World::canCling(int wall) const {
    // A wall of tiles beside the hands, flat and solid on that side; not a slick one, nor one that hurts. Those
    // that move, crushers and crates, aren't clung to.
    const Player &p = me();
    const int edge = wall > 0 ? p.x + kPlayerHalfWidth : p.x - kPlayerHalfWidth;
    if (edge % kTileUnits != 0)
        return false;
    const int column = wall > 0 ? edge >> 8 : (edge >> 8) - 1;
    const TileInfo &info = tileAt(column, (p.y - kPlayerHeight + kHands) >> 8);
    return (info.solid & (wall > 0 ? side::kLeft : side::kRight)) && info.slope == Slope::kNone &&
           info.kind != TileKind::kSlick && info.kind != TileKind::kHazard;
}

void World::tickCling(const Controls &in, int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    const int wall = p.dir;
    if (pressed(in.jump, was().jump)) {
        // Off the wall, away from it: the jump steers a moment, so that held towards it they aren't back at once.
        p.dir = -wall;
        p.vx = -wall * t.wallKick;
        p.vy = -jumpSpeed();
        p.jumpTicks = t.jumpHold / 2;
        p.kick = kKickTicks;
        p.state = PlayerState::kAir;
        sound(Sfx::kJump);
        return;
    }
    // Let go of, or down pressed, they fall, not clinging again for a moment; slid into water, as no wall is clung to
    // there.
    if (want != wall || (in.down && !in.up) || p.water) {
        p.vy = 0;
        p.noGrab = in.down ? 20 : 0;
        p.state = PlayerState::kAir;
        return;
    }
    const int y = p.y + t.clingSlide;
    int platform = -1;
    const int floor = floorBetween(p.x, kPlayerHalfWidth, p.y, y, &platform, p.dropped);
    if (floor >= 0) {
        p.y = floor;
        p.platform = platform;
        p.stood = true;
        p.state = PlayerState::kGround;
        return;
    }
    p.y = y;
    // Slid past the wall's end, they fall on from there.
    if (!canCling(wall)) {
        p.vy = t.clingSlide;
        p.state = PlayerState::kAir;
    }
}

bool World::tryGrabRope() {
    Player &p = me();
    const int hx = p.x;
    const int hy = p.y - kPlayerHeight + kHands;
    for (const int i : _ropes) {
        Actor &rope = _actors[size_t(i)];
        if (!rope.alive)
            continue;
        // The hands' place along the rope and off it, as it hangs now.
        const int64_t rx = hx - rope.homeX;
        const int64_t ry = hy - rope.homeY;
        const int sinA = sine(rope.value);
        const int cosA = cosine(rope.value);
        const int along = int((rx * sinA + ry * cosA) / kSineOne);
        const int off = int((rx * cosA - ry * sinA) / kSineOne);
        if (along < kRopeTop || along > rope.height || std::abs(off) > kRopeReach)
            continue;
        int x = 0;
        int y = 0;
        ropePoint(rope, along, x, y);
        Player moved = p;
        moved.x = x;
        moved.y = feetFromHands(y);
        const Box body = moved.box();
        bool clear = true;
        for (int ty = body.top >> 8; clear && ty <= (body.bottom - 1) >> 8; ++ty)
            for (int tx = body.left >> 8; clear && tx <= (body.right - 1) >> 8; ++tx)
                clear = !(tileAt(tx, ty).solid & (side::kLeft | side::kRight));
        if (!clear || crusherIn(body))
            continue;
        // What speed along the swing they came with, it takes on.
        const int64_t along64 = std::max(along, kRopeTop);
        const int64_t across = (int64_t(p.vx) * cosA - int64_t(p.vy) * sinA) / kSineOne;
        rope.speed =
            int(std::clamp<int64_t>(rope.speed + across * kPerRadian / along64, -kRopeTurn / 8, kRopeTurn / 8));
        p.x = x;
        p.y = moved.y;
        p.vx = 0;
        p.vy = 0;
        p.jumpTicks = 0;
        p.kick = 0;
        p.platform = -1;
        p.hold = i;
        p.holdAt = along;
        p.state = PlayerState::kRope;
        p.stateTicks = 0;
        return true;
    }
    return false;
}

void World::leaveRope(Player &p) {
    p.hold = -1;
    p.holdAt = 0;
}

void World::tickRope(const Controls &in, int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    if (p.hold < 0 || p.hold >= int(_actors.size()) || !_actors[size_t(p.hold)].alive) {
        leaveRope(p);
        p.state = PlayerState::kAir;
        return;
    }
    Actor &rope = _actors[size_t(p.hold)];
    if (want != 0)
        p.dir = want;
    if (pressed(in.jump, was().jump)) {
        // Let go, with the speed the swing had where they held it, and a little jump.
        const int64_t w = int64_t(p.holdAt) * rope.speed;
        const int vx = int(w * cosine(rope.value) / (kPerRadian * kSineOne));
        const int vy = int(-w * sine(rope.value) / (kPerRadian * kSineOne));
        p.vx = std::clamp(vx, -kRopeFling, kRopeFling);
        p.vy = std::clamp(vy - jumpSpeed() / 2, -kRopeFling, kRopeFling);
        p.jumpTicks = 0;
        p.kick = kRopeKickTicks;
        p.noGrab = 15;
        leaveRope(p);
        p.state = PlayerState::kAir;
        sound(Sfx::kJump);
        return;
    }
    // Left and right swing it, each tick they're held: the rope's own tick takes it on.
    rope.speed += want * t.ropePump;
    int at = p.holdAt;
    if (in.up && !in.down)
        at = std::max(kRopeTop, at - t.ladder);
    else if (in.down && !in.up)
        at += t.ladder;
    // Down past its end lets go.
    if (at > rope.height) {
        leaveRope(p);
        p.vx = 0;
        p.vy = 0;
        p.noGrab = 15;
        p.state = PlayerState::kAir;
        return;
    }
    if (at != p.holdAt) {
        const int was = p.holdAt;
        p.holdAt = at;
        if (!ropeClear(rope, rope.value, p.hold))
            p.holdAt = was;
        else
            ++p.walkTicks;
    }
    int x = 0;
    int y = 0;
    ropePoint(rope, p.holdAt, x, y);
    p.x = x;
    p.y = feetFromHands(y);
}

bool World::ropeClear(const Actor &rope, int angle, int index) const {
    // Those on it, swung to that angle, in no wall, crusher or crate.
    Actor swung = rope;
    swung.value = angle;
    for (int i = 0; i < _count; ++i) {
        const Player &p = _players[size_t(i)];
        if (p.out || p.state != PlayerState::kRope || p.hold != index)
            continue;
        int x = 0;
        int y = 0;
        ropePoint(swung, p.holdAt, x, y);
        const Box body = {x - kPlayerHalfWidth, feetFromHands(y) - kPlayerHeight, x + kPlayerHalfWidth,
                          feetFromHands(y)};
        for (int ty = body.top >> 8; ty <= (body.bottom - 1) >> 8; ++ty)
            for (int tx = body.left >> 8; tx <= (body.right - 1) >> 8; ++tx)
                if (tileAt(tx, ty).solid & (side::kLeft | side::kRight))
                    return false;
        if (crusherIn(body))
            return false;
    }
    return true;
}

void World::tickRopeActor(Actor &a, int index) {
    // A pendulum, in whole numbers: pulled back towards straight down by the sine of its angle over the length to
    // the hands of the first on it (or its own, with none), slowed a little each tick.
    int length = a.height;
    bool held = false;
    for (int i = 0; i < _count; ++i) {
        const Player &p = _players[size_t(i)];
        if (!p.out && p.state == PlayerState::kRope && p.hold == index) {
            length = held ? length : std::max(p.holdAt, kRopeTop);
            held = true;
        }
    }
    const int64_t pull = int64_t(kGravity) * kPerRadian * sine(a.value) / (int64_t(kSineOne) * length);
    a.speed -= int(pull);
    // Rounded away from nothing, so that a slow swing slows too.
    const int drag = held ? kRopeDrag : kRopeDragAlone;
    a.speed -= (a.speed > 0 ? a.speed + drag - 1 : a.speed < 0 ? a.speed - drag + 1 : 0) / drag;
    int angle = a.value + a.speed;
    if (std::abs(angle) > kRopeMost) {
        angle = angle > 0 ? kRopeMost : -kRopeMost;
        a.speed = 0;
    }
    // Swung into a wall, it's stopped there, and sent back a little.
    if (held && !ropeClear(a, angle, index)) {
        a.speed = -a.speed / 4;
        return;
    }
    a.value = angle;
    // Left alone, it comes to rest at last, rather than trembling by a part of a turn for ever.
    if (!held && std::abs(a.value) < 64 && std::abs(a.speed) < 64) {
        a.value = 0;
        a.speed = 0;
    }
}

bool World::pushCrate(int dir) {
    // The crate the body is against that way, standing: of a stack, the lowest, the rest riding on it. The player
    // goes after it as far as it goes.
    Player &p = me();
    const Tuning &t = _project->tuning;
    const Box body = p.box();
    int pushed = -1;
    for (const int i : _crates) {
        const Actor &c = _actors[size_t(i)];
        const Box b = c.box();
        const bool against = dir > 0 ? b.left == body.right : b.right == body.left;
        if (c.alive && c.ground && against && b.top < body.bottom && b.bottom > body.top &&
            (pushed < 0 || c.y > _actors[size_t(pushed)].y))
            pushed = i;
    }
    if (pushed < 0)
        return false;
    Actor &c = _actors[size_t(pushed)];
    const int from = c.x;
    moveCrate(c, pushed, dir * t.push);
    if (c.x == from)
        return false;
    moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, c.x - from, kPlayerHalfWidth + kUnit);
    return true;
}

bool World::moveCrate(Actor &a, int index, int dx) {
    // Walls and what's solid stop it, a step as much as a wall; so do the players and enemies in its way, which it
    // doesn't push, but not No-Clip's player. What stands on it goes with it: a crate on it as a crate is pushed, the
    // rest as on a platform.
    if (dx == 0)
        return true;
    int x = a.x;
    moveAcross(x, a.y, a.halfWidth, a.height, dx, 0);
    const auto stop = [&](const Box &b) {
        if (b.top >= a.y || b.bottom <= a.y - a.height)
            return;
        if (dx > 0 && a.x + a.halfWidth <= b.left && x + a.halfWidth > b.left)
            x = b.left - a.halfWidth;
        else if (dx < 0 && a.x - a.halfWidth >= b.right && x - a.halfWidth < b.right)
            x = b.right + a.halfWidth;
    };
    for (int i = 0; i < _count; ++i)
        if (const Player &p = _players[size_t(i)]; standing(i) && p.platform != index && !_powers.noClip)
            stop(p.box());
    for (const Actor &e : _actors)
        if (e.alive && isEnemyType(e.type) && e.state != kAttached)
            stop(e.box());
    const int moved = x - a.x;
    const Box was = a.box();
    a.x = x;
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        if (!p.out && p.state == PlayerState::kGround && p.platform == index)
            moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, moved, kPlayerHalfWidth + kUnit);
    }
    for (size_t i = 0; i < _actors.size() && moved != 0; ++i) {
        Actor &e = _actors[i];
        const bool falls = isEnemyType(e.type) || e.type == ActorType::kCrate || e.type == ActorType::kBomb ||
                           (e.type == ActorType::kItem && e.state == kItemFalling);
        if (!e.alive || !falls || !e.ground || e.state == kAttached || int(i) == index || e.y != was.top ||
            e.x + e.halfWidth <= was.left || e.x - e.halfWidth >= was.right)
            continue;
        if (e.type == ActorType::kCrate)
            moveCrate(e, int(i), moved);
        else
            moveAcross(e.x, e.y, e.halfWidth, e.height, moved, e.halfWidth + kUnit);
    }
    return moved == dx;
}

void World::tickCrate(Actor &a, int index) {
    // It falls as a stunned enemy does, but sinks in water as in air, isn't thrown by springs, and lands on heads.
    // What it carries, moveCrate moves: its vx stays 0, so that nothing on it is carried twice.
    int platform = -1;
    if (a.ground) {
        const int floor = floorBetween(a.x, a.halfWidth, a.y - kStep, a.y + kStep, &platform, index);
        if (floor >= 0) {
            a.vy = 0;
            if (platform >= 0 && floor < a.y && moveUp(a.x, a.y, a.halfWidth, a.height, floor - a.y)) {
                a.ground = false;
                return;
            }
            a.y = floor;
            if (platform >= 0) {
                moveCrate(a, index, _actors[size_t(platform)].vx);
                return;
            }
            const TileKind kind = tileAt(a.x >> 8, a.y >> 8).kind;
            if (kind == TileKind::kConveyorLeft || kind == TileKind::kConveyorRight)
                moveCrate(a, index, (kind == TileKind::kConveyorLeft ? -1 : 1) * _project->tuning.conveyor);
            return;
        }
        a.ground = false;
    }
    a.vy = std::min(a.vy + kGravity, kMaxFall);
    int floor = floorBetween(a.x, a.halfWidth, a.y, a.y + a.vy, &platform, index);
    int y = a.y;
    if (platform >= 0 && floor < a.y && moveUp(a.x, y, a.halfWidth, a.height, floor - a.y))
        floor = floorBetween(a.x, a.halfWidth, a.y, a.y + a.vy);
    // A player's or an enemy's head under it is a floor too: it rests on them, and falls on once they're from under it.
    if (const int head = headUnder(a, a.y + a.vy); head >= 0 && (floor < 0 || head < floor))
        floor = head;
    if (floor >= 0) {
        a.y = floor;
        a.vy = 0;
        a.ground = true;
    } else {
        a.y += a.vy;
    }
    if (a.y - a.height > _level.height * kTileUnits)
        a.alive = false;
}

int World::headUnder(const Actor &a, int to) const {
    // No-Clip's player, whom nothing holds, holds nothing up.
    int best = -1;
    const auto head = [&](const Box &b) {
        if (b.right > a.x - a.halfWidth && b.left < a.x + a.halfWidth && b.top >= a.y && b.top <= to &&
            (best < 0 || b.top < best))
            best = b.top;
    };
    for (int i = 0; i < _count; ++i)
        if (standing(i) && _players[size_t(i)].state != PlayerState::kWarp && !_powers.noClip)
            head(_players[size_t(i)].box());
    for (const Actor &e : _actors)
        if (e.alive && isEnemyType(e.type) && e.state != kAttached)
            head(e.box());
    return best;
}

void World::liftCrate(Actor &a, int index, int dy) {
    // What stands on it first, so that a crate on it doesn't stop it: each lifted with it, and against a ceiling a
    // crate or an enemy is broken, a player crushed, as on a crusher; a bomb or an item is left under it.
    const Box was = a.box();
    for (size_t i = 0; i < _actors.size(); ++i) {
        Actor &e = _actors[i];
        const bool rides = isEnemyType(e.type) || e.type == ActorType::kCrate || e.type == ActorType::kBomb ||
                           (e.type == ActorType::kItem && e.state == kItemFalling);
        if (!e.alive || !rides || !e.ground || e.state == kAttached || int(i) == index || e.y != was.top ||
            e.x + e.halfWidth <= was.left || e.x - e.halfWidth >= was.right)
            continue;
        if (e.type == ActorType::kCrate) {
            liftCrate(e, int(i), dy);
            continue;
        }
        if (moveUp(e.x, e.y, e.halfWidth, e.height, dy) && isEnemyType(e.type))
            crushed(e);
    }
    if (moveUp(a.x, a.y, a.halfWidth, a.height, dy)) {
        crushed(a);
        return;
    }
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        if (p.out || p.state != PlayerState::kGround || p.platform != index)
            continue;
        if (int y = p.y; moveUp(p.x, y, kPlayerHalfWidth, kPlayerHeight, dy))
            squash(i);
        else
            p.y = y;
    }
}

} // namespace reluva::platformer

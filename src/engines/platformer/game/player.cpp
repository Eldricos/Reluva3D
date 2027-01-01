// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/game/world.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::platformer {

namespace {

// How far the feet follow the ground up and down from one tick to the next.
constexpr int kStepUp = 6 * kUnit;
constexpr int kStepDown = 8 * kUnit;
// How far down and jump put the feet through a floor.
constexpr int kDrop = 4 * kUnit;
// How much of the bottom walls don't stop, walking: enough for a 45-degree slope under half the width.
constexpr int kWalkMargin = kPlayerHalfWidth + kUnit;
// The hands, below the top of the head.
constexpr int kHands = 4 * kUnit;
constexpr int kShootShow = 10;
constexpr int kShootEvery = 14;
constexpr int kClimbTicks = 24;
constexpr int kDoorTicks = 30;
constexpr int kDeathTicks = 100;
constexpr int kMapSpeed = 20;
constexpr int kMapDiagonal = 14;
// How much a fall faster than water lets slows each tick in it.
constexpr int kWaterDrag = 6;
// The longest a hit's throw steers nothing, in the air.
constexpr int kKnockTicks = 20;

int toward(int value, int target, int step) {
    return value < target ? std::min(value + step, target) : std::max(value - step, target);
}

} // namespace

int World::walkSpeed() const {
    const Tuning &t = _project->tuning;
    return boostOf(me()) == kBoostSpeed ? t.walk * t.boostWalk / 100 : t.walk;
}

int World::jumpSpeed() const {
    const Tuning &t = _project->tuning;
    return boostOf(me()) == kBoostJump ? t.jump * t.boostJump / 100 : t.jump;
}

void World::tickPlayer(const Controls &given) {
    Player &p = me();
    // Thrown back by a hit, they steer nothing till they land, or a while has gone.
    const Controls none;
    if (p.knock > 0 && (p.state != PlayerState::kAir || --p.knock == 0))
        p.knock = 0;
    const Controls &in = p.knock > 0 ? none : given;
    if (p.boostTicks > 0 && --p.boostTicks == 0) {
        p.boost = kBoostNone;
        sound(Sfx::kBoostEnd);
    }
    ++p.stateTicks;
    if (p.cooldown > 0)
        --p.cooldown;
    if (p.shootTicks > 0)
        --p.shootTicks;
    if (p.noGrab > 0)
        --p.noGrab;
    if (p.safeTicks > 0)
        --p.safeTicks;
    if (p.dropped >= 0) {
        // Clear of it once beside it, wholly below, or above it and not falling: a platform going down faster
        // than the player falls is still passed through.
        const Box body = p.box();
        const Box from = _actors[size_t(p.dropped)].box();
        const bool above = body.bottom <= from.top && (p.state == PlayerState::kGround || p.vy < 0);
        if (body.right <= from.left || body.left >= from.right || body.top >= from.bottom || above)
            p.dropped = -1;
    }
    const int want = in.left == in.right ? 0 : in.left ? -1 : 1;
    if (_powers.noClip && p.state != PlayerState::kMap && p.state != PlayerState::kDead &&
        p.state != PlayerState::kWarp && p.state != PlayerState::kDoor) {
        flyThrough(in, want);
        return;
    }
    if (p.state != PlayerState::kMap && p.state != PlayerState::kDead && p.state != PlayerState::kWarp) {
        const bool water = inWater();
        if (water && !p.water && p.vy > _project->tuning.waterFall)
            sound(Sfx::kSplash);
        p.water = water;
        // One who can't swim drowns in water up to the middle of the body, out of reach or not, as in a hazard; but
        // not going in at the exit, which nothing stops, though it puts them at the door's middle.
        if (water && !can(kAbilitySwim) && p.state != PlayerState::kDoor && !_powers.god) {
            kill();
            return;
        }
        // The pogo stick doesn't bounce in water.
        if (water && p.state == PlayerState::kPogo)
            p.state = PlayerState::kAir;
    }
    if (pressed(in.weapon, was().weapon) && !_project->weapons.empty() && p.state != PlayerState::kMap &&
        p.state != PlayerState::kDead && p.state != PlayerState::kWarp && p.state != PlayerState::kDoor)
        nextWeapon();
    if (!_project->items.empty() && p.state != PlayerState::kMap && p.state != PlayerState::kDead &&
        p.state != PlayerState::kWarp && p.state != PlayerState::kDoor) {
        if (pressed(in.nextItem, was().nextItem))
            nextItem(_who);
        if (pressed(in.item, was().item))
            useItem();
    }
    const PlayerState was = p.state;
    p.stomping = false;
    switch (p.state) {
    case PlayerState::kGround:
        tickGround(in, want);
        break;
    case PlayerState::kAir:
    case PlayerState::kPogo:
        tickAir(in, want);
        break;
    case PlayerState::kPole:
        tickPole(in, want);
        break;
    case PlayerState::kHang:
        tickHang(in, want);
        break;
    case PlayerState::kClimb:
        tickClimb();
        break;
    case PlayerState::kDoor:
        if (p.stateTicks >= kDoorTicks)
            _outcome = Outcome::kExited;
        break;
    case PlayerState::kDead:
        tickDead();
        return;
    case PlayerState::kMap:
        tickMap(in);
        return;
    case PlayerState::kWarp:
        tickWarp();
        return;
    case PlayerState::kLadder:
        tickLadder(in, want);
        break;
    case PlayerState::kCling:
        tickCling(in, want);
        break;
    case PlayerState::kRope:
        tickRope(in, want);
        break;
    }
    if (p.state != was)
        p.stateTicks = 0;
    // A jump kept for later is only for one just off an edge, or for landing; a kick's steering, for the flight it
    // began.
    if (p.state != PlayerState::kAir)
        p.coyote = 0;
    if (p.state != PlayerState::kAir && p.state != PlayerState::kPogo)
        p.kick = 0;
    if (p.state != PlayerState::kAir && p.state != PlayerState::kGround)
        p.jumpBuffer = 0;

    // The view follows up and down held: standing still, on a pole or ladder, or from a ledge (down only: up climbs).
    const ViewTuning &view = _project->view;
    int lookTarget = 0;
    const bool still = (p.state == PlayerState::kGround && want == 0) || p.state == PlayerState::kPole ||
                       p.state == PlayerState::kLadder || p.state == PlayerState::kHang;
    if (still && in.up != in.down) {
        p.lookTicks = in.up ? std::min(p.lookTicks, 0) - 1 : std::max(p.lookTicks, 0) + 1;
        if (p.lookTicks <= -view.lookAfter)
            lookTarget = -view.lookUp;
        if (p.lookTicks >= view.lookAfter)
            lookTarget = view.lookDown;
    } else {
        p.lookTicks = 0;
    }
    p.look = toward(p.look, lookTarget, view.lookSpeed);

    if (p.state != PlayerState::kDead && p.y - kPlayerHeight > _level.height * kTileUnits) {
        if (_powers.god) {
            godFall();
            return;
        }
        p.fell = true;
        kill();
    }
    // Last, so that a checkpoint it lights is lit only for a player who lives through the tick.
    if (p.state != PlayerState::kDead && p.state != PlayerState::kDoor && p.state != PlayerState::kWarp)
        touch(in);
}

bool World::onLedgeTile() const {
    // Down and jump drop through a floor that's only a floor: one stood on, and nothing else.
    const Player &p = me();
    // A crusher or crate is solid all through: there's no dropping through its top.
    if (p.platform >= 0)
        return _actors[size_t(p.platform)].type != ActorType::kCrusher &&
               _actors[size_t(p.platform)].type != ActorType::kCrate;
    const int row = p.y >> 8;
    if (p.y != row * kTileUnits)
        return false;
    bool any = false;
    for (int tx = (p.x - kPlayerHalfWidth) >> 8; tx <= (p.x + kPlayerHalfWidth - 1) >> 8; ++tx) {
        const TileInfo &info = tileAt(tx, row);
        if (info.solid & ~side::kTop)
            return false;
        any = any || info.solid;
    }
    return any;
}

TileKind World::groundKind() const {
    // By the tile under the middle of the feet, as for a slope; a platform is none.
    const Player &p = me();
    return p.platform >= 0 ? TileKind::kNone : tileAt(p.x >> 8, p.y >> 8).kind;
}

bool World::inWater() const {
    const Player &p = me();
    const int y = p.y - kPlayerHeight / 2;
    return tileAt(p.x >> 8, y >> 8).kind == TileKind::kWater || liquidAt(p.x, y) == TileKind::kWater;
}

bool World::breakUnder(int floor) {
    // What made the floor breaks, as floorBetween found it: a slope under the middle of the feet, else the flat tops
    // under them.
    const Player &p = me();
    const int row = floor >> 8;
    const int middle = p.x >> 8;
    const TileInfo &under = tileAt(middle, row);
    if (under.slope != Slope::kNone && (under.solid & side::kTop) && surfaceOf(under, middle, row, p.x) == floor) {
        if (under.kind != TileKind::kBreakable)
            return false;
        breakTile(middle, row);
        return true;
    }
    if (floor % kTileUnits != 0)
        return false;
    bool broke = false;
    for (int tx = (p.x - kPlayerHalfWidth) >> 8; tx <= (p.x + kPlayerHalfWidth - 1) >> 8; ++tx) {
        const TileInfo &info = tileAt(tx, row);
        if (info.kind == TileKind::kBreakable && (info.solid & side::kTop) && info.slope == Slope::kNone) {
            breakTile(tx, row);
            broke = true;
        }
    }
    return broke;
}

void World::tickGround(const Controls &in, int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    if (want != 0)
        p.dir = want;

    // One pressed in the air just before landing counts as pressed here, held or not.
    const bool jump = pressed(in.jump, was().jump) || p.jumpBuffer > 0;
    p.jumpBuffer = 0;
    // A spring throws them up the tick after they're on it, a jump pressed or not, higher with jump held.
    if (groundKind() == TileKind::kSpring) {
        p.vy = -t.spring;
        p.jumpTicks = in.jump ? t.pogoHold : 0;
        p.vx = want * (p.water ? t.waterWalk : walkSpeed());
        p.platform = -1;
        p.state = PlayerState::kAir;
        sound(Sfx::kSpring);
        return;
    }
    if (jump) {
        if (in.down && onLedgeTile()) {
            // Off a platform, ground within the drop is stood on: the drop would end inside it.
            const int ground = p.platform >= 0 ? floorBetween(p.x, kPlayerHalfWidth, p.y, p.y + kDrop) : -1;
            p.vy = 0;
            p.dropped = p.platform;
            p.platform = -1;
            if (ground >= 0) {
                p.y = ground;
                return;
            }
            p.y += kDrop;
            p.state = PlayerState::kAir;
            return;
        }
        startJump(want);
        return;
    }
    // No bounce starts in water, where it would throw the player out higher than any stroke.
    if (pressed(in.pogo, was().pogo) && !p.water && can(kAbilityPogo)) {
        p.vy = -(in.jump ? t.pogoHigh : t.pogo);
        p.jumpTicks = in.jump ? t.pogoHold : 0;
        p.vx = want * walkSpeed();
        p.platform = -1;
        p.state = PlayerState::kPogo;
        sound(Sfx::kPogo);
        return;
    }
    if (wantsShot(in))
        shoot(in, false);
    if (pressed(in.up, was().up) && pressUp())
        return;
    if (p.noGrab == 0 && ((in.up && !in.down && (tryGrabPole(false) || tryGrabClimb(false) || tryGrabRope())) ||
                          (in.down && !in.up && (tryGrabPole(true) || tryGrabClimb(true)))))
        return;

    // A shot stops the player a moment; ice keeps them sliding.
    const TileKind under = groundKind();
    const int target = p.shootTicks > 0 ? 0 : want * (p.water ? t.waterWalk : walkSpeed());
    p.vx = under == TileKind::kIce ? toward(p.vx, target, 1) : target;
    if (p.vx != 0 && moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, p.vx, kWalkMargin)) {
        // Walked into a crate, they push it, and go on after it as far as it went.
        const int dir = p.vx > 0 ? 1 : -1;
        p.vx = 0;
        if (want == dir && !_crates.empty() && pushCrate(dir))
            p.vx = dir;
    }
    p.walkTicks = p.vx != 0 ? p.walkTicks + 1 : 0;
    if (under == TileKind::kConveyorLeft || under == TileKind::kConveyorRight)
        moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, (under == TileKind::kConveyorLeft ? -1 : 1) * t.conveyor,
                   kWalkMargin);

    int platform = -1;
    const int floor = floorBetween(p.x, kPlayerHalfWidth, p.y - kStepUp, p.y + kStepDown, &platform, p.dropped);
    if (floor < 0) {
        p.vy = 0;
        p.jumpTicks = 0;
        p.platform = -1;
        p.coyote = p.stood ? t.coyote : 0;
        p.state = PlayerState::kAir;
        return;
    }
    if (platform >= 0 && floor < p.y && moveUp(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, floor - p.y)) {
        // Lifted into a ceiling, the player is left under it, and falls.
        p.vy = 0;
        p.jumpTicks = 0;
        p.platform = -1;
        p.state = PlayerState::kAir;
        return;
    }
    p.y = floor;
    p.platform = platform;
    p.stood = true;
}

void World::startJump(int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    // In water, a stroke up; with the head out of it at the top, a whole jump, to leave it.
    const int head = p.y - kPlayerHeight;
    if (p.water && (tileAt(p.x >> 8, head >> 8).kind == TileKind::kWater || liquidAt(p.x, head) == TileKind::kWater)) {
        p.vy = -t.swim;
        p.jumpTicks = 0;
        p.vx = want * t.waterWalk;
        p.platform = -1;
        p.coyote = 0;
        p.state = PlayerState::kAir;
        sound(Sfx::kSwim);
        return;
    }
    p.vy = -jumpSpeed();
    p.jumpTicks = t.jumpHold;
    p.vx = want * walkSpeed();
    p.platform = -1;
    p.coyote = 0;
    p.state = PlayerState::kAir;
    sound(Sfx::kJump);
}

void World::tickAir(const Controls &in, int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    const bool pogo = p.state == PlayerState::kPogo;
    p.platform = -1;
    if (pressed(in.pogo, was().pogo) && !p.water && can(kAbilityPogo)) {
        p.state = pogo ? PlayerState::kAir : PlayerState::kPogo;
        p.jumpTicks = 0;
    }
    // Just off an edge, a jump still jumps; else it's kept a while for landing. Not on the pogo stick, where jump
    // is for bouncing high.
    if (p.water && pressed(in.jump, was().jump)) {
        startJump(want);
    } else if (p.state == PlayerState::kAir && pressed(in.jump, was().jump)) {
        if (p.coyote > 0)
            startJump(want);
        else
            p.jumpBuffer = t.jumpBuffer;
    } else if (p.jumpBuffer > 0) {
        --p.jumpBuffer;
    }
    if (p.coyote > 0)
        --p.coyote;
    if (want != 0 && p.kick == 0)
        p.dir = want;
    if (wantsShot(in))
        shoot(in, true);

    // Steered in the air; on the pogo stick it keeps going when let go. Just off a wall or a rope, the jump steers.
    if (p.kick > 0)
        --p.kick;
    else if (want != 0)
        p.vx = toward(p.vx, want * (p.water ? t.waterWalk : walkSpeed()), t.air);
    else if (!pogo)
        p.vx = toward(p.vx, 0, 1);
    if (p.jumpTicks > 0 && in.jump) {
        --p.jumpTicks;
    } else {
        p.jumpTicks = 0;
        if (!p.water)
            p.vy = std::min(p.vy + t.gravity, t.maxFall);
        else if (p.vy > t.waterFall)
            p.vy = std::max(t.waterFall, p.vy - kWaterDrag);
        else
            p.vy = std::min(p.vy + t.waterGravity, t.waterFall);
    }

    const bool against = moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, p.vx != 0 ? p.vx : want, 0);
    if (against)
        p.vx = 0;

    const int oldTop = p.y - kPlayerHeight;
    if (p.vy < 0) {
        if (moveUp(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, p.vy)) {
            p.vy = 0;
            p.jumpTicks = 0;
            sound(Sfx::kBump);
            // A head hitting a box from below.
            if (!_blocks.empty())
                bumpBox(((p.y - kPlayerHeight) >> 8) - 1, kBoxByHead);
        }
    } else {
        p.stomping = p.state == PlayerState::kPogo && p.vy > 0;
        p.stompFrom = p.y;
        int platform = -1;
        int floor = floorBetween(p.x, kPlayerHalfWidth, p.y, p.y + p.vy, &platform, p.dropped);
        // Landing on the pogo stick breaks breakable tiles under the feet, and the fall goes on where they were.
        if (floor >= 0 && platform < 0 && p.state == PlayerState::kPogo && breakUnder(floor))
            floor = floorBetween(p.x, kPlayerHalfWidth, p.y, p.y + p.vy, &platform, p.dropped);
        // So does landing on a box that opens to the pogo stick, once it's open, if it goes.
        if (floor >= 0 && platform < 0 && p.state == PlayerState::kPogo && !_blocks.empty() &&
            floor % kTileUnits == 0 && bumpBox(floor >> 8, kBoxByPogo))
            floor = floorBetween(p.x, kPlayerHalfWidth, p.y, p.y + p.vy, &platform, p.dropped);
        // Nor does a platform coming up past the feet catch them against a ceiling: they fall past it.
        int y = p.y;
        if (platform >= 0 && floor < p.y && moveUp(p.x, y, kPlayerHalfWidth, kPlayerHeight, floor - p.y)) {
            floor = floorBetween(p.x, kPlayerHalfWidth, p.y, p.y + p.vy);
            platform = -1;
        }
        if (floor >= 0) {
            p.y = floor;
            p.platform = platform;
            if (p.state == PlayerState::kPogo) {
                // The platform bounced off is kept to the tick's end, for touch() to tell it from tiles.
                const bool spring = platform < 0 && tileAt(p.x >> 8, floor >> 8).kind == TileKind::kSpring;
                p.vy = -(spring ? t.spring : in.jump ? t.pogoHigh : t.pogo);
                p.jumpTicks = in.jump ? t.pogoHold : 0;
                sound(spring ? Sfx::kSpring : Sfx::kPogo);
            } else {
                if (p.vy > t.maxFall / 2)
                    sound(Sfx::kLand);
                p.vy = 0;
                p.state = PlayerState::kGround;
                p.stood = true;
            }
            return;
        }
        p.y += p.vy;
    }

    if (p.state == PlayerState::kAir && against && want == p.dir && p.vy > 0 && p.noGrab == 0 &&
        tryGrabLedge(want, oldTop))
        return;
    // Falling against a wall, held towards it: a game with wall_cling has them cling to it.
    if (t.wallCling && p.state == PlayerState::kAir && against && want != 0 && want == p.dir && p.vy > 0 &&
        p.noGrab == 0 && p.knock == 0 && !p.water && canCling(want)) {
        p.vx = 0;
        p.vy = 0;
        p.jumpTicks = 0;
        p.kick = 0;
        p.state = PlayerState::kCling;
        p.stateTicks = 0;
        return;
    }
    if (p.noGrab == 0 && in.up && !in.down && !tryGrabPole(false) && !tryGrabClimb(false))
        tryGrabRope();
}

bool World::tryGrabLedge(int want, int oldTop) {
    Player &p = me();
    const int column = want > 0 ? (p.x + kPlayerHalfWidth) >> 8 : ((p.x - kPlayerHalfWidth) >> 8) - 1;
    const int hands = p.y - kPlayerHeight + kHands;
    const int row = hands >> 8;
    const int ledge = row * kTileUnits;
    if (ledge < oldTop + kHands || ledge > hands)
        return false;
    const TileInfo &edge = tileAt(column, row);
    const uint8_t wall = want > 0 ? side::kLeft : side::kRight;
    if (!(edge.solid & side::kTop) || !(edge.solid & wall) || edge.slope != Slope::kNone)
        return false;
    // Room to stand on it, and nothing in the way of the hands: a crusher on it fills it as tiles would.
    if (tileAt(column, row - 1).solid || tileAt(column, row - 2).solid ||
        crusherIn({column * kTileUnits, ledge - 2 * kTileUnits, (column + 1) * kTileUnits, ledge}))
        return false;
    p.x = want > 0 ? column * kTileUnits - kPlayerHalfWidth : (column + 1) * kTileUnits + kPlayerHalfWidth;
    p.y = ledge - kHands + kPlayerHeight;
    p.vx = 0;
    p.vy = 0;
    p.ledgeX = want > 0 ? column * kTileUnits + kPlayerHalfWidth + 2 * kUnit
                        : (column + 1) * kTileUnits - kPlayerHalfWidth - 2 * kUnit;
    p.ledgeY = ledge;
    p.state = PlayerState::kHang;
    p.stateTicks = 0;
    sound(Sfx::kLedge);
    return true;
}

void World::tickHang(const Controls &in, int want) {
    Player &p = me();
    // Down lets go once it's let up, unless it was held long enough to look down: then the player still hangs.
    const bool tapped = !in.down && p.lookTicks > 0 && p.lookTicks < _project->view.lookAfter;
    if (tapped || want == -p.dir) {
        p.state = PlayerState::kAir;
        p.noGrab = 20;
        return;
    }
    if (in.up || pressed(in.jump, was().jump)) {
        p.fromX = p.x;
        p.fromY = p.y;
        p.state = PlayerState::kClimb;
    }
}

void World::tickClimb() {
    // Up beside the ledge first, then across onto it: never into the wall.
    Player &p = me();
    // A crusher come down onto the ledge leaves no room on it: the player lets go.
    if (crusherIn({p.ledgeX - kPlayerHalfWidth, p.ledgeY - kPlayerHeight, p.ledgeX + kPlayerHalfWidth, p.ledgeY})) {
        p.state = PlayerState::kAir;
        p.noGrab = 20;
        return;
    }
    const int half = kClimbTicks / 2;
    const int t = std::min(p.stateTicks + 1, kClimbTicks);
    if (t <= half) {
        p.y = p.fromY + (p.ledgeY - p.fromY) * t / half;
    } else {
        p.y = p.ledgeY;
        p.x = p.fromX + (p.ledgeX - p.fromX) * (t - half) / half;
    }
    if (t >= kClimbTicks) {
        p.x = p.ledgeX;
        p.y = p.ledgeY;
        p.state = PlayerState::kGround;
        p.noGrab = 10;
    }
}

bool World::tryGrabPole(bool below) {
    Player &p = me();
    const int column = p.x >> 8;
    const int at = below ? p.y + kUnit : p.y - kPlayerHeight / 2;
    if (tileAt(column, at >> 8).kind != TileKind::kPole)
        return false;
    const int middle = column * kTileUnits + kTileUnits / 2;
    int x = p.x;
    if (moveAcross(x, p.y, kPlayerHalfWidth, kPlayerHeight, middle - p.x, 0))
        return false;
    p.x = middle;
    if (below)
        p.y += 4 * kUnit;
    p.vx = 0;
    p.vy = 0;
    p.jumpTicks = 0;
    p.platform = -1;
    p.state = PlayerState::kPole;
    p.stateTicks = 0;
    return true;
}

void World::tickPole(const Controls &in, int want) {
    Player &p = me();
    const Tuning &t = _project->tuning;
    if (want != 0)
        p.dir = want;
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
    if (in.up && !in.down) {
        const int y = p.y - t.climb;
        if (tileAt(column, (y - kPlayerHeight + kHands) >> 8).kind == TileKind::kPole) {
            int moved = p.y;
            moveUp(p.x, moved, kPlayerHalfWidth, kPlayerHeight, -t.climb);
            p.y = moved;
        }
        ++p.walkTicks;
    } else if (in.down && !in.up) {
        const int y = p.y + t.slide;
        const int floor = floorBetween(p.x, kPlayerHalfWidth, p.y, y);
        if (floor >= 0 && tileAt(column, floor >> 8).kind != TileKind::kPole) {
            p.y = floor;
            p.state = PlayerState::kGround;
            return;
        }
        p.y = y;
        if (tileAt(column, (p.y - kUnit) >> 8).kind != TileKind::kPole) {
            p.vy = 0;
            p.noGrab = 10;
            p.state = PlayerState::kAir;
        }
        ++p.walkTicks;
    }
}

bool World::wantsShot(const Controls &in) const {
    // Newly pressed; or held, for a weapon that fires while it is.
    const Weapon *w = weaponOf(_who);
    return pressed(in.shoot, was().shoot) || (in.shoot && w && w->hold);
}

void World::shoot(const Controls &in, bool canShootDown) {
    Player &p = me();
    if (p.cooldown > 0 || !can(kAbilityShoot))
        return;
    const Weapon *w = weaponOf(_who);
    const int held = _carried.weapon[size_t(_who)];
    p.cooldown = w ? w->every : kShootEvery;
    int &ammo = w ? _carried.weaponAmmo[size_t(held)] : _carried.ammo;
    if (!w || !w->unlimited) {
        if (ammo <= 0) {
            sound(Sfx::kNoAmmo);
            return;
        }
        --ammo;
    }
    p.shootTicks = kShootShow;
    p.shootDir = in.up && !in.down ? -1 : in.down && !in.up && canShootDown ? 1 : 0;
    const int speed = w ? w->speed : _project->tuning.shot;
    const int count = w ? w->spread : 1;
    for (int i = 0; i < count; ++i) {
        // Fanned out either side of the way it's fired, as evenly as whole numbers go.
        const int side = w ? (2 * i - (count - 1)) * w->spreadStep / 2 : 0;
        Actor shot;
        shot.type = ActorType::kShot;
        shot.kind = w ? held : -1;
        shot.halfWidth = 3 * kUnit;
        shot.height = 6 * kUnit;
        shot.timer = w ? w->ticks : _project->tuning.shotTicks;
        if (p.shootDir < 0) {
            shot.x = p.x + p.dir * 2 * kUnit;
            shot.y = p.y - kPlayerHeight;
            shot.vx = side;
            shot.vy = -speed;
        } else if (p.shootDir > 0) {
            shot.x = p.x + p.dir * 2 * kUnit;
            shot.y = p.y + shot.height;
            shot.vx = side;
            shot.vy = speed;
        } else {
            shot.x = p.x + p.dir * 8 * kUnit;
            shot.y = p.y - 10 * kUnit;
            shot.vx = p.dir * speed;
            shot.vy = side;
        }
        shot.dir = p.dir;
        add(shot);
    }
    sound(Sfx::kShoot);
    // Its last shot gone, the blaster is back in hand.
    if (w && !w->unlimited && ammo == 0)
        _carried.weapon[size_t(_who)] = -1;
}

void World::nextWeapon() {
    // The game's weapons had, with shots left or never running out, in its order after the blaster, and round.
    int &held = _carried.weapon[size_t(_who)];
    const int count = int(_project->weapons.size());
    for (int step = 1; step <= count; ++step) {
        const int i = (held + 1 + step) % (count + 1) - 1;
        const bool usable = i < 0 || ((_carried.weapons >> i & 1) &&
                                      (_project->weapons[size_t(i)].unlimited || _carried.weaponAmmo[size_t(i)] > 0));
        if (usable) {
            if (i != held) {
                held = i;
                sound(Sfx::kWeapon);
            }
            return;
        }
    }
}

const Weapon *World::weaponOf(int which) const {
    const int held = _carried.weapon[size_t(which)];
    return held >= 0 && held < int(_project->weapons.size()) ? &_project->weapons[size_t(held)] : nullptr;
}

int World::shotsOf(int which) const {
    const Weapon *w = weaponOf(which);
    if (!w)
        return _carried.ammo;
    return w->unlimited ? -1 : _carried.weaponAmmo[size_t(_carried.weapon[size_t(which)])];
}

void World::giveWeapons() {
    for (size_t i = 0; i < _project->weapons.size(); ++i) {
        _carried.weapons |= 1 << i;
        _carried.weaponAmmo[i] = std::max(_carried.weaponAmmo[i], 99);
    }
    for (size_t i = 0; i < _project->items.size(); ++i)
        _carried.items[i] = std::max(_carried.items[i], _project->items[i].max);
    chooseItems();
    for (int i = 0; i < _count; ++i)
        if (_players[size_t(i)].health > 0)
            _players[size_t(i)].health = fullHealth();
}

const ItemType *World::itemOf(int which) const {
    const int chosen = _carried.item[size_t(which)];
    return chosen >= 0 && chosen < int(_project->items.size()) ? &_project->items[size_t(chosen)] : nullptr;
}

void World::nextItem(int which) {
    // Those carried, in game.ini's order, and round; with none, none is chosen.
    int &chosen = _carried.item[size_t(which)];
    const int count = int(_project->items.size());
    for (int step = 1; step <= count; ++step) {
        const int i = (std::max(chosen, -1) + step + count) % count;
        if (_carried.items[size_t(i)] > 0) {
            if (i != chosen) {
                chosen = i;
                sound(Sfx::kItem);
            }
            return;
        }
    }
    chosen = -1;
}

void World::chooseItems() {
    // Each player's choice is one they still carry: else the next, or the first taken by one who had none.
    for (int i = 0; i < _count; ++i) {
        const int chosen = _carried.item[size_t(i)];
        if (chosen < 0 || chosen >= int(_project->items.size()) || _carried.items[size_t(chosen)] <= 0) {
            const size_t sounds = _sounds.size();
            nextItem(i);
            _sounds.resize(sounds);
        }
    }
}

bool World::spendCard(int item) {
    // Only a card opens what names it; one kept isn't spent.
    if (item < 0 || item >= int(_project->items.size()) || _carried.items[size_t(item)] <= 0 ||
        _project->items[size_t(item)].use != ItemUse::kCard)
        return false;
    if (!_project->items[size_t(item)].kept) {
        --_carried.items[size_t(item)];
        chooseItems();
    }
    return true;
}

void World::useItem() {
    Player &p = me();
    const ItemType *item = itemOf(_who);
    const int chosen = _carried.item[size_t(_who)];
    // A card opens what asks for it by touch alone; health is no use whole, nor in a game without it.
    if (!item || _carried.items[size_t(chosen)] <= 0 || item->use == ItemUse::kCard ||
        (item->use == ItemUse::kHeal && (p.health <= 0 || p.health >= fullHealth()))) {
        sound(Sfx::kBump);
        return;
    }
    switch (item->use) {
    case ItemUse::kBomb:
        throwBomb(chosen);
        break;
    case ItemUse::kHeal:
        p.health = std::min(fullHealth(), p.health + item->heal);
        sound(Sfx::kHealth);
        break;
    case ItemUse::kBoost:
        p.boost = std::clamp(item->boost, 1, kBoosts);
        p.boostTicks = item->seconds * kTicksPerSecond;
        sound(Sfx::kBoost);
        break;
    case ItemUse::kCard:
        break;
    }
    --_carried.items[size_t(chosen)];
    chooseItems();
}

void World::throwBomb(int item) {
    const Player &p = me();
    const ItemType &type = _project->items[size_t(item)];
    Actor bomb;
    bomb.type = ActorType::kBomb;
    bomb.kind = item;
    bomb.halfWidth = 5 * kUnit;
    bomb.height = 10 * kUnit;
    bomb.dir = p.dir;
    bomb.timer = type.fuse;
    bomb.x = p.x;
    bomb.y = p.y;
    // Put down, it's at the feet, falling from there if they're in the air; thrown, from the hands, up and ahead.
    if (type.throwSpeed > 0) {
        bomb.y = p.y - kPlayerHeight / 2 + bomb.height / 2;
        bomb.vx = p.dir * type.throwSpeed;
        bomb.vy = -type.throwSpeed / 2;
    }
    bomb.ground = type.throwSpeed == 0 && p.state == PlayerState::kGround;
    add(bomb);
    sound(Sfx::kBombDown);
}

void World::kill() {
    Player &p = me();
    if (p.state == PlayerState::kDead || p.state == PlayerState::kDoor || p.state == PlayerState::kWarp || _powers.god)
        return;
    p.state = PlayerState::kDead;
    p.stateTicks = 0;
    p.vx = -p.dir * 12;
    p.vy = -40;
    sound(Sfx::kDie);
}

void World::harm(int damage, int fromX) {
    // In a game without health, any hit kills; with it, one that leaves health throws them back, out of reach a while.
    Player &p = me();
    if (p.health <= 0) {
        kill();
        return;
    }
    if (p.state == PlayerState::kDead || p.state == PlayerState::kDoor || p.state == PlayerState::kWarp || _powers.god)
        return;
    p.health = std::max(0, p.health - damage);
    if (p.health == 0) {
        kill();
        return;
    }
    const Tuning &t = _project->tuning;
    const int away = p.x < fromX ? -1 : p.x > fromX ? 1 : -p.dir;
    p.vx = away * t.knockBack;
    p.vy = -t.knockUp;
    p.jumpTicks = 0;
    p.coyote = 0;
    p.jumpBuffer = 0;
    p.platform = -1;
    p.hold = -1;
    p.holdAt = 0;
    p.state = PlayerState::kAir;
    p.stateTicks = 0;
    p.knock = kKnockTicks;
    p.noGrab = kKnockTicks;
    p.safeTicks = t.hurtTicks;
    sound(Sfx::kHurt);
}

bool World::pointsBoosted() const {
    for (int i = 0; i < _count; ++i)
        if (standing(i) && boostOf(_players[size_t(i)]) == kBoostPoints)
            return true;
    return false;
}

void World::godFall() {
    // Back where a lost life would bring them, with nothing lost.
    Player &p = me();
    const int dir = p.dir;
    const int health = p.health;
    const int boost = p.boost;
    const int boostTicks = p.boostTicks;
    p = Player{};
    p.x = _respawnX;
    p.y = _respawnY;
    p.dir = dir;
    p.health = health;
    p.boost = boost;
    p.boostTicks = boostTicks;
    p.teleporter = padUnder(p);
}

void World::flyThrough(const Controls &in, int want) {
    // Through walls and floors, nothing pulling: two pixels a tick each way, kept inside the level.
    constexpr int kFly = 2 * kUnit;
    Player &p = me();
    const int upDown = in.up == in.down ? 0 : in.up ? -1 : 1;
    if (p.state != PlayerState::kAir)
        p.stateTicks = 0;
    p.state = PlayerState::kAir;
    p.vx = p.vy = 0;
    p.jumpTicks = p.coyote = p.jumpBuffer = p.kick = p.holdAt = 0;
    p.platform = p.dropped = p.hold = -1;
    if (want != 0)
        p.dir = want;
    p.x = std::clamp(p.x + want * kFly, kPlayerHalfWidth,
                     std::max(kPlayerHalfWidth, _level.width * kTileUnits - kPlayerHalfWidth));
    p.y = std::clamp(p.y + upDown * kFly, kPlayerHeight, std::max(kPlayerHeight, _level.height * kTileUnits));
    p.water = inWater();
    touch(in);
}

void World::tickDead() {
    Player &p = me();
    // Thrown up and off the screen, through everything; out of the bottom, just gone.
    if (!p.fell) {
        p.x += p.vx;
        p.y += p.vy;
        p.vy = std::min(p.vy + 2, 64);
    }
    if (p.stateTicks >= (p.fell ? kDeathTicks / 2 : kDeathTicks))
        fallen();
}

void World::fallen() {
    // While the other plays on, the one who fell costs a life and waits for a checkpoint; else the level is lost.
    for (int i = 0; i < _count; ++i)
        if (i != _who && standing(i)) {
            me().out = true;
            _carried.lives = std::max(0, _carried.lives - 1);
            ++_lost;
            return;
        }
    _outcome = Outcome::kDied;
}

void World::comeBack(int x, int y) {
    // Only with a life to come back with: one who fell with none left stays out till there's one.
    if (_carried.lives <= 0)
        return;
    for (Player &p : _players)
        if (p.out) {
            const int dir = p.dir;
            p = Player{};
            p.x = x;
            p.y = y;
            p.dir = dir;
            p.health = fullHealth();
            p.safeTicks = kRespawnSafeTicks;
            p.teleporter = padUnder(p);
            _checkpoint = true;
        }
}

void World::keepTogether() {
    // The second, too far from the first too long, is brought to them once they stand, so the view has both.
    Player &lead = _players[0];
    Player &other = _players[1];
    const auto going = [](const Player &p) { return p.state == PlayerState::kDoor || p.state == PlayerState::kWarp; };
    const bool inPlay = standing(0) && standing(1) && !going(lead) && !going(other);
    if (!inPlay || (std::abs(lead.x - other.x) <= kApartX && std::abs(lead.y - other.y) <= kApartY)) {
        _apart = 0;
        return;
    }
    if (++_apart < kApartTicks || lead.state != PlayerState::kGround)
        return;
    const Player was = other;
    other = Player{};
    other.x = lead.x;
    other.y = lead.y;
    other.dir = was.dir;
    other.health = was.health;
    other.boost = was.boost;
    other.boostTicks = was.boostTicks;
    other.platform = lead.platform;
    other.stood = true;
    other.safeTicks = kRespawnSafeTicks;
    other.teleporter = padUnder(other);
    _apart = 0;
    sound(Sfx::kTeleport);
}

bool World::pressUp() {
    const Box body = me().box();
    for (Actor &a : _actors) {
        if (!a.alive || !body.overlaps(a.box()))
            continue;
        if (a.type == ActorType::kExit && !a.on) {
            _exitObject = a.object;
            me().x = a.x;
            me().vx = 0;
            me().state = PlayerState::kDoor;
            me().stateTicks = 0;
            sound(Sfx::kExit);
            return true;
        }
        if (a.type == ActorType::kSwitch && (a.kind & kByUp)) {
            workSwitch(a);
            return true;
        }
        if (a.type == ActorType::kSign) {
            _message = a.text;
            return true;
        }
        if (a.type == ActorType::kTeleport && a.value == 0 && !isMap())
            if (const Actor *to = teleportTarget(a)) {
                startWarp(*to);
                return true;
            }
    }
    return false;
}

const Actor *World::teleportTarget(const Actor &from) const {
    if (from.target.empty() || from.target == from.id)
        return nullptr;
    for (const Actor &to : _actors)
        if (to.alive && to.type == ActorType::kTeleport && to.id == from.target)
            return &to;
    return nullptr;
}

void World::startWarp(const Actor &to) {
    // Both go, together, so that the view keeps them; one out, dying or going in at the exit stays.
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        if (!standing(i) || p.state == PlayerState::kDoor || p.state == PlayerState::kWarp)
            continue;
        p.vx = 0;
        p.vy = 0;
        p.jumpTicks = 0;
        p.coyote = 0;
        p.jumpBuffer = 0;
        p.shootTicks = 0;
        p.lookTicks = 0;
        p.look = 0;
        p.platform = -1;
        p.dropped = -1;
        p.hold = -1;
        p.holdAt = 0;
        p.kick = 0;
        p.warpX = to.x;
        p.warpY = to.y;
        p.teleporter = int(&to - _actors.data());
        p.state = PlayerState::kWarp;
        // One not yet moved this tick counts it as moved, so that the two go in step.
        p.stateTicks = i > _who ? -1 : 0;
    }
    sound(Sfx::kTeleport);
}

void World::tickWarp() {
    Player &p = me();
    if (p.stateTicks == kWarpTicks / 2) {
        p.x = p.warpX;
        p.y = p.warpY;
    }
    // Standing where it put them, or falling if there's no floor.
    if (p.stateTicks >= kWarpTicks) {
        p.state = PlayerState::kGround;
        p.stateTicks = 0;
    }
}

bool World::warpedNow() const {
    for (int i = 0; i < _count; ++i) {
        const Player &p = _players[size_t(i)];
        if (!p.out && p.state == PlayerState::kWarp && p.stateTicks == kWarpTicks / 2)
            return true;
    }
    return false;
}

void World::touch(const Controls &in) {
    Player &p = me();
    const Box body = p.box();
    // A little smaller for what hurts, so that a near miss is a miss.
    const Box hurt = {body.left + 2 * kUnit, body.top + 3 * kUnit, body.right - 2 * kUnit, body.bottom - kUnit};
    // Hazard tiles in a block of them, solid on the given side (0 for any).
    const auto hazard = [&](int left, int top, int right, int bottom, uint8_t face) {
        for (int tx = left; tx <= right; ++tx)
            for (int ty = top; ty <= bottom; ++ty) {
                const TileInfo &info = tileAt(tx, ty);
                if (info.kind == TileKind::kHazard && (info.solid & face) == face)
                    return true;
            }
        return false;
    };
    const int across = hurt.left >> 8;
    const int acrossEnd = (hurt.right - 1) >> 8;
    const int down = hurt.top >> 8;
    const int downEnd = (hurt.bottom - 1) >> 8;
    // A solid one stops the body at its face, short of the hurt box: pressed against it, the player touches it.
    const bool onTiles = (p.state == PlayerState::kGround || p.state == PlayerState::kPogo) && p.platform < 0;
    const int under = body.bottom >> 8;
    const int ahead = body.right >> 8;
    const int behind = (body.left >> 8) - 1;
    const int above = (body.top >> 8) - 1;
    const bool pressed =
        (onTiles && body.bottom % kTileUnits == 0 && hazard(across, under, acrossEnd, under, side::kTop)) ||
        (body.right % kTileUnits == 0 && hazard(ahead, down, ahead, downEnd, side::kLeft)) ||
        (body.left % kTileUnits == 0 && hazard(behind, down, behind, downEnd, side::kRight)) ||
        (body.top % kTileUnits == 0 && hazard(across, above, acrossEnd, above, side::kBottom));
    const bool invincible = boostOf(p) == kBoostInvincible;
    // With health, the moment out of reach, a hit's or a lost life's, is out of the tiles' reach too, else a spike
    // would take it all at once.
    const bool health = p.health > 0;
    if (!_powers.god && !invincible && !(health && p.safeTicks > 0) &&
        (pressed || hazard(across, down, acrossEnd, hurt.bottom >> 8, 0) || lavaIn(hurt))) {
        harm(_project->hazardDamage, p.x);
        return;
    }
    // Back after a life lost, what moves can't kill for a while; without health, the tiles still can.
    const bool safe = p.safeTicks > 0 || _powers.god || invincible;
    // The feet as they were before this tick's fall, so that a fast one can't pass an enemy's top half between two
    // ticks, nor count as going up once it's bounced off the floor.
    const bool stomping = p.stomping && p.state == PlayerState::kPogo;
    const int feetBefore = p.stompFrom;
    int bounceFrom = -1; // the top of the highest enemy landed on that way
    Actor *reached = nullptr;
    const Actor *pad = nullptr; // a teleporter worked by touch that the body is on, as padUnder finds it
    bool anyOut = false;
    for (int i = 0; i < _count; ++i)
        anyOut = anyOut || _players[size_t(i)].out;
    const Box reach = {body.left - 2 * kUnit, body.top, body.right + 2 * kUnit, body.bottom};
    for (Actor &a : _actors) {
        if (!a.alive)
            continue;
        switch (a.type) {
        case ActorType::kItem:
            if (a.state != kItemInBox && body.overlaps(a.box()))
                collect(a);
            break;
        case ActorType::kDevice:
            if (a.on && a.value == 1 && !safe && hurt.overlaps(a.box())) {
                harm(_project->hazardDamage, a.x);
                return;
            }
            break;
        case ActorType::kWalker:
        case ActorType::kHopper:
        case ActorType::kFlyer:
        case ActorType::kCharger:
        case ActorType::kDropper:
        case ActorType::kGuard:
        case ActorType::kEnemy: {
            const EnemyType *own = gameEnemy(a);
            const bool drops = a.type == ActorType::kDropper || (own && own->move == EnemyMove::kDrop);
            if (a.state == kStunned || (drops && a.state == kHanging) || (a.type == ActorType::kEnemy && !own) ||
                !hurt.overlaps(a.box()))
                break;
            if (a.stomp && stomping && feetBefore <= a.y - a.height / 2) {
                // Landed on, it's its top that's hit, under the player's feet: a weak spot must reach it.
                const Box landed = {body.left, a.y - a.height, body.right, a.y - a.height + 2 * kUnit};
                hitEnemy(a, &landed);
                const int top = a.y - a.height;
                bounceFrom = bounceFrom < 0 ? top : std::min(bounceFrom, top);
                break;
            }
            // Invincible, the player stuns what they touch at once; a boss, with its health bar, it only can't hurt.
            if (invincible && !a.boss) {
                hitEnemy(a, nullptr, std::max(1, a.health));
                break;
            }
            if (!safe && (!own || own->harms)) {
                harm(own ? own->damage : 1, a.x);
                return;
            }
            break;
        }
        case ActorType::kDart:
            if (!safe && hurt.overlaps(a.box())) {
                // With health, a dart is spent on the one it hits; it's thrown on the way the dart was going.
                if (health)
                    hitShot(a);
                harm(std::max(1, a.value), a.vx > 0 ? p.x - 1 : a.vx < 0 ? p.x + 1 : a.x);
                return;
            }
            break;
        case ActorType::kZapper:
            if (!safe && zapperLit(a) && hurt.overlaps(beamBox(a))) {
                harm(_project->hazardDamage, a.x);
                return;
            }
            break;
        case ActorType::kCheckpoint:
            // With two, one already lit still brings back the other.
            if ((!a.on || anyOut) && body.overlaps(a.box()))
                reached = &a;
            break;
        case ActorType::kSecret:
            if (a.on && body.overlaps(a.box()))
                findSecret(a);
            break;
        case ActorType::kTeleport:
            if (a.value == 1 && !pad && body.overlaps(a.box()))
                pad = &a;
            break;
        case ActorType::kDoor:
            if (a.on && a.value > 0 && reach.overlaps(a.box()) && spendCard(a.value - 1)) {
                openArea(a);
            } else if (a.on && a.value == 0 && a.kind >= 0 && _keys[size_t(a.kind)] > 0 && reach.overlaps(a.box())) {
                --_keys[size_t(a.kind)];
                openArea(a);
            }
            break;
        case ActorType::kHolder:
            // One that asks for an item takes that in place of a gem.
            if (!a.on && body.overlaps(a.box()) &&
                (a.value > 0 ? spendCard(a.value - 1) : a.kind >= 0 && _keys[size_t(a.kind)] > 0)) {
                if (a.value == 0)
                    --_keys[size_t(a.kind)];
                a.on = true;
                sound(Sfx::kKey);
                work(a.target);
            }
            break;
        default:
            break;
        }
    }
    if (bounceFrom >= 0) {
        // Off its top, as off the ground; no higher than a ceiling lets them.
        const Tuning &t = _project->tuning;
        if (bounceFrom < p.y)
            moveUp(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, bounceFrom - p.y);
        p.vy = -(in.jump ? t.pogoHigh : t.pogo);
        p.jumpTicks = in.jump ? t.pogoHold : 0;
        sound(Sfx::kPogo);
    }
    // After all else touched, so that it isn't lit on the tick something kills the player: the world kept for it
    // would be one in which they're dying.
    if (reached && !reached->on) {
        reached->on = true;
        _checkpoint = true;
        _respawnX = reached->x;
        _respawnY = reached->y;
        sound(Sfx::kCheckpoint);
    } else if (reached && _carried.lives > 0) {
        sound(Sfx::kCheckpoint);
    }
    if (reached && anyOut)
        comeBack(reached->x, reached->y);
    // Only coming onto one: arrived on another worked by touch, the player has to step off it first.
    const int on = pad ? int(pad - _actors.data()) : -1;
    const Actor *to = pad && on != p.teleporter && !isMap() ? teleportTarget(*pad) : nullptr;
    p.teleporter = on;
    if (to)
        startWarp(*to);
}

void World::tickMap(const Controls &in) {
    Player &p = me();
    const int dx = int(in.right) - int(in.left);
    const int dy = int(in.down) - int(in.up);
    if (dx != 0 || dy != 0) {
        p.mapDx = dx;
        p.mapDy = dy;
        const int speed = dx != 0 && dy != 0 ? kMapDiagonal : kMapSpeed;
        const int fromX = p.x;
        const int fromY = p.y;
        moveAcross(p.x, p.y, kMapHalfWidth, kMapHeight, dx * speed, 0);
        stopAtBlockers(p, fromX, p.y);
        if (dy < 0) {
            moveUp(p.x, p.y, kMapHalfWidth, kMapHeight, -speed);
        } else if (dy > 0) {
            // From above, any solid tile is in the way, whatever its sides.
            const int y = p.y + speed;
            bool blocked = false;
            for (int tx = (p.x - kMapHalfWidth) >> 8; tx <= (p.x + kMapHalfWidth - 1) >> 8; ++tx)
                for (int ty = ((p.y - 1) >> 8) + 1; ty <= (y - 1) >> 8; ++ty)
                    if (tileAt(tx, ty).solid) {
                        p.y = ty * kTileUnits;
                        blocked = true;
                    }
            if (!blocked)
                p.y = y;
        }
        stopAtBlockers(p, p.x, fromY);
        ++p.walkTicks;
    } else {
        p.walkTicks = 0;
    }
    // The last entrance stood on is where a wanderer sends the player back to.
    const Box feet = p.box();
    for (const Actor &a : _actors)
        if (a.alive && a.type == ActorType::kEntrance && feet.overlaps(a.box())) {
            _respawnX = a.x;
            _respawnY = a.y;
        }
    if (meetWanderers())
        return;
    if (pressed(in.jump, was().jump) || pressed(in.shoot, was().shoot) || pressed(in.pogo, was().pogo))
        mapAction();
}

void World::stopAtBlockers(Player &p, int fromX, int fromY) {
    // A wall to the feet, stopped at its side: one moved in from, as when put on it, is walked out of.
    for (const Actor &a : _actors) {
        if (!a.alive || a.type != ActorType::kBlocker)
            continue;
        const Box b = a.box();
        Player was = p;
        was.x = fromX;
        was.y = fromY;
        if (!p.box().overlaps(b) || was.box().overlaps(b))
            continue;
        if (p.x != fromX)
            p.x = p.x > fromX ? b.left - kMapHalfWidth : b.right + kMapHalfWidth;
        else
            p.y = p.y > fromY ? b.top : b.bottom + kMapHeight;
    }
}

bool World::meetWanderers() {
    Player &p = me();
    if (p.safeTicks > 0)
        return false;
    const Box feet = p.box();
    for (const Actor &a : _actors) {
        if (!a.alive || a.type != ActorType::kWanderer || !feet.overlaps(a.box()))
            continue;
        if (!a.text.empty()) {
            _enter = a.text;
            _outcome = Outcome::kEnter;
            sound(Sfx::kEnter);
        } else {
            placePlayer(_respawnX, _respawnY);
            sound(Sfx::kTeleport);
        }
        return true;
    }
    return false;
}

void World::mapAction() {
    const Box feet = me().box();
    for (const Actor &a : _actors) {
        if (!a.alive || !feet.overlaps(a.box()))
            continue;
        if (a.type == ActorType::kEntrance) {
            if (!a.on && a.value == 0) {
                sound(Sfx::kBump);
                return;
            }
            _enter = a.text;
            _outcome = Outcome::kEnter;
            sound(Sfx::kEnter);
            return;
        }
        if (a.type == ActorType::kTeleport) {
            for (const Actor &to : _actors)
                if (to.alive && to.type == ActorType::kTeleport && !a.target.empty() && to.id == a.target) {
                    me().x = to.x;
                    me().y = to.y;
                    _respawnX = to.x;
                    _respawnY = to.y;
                    // As anywhere else the player is put, a moment to step out of a wanderer's way.
                    if (wanderers())
                        me().safeTicks = kRespawnSafeTicks;
                    sound(Sfx::kTeleport);
                    return;
                }
        }
        if (a.type == ActorType::kSign) {
            _message = a.text;
            return;
        }
    }
    // A blocker is never stood on: touching it on any side, it says its message.
    const Box reach = {feet.left - kUnit, feet.top - kUnit, feet.right + kUnit, feet.bottom + kUnit};
    for (const Actor &a : _actors)
        if (a.alive && a.type == ActorType::kBlocker && reach.overlaps(a.box())) {
            if (a.text.empty())
                sound(Sfx::kBump);
            else
                _message = a.text;
            return;
        }
}

} // namespace reluva::platformer

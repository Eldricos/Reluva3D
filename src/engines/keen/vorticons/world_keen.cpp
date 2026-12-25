// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Keen does in a level. See
// docs/engines/keen/systems/vorticons-keen.md.

#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::keen::vorticons {

namespace {

// How a tile is to stand on, by its top.
constexpr int kGround = 1;
constexpr int kIceGround = 3;

constexpr int kSliding = 0xb4;
constexpr int kJumpSpeed = 0x78; // the most sideways as he jumps
constexpr int kPogoSpeed = 0xc8;
constexpr int kHalfTile = kTile / 2;

} // namespace

void World::steer(Object &o, int change) {
    const int way = _controls.sideways();
    if (!way)
        return;
    accelerate(o, way * change);
    // Until he goes that way it counts as nothing held.
    if (o.speedX * way < 0)
        _controls.direction = Controls::kNoDirection;
}

void World::slowDown(Object &o, int change) const {
    const int way = o.speedX > 0 ? 1 : o.speedX < 0 ? -1 : 0;
    if (!way)
        return;
    accelerate(o, -way * change);
    if (o.speedX * way < 0)
        o.speedX = 0;
}

void World::startCrouch(Object &o) const {
    o.next = o.speedX;
    o.speedX = 0;
    o.own = 0;
    o.time = 0;
    o.firstPicture = _facing < 0 ? sprite::kCrouchLeft : sprite::kCrouchRight;
    o.action = Action::kCrouch;
}

void World::startShooting(Object &o) const {
    o.action = Action::kShoot;
    o.moveX = 0;
    o.own = 0;
    o.time = 0;
    o.picture = _facing > 0 ? sprite::kShootRight : sprite::kShootLeft;
}

void World::startPogo(Object &o) const {
    o.time = 0;
    o.own = o.speedX;
    o.speedX = 0;
    if (_progress.pogo)
        o.action = Action::kPogoGround;
}

// Standing, walking and sliding (0x3867).
void World::walk(Object &o) {
    int ground = kGround;
    if (!o.stood) {
        const int row = tileOf(o.box.bottom) + 1;
        for (int column = tileOf(o.box.left); column <= tileOf(o.box.right); ++column)
            if (const int top = infoAt(column, row).top; top > kGround)
                ground = top;
    }
    if (_controls.jump)
        startCrouch(o);
    if (ground < kIceGround)
        steer(o, 2);
    if (ground == kGround && _controls.direction == Controls::kNoDirection)
        slowDown(o, 3);
    if (ground == kIceGround && _facing != 0)
        o.speedX = int16_t(_facing > 0 ? kSliding : -kSliding);

    const uint32_t clock = _console.lastStep();
    if (o.speedX == 0) {
        o.picture = _facing < 0 ? sprite::kWalkLeft : sprite::kWalkRight;
    } else {
        o.picture = o.speedX > 0 ? sprite::kWalkRight : sprite::kWalkLeft;
        if (ground < kIceGround)
            o.picture = int16_t(o.picture + (clock >> 4 & 3));
        _facing = o.speedX;
        if ((clock >> 4 & 1) && ground < kIceGround)
            _console.play(clock >> 5 & 1 ? sound::kOtherStep : sound::kStep);
    }

    fall(o);
    const unsigned sides = move(o);
    keepOnMap(o);
    if ((sides & (kLeftSide | kRightSide)) && (clock >> 4 & 1))
        _console.play(sound::kBump);
    if (!(sides & kBottomSide) && !o.stood) {
        o.action = Action::kAir;
        _console.play(sound::kFallOff);
        return;
    }
    if (_controls.jump)
        startCrouch(o);
    if (pogoPressed()) {
        if (_atSwitch)
            useSwitch(o);
        else
            startPogo(o);
    }
    if (pogoPressed() && _controls.jump && !_lastControls.jump)
        startShooting(o);
    if (o.stood)
        --o.stood;
}

// Down before a jump, which is higher the longer the button is held (0x3b8b).
void World::crouch(Object &o) {
    constexpr int kPictureTicks = 6;
    constexpr int kLeast = 0xc;
    constexpr int kWhole = 0x24;
    o.picture = int16_t(o.firstPicture + o.time / kPictureTicks);
    if (_controls.jump)
        o.own = int16_t(o.own + _ticks * 6);
    else if (o.time < kLeast)
        o.time = int16_t(2 * kLeast - o.time);
    if (const int way = _controls.sideways())
        o.next =
            int16_t(way > 0 ? std::min(o.next + _ticks * 2, kJumpSpeed) : std::max(o.next - _ticks * 2, -kJumpSpeed));
    o.speedX = 0;
    o.time = int16_t(o.time + _ticks);
    if (o.time >= kWhole) {
        o.action = Action::kAir;
        o.speedY = int16_t(o.speedY - o.own);
        o.speedX = o.next;
        _console.play(sound::kJump);
    }
    fall(o);
    move(o);
    keepOnMap(o);
    if (_controls.jump && _controls.pogo)
        startShooting(o);
}

// Jumping and falling (0x3c99).
void World::air(Object &o) {
    steer(o, 2);
    if (_controls.direction == Controls::kNoDirection)
        slowDown(o, 1);
    o.picture = _facing > 0 ? sprite::kJumpRight : sprite::kJumpLeft;
    if (o.speedX != 0)
        _facing = o.speedX;
    fall(o);
    const unsigned sides = move(o);
    if ((sides & (kLeftSide | kRightSide)) && (_console.lastStep() >> 4 & 1))
        _console.play(sound::kBump);
    if (sides & kBottomSide) {
        o.action = Action::kWalk;
        _console.play(sound::kLand);
        return;
    }
    if (sides & kTopSide)
        _console.play(sound::kBumpHead);
    keepOnMap(o);
    if (pogoPressed()) {
        if (_atSwitch)
            useSwitch(o);
        else if (_progress.pogo)
            o.action = Action::kPogoAir;
    }
    if (pogoPressed() && _controls.jump && !_lastControls.jump)
        startShooting(o);
}

// The raygun out, with a shot from it or without (0x3e12).
void World::shoot(Object &o) {
    constexpr int kWhole = 0x1e;
    o.time = int16_t(o.time + _ticks);
    if (!o.own && o.time > 1) {
        if (_progress.shots) {
            _console.play(sound::kShoot);
            --_progress.shots;
            addKeenShot(o);
        } else {
            _console.play(sound::kNoShots);
        }
        o.own = 1;
    }
    if (o.time > kWhole && !_controls.button())
        o.action = Action::kWalk;
    slowDown(o, 1);
    fall(o);
    move(o);
    keepOnMap(o);
}

// On the pogo stick, off the ground (0x3ec8).
void World::pogoAir(Object &o) {
    _controls = _console.controls();
    steer(o, 1);
    if (_controls.jump && o.speedY < 0)
        fallBy(o, kPogoSpeed, -1);
    if (_game.god && _controls.jump)
        o.speedY = -kPogoSpeed;
    if (o.speedX != 0)
        _facing = o.speedX;
    o.firstPicture = _facing < 0 ? sprite::kPogoLeft : sprite::kPogoRight;
    o.picture = o.firstPicture;
    fall(o);
    const unsigned sides = move(o);
    if ((sides & (kLeftSide | kRightSide)) && (_console.lastStep() >> 4 & 1))
        _console.play(sound::kBump);
    if (sides & kBottomSide) {
        o.action = Action::kPogoGround;
        o.time = 0;
        o.own = o.speedX;
        o.speedX = 0;
    }
    if (sides & kTopSide)
        _console.play(sound::kBumpHead);
    keepOnMap(o);
    if (pogoPressed()) {
        if (_atSwitch)
            useSwitch(o);
        else
            o.action = Action::kAir;
    }
    if (_controls.jump && _controls.pogo)
        startShooting(o);
    if (o.stood)
        --o.stood;
}

// The pogo stick on the ground, until it goes up again (0x4054).
void World::pogoGround(Object &o) {
    constexpr int kWhole = 0x16;
    o.speedX = 0;
    o.moveX = 0;
    o.picture = int16_t(o.firstPicture + 1);
    o.time = int16_t(o.time + _ticks);
    if (o.time > kWhole) {
        o.action = Action::kPogoAir;
        o.stood = 0;
        o.speedY = int16_t(o.speedY - kPogoSpeed);
        o.speedX = o.own;
        _console.play(sound::kJump);
    }
    if (pogoPressed())
        o.action = Action::kWalk;
    if (_controls.jump && _controls.pogo)
        startShooting(o);
    move(o);
    o.stood = 0;
}

// Hit by ice (0x26fe).
void World::frozen(Object &o) {
    constexpr int kThawing = 0x32;
    o.picture = int16_t(sprite::kFrozen + (_console.lastStep() >> 5 & 1));
    o.time = int16_t(o.time - _ticks);
    if (o.time < 0) {
        o.picture = sprite::kThawed;
        if (o.time < -kThawing)
            o.action = Action::kWalk;
    }
    fall(o);
    move(o);
    keepOnMap(o);
}

// Out through the door, which covers him; its place is in his own numbers (0x40ef).
void World::leave(Object &o) {
    constexpr int kSpeed = 0x3c;
    o.moveX = int16_t(_ticks * kSpeed);
    o.picture = int16_t(sprite::kWalkRight + (_console.lastStep() >> 4 & 3));
    _facing = o.speedX;
    const int32_t x = o.time * kTile;
    const int32_t y = o.own * kTile;
    _game.scene.addTile(x, y, tile::kDoorway);
    _game.scene.addTile(x, y + kTile, tile::kDoorway);
    _game.scene.addTile(x + kTile, y, tile::kNothing);
    _game.scene.addTile(x + kTile, y + kTile, tile::kNothing);
    if (o.x >= x) {
        o.kind = Kind::kNone;
        _leaving = 1;
    }
}

// Lying, then flying off the screen (0x41f8).
void World::die(Object &o) {
    constexpr int kLying = 0xc8;
    o.time = int16_t(o.time + _ticks);
    if (o.time >= kLying) {
        o.time = -999;
        o.speedX = int16_t(_random.next() - 0x80);
        o.speedY = -400;
    }
    o.picture = int16_t(sprite::kDead + (_console.lastStep() >> 4 & 1));
    o.moveX = int16_t(o.speedX * _ticks);
    o.moveY = int16_t(o.speedY * _ticks);
    if (o.box.bottom < _view.y)
        o.kind = Kind::kNone;
}

void World::keepOnMap(Object &o) {
    // Not all the way at the left.
    constexpr int32_t kLeft = View::kEdge + 8;
    if (o.x < kLeft || o.x > _keenRight) {
        o.moveX = 0;
        o.speedX = 0;
        o.x = o.x < kLeft ? kLeft : _keenRight;
    }
    if (o.y < View::kEdge) {
        o.moveY = 0;
        o.speedY = 0;
        o.y = View::kEdge;
    } else if (o.y > _keenBottom) {
        _console.play(sound::kFallOff);
        _console.waitForSound();
        // As killKeen, but god mode doesn't help, and what's falling goes on
        // falling (0x42ac).
        o.action = Action::kDie;
        o.contact = Contact::kNothing;
        o.y += kHalfTile;
        o.speedX = 0;
        o.time = 0;
        o.picture = sprite::kDead;
        _console.play(sound::kDie);
    }
}

void World::killKeen() {
    if (_game.god)
        return;
    Object &o = keen();
    o.action = Action::kDie;
    o.contact = Contact::kNothing;
    o.y += kHalfTile;
    o.speedX = 0;
    o.speedY = 0;
    o.time = 0;
    o.picture = sprite::kDead;
    _console.play(sound::kDie);
}

// What others do to him (0x45c4).
void World::keenMeets(Object &o, Object &other) {
    constexpr int kPush = 0xf0;
    const auto push = [&] {
        o.speedY = 0;
        o.speedX = int16_t(other.speedX > 0 ? kPush : -kPush);
        _console.play(sound::kPushed);
    };
    switch (other.kind) {
    case Kind::kYorp:
        if (other.action == Action::kYorpStunned)
            break;
        if (o.speedY > 0 && o.y + kHalfTile <= other.y) {
            other.action = Action::kYorpStunned;
            other.time = 0;
            o.speedY = 0;
            o.action = Action::kWalk;
            _console.play(sound::kStun);
        } else {
            push();
        }
        break;
    case Kind::kButler:
    case Kind::kTank:
        push();
        break;
    case Kind::kTankShot:
        if (o.action == Action::kFrozen) {
            o.time = 0;
            break;
        }
        [[fallthrough]];
    case Kind::kGarg:
    case Kind::kVorticon:
        killKeen();
        break;
    case Kind::kIce:
        o.action = Action::kFrozen;
        o.speedX = other.speedX;
        o.speedY = other.speedY;
        o.time = 0x320;
        _console.play(sound::kFreeze);
        break;
    default:
        break;
    }
}

} // namespace reluva::keen::vorticons

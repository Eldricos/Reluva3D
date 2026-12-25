// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 3's creatures. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/episode_world.h"

namespace reluva::keen::vorticons::episode3 {

// (0x440c)
void EpisodeWorld::motherWalk(Object &o) {
    o.picture = int16_t((o.speedX > 0 ? sprite::kMotherRight : sprite::kMotherLeft) + (_console.lastStep() >> 4 & 1));
    if (_random.next() < _ticks) {
        // She turns round once she has breathed.
        o.next = int16_t(-o.speedX);
        o.speedX = 0;
        o.own = 0;
        o.time = 0;
        o.action = Action::kMotherShoot;
    }
    fall(o);
    const unsigned sides = move(o);
    if (!(sides & kBottomSide)) {
        o.speedX = int16_t(-o.speedX);
        o.x += o.speedX * 2;
    }
    turn(o, sides, kMotherSpeed);
}

void EpisodeWorld::motherShoot(Object &o) {
    constexpr int kBreathingIn = 30;
    constexpr int kWhole = 50;
    o.picture = o.next < 0 ? sprite::kMotherFireLeft : sprite::kMotherFireRight;
    o.time = int16_t(o.time + _ticks);
    if (o.time < kBreathingIn)
        return;
    if (!o.own) {
        o.own = 1;
        breatheFire(o);
    }
    if (o.time > kWhole) {
        o.speedX = o.next;
        o.action = Action::kMotherWalk;
    }
}

// (0x453e)
void EpisodeWorld::breatheFire(const Object &o) {
    constexpr int kSpeed = 150;
    constexpr int32_t kBelow = 13 * kPixel;
    const bool left = o.next < 0;
    const int32_t y = o.y - kPixel;
    _console.play(sound::kTankShoots);
    Object &fire = addObject();
    fire.kind = Kind::kEnemyShot;
    fire.x = o.x;
    fire.y = y + kBelow;
    fire.action = Action::kFireFly;
    fire.contact = Contact::kEnemyShot;
    // Its first picture, as it's no use for a time.
    fire.time = left ? sprite::kFireLeft : sprite::kFireRight;
    fire.picture = fire.time;
    startShot(fire, o.x, y, left ? -kSpeed : kSpeed);
}

void EpisodeWorld::fireFly(Object &o) {
    o.picture = int16_t(o.time + (_console.lastStep() >> 3 & 1));
    flyShot(o);
}

void EpisodeWorld::startSinging(Object &o) const {
    o.next = o.speedX;
    o.speedX = 0;
    o.own = 0;
    o.time = 0;
    o.action = Action::kMeepSing;
}

// (0x4746)
void EpisodeWorld::meepWalk(Object &o) {
    o.picture = int16_t((o.speedX > 0 ? sprite::kMeepRight : sprite::kMeepLeft) + (_console.lastStep() >> 4 & 1));
    if (_random.next() < _ticks)
        startSinging(o);
    fall(o);
    const unsigned sides = move(o);
    if (!(sides & kBottomSide))
        startSinging(o);
    turn(o, sides, kMeepSpeed);
}

void EpisodeWorld::meepSing(Object &o) {
    constexpr int kBreathingIn = 60;
    constexpr int kWhole = 80;
    constexpr int kWaveSpeed = 200;
    const bool left = o.next < 0;
    o.picture = left ? sprite::kMeepSingLeft : sprite::kMeepSingRight;
    o.time = int16_t(o.time + _ticks);
    if (o.time < kBreathingIn)
        return;
    if (!o.own) {
        o.own = 1;
        _console.play(sound::kWave);
        Object &wave = addObject();
        wave.kind = Kind::kWave;
        wave.x = left ? o.x : o.x + kTile;
        wave.y = o.y + kTile / 4;
        wave.speedX = left ? -kWaveSpeed : kWaveSpeed;
        wave.time = left ? sprite::kWaveLeft : sprite::kWaveRight; // as a fire's
        wave.picture = wave.time;
        wave.action = Action::kWaveFly;
    }
    if (o.time > kWhole) {
        o.speedX = o.next;
        o.action = Action::kMeepWalk;
    }
}

// Through walls (0x48d2).
void EpisodeWorld::waveFly(Object &o) const {
    o.picture = int16_t(o.time + (_console.lastStep() >> 3 & 1));
    o.moveX = int16_t(o.speedX * _ticks);
}

// On the spot, until Keen is about as high as it is (0x48f7).
void EpisodeWorld::ninjaStand(Object &o) {
    constexpr int16_t kSpeed = 250;
    constexpr int32_t kNear = 5 * kTile;
    constexpr int kHighestJump = 350;
    const bool right = o.x < keen().x;
    o.speedX = right ? kSpeed : -kSpeed;
    o.picture = int16_t((right ? sprite::kNinjaRight : sprite::kNinjaLeft) + (_console.lastStep() >> 5 & 1));
    const int32_t below = keen().y - o.y;
    if (below > kNear || below < -kNear)
        return;
    if (_random.next() < _ticks * 3) {
        o.speedY = int16_t(-_random.upTo(kHighestJump));
        o.action = Action::kNinjaJump;
    }
}

void EpisodeWorld::ninjaJump(Object &o) {
    o.picture = o.speedX > 0 ? sprite::kNinjaJumpRight : sprite::kNinjaJumpLeft;
    fall(o);
    if (move(o) & kBottomSide)
        o.action = Action::kNinjaStand;
}

// (0x4a0c)
void EpisodeWorld::foobWalk(Object &o) {
    constexpr int kSeenAcross = 19;
    constexpr int kSeenDown = 12;
    o.picture = int16_t((o.speedX > 0 ? sprite::kFoobRight : sprite::kFoobLeft) + (_console.lastStep() >> 5 & 1));
    const int x = tileOf(o.x) - _viewTileX;
    const int y = tileOf(o.y) - _viewTileY;
    if (x > 0 && y > 0 && x < kSeenAcross && _random.next() < _ticks * 2 && y < kSeenDown) {
        o.time = 0;
        o.action = Action::kFoobScared;
        _console.play(sound::kFoob);
    }
    fall(o);
    turn(o, move(o), kFoobSpeed);
}

void EpisodeWorld::foobScared(Object &o) {
    constexpr int16_t kRunning = 250;
    constexpr int kWhole = 24;
    o.picture = int16_t(sprite::kFoobScared + _console.lastStep() / 10 % 2);
    o.time = int16_t(o.time + _ticks);
    if (o.time <= kWhole)
        return;
    o.speedX = o.x > keen().x ? kRunning : -kRunning;
    o.action = Action::kFoobRun;
}

// At a wall it all but stops, turned round (0x4ad8).
void EpisodeWorld::foobRun(Object &o) {
    o.picture = int16_t((o.speedX > 0 ? sprite::kFoobRight : sprite::kFoobLeft) + (_console.lastStep() >> 3 & 1));
    fall(o);
    const unsigned sides = move(o);
    if (sides & kLeftSide)
        o.speedX = -1;
    else if (sides & kRightSide)
        o.speedX = 1;
}

void EpisodeWorld::wake(Object &o) {
    if (o.action != Action::kFoobRun)
        return;
    o.action = Action::kFoobWalk;
    o.speedX = o.x > keen().x ? kFoobSpeed : -kFoobSpeed;
}

// (0x4c0b)
void EpisodeWorld::bounce(Object &o) const {
    const unsigned sides = move(o);
    turn(o, sides, kBallSpeed);
    if (sides & kBottomSide)
        o.speedY = -kBallSpeed;
    if (sides & kTopSide)
        o.speedY = kBallSpeed;
}

// It waits at each end but the lower one (0x4c47).
void EpisodeWorld::platformFly(Object &o) {
    o.picture = int16_t(sprite::kPlatform + (_console.lastStep() >> 5 & 1));
    const unsigned sides = move(o);
    if (sides & (kLeftSide | kRightSide)) {
        o.own = sides & kLeftSide ? kPlatformSpeed : -kPlatformSpeed;
        o.next = 0;
        o.speedX = 0;
        o.time = 0;
        o.action = Action::kPlatformWait;
    }
    if (sides & kTopSide) {
        o.own = 0;
        o.next = kPlatformSpeed;
        o.speedY = 0;
        o.time = 0;
        o.action = Action::kPlatformWait;
    } else if (sides & kBottomSide) {
        o.speedY = -kPlatformSpeed;
    }
}

void EpisodeWorld::platformWait(Object &o) {
    constexpr int kWhole = 75;
    o.time = int16_t(o.time + _ticks);
    if (o.time <= kWhole)
        return;
    o.speedX = o.own;
    o.speedY = o.next;
    o.action = Action::kPlatformFly;
}

// To its side that his middle is on. What he already moves down he moves once more (0x6877).
void EpisodeWorld::shoveKeen(Object &o, const Object &other) {
    const bool left = (o.box.left + o.box.right) / 2 < (other.box.left + other.box.right) / 2;
    o.moveX = int16_t(left ? other.box.left - o.box.right - 1 : other.box.right - o.box.left + 1);
    moveKeen(o);
}

// (0x4d34, 0x4d9b)
void EpisodeWorld::shootCannon(Thing &cannon) {
    constexpr int kBetween = 400;
    constexpr int16_t kSpeed = 400;
    cannon.time = int16_t(cannon.time + _ticks);
    if (cannon.time < kBetween)
        return;
    cannon.time = int16_t(cannon.time - kBetween);
    _console.play(sound::kTankShoots);
    const bool right = cannon.action == ThingAction::kShootRight;
    Object &shot = addObject();
    shot.kind = Kind::kEnemyShot;
    shot.action = Action::kCannonFly;
    shot.x = cannon.x + (right ? 0 : 4 * kPixel);
    shot.y = cannon.y + (right ? 3 * kPixel : 0);
    shot.picture = right ? sprite::kCannonRight : sprite::kCannonDown;
    (right ? shot.speedX : shot.speedY) = kSpeed;
}

} // namespace reluva::keen::vorticons::episode3

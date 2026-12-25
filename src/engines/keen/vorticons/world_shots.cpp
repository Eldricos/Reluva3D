// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Shots in a level, Keen's and the others'. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/world.h"

namespace reluva::keen::vorticons {

void World::burst(Object &shot) {
    shot.action = Action::kBurst;
    shot.time = 0;
    shot.picture = _random.next() > 0x80 ? sprite::kBurstOne : sprite::kBurstOther;
}

// One that starts against a wall goes no further; it looks in the row below
// the top of whoever shoots (0x46ba).
void World::startShot(Object &shot, const Object &from, int speed) {
    shot.action = Action::kFly;
    shot.speedX = int16_t(speed);
    const int x = tileOf(from.x);
    const int y = tileOf(from.y) + 1;
    if (speed < 0 ? !infoAt(x, y).left : !infoAt(x + 1, y).right)
        return;
    _console.play(sound::kShotHits);
    shot.kind = Kind::kBurst;
    burst(shot);
}

void World::addKeenShot(const Object &o) {
    constexpr int kSpeed = 400;
    Object &shot = addObject();
    shot.kind = Kind::kShot;
    shot.x = o.x;
    shot.y = o.y + 9 * kPixel;
    shot.contact = Contact::kShot;
    shot.picture = sprite::kShot;
    startShot(shot, o, _facing < 0 ? -kSpeed : kSpeed);
}

void World::addTankShot(const Object &o, int speed) {
    Object &shot = addObject();
    shot.kind = Kind::kTankShot;
    shot.x = o.x;
    shot.y = o.y + 5 * kPixel;
    shot.contact = Contact::kTankShot;
    shot.picture = sprite::kTankShot;
    startShot(shot, o, speed);
}

void World::flyShot(Object &o) {
    if (!move(o))
        return;
    _console.play(sound::kShotHits);
    o.kind = Kind::kBurst;
    burst(o);
}

void World::shotMeets(Object &o, const Object &other, Kind ignored) {
    if (other.kind == ignored || other.kind == Kind::kSpent)
        return;
    _console.play(sound::kShotHits);
    o.contact = Contact::kNothing;
    burst(o);
}

} // namespace reluva::keen::vorticons

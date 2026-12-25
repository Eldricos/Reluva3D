// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Shots in a level, Keen's and the others'. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>

namespace reluva::keen::vorticons {

void World::burst(Object &shot) {
    shot.action = Action::kBurst;
    shot.time = 0;
    shot.picture = _random.next() > 0x80 ? _rules.burstOne : _rules.burstOther;
}

// (0x47ee in episodes 2 and 3)
void World::burstTile(int x, int y, uint16_t tile) {
    _console.play(sound::kShotHits);
    Object &o = addObject();
    o.kind = Kind::kSpent;
    o.x = x * kTile;
    o.y = y * kTile;
    burst(o);
    setTile(x, y, tile);
}

// (0x46ba)
void World::startShot(Object &shot, int32_t x, int32_t y, int speed) {
    shot.speedX = int16_t(speed);
    // It looks in the row below, wherever the shot itself is.
    const int column = tileOf(x);
    const int row = tileOf(y) + 1;
    if (speed < 0 ? !infoAt(column, row).left : !infoAt(column + 1, row).right)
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
    shot.action = Action::kFly;
    shot.contact = Contact::kShot;
    shot.picture = _rules.shot;
    startShot(shot, o.x, o.y, _facing < 0 ? -kSpeed : kSpeed);
}

void World::addEnemyShot(int32_t x, int32_t y, int32_t below, int speed) {
    Object &shot = addObject();
    shot.kind = Kind::kEnemyShot;
    shot.x = x;
    shot.y = y + below;
    shot.action = Action::kFly;
    shot.contact = Contact::kEnemyShot;
    shot.picture = _rules.enemyShot;
    startShot(shot, x, y, speed);
}

void World::flyShot(Object &o) {
    if (!move(o))
        return;
    _console.play(sound::kShotHits);
    o.kind = Kind::kBurst;
    burst(o);
}

void World::shotMeets(Object &o, const Object &other) {
    if (other.kind == Kind::kSpent)
        return;
    if (o.contact == Contact::kShot ? other.kind == Kind::kKeen
                                    : std::ranges::find(_rules.shooters, other.kind) != _rules.shooters.end())
        return;
    _console.play(sound::kShotHits);
    o.contact = Contact::kNothing;
    burst(o);
}

} // namespace reluva::keen::vorticons

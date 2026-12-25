// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What creatures of more than one episode do. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/world.h"

#include <cstdlib>

namespace reluva::keen::vorticons {

namespace {

constexpr int kVorticonRunning = 0x78;
// A Vorticon's sprites, from its first.
constexpr int kRight = 4;
constexpr int kJumpRight = 10;
constexpr int kJumpLeft = 11;
constexpr int kDead = 12;
// A youth's.
constexpr int kYouthJumpLeft = 3;
constexpr int kYouthRight = 4;
constexpr int kYouthJumpRight = 7;
constexpr int kYouthDead = 8;

} // namespace

void World::kill(Object &o, int16_t picture, int pictures) {
    o.time = 0;
    o.own = int16_t(pictures);
    o.picture = picture;
    o.action = Action::kFall;
    o.contact = Contact::kNothing;
}

void World::kill(Object &o, int16_t picture, int pictures, int sound) {
    kill(o, picture, pictures);
    _console.play(sound);
}

int16_t World::towardsKeen(const Object &o, int speed) const {
    return int16_t(o.x > _objects.front().x ? -speed : speed);
}

void World::turn(Object &o, unsigned sides, int speed) const {
    if (sides & kRightSide)
        o.speedX = int16_t(-speed);
    if (sides & kLeftSide)
        o.speedX = int16_t(speed);
}

void World::flashBorder() {
    Thing &border = addThing();
    border.kind = ThingKind::kBorder;
    border.action = ThingAction::kFlash;
}

void World::actVorticon(Object &o, int16_t first) {
    if (o.action == Action::kVorticonWalk)
        vorticonWalk(o, first);
    else if (o.action == Action::kVorticonJump)
        vorticonJump(o, first);
    else
        vorticonLook(o, first);
}

void World::killVorticon(Object &o, int16_t first) {
    kill(o, int16_t(first + kDead), _rules.laterVorticons ? 2 : 6, sound::kVorticonDies);
}

void World::vorticonWalk(Object &o, int16_t first) {
    constexpr int kHighestJump = 300;
    o.picture = int16_t((o.speedX > 0 ? first + kRight : first) + (_console.lastStep() >> 4 & 3));
    if (_random.next() < _ticks * 2 && !(_rules.laterVorticons && _console.light() == Light::kDim)) {
        o.speedY = int16_t(-_random.upTo(kHighestJump));
        o.action = Action::kVorticonJump;
    } else if (_random.next() < _ticks * 2) {
        const int speed = std::abs(o.speedX);
        const int other = speed == kVorticonSpeed     ? kVorticonRunning
                          : speed == kVorticonRunning ? kVorticonSpeed
                                                      : speed;
        o.speedX = int16_t(o.speedX < 0 ? -other : other);
    }
    fall(o);
    const unsigned sides = move(o);
    turn(o, sides, kVorticonSpeed);
    if (_rules.laterVorticons && !(sides & kBottomSide))
        o.action = Action::kVorticonJump;
}

void World::vorticonJump(Object &o, int16_t first) {
    o.picture = int16_t(first + (o.speedX > 0 ? kJumpRight : kJumpLeft));
    fall(o);
    const unsigned sides = move(o);
    if (sides & kBottomSide) {
        o.action = Action::kVorticonLook;
        o.time = 0;
    }
    turn(o, sides, kVorticonSpeed);
}

void World::vorticonLook(Object &o, int16_t first) {
    constexpr int kWhole = 80;
    o.speedX = 0;
    o.picture = int16_t(first + kVorticonLook + (_console.lastStep() >> 5 & 3));
    o.time = int16_t(o.time + _ticks);
    if (o.time >= kWhole) {
        o.speedX = towardsKeen(o, kVorticonSpeed);
        o.action = Action::kVorticonWalk;
    }
    fall(o);
    move(o);
}

// Episode 2's (0x3fcc, 0x404c).
void World::actYouth(Object &o, int16_t first) {
    constexpr int kHighestJump = 400;
    const bool right = o.speedX > 0;
    const bool jumping = o.action == Action::kYouthJump;
    if (jumping) {
        o.picture = int16_t(first + (right ? kYouthJumpRight : kYouthJumpLeft));
    } else {
        o.picture = int16_t(first + (right ? kYouthRight : 0) + (_console.lastStep() >> 4 & 3));
        if (_random.next() < _ticks * 3) {
            o.speedY = int16_t(-_random.upTo(kHighestJump));
            o.action = Action::kYouthJump;
        }
    }
    fall(o);
    const unsigned sides = move(o);
    if (jumping && (sides & kBottomSide))
        o.action = Action::kYouthWalk;
    if (!jumping && !(sides & kBottomSide))
        o.action = Action::kYouthJump;
    turn(o, sides, kYouthSpeed);
}

void World::killYouth(Object &o, int16_t first) {
    kill(o, int16_t(first + kYouthDead), 2, sound::kVorticonDies);
}

} // namespace reluva::keen::vorticons

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 1's creatures. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/world.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::keen::vorticons {

namespace {

constexpr int kHalfTile = kTile / 2;
constexpr int kYorpSpeed = 0x3c;
constexpr int kGargSpeed = 0x3c;
constexpr int kGargRunning = 0xdc;
constexpr int kVorticonSpeed = 0x5a;
constexpr int kVorticonRunning = 0x78;
constexpr int kRobotSpeed = 0x5a;
// How many hits a Vorticon takes besides the last, the commander in level 16 among them.
constexpr int kVorticonHits = 3;
constexpr int kCommanderHits = 0x68;
constexpr int kCommanderLevel = 16;

} // namespace

// Episode 1's numbers in levels (0x15eb).
void World::addCreature(int number, int x, int y) {
    enum { kYorp = 1, kGarg, kVorticon, kButler, kTank, kFirstCannon, kLastCannon = 9, kChain };
    if (number >= kFirstCannon && number <= kLastCannon) {
        Thing &cannon = addThing();
        cannon.kind = ThingKind::kIceCannon;
        cannon.action = ThingAction::kThrow;
        cannon.x = x;
        cannon.y = y;
        cannon.time = int16_t(number - kFirstCannon);
        return;
    }
    if (number < kYorp || number > kChain)
        return;
    Object &o = addObject();
    o.x = x * kTile;
    o.y = y * kTile;
    // Keen's place is the one he has so far: he may be placed after it.
    const bool pastKeen = o.x >= keen().x;
    switch (number) {
    case kYorp:
        o.kind = Kind::kYorp;
        o.y += kHalfTile;
        o.action = Action::kYorpWalk;
        o.contact = Contact::kYorp;
        o.speedX = pastKeen ? -kYorpSpeed : kYorpSpeed;
        o.picture = sprite::kYorpLook;
        break;
    case kGarg:
        o.kind = Kind::kGarg;
        o.action = Action::kGargLook;
        o.contact = Contact::kGarg;
        o.picture = sprite::kGargLook;
        break;
    case kVorticon:
        o.kind = Kind::kVorticon;
        o.action = Action::kVorticonWalk;
        o.contact = Contact::kVorticon;
        o.hits = _number == kCommanderLevel ? kCommanderHits : kVorticonHits;
        o.speedX = towardsKeen(o, kVorticonSpeed);
        o.picture = sprite::kVorticonLook;
        break;
    case kButler:
        o.kind = Kind::kButler;
        o.action = Action::kButlerWalk;
        o.contact = Contact::kButler;
        o.speedX = pastKeen ? kRobotSpeed : -kRobotSpeed;
        o.picture = sprite::kButlerTurn;
        break;
    case kTank:
        o.kind = Kind::kTank;
        o.y += kHalfTile;
        o.action = Action::kTankLand;
        o.contact = Contact::kTank;
        o.speedX = pastKeen ? kRobotSpeed : -kRobotSpeed;
        o.picture = sprite::kTankTurn;
        break;
    default:
        o.kind = Kind::kChain;
        o.contact = Contact::kChain;
        o.picture = sprite::kChain;
        break;
    }
}

void World::actCreature(Object &o) {
    switch (o.action) {
    case Action::kYorpWalk:
        return yorpWalk(o);
    case Action::kYorpLook:
        return yorpLook(o);
    case Action::kYorpStunned:
        return yorpStunned(o);
    case Action::kGargWalk:
        return gargWalk(o);
    case Action::kGargLook:
        return gargLook(o);
    case Action::kVorticonWalk:
        return vorticonWalk(o);
    case Action::kVorticonJump:
        return vorticonJump(o);
    case Action::kVorticonLook:
        return vorticonLook(o);
    case Action::kButlerWalk:
        return butlerWalk(o);
    case Action::kButlerTurn:
        return butlerTurn(o);
    case Action::kTankLand:
        fall(o);
        if (move(o) & kBottomSide)
            o.action = Action::kTankWalk;
        return;
    case Action::kTankWalk:
        return tankWalk(o);
    case Action::kTankTurn:
        return tankTurn(o);
    case Action::kTankShoot:
        return tankShoot(o);
    case Action::kIceFly:
        return iceFly(o);
    case Action::kIceBitFly:
        return iceBitFly(o);
    default:
        return;
    }
}

void World::creatureMeets(Object &o, const Object &other) {
    const bool shot = other.kind == Kind::kShot || other.kind == Kind::kTankShot;
    constexpr int kThrownUp = -0x50;
    switch (o.contact) {
    case Contact::kYorp:
        if (shot) {
            kill(o, sprite::kYorpDead, 2, sound::kYorpDies);
            o.speedY = kThrownUp;
        }
        return;
    case Contact::kGarg:
        if (shot) {
            kill(o, sprite::kGargDead, 2, sound::kGargDies);
            o.speedY = kThrownUp;
        }
        return;
    case Contact::kVorticon:
        if (shot && o.hits-- == 0) {
            killVorticon(o);
            Thing &border = addThing();
            border.kind = ThingKind::kBorder;
            border.action = ThingAction::kFlash;
        }
        return;
    case Contact::kButler:
        if (other.kind == Kind::kShot)
            o.time = 0;
        return;
    case Contact::kChain:
        if (other.kind == Kind::kShot)
            breakChain(o);
        return;
    case Contact::kIce:
        if (other.kind == Kind::kKeen)
            o.action = Action::kVanish;
        return;
    default:
        return;
    }
}

void World::kill(Object &o, int16_t picture, int pictures, int sound) {
    o.time = 0;
    o.own = int16_t(pictures);
    o.picture = picture;
    o.action = Action::kFall;
    o.contact = Contact::kNothing;
    _console.play(sound);
}

void World::killVorticon(Object &o) {
    kill(o, sprite::kVorticonDead, 6, sound::kVorticonDies);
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

void World::yorpWalk(Object &o) {
    constexpr int kHighestHop = 0x80;
    if (o.speedY == 0) {
        if (_random.next() < _ticks) {
            o.speedY = int16_t(-_random.upTo(kHighestHop));
        } else if (_random.next() < _ticks) {
            o.action = Action::kYorpLook;
            o.time = 0;
        }
    }
    o.picture = int16_t((o.speedX > 0 ? sprite::kYorpRight : sprite::kYorpLeft) + (_console.lastStep() >> 4 & 1));
    fall(o);
    turn(o, move(o), kYorpSpeed);
}

void World::yorpLook(Object &o) {
    constexpr int kWhole = 200;
    o.speedX = 0;
    o.picture = int16_t(sprite::kYorpLook + (_console.lastStep() >> 5 & 3));
    o.time = int16_t(o.time + _ticks);
    if (o.time >= kWhole) {
        o.speedX = int16_t(o.x >= keen().x ? -kYorpSpeed : kYorpSpeed);
        o.action = Action::kYorpWalk;
    }
    fall(o);
    move(o);
}

void World::yorpStunned(Object &o) {
    constexpr int kWhole = 800;
    o.picture = int16_t(sprite::kYorpStunned + (_console.lastStep() >> 4 & 1));
    o.time = int16_t(o.time + _ticks);
    if (o.time >= kWhole) {
        o.time = 0;
        o.action = Action::kYorpLook;
    }
    o.speedX = 0;
    fall(o);
    move(o);
}

void World::gargWalk(Object &o) {
    constexpr int kLeap = 200;
    if (o.speedY == 0 && std::abs(o.speedX) < kGargRunning && _random.next() < _ticks) {
        o.action = Action::kGargLook;
        o.time = 0;
    }
    o.picture = int16_t((o.speedX > 0 ? sprite::kGargRight : sprite::kGargLeft) + (_console.lastStep() >> 4 & 1));
    fall(o);
    const unsigned sides = move(o);
    turn(o, sides, kGargSpeed);
    // One that runs over an edge leaps, once.
    if (sides & kBottomSide) {
        o.time = 0;
    } else if (std::abs(o.speedX) == kGargRunning && o.time == 0) {
        o.time = 1;
        o.speedY = -kLeap;
    }
}

void World::gargLook(Object &o) {
    constexpr int kWhole = 80;
    o.speedX = 0;
    o.picture = int16_t(sprite::kGargLook + (_console.lastStep() >> 5 & 3));
    o.time = int16_t(o.time + _ticks);
    fall(o);
    move(o);
    if (o.time < kWhole)
        return;
    // It runs at Keen if they stand equally high.
    o.speedX = towardsKeen(o, o.y + kHalfTile == keen().y ? kGargRunning : kGargSpeed);
    o.action = Action::kGargWalk;
}

void World::vorticonWalk(Object &o) {
    constexpr int kHighestJump = 300;
    o.picture =
        int16_t((o.speedX > 0 ? sprite::kVorticonRight : sprite::kVorticonLeft) + (_console.lastStep() >> 4 & 3));
    if (_random.next() < _ticks * 2) {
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
    turn(o, move(o), kVorticonSpeed);
}

void World::vorticonJump(Object &o) {
    o.picture = o.speedX > 0 ? sprite::kVorticonJumpRight : sprite::kVorticonJumpLeft;
    fall(o);
    const unsigned sides = move(o);
    if (sides & kBottomSide) {
        o.action = Action::kVorticonLook;
        o.time = 0;
    }
    turn(o, sides, kVorticonSpeed);
}

void World::vorticonLook(Object &o) {
    constexpr int kWhole = 80;
    o.speedX = 0;
    o.picture = int16_t(sprite::kVorticonLook + (_console.lastStep() >> 5 & 3));
    o.time = int16_t(o.time + _ticks);
    if (o.time >= kWhole) {
        o.speedX = towardsKeen(o, kVorticonSpeed);
        o.action = Action::kVorticonWalk;
    }
    fall(o);
    move(o);
}

void World::startTurn(Object &o, int speed) const {
    o.own = int16_t(speed);
    o.action = o.kind == Kind::kTank ? Action::kTankTurn : Action::kButlerTurn;
    o.speedX = 0;
    o.time = 0;
}

void World::butlerWalk(Object &o) {
    o.picture = int16_t((o.speedX > 0 ? sprite::kButlerRight : sprite::kButlerLeft) + (_console.lastStep() >> 5 & 3));
    fall(o);
    const unsigned sides = move(o);
    // Over an edge it goes back twice as far.
    if (!(sides & kBottomSide)) {
        o.moveX = int16_t(-o.moveX * 2);
        o.moveY = 0;
        startTurn(o, -o.speedX);
    }
    if (sides & kRightSide)
        startTurn(o, -kRobotSpeed);
    if (sides & kLeftSide)
        startTurn(o, kRobotSpeed);
}

void World::butlerTurn(Object &o) {
    constexpr int kWhole = 50;
    o.time = int16_t(o.time + _ticks);
    if (o.time > kWhole) {
        o.action = Action::kButlerWalk;
        o.speedX = o.own;
    }
    o.picture = int16_t(sprite::kButlerTurn + (_console.lastStep() >> 5 & 1));
    fall(o);
    move(o);
}

void World::tankWalk(Object &o) {
    constexpr int kBack = 0xb4;
    o.picture = int16_t((o.speedX > 0 ? sprite::kTankRight : sprite::kTankLeft) + (_console.lastStep() >> 3 & 3));
    if (_random.next() < _ticks) {
        o.action = Action::kTankShoot;
        o.time = 0;
        o.own = 0;
        o.next = o.speedX;
        o.speedX = 0;
    }
    fall(o);
    const unsigned sides = move(o);
    o.speedY = 0;
    o.moveY = 0;
    if (!(sides & kBottomSide)) {
        const bool right = o.picture < sprite::kTankLeft;
        o.moveX = int16_t(_ticks * (right ? -kBack : kBack));
        startTurn(o, right ? -kRobotSpeed : kRobotSpeed);
        return;
    }
    if (sides & kRightSide)
        startTurn(o, -kRobotSpeed);
    if (sides & kLeftSide)
        startTurn(o, kRobotSpeed);
}

void World::tankTurn(Object &o) {
    constexpr int kWhole = 50;
    o.time = int16_t(o.time + _ticks);
    o.picture = int16_t(sprite::kTankTurn + (_console.lastStep() >> 4 & 1));
    if (o.time > kWhole) {
        o.action = Action::kTankWalk;
        o.speedX = o.own;
    }
}

void World::tankShoot(Object &o) {
    constexpr int kAiming = 80;
    constexpr int kWhole = 120;
    constexpr int kShotSpeed = 350;
    o.time = int16_t(o.time + _ticks);
    if (!o.own && o.time > kAiming) {
        _console.play(sound::kTankShoots);
        addTankShot(o, o.next < 0 ? -kShotSpeed : kShotSpeed);
        o.own = 1;
    }
    if (o.time > kWhole)
        startTurn(o, towardsKeen(o, kRobotSpeed));
}

// Each time the clock's seventh bit changes, if it's near the view (0x204a).
void World::throwIce(Thing &thing) {
    constexpr int kSpeed = 200;
    const int turn = int(_console.lastStep() >> 7);
    if (int16_t(turn) == thing.own[0])
        return;
    thing.own[0] = int16_t(turn);
    if (thing.x <= _viewTileX - 4 || thing.y <= _viewTileY - 4 || thing.x >= _viewTileX + 24 ||
        thing.y >= _viewTileY + 14)
        return;
    _console.play(sound::kIceCannon);
    Object &ice = addObject();
    ice.kind = Kind::kIce;
    ice.x = thing.x * kTile;
    ice.y = thing.y * kTile;
    ice.action = Action::kIceFly;
    ice.contact = Contact::kIce;
    ice.picture = sprite::kIce;
    enum { kUpRight, kUp, kDown, kUpLeft };
    ice.speedY = thing.time == kDown ? kSpeed : -kSpeed;
    if (thing.time == kUpRight) {
        ice.x += kTile;
        ice.speedX = kSpeed;
    } else if (thing.time == kUpLeft) {
        ice.speedX = -kSpeed;
    }
}

void World::iceFly(Object &o) {
    constexpr int kSpeed = 300;
    if (!move(o))
        return;
    o.kind = Kind::kNone;
    for (const int x : {1, -1}) {
        for (const int y : {1, -1}) {
            Object &bit = addObject();
            bit.kind = Kind::kIceBit;
            bit.action = Action::kIceBitFly;
            bit.x = o.x;
            bit.y = o.y;
            bit.speedX = int16_t(x * kSpeed);
            bit.speedY = int16_t(y * kSpeed);
            bit.picture = sprite::kIceBit;
        }
    }
    _console.play(sound::kIceBreaks);
}

// Through walls (0x2151).
void World::iceBitFly(Object &o) {
    constexpr int kWhole = 60;
    o.time = int16_t(o.time + _ticks);
    if (o.time > kWhole) {
        o.kind = Kind::kNone;
        return;
    }
    fall(o);
    o.moveX = int16_t(o.moveX + o.speedX * _ticks);
    o.moveY = int16_t(o.moveY + o.speedY * _ticks);
}

// The last Vorticon dies at once, wherever it is (0x22bb).
void World::breakChain(Object &o) {
    o.contact = Contact::kNothing;
    burst(o);
    Thing &stone = addThing();
    stone.kind = ThingKind::kStone;
    stone.action = ThingAction::kDrop;
    stone.x = tileOf(o.x);
    stone.y = tileOf(o.y) + 1;
    const auto last =
        std::find_if(_objects.rbegin(), _objects.rend(), [](const Object &v) { return v.kind == Kind::kVorticon; });
    if (last != _objects.rend())
        killVorticon(*last);
}

// A tile further down each time the clock's fifth bit changes, four in all (0x2369).
void World::dropStone(Thing &thing) {
    constexpr int kReach = 4; // tiles, to either side
    constexpr int kTiles = 4;
    const int turn = int(_console.lastStep() >> 5);
    if (int16_t(turn) == thing.own[0])
        return;
    thing.own[0] = int16_t(turn);
    for (int across = -kReach; across <= kReach; ++across) {
        const int part = across == -kReach ? 0 : across == kReach ? 2 : 1;
        setTile(thing.x + across, thing.y, tile::kDark);
        setTile(thing.x + across, thing.y + 1, uint16_t(tile::kStoneTop + part));
        setTile(thing.x + across, thing.y + 2, uint16_t(tile::kStoneBottom + part));
    }
    ++thing.y;
    if (++thing.time == kTiles)
        thing.kind = ThingKind::kNone;
}

} // namespace reluva::keen::vorticons

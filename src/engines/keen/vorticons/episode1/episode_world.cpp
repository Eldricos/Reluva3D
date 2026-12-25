// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 1's creatures. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode1/episode_world.h"

#include "engines/keen/vorticons/episode1/art.h"
#include "engines/keen/vorticons/episode1/words.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::keen::vorticons::episode1 {

namespace {

constexpr int kHalfTile = kTile / 2;
constexpr int kYorpSpeed = 0x3c;
constexpr int kGargSpeed = 0x3c;
constexpr int kGargRunning = 0xdc;
constexpr int kRobotSpeed = 0x5a;
// How many hits a Vorticon takes besides the last, the commander in level 16 among them.
constexpr int kVorticonHits = 3;
constexpr int kCommanderHits = 0x68;
constexpr int kCommanderLevel = 16;

// Kinds 7 and 9 are never there.
constexpr std::array<Kind, 16> kKinds = {
    Kind::kNone,  Kind::kKeen, Kind::kYorp, Kind::kGarg,      Kind::kVorticon, Kind::kButler, Kind::kTank,  Kind::kNone,
    Kind::kChain, Kind::kNone, Kind::kShot, Kind::kEnemyShot, Kind::kIceBit,   Kind::kBurst,  Kind::kSpent, Kind::kIce};
constexpr std::array<ThingKind, 6> kThings = {ThingKind::kNone,      ThingKind::kDoor,  ThingKind::kBridge,
                                              ThingKind::kIceCannon, ThingKind::kStone, ThingKind::kBorder};
constexpr LevelRules kRules = {.kinds = kKinds,
                               .things = kThings,
                               .firstToGo = 9,
                               .shot = sprite::kShot,
                               .enemyShot = sprite::kTankShot,
                               .burstOne = sprite::kBurstOne,
                               .burstOther = sprite::kBurstOther,
                               .thawed = sprite::kThawed,
                               .thawing = 0x32,
                               .frozenSlowing = 0,
                               .shooters = {Kind::kTank, Kind::kTank},
                               .laterVorticons = false,
                               .doorway = {tile::kDoorway, tile::kNothing}};

constexpr int kPartPoints = 10000;
// The level whose statue is among other tiles.
constexpr int kBlueStatueLevel = 11;

} // namespace

EpisodeWorld::EpisodeWorld(Game &game, int number) : World(game, number, kRules) {
}

// Episode 1's numbers in levels (0x15eb).
void EpisodeWorld::addCreature(int number, int x, int y) {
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
        o.picture = sprite::kVorticon + kVorticonLook;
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

void EpisodeWorld::actOwn(Object &o) {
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
    case Action::kVorticonJump:
    case Action::kVorticonLook:
        return actVorticon(o, sprite::kVorticon);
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

void EpisodeWorld::meetOwn(Object &o, const Object &other) {
    constexpr int kThrownUp = -0x50;
    switch (o.contact) {
    case Contact::kYorp:
        if (isShot(other)) {
            kill(o, sprite::kYorpDead, 2, sound::kYorpDies);
            o.speedY = kThrownUp;
        }
        return;
    case Contact::kGarg:
        if (isShot(other)) {
            kill(o, sprite::kGargDead, 2, sound::kGargDies);
            o.speedY = kThrownUp;
        }
        return;
    case Contact::kVorticon:
        if (isShot(other) && o.hits-- == 0) {
            killVorticon(o, sprite::kVorticon);
            flashBorder();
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

// (0x45c4)
void EpisodeWorld::keenMeets(Object &o, Object &other) {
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
            pushKeen(o, other);
        }
        break;
    case Kind::kButler:
    case Kind::kTank:
        pushKeen(o, other);
        break;
    case Kind::kEnemyShot:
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
        freezeKeen(o, other, 0x320);
        _console.play(sound::kFreeze);
        break;
    default:
        break;
    }
}

void EpisodeWorld::wake(Object &o) {
    if (o.action != Action::kYorpStunned)
        return;
    o.action = Action::kYorpLook;
    o.time = 0;
}

void EpisodeWorld::touchOwnTile(int does, int x, int y) {
    if (does < behaviour::kFirstPart || does > behaviour::kLastPart)
        return;
    _progress.parts[size_t(does - behaviour::kFirstPart)] = true;
    takePoints(kPartPoints);
    _console.play(sound::kPart);
    setTile(x, y, tile::kNothing);
}

uint16_t EpisodeWorld::tileLeft(int x, int y, int does) const {
    if (does == behaviour::kStatue)
        return _number == kBlueStatueLevel ? tile::kSpentBlue : tile::kSpentPurple;
    return behaviour::givesPoints(does) && tileAt(x, y) >= tile::kSecret ? tile::kNothingInSecret : tile::kNothing;
}

Message EpisodeWorld::message() const {
    const auto said = std::ranges::find(words::kMessages, _number, &words::Message::level);
    if (said == words::kMessages.end())
        return {};
    return {said->at, said->lines, 21, 10, 5};
}

// Whoever dies where a part of the ship is has to find it again.
void EpisodeWorld::loseFinds() {
    struct PartPlace {
        int level;
        size_t part;
    };
    for (const PartPlace &place : {PartPlace{4, 0}, PartPlace{3, 1}, PartPlace{8, 2}, PartPlace{16, 3}})
        if (place.level == _number)
            _progress.parts[place.part] = false;
}

void EpisodeWorld::yorpWalk(Object &o) {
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

void EpisodeWorld::yorpLook(Object &o) {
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

void EpisodeWorld::yorpStunned(Object &o) {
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

void EpisodeWorld::gargWalk(Object &o) {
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

void EpisodeWorld::gargLook(Object &o) {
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

void EpisodeWorld::startTurn(Object &o, int speed) const {
    o.own = int16_t(speed);
    o.action = o.kind == Kind::kTank ? Action::kTankTurn : Action::kButlerTurn;
    o.speedX = 0;
    o.time = 0;
}

void EpisodeWorld::butlerWalk(Object &o) {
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

void EpisodeWorld::butlerTurn(Object &o) {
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

void EpisodeWorld::tankWalk(Object &o) {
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

void EpisodeWorld::tankTurn(Object &o) {
    constexpr int kWhole = 50;
    o.time = int16_t(o.time + _ticks);
    o.picture = int16_t(sprite::kTankTurn + (_console.lastStep() >> 4 & 1));
    if (o.time > kWhole) {
        o.action = Action::kTankWalk;
        o.speedX = o.own;
    }
}

void EpisodeWorld::tankShoot(Object &o) {
    constexpr int kAiming = 80;
    constexpr int kWhole = 120;
    constexpr int kShotSpeed = 350;
    o.time = int16_t(o.time + _ticks);
    if (!o.own && o.time > kAiming) {
        _console.play(sound::kTankShoots);
        addEnemyShot(o.x, o.y, 5 * kPixel, o.next < 0 ? -kShotSpeed : kShotSpeed);
        o.own = 1;
    }
    if (o.time > kWhole)
        startTurn(o, towardsKeen(o, kRobotSpeed));
}

void EpisodeWorld::actOwnThing(Thing &thing) {
    if (thing.action == ThingAction::kThrow)
        throwIce(thing);
    else
        dropStone(thing);
}

// Each time the clock's seventh bit changes, if it's near the view (0x204a).
void EpisodeWorld::throwIce(Thing &thing) {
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

void EpisodeWorld::iceFly(Object &o) {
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
void EpisodeWorld::iceBitFly(Object &o) {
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
void EpisodeWorld::breakChain(Object &o) {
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
        killVorticon(*last, sprite::kVorticon);
}

// A tile further down each time the clock's fifth bit changes, four in all (0x2369).
void EpisodeWorld::dropStone(Thing &thing) {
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

} // namespace reluva::keen::vorticons::episode1

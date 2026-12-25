// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 2's creatures. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode2/episode_world.h"

#include "engines/keen/vorticons/episode2/art.h"
#include "engines/keen/vorticons/episode2/episode.h"
#include "engines/keen/vorticons/episode2/words.h"

#include <algorithm>
#include <array>

namespace reluva::keen::vorticons::episode2 {

namespace {

constexpr int kHalfTile = kTile / 2;
constexpr int kEliteSpeed = 0x64;
constexpr int kEliteRunning = 0xc8;
constexpr int kGuardSpeed = 0x64;
constexpr int kFlyingSpeed = 0x4b; // a platform's and a spark's
constexpr int kShotSpeed = 350;
constexpr int32_t kShotBelow = 9 * kPixel;

// Kind 9 is never there.
constexpr std::array<Kind, 14> kKinds = {Kind::kNone,  Kind::kKeen,      Kind::kVorticon, Kind::kYouth, Kind::kElite,
                                         Kind::kScrub, Kind::kGuard,     Kind::kPlatform, Kind::kSpark, Kind::kNone,
                                         Kind::kShot,  Kind::kEnemyShot, Kind::kBurst,    Kind::kSpent};
constexpr std::array<ThingKind, 6> kThings = {ThingKind::kNone, ThingKind::kDoor,   ThingKind::kBridge,
                                              ThingKind::kNone, ThingKind::kBorder, ThingKind::kWeapon};
constexpr LevelRules kRules = {.kinds = kKinds,
                               .things = kThings,
                               .firstToGo = 9,
                               .shot = sprite::kShot,
                               .enemyShot = sprite::kEnemyShot,
                               .burstOne = sprite::kBurstOne,
                               .burstOther = sprite::kBurstOther,
                               .thawed = sprite::kThawed,
                               .thawing = 0x28,
                               .frozenSlowing = 3,
                               .shooters = {Kind::kGuard, Kind::kElite},
                               .laterVorticons = true,
                               .doorway = {tile::kDoorway, tile::kNothing}};

} // namespace

EpisodeWorld::EpisodeWorld(Game &game, int number) : World(game, number, kRules) {
}

// Episode 2's numbers in levels (0x3b03).
void EpisodeWorld::addCreature(int number, int x, int y) {
    enum { kVorticon = 1, kYouth, kElite, kScrub, kGuard, kPlatform, kSpark };
    if (number < kVorticon || number > kSpark)
        return;
    Object &o = addObject();
    o.x = x * kTile;
    o.y = y * kTile;
    switch (number) {
    case kVorticon:
        o.kind = Kind::kVorticon;
        o.action = Action::kVorticonWalk;
        o.contact = Contact::kVorticon;
        o.hits = 1;
        o.speedX = towardsKeen(o, kVorticonSpeed);
        o.picture = sprite::kVorticon + kVorticonLook;
        break;
    case kYouth:
        o.kind = Kind::kYouth;
        o.action = Action::kYouthWalk;
        o.contact = Contact::kYouth;
        o.hits = 1;
        o.speedX = towardsKeen(o, kYouthSpeed);
        o.picture = sprite::kYouth;
        break;
    case kElite:
        o.kind = Kind::kElite;
        o.action = Action::kEliteWalk;
        o.contact = Contact::kElite;
        o.hits = 2;
        o.speedX = towardsKeen(o, kEliteSpeed);
        o.picture = sprite::kEliteLeft;
        break;
    case kScrub:
        o.kind = Kind::kScrub;
        o.action = Action::kScrubLeft;
        o.contact = Contact::kScrub;
        o.picture = sprite::kScrubLeft;
        break;
    case kGuard:
        o.kind = Kind::kGuard;
        o.action = Action::kGuardWalk;
        o.speedX = kGuardSpeed;
        o.hits = 99;
        o.picture = sprite::kGuardTurn;
        break;
    case kPlatform:
        o.kind = Kind::kPlatform;
        o.y -= 4 * kPixel;
        o.action = Action::kPlatformFly;
        o.speedX = kFlyingSpeed;
        o.picture = sprite::kPlatform;
        break;
    default:
        o.kind = Kind::kSpark;
        o.action = Action::kSparkFly;
        o.contact = Contact::kSpark;
        o.picture = sprite::kSpark;
        break;
    }
}

void EpisodeWorld::actOwn(Object &o) {
    switch (o.action) {
    case Action::kVorticonWalk:
    case Action::kVorticonJump:
    case Action::kVorticonLook:
        return actVorticon(o, sprite::kVorticon);
    case Action::kYouthWalk:
    case Action::kYouthJump:
        return actYouth(o, sprite::kYouth);
    case Action::kEliteWalk:
        return eliteWalk(o);
    case Action::kEliteJump:
        return eliteJump(o);
    case Action::kEliteShoot:
        return eliteShoot(o);
    case Action::kScrubLeft:
    case Action::kScrubUp:
    case Action::kScrubRight:
    case Action::kScrubDown:
        return scrubWalk(o);
    case Action::kScrubFall:
        return scrubFall(o);
    case Action::kGuardWalk:
        return guardWalk(o);
    case Action::kGuardTurn:
        return guardTurn(o);
    case Action::kGuardShoot:
        return guardShoot(o);
    case Action::kPlatformFly:
        return platformFly(o);
    case Action::kPlatformWait:
        return platformWait(o);
    case Action::kSparkFly:
        return sparkFly(o);
    default:
        return;
    }
}

void EpisodeWorld::meetOwn(Object &o, const Object &other) {
    switch (o.contact) {
    case Contact::kVorticon:
        if (isShot(other) && --o.hits == 0)
            killVorticon(o, sprite::kVorticon);
        return;
    case Contact::kYouth:
        if (isShot(other))
            killYouth(o, sprite::kYouth);
        return;
    case Contact::kElite:
        if (other.kind == Kind::kShot && o.hits-- == 0)
            kill(o, sprite::kEliteDead, 2, sound::kVorticonDies);
        return;
    case Contact::kScrub:
        if (isShot(other))
            kill(o, sprite::kScrubDead, 2);
        return;
    case Contact::kSpark:
        // Whatever touches it, even if it stays there (0x4716).
        setCity(true);
        if (other.kind == Kind::kShot)
            breakSpark(o);
        return;
    default:
        return;
    }
}

// (0x73ba)
void EpisodeWorld::keenMeets(Object &o, Object &other) {
    constexpr int kStunned = 400;
    switch (other.kind) {
    case Kind::kVorticon:
    case Kind::kElite:
    case Kind::kGuard:
    case Kind::kEnemyShot:
        killKeen();
        break;
    case Kind::kYouth:
        if (o.action != Action::kFrozen)
            freezeKeen(o, other, kStunned);
        break;
    case Kind::kScrub:
    case Kind::kPlatform:
        carryKeen(o, other);
        break;
    default:
        break;
    }
}

uint16_t EpisodeWorld::tileLeft(int x, int y, int does) const {
    const uint16_t tile = tileAt(x, y);
    const bool item = does == behaviour::kRaygun || does == behaviour::kPogoStick;
    return (behaviour::givesPoints(does) && tile >= tile::kSecret) || (item && tile > tile::kSecret)
               ? tile::kNothingInSecret
               : tile::kNothing;
}

Message EpisodeWorld::message() const {
    const auto said = std::ranges::find(words::kMessages, _number, &words::Message::level);
    const bool any = said != words::kMessages.end();
    return {any ? said->at : uint16_t(0), any ? said->lines : 0, 22, 13, 7};
}

void EpisodeWorld::setCity(bool saved) {
    const auto city = std::ranges::find(kCityLevels, _number);
    if (city != kCityLevels.end())
        _progress.cities[size_t(city - kCityLevels.begin())] = saved;
}

void EpisodeWorld::loseFinds() {
    setCity(false);
}

// (0x40ce)
void EpisodeWorld::eliteWalk(Object &o) {
    constexpr int kHighestJump = 300;
    o.picture = int16_t((o.speedX > 0 ? sprite::kEliteRight : sprite::kEliteLeft) + (_console.lastStep() >> 4 & 3));
    if (_random.next() < _ticks * 2 && _console.light() != Light::kDim) {
        o.speedY = int16_t(-_random.upTo(kHighestJump));
        o.action = Action::kEliteJump;
    } else if (_random.next() < _ticks * 2) {
        o.speedX = towardsKeen(o, o.y + kHalfTile == keen().y ? kEliteRunning : kEliteSpeed);
    } else if (_random.next() < _ticks * 2) {
        o.action = Action::kEliteShoot;
        o.own = 0;
        o.time = 0;
    }
    fall(o);
    const unsigned sides = move(o);
    turn(o, sides, kEliteSpeed);
    if (!(sides & kBottomSide))
        o.action = Action::kEliteJump;
}

void EpisodeWorld::eliteJump(Object &o) {
    o.picture = o.speedX > 0 ? sprite::kEliteJumpRight : sprite::kEliteJumpLeft;
    fall(o);
    const unsigned sides = move(o);
    if (sides & kBottomSide)
        o.action = Action::kEliteWalk;
    turn(o, sides, kEliteSpeed);
}

void EpisodeWorld::eliteShoot(Object &o) {
    constexpr int kAiming = 30;
    constexpr int kWhole = 50;
    o.picture = o.speedX < 0 ? sprite::kEliteShootLeft : sprite::kEliteShootRight;
    o.time = int16_t(o.time + _ticks);
    if (o.time < kAiming)
        return;
    if (!o.own) {
        o.own = 1;
        _console.play(sound::kTankShoots);
        addEnemyShot(o.x, o.y - kPixel, kShotBelow, o.speedX < 0 ? -kShotSpeed : kShotSpeed);
    }
    if (o.time > kWhole)
        o.action = Action::kEliteWalk;
}

// Round whatever it's on, always held to it. Its time is 0 until it has met
// that since it came round a corner (0x42c1, 0x444d, 0x43c9, 0x4345).
void EpisodeWorld::scrubWalk(Object &o) {
    constexpr int16_t kSpeed = 0x50;
    constexpr int16_t kPressed = 4 * kPixel;
    struct Way {
        Action action;
        int16_t picture;
        // Which way it goes, and which way what holds it is.
        int8_t ahead[2];
        int8_t hold[2];
        Side aheadSide;
        Side holdSide;
        Action atWall;
        Action atEdge;
    };
    static constexpr std::array<Way, 4> kWays = {{
        {Action::kScrubLeft,
         sprite::kScrubLeft,
         {-1, 0},
         {0, 1},
         kLeftSide,
         kBottomSide,
         Action::kScrubUp,
         Action::kScrubDown},
        {Action::kScrubUp,
         sprite::kScrubUp,
         {0, -1},
         {-1, 0},
         kTopSide,
         kLeftSide,
         Action::kScrubRight,
         Action::kScrubLeft},
        {Action::kScrubRight,
         sprite::kScrubRight,
         {1, 0},
         {0, -1},
         kRightSide,
         kTopSide,
         Action::kScrubDown,
         Action::kScrubUp},
        {Action::kScrubDown,
         sprite::kScrubDown,
         {0, 1},
         {1, 0},
         kBottomSide,
         kRightSide,
         Action::kScrubLeft,
         Action::kScrubRight},
    }};
    const Way &way = *std::ranges::find(kWays, o.action, &Way::action);
    o.picture = int16_t(way.picture + (_console.lastStep() >> 5 & 1));
    o.speedX = int16_t((way.ahead[0] + way.hold[0]) * kSpeed);
    o.speedY = int16_t((way.ahead[1] + way.hold[1]) * kSpeed);
    if (!o.time) {
        o.moveX = int16_t(o.moveX + way.hold[0] * kPressed);
        o.moveY = int16_t(o.moveY + way.hold[1] * kPressed);
    }
    const unsigned sides = move(o);
    if (sides & way.aheadSide) {
        o.action = way.atWall;
        o.time = 0;
        return;
    }
    if (!(sides & way.holdSide)) {
        if (o.time) {
            o.action = way.atEdge;
            o.time = 0;
            o.x += way.hold[0] * kPixel;
            o.y += way.hold[1] * kPixel;
            return;
        }
        o.action = Action::kScrubFall;
    }
    if (!o.time)
        o.time = 1;
}

void EpisodeWorld::scrubFall(Object &o) {
    o.picture = int16_t(sprite::kScrubLeft + (_console.lastStep() >> 5 & 1));
    o.speedX = 0;
    fall(o);
    if (move(o) & kBottomSide) {
        o.action = Action::kScrubLeft;
        o.time = 0;
    }
}

// (0x4539)
void EpisodeWorld::guardWalk(Object &o) {
    o.picture = int16_t((o.speedX > 0 ? sprite::kGuardRight : sprite::kGuardLeft) + (_console.lastStep() >> 4 & 3));
    if (_random.next() < _ticks) {
        o.action = Action::kGuardShoot;
        o.own = 0;
        o.time = 0;
    }
    const unsigned sides = move(o);
    if (!(sides & (kLeftSide | kRightSide)))
        return;
    o.own = sides & kLeftSide ? kGuardSpeed : -kGuardSpeed;
    o.time = 0;
    o.action = Action::kGuardTurn;
}

void EpisodeWorld::guardTurn(Object &o) {
    constexpr int kWhole = 50;
    o.time = int16_t(o.time + _ticks);
    if (o.time > kWhole) {
        o.action = Action::kGuardWalk;
        o.speedX = o.own;
    }
    o.picture = int16_t(sprite::kGuardTurn + (_console.lastStep() >> 4 & 1));
}

void EpisodeWorld::guardShoot(Object &o) {
    constexpr int kAiming = 50;
    constexpr int kWhole = 150;
    constexpr int kBetween = 20;
    o.picture = int16_t((o.speedX > 0 ? sprite::kGuardRight : sprite::kGuardLeft) + (_console.lastStep() >> 4 & 3));
    o.time = int16_t(o.time + _ticks);
    if (o.time < kAiming)
        return;
    if (o.time > kWhole)
        o.action = Action::kGuardWalk;
    o.own = int16_t(o.own + _ticks);
    if (o.own <= kBetween)
        return;
    o.own = 0;
    _console.play(sound::kTankShoots);
    addEnemyShot(o.x, o.y - 4 * kPixel, kShotBelow, o.speedX < 0 ? -kShotSpeed : kShotSpeed);
}

// From wall to wall (0x467c).
void EpisodeWorld::platformFly(Object &o) {
    o.picture = int16_t(sprite::kPlatform + (_console.lastStep() >> 5 & 1));
    const unsigned sides = move(o);
    if (!(sides & (kLeftSide | kRightSide)))
        return;
    o.own = sides & kLeftSide ? kFlyingSpeed : -kFlyingSpeed;
    o.speedX = 0;
    o.time = 0;
    o.action = Action::kPlatformWait;
}

void EpisodeWorld::platformWait(Object &o) {
    constexpr int kWhole = 75;
    o.time = int16_t(o.time + _ticks);
    if (o.time <= kWhole)
        return;
    o.speedX = o.own;
    o.action = Action::kPlatformFly;
}

// It never starts to move, but would turn at walls (0x46df).
void EpisodeWorld::sparkFly(Object &o) {
    o.picture = int16_t(sprite::kSpark + (_console.lastStep() >> 3 & 3));
    turn(o, move(o), kFlyingSpeed);
}

void EpisodeWorld::breakSpark(Object &o) {
    constexpr int kSparkPoints = 10000;
    o.kind = Kind::kNone;
    takePoints(kSparkPoints);
    Thing &weapon = addThing();
    weapon.kind = ThingKind::kWeapon;
    weapon.action = ThingAction::kBreakUp;
    weapon.x = tileOf(o.x);
    weapon.y = tileOf(o.y);
    flashBorder();
}

// (0x47ee)
void EpisodeWorld::burstTile(int x, int y, uint16_t tile) {
    _console.play(sound::kShotHits);
    Object &o = addObject();
    o.kind = Kind::kSpent;
    o.x = x * kTile;
    o.y = y * kTile;
    burst(o);
    setTile(x, y, tile);
}

// The weapon, from its spark outwards, and at last the end that points at the earth (0x4860).
void EpisodeWorld::breakUp(Thing &thing) {
    constexpr int kStepTicks = 40;
    thing.time = int16_t(thing.time + _ticks);
    if (thing.time < kStepTicks)
        return;
    thing.time = int16_t(thing.time - kStepTicks);
    const int step = ++thing.own[0];
    const int x = thing.x;
    const int y = thing.y;
    if (step == 1) {
        for (int i = 0; i < 3; ++i) {
            setTile(x - 1 + i, y - 1, tile::kNothing);
            setTile(x - 1 + i, y, uint16_t(tile::kBrokenTop + i));
        }
        setTile(x - 3, y + 4, tile::kBrokenSwitch);
    } else if (step <= 3) {
        burstTile(step == 2 ? x - 2 : x + 2, y, tile::kBrokenSide);
    } else if (step <= 6) {
        burstTile(x, y + step - 1, tile::kBrokenStem);
    } else if (step <= 10) {
        for (int row = y + 3; row < y + 6; ++row)
            burstTile(x + step - 4, row, tile::kBrokenBarrel);
    } else {
        for (int column = x - 7; column < x - 4; ++column)
            for (int row = y + 2; row < y + 5; ++row)
                setTile(column, row, tile::kBrokenEnd);
        thing.kind = ThingKind::kNone;
    }
}

} // namespace reluva::keen::vorticons::episode2

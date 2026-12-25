// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 3's levels: what's in them, and what touches what. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/episode3/episode_world.h"

#include "engines/keen/vorticons/episode3/art.h"

#include <algorithm>
#include <array>

namespace reluva::keen::vorticons::episode3 {

namespace {

constexpr int kHalfTile = kTile / 2;
constexpr int kLastLevel = 16;

// Kinds 11 and 14 are never there.
constexpr std::array<Kind, 20> kKinds = {
    Kind::kNone, Kind::kKeen, Kind::kVorticon,  Kind::kYouth,    Kind::kMother, Kind::kMeep,  Kind::kNinja,
    Kind::kFoob, Kind::kBall, Kind::kJack,      Kind::kPlatform, Kind::kNone,   Kind::kHeart, Kind::kSpark,
    Kind::kNone, Kind::kShot, Kind::kEnemyShot, Kind::kWave,     Kind::kBurst,  Kind::kSpent};
constexpr std::array<ThingKind, 10> kThings = {
    ThingKind::kNone,   ThingKind::kDoor, ThingKind::kBridge, ThingKind::kNone,    ThingKind::kBorder,
    ThingKind::kCannon, ThingKind::kLeg,  ThingKind::kArm,    ThingKind::kLegsEnd, ThingKind::kEnd};
constexpr LevelRules kRules = {.kinds = kKinds,
                               .things = kThings,
                               .firstToGo = 14,
                               .shot = sprite::kShot,
                               .enemyShot = sprite::kFireLeft,
                               .burstOne = sprite::kBurstOne,
                               .burstOther = sprite::kBurstOther,
                               .thawed = sprite::kThawed,
                               .thawing = 0x28,
                               .frozenSlowing = 3,
                               .shooters = {Kind::kMother, Kind::kMother},
                               .laterVorticons = true,
                               .doorway = {tile::kDoorwayTop, tile::kDoorwaySide}};

} // namespace

EpisodeWorld::EpisodeWorld(Game &game, int number) : World(game, number, kRules) {
}

// Episode 3's numbers in levels (0x3a91).
void EpisodeWorld::addCreature(int number, int x, int y) {
    enum {
        kVorticon = 1,
        kYouth,
        kMother,
        kMeep,
        kNinja,
        kFoob,
        kBall,
        kJack,
        kAcross,
        kUpAndDown,
        kOtherVorticon,
        kSpark,
        kHeart,
        kFirstThing
    };
    constexpr int kLastThing = 0x12;
    if (number < kVorticon || number > kLastThing)
        return;
    if (number >= kFirstThing) {
        addThing(number, x, y);
        return;
    }
    Object &o = addObject();
    o.x = x * kTile;
    o.y = y * kTile;
    o.hits = 1;
    const auto set = [&o](Kind kind, Action action, Contact contact, int16_t picture) {
        o.kind = kind;
        o.action = action;
        o.contact = contact;
        o.picture = picture;
    };
    switch (number) {
    case kVorticon:
    case kOtherVorticon:
        set(Kind::kVorticon, Action::kVorticonWalk, Contact::kVorticon, sprite::kVorticon + kVorticonLook);
        o.speedX = towardsKeen(o, kVorticonSpeed);
        break;
    case kYouth:
        set(Kind::kYouth, Action::kYouthWalk, Contact::kYouth, sprite::kYouth);
        o.speedX = towardsKeen(o, kYouthSpeed);
        break;
    case kMother:
        set(Kind::kMother, Action::kMotherWalk, Contact::kMother, sprite::kMotherLeft);
        o.speedX = towardsKeen(o, kMotherSpeed);
        o.hits = 5;
        break;
    case kMeep:
        set(Kind::kMeep, Action::kMeepWalk, Contact::kMeep, sprite::kMeepLeft);
        o.y += kHalfTile;
        o.speedX = towardsKeen(o, kMeepSpeed);
        break;
    case kNinja:
        set(Kind::kNinja, Action::kNinjaStand, Contact::kNinja, sprite::kNinjaLeft);
        o.speedX = towardsKeen(o, 1);
        o.hits = 3;
        break;
    case kFoob:
        set(Kind::kFoob, Action::kFoobWalk, Contact::kFoob, sprite::kFoobLeft);
        o.speedX = towardsKeen(o, kFoobSpeed);
        break;
    case kBall:
    case kJack:
        if (number == kBall)
            set(Kind::kBall, Action::kBallFly, Contact::kNothing, sprite::kBall);
        else
            set(Kind::kJack, Action::kJackFly, Contact::kNothing, sprite::kJack);
        o.speedX = towardsKeen(o, kBallSpeed);
        o.speedY = o.y > keen().y ? -kBallSpeed : kBallSpeed;
        break;
    case kAcross:
    case kUpAndDown:
        set(Kind::kPlatform, Action::kPlatformFly, Contact::kNothing, sprite::kPlatform);
        o.hits = 0;
        if (number == kAcross) {
            o.y -= 4 * kPixel;
            o.speedX = kPlatformSpeed;
        } else {
            o.speedY = kPlatformSpeed;
        }
        break;
    case kSpark:
        set(Kind::kSpark, Action::kSparkFly, Contact::kSpark, sprite::kSpark);
        o.hits = 0;
        break;
    default:
        set(Kind::kHeart, Action::kHeartBeat, Contact::kHeart, sprite::kSpark);
        o.hits = 0;
        break;
    }
}

void EpisodeWorld::addThing(int number, int x, int y) {
    enum { kRight = 0xe, kDown, kLeg, kLeftArm, kRightArm };
    Thing &thing = World::addThing();
    thing.x = x;
    thing.y = y;
    if (number <= kDown) {
        thing.kind = ThingKind::kCannon;
        thing.action = number == kRight ? ThingAction::kShootRight : ThingAction::kShootDown;
        thing.x *= kTile;
        thing.y *= kTile;
    } else if (number == kLeg) {
        thing.kind = ThingKind::kLeg;
        thing.action = ThingAction::kStamp;
        thing.time = 1;
        thing.own[1] = kLegDownTicks;
    } else {
        thing.kind = ThingKind::kArm;
        thing.action = ThingAction::kReach;
        thing.time = number == kLeftArm ? -1 : 1;
        thing.own[1] = thing.time;
    }
}

void EpisodeWorld::actOwn(Object &o) {
    const uint32_t clock = _console.lastStep();
    switch (o.action) {
    case Action::kVorticonWalk:
    case Action::kVorticonJump:
    case Action::kVorticonLook:
        return actVorticon(o, sprite::kVorticon);
    case Action::kYouthWalk:
    case Action::kYouthJump:
        return actYouth(o, sprite::kYouth);
    case Action::kMotherWalk:
        return motherWalk(o);
    case Action::kMotherShoot:
        return motherShoot(o);
    case Action::kFireFly:
        return fireFly(o);
    case Action::kCannonFly:
        return flyShot(o);
    case Action::kMeepWalk:
        return meepWalk(o);
    case Action::kMeepSing:
        return meepSing(o);
    case Action::kWaveFly:
        return waveFly(o);
    case Action::kNinjaStand:
        return ninjaStand(o);
    case Action::kNinjaJump:
        return ninjaJump(o);
    case Action::kFoobWalk:
        return foobWalk(o);
    case Action::kFoobScared:
        return foobScared(o);
    case Action::kFoobRun:
        return foobRun(o);
    case Action::kJackFly:
        o.picture = int16_t(sprite::kJack + (clock >> 3 & 3));
        return bounce(o);
    case Action::kBallFly:
        return bounce(o);
    case Action::kPlatformFly:
        return platformFly(o);
    case Action::kPlatformWait:
        return platformWait(o);
    case Action::kSparkFly:
        o.picture = int16_t(sprite::kSpark + (clock >> 3 & 3));
        return;
    case Action::kHeartBeat:
        o.picture = int16_t(sprite::kHeart + clock / 24 % 2);
        return;
    default:
        return;
    }
}

void EpisodeWorld::meetOwn(Object &o, const Object &other) {
    const bool shot = other.kind == Kind::kShot;
    switch (o.contact) {
    case Contact::kVorticon:
        if (isShot(other) && --o.hits == 0)
            killVorticon(o, sprite::kVorticon);
        return;
    case Contact::kYouth:
        if (shot)
            killYouth(o, sprite::kYouth);
        return;
    case Contact::kMother:
        if (shot && --o.hits == 0)
            kill(o, sprite::kMotherDead, 2, sound::kVorticonDies);
        return;
    case Contact::kMeep:
        if (shot && --o.hits == 0)
            kill(o, sprite::kMeepDead, 2, sound::kVorticonDies);
        return;
    case Contact::kNinja:
        if (shot && o.hits-- == 0)
            kill(o, sprite::kNinjaDead, 2, sound::kVorticonDies);
        return;
    case Contact::kFoob:
        if (isShot(other) || other.kind == Kind::kKeen)
            kill(o, sprite::kFoobDead, 3, sound::kFoob);
        return;
    case Contact::kSpark:
        if (shot)
            breakSpark(o);
        return;
    case Contact::kHeart:
        if (shot)
            breakHeart(o);
        return;
    default:
        return;
    }
}

// (0x7c53)
void EpisodeWorld::keenMeets(Object &o, Object &other) {
    constexpr int kStunned = 400;
    switch (other.kind) {
    case Kind::kVorticon:
    case Kind::kNinja:
    case Kind::kJack:
    case Kind::kEnemyShot:
    case Kind::kWave:
        killKeen();
        break;
    case Kind::kYouth:
        if (o.action != Action::kFrozen && !isSafe())
            freezeKeen(o, other, kStunned);
        break;
    case Kind::kMother:
    case Kind::kMeep:
        shoveKeen(o, other);
        break;
    case Kind::kBall:
    case Kind::kPlatform:
        carryKeen(o, other);
        break;
    default:
        break;
    }
}

void EpisodeWorld::actOwnThing(Thing &thing) {
    switch (thing.action) {
    case ThingAction::kShootRight:
    case ThingAction::kShootDown:
        return shootCannon(thing);
    case ThingAction::kStamp:
        return moveLeg(thing);
    case ThingAction::kReach:
        return moveArm(thing);
    case ThingAction::kHold:
        return holdArm(thing);
    case ThingAction::kLoseLegs:
        return loseLegs(thing);
    case ThingAction::kLoseRest:
        return loseRest(thing);
    default:
        return;
    }
}

void EpisodeWorld::touchOwnTile(int does, int x, int y) {
    constexpr int kAnkhTicks = 1400;
    if (does == behaviour::kAnkh) {
        _game.ankh = int16_t(_game.ankh + kAnkhTicks);
        _console.play(sound::kAnkh);
        setTile(x, y, tileLeft(x, y, does));
    } else if (does == behaviour::kOneShot) {
        ++_progress.shots;
        _console.play(sound::kItem);
        setTile(x, y, tileLeft(x, y, does));
    }
}

uint16_t EpisodeWorld::tileLeft(int x, int y, int does) const {
    // Tiles go in rows of this many, each a kind of ground with what can be on it.
    constexpr int kRow = 13;
    return does == behaviour::kStatue ? tile::kNothing : uint16_t(tileAt(x, y) / kRow * kRow);
}

// The ankh round Keen, which flickers once it has little time left, and for
// the cheat that does the same (0x84ea).
void EpisodeWorld::afterSprites() {
    constexpr int kLittle = 250;
    if (!isSafe())
        return;
    const uint32_t clock = _console.lastStep();
    const bool much = _game.ankh > kLittle;
    if (much || (clock >> 4 & 1))
        _game.scene.addSprite(keen().x - kHalfTile, keen().y - kHalfTile,
                              sprite::kAnkh + int(clock >> (much ? 4 : 5) & 1));
    _game.ankh = int16_t(std::max(_game.ankh - _ticks, 0));
}

void EpisodeWorld::afterStep() {
    if (_number == kLastLevel && !_talked)
        talk();
    _talked = true;
}

} // namespace reluva::keen::vorticons::episode3

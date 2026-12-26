// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/shots.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

/** How a shot moves in its turn. */
enum class Mover { kStraight, kFalling, kLying, kSeeking };

struct ShotKind {
    const char *look = nullptr;
    Mover mover = Mover::kStraight;
    bool shines = false;
    Fixed harm = 0;
    /** What it loses of it, how often, and what it keeps. */
    ///@{
    Fixed loss = 0;
    uint32_t lossTicks = 0;
    Fixed leastHarm = 0;
    ///@}
    Fixed push = 0; // for each 1 of its speed
    Fixed speed = 0;
    uint32_t life = 0; // in ticks
    int bounces = 0;   // off a magnetic seal; kAlways off anything
    int scatter = 0;   // of a bounce
    /** What a bounce leaves of its speed. */
    ///@{
    Fixed offWall = 0;
    Fixed offFlat = 0;
    ///@}
    int bounceBlast = Blast::kNone;
    int endBlast = Blast::kNone;
    const char *passSound = nullptr;
    const char *bounceSound = nullptr;
    const char *flightSound = nullptr;
    bool goesOff = false; // when its time is up
};

constexpr int kAlways = -1;
constexpr const char *kBoltPasses = "lasrby.voc";
constexpr const char *kBoltBounces = "boltref1.voc";
constexpr const char *kBallPasses = "emisby.voc";
constexpr const char *kBallBounces = "bigrefl1.voc";

// 0x48794. The repeater's bullets were surely to lose their harm by the
// tick as the bolts do, but the time has the loss's own number in it.
constexpr ShotKind kShots[] = {
    {.harm = 6 * kOne, .push = 0x51e, .speed = 230 * kOne},
    {.look = "WRBOLT.3DO",
     .shines = true,
     .harm = 10 * kOne,
     .loss = kOne,
     .lossTicks = 0xe,
     .leastHarm = kOne,
     .push = 0x28f,
     .speed = 250 * kOne,
     .life = 0x1b4,
     .bounces = 3,
     .scatter = 9,
     .offWall = kOne,
     .offFlat = kOne,
     .bounceBlast = Blast::kSpark,
     .endBlast = Blast::kSpark,
     .passSound = kBoltPasses,
     .bounceSound = kBoltBounces},
    {.look = "WRBOLT.3DO",
     .shines = true,
     .harm = 10 * kOne,
     .loss = 0xcccc,
     .lossTicks = 0xe,
     .leastHarm = kOne,
     .push = 0x28f,
     .speed = 250 * kOne,
     .life = 0x246,
     .bounces = 3,
     .scatter = 9,
     .offWall = kOne,
     .offFlat = kOne,
     .bounceBlast = Blast::kSpark,
     .endBlast = Blast::kSpark,
     .passSound = kBoltPasses,
     .bounceSound = kBoltBounces},
    {.look = "WDET.FME",
     .mover = Mover::kFalling,
     .push = 0x1999,
     .speed = 80 * kOne,
     .life = 0x1b4,
     .bounces = kAlways,
     .offWall = 0x7333,
     .offFlat = 0xe3d7,
     .endBlast = Blast::kDetonator,
     .bounceSound = "thermal1.voc",
     .goesOff = true},
    {.look = "BULLET.FME",
     .shines = true,
     .harm = 10 * kOne,
     .loss = 0x4ccc,
     .lossTicks = 0x4ccc,
     .leastHarm = kOne,
     .push = 0x7ae,
     .speed = 270 * kOne,
     .life = 0x246,
     .bounces = 3,
     .scatter = 9,
     .endBlast = Blast::kBullet,
     .passSound = kBoltPasses,
     .bounceSound = kBoltBounces},
    {.look = "WEMISS.WAX",
     .shines = true,
     .harm = 15 * kOne,
     .loss = 0x9999,
     .lossTicks = 0x1d,
     .leastHarm = kOne,
     .push = 0xccc,
     .speed = 100 * kOne,
     .life = 0x5b0,
     .bounces = 3,
     .scatter = 9,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kRepeater,
     .passSound = kBallPasses,
     .bounceSound = kBallBounces},
    {.look = "WSHELL.WAX",
     .mover = Mover::kFalling,
     .push = 0x3333,
     .speed = 110 * kOne,
     .life = 0x246,
     .offWall = 0x6666,
     .offFlat = 0x9999,
     .endBlast = Blast::kMortar},
    {.look = "WMINE.FME",
     .mover = Mover::kFalling,
     .push = 0x3333,
     .life = 0x1b4,
     .bounces = kAlways,
     .endBlast = Blast::kMine,
     .goesOff = true},
    {.look = "WMINE.FME",
     .mover = Mover::kFalling,
     .push = 0x3333,
     .life = 0x1b4,
     .bounces = kAlways,
     .endBlast = Blast::kMine,
     .goesOff = true},
    {.look = "WLMINE.FME",
     .mover = Mover::kLying,
     .push = 0x3333,
     .bounces = kAlways,
     .endBlast = Blast::kMine,
     .goesOff = true},
    {.push = 0xf5c,
     .speed = 190 * kOne,
     .life = 0x2d8,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kConcussion},
    {.look = "WPLASMA.WAX",
     .shines = true,
     .harm = 30 * kOne,
     .push = 0xf5c,
     .speed = 100 * kOne,
     .life = 0x246,
     .bounces = 3,
     .scatter = 0x12,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kPlasma,
     .passSound = kBallPasses,
     .bounceSound = kBallBounces},
    {.look = "WMSL.WAX",
     .push = kOne,
     .speed = 74 * kOne,
     .life = 0x3fb,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kMissile,
     .flightSound = "rocket-1.voc"},
    {.look = "WGBOLT.3DO",
     .shines = true,
     .harm = 17 * kOne,
     .loss = kOne,
     .lossTicks = 0xe,
     .leastHarm = kOne,
     .push = 0x7ae,
     .speed = 300 * kOne,
     .life = 0x1b4,
     .bounces = 3,
     .scatter = 9,
     .offWall = kOne,
     .offFlat = kOne,
     .bounceBlast = Blast::kSpark,
     .endBlast = Blast::kSpark,
     .passSound = kBoltPasses,
     .bounceSound = kBoltBounces},
    {.look = "WGBOLT.3DO",
     .shines = true,
     .harm = kOne,
     .loss = kOne,
     .lossTicks = 0xe,
     .push = 0x28f,
     .speed = 300 * kOne,
     .life = 0x1b4,
     .bounces = 3,
     .scatter = 9,
     .offWall = kOne,
     .offFlat = kOne,
     .bounceBlast = Blast::kSpark,
     .endBlast = Blast::kSpark,
     .passSound = kBoltPasses,
     .bounceSound = kBoltBounces},
    {.endBlast = Blast::kLandMine, .goesOff = true},
    {.look = "WDT3MSL.WAX",
     .mover = Mover::kSeeking,
     .push = kOne,
     .speed = 58 * kOne,
     .life = 0x5b0,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kMissile,
     .flightSound = "tracker.voc",
     .goesOff = true},
    {.look = "WIDBALL.WAX",
     .shines = true,
     .harm = 10 * kOne,
     .loss = kOne,
     .lossTicks = 0xe,
     .leastHarm = kOne,
     .push = 0xa3d,
     .speed = 100 * kOne,
     .life = 0x48d,
     .bounces = 3,
     .scatter = 9,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kRepeater,
     .passSound = kBallPasses,
     .bounceSound = kBallBounces},
    {.look = "BOBABALL.WAX",
     .push = kOne,
     .speed = 90 * kOne,
     .life = 0x5b0,
     .offWall = 0xe666,
     .offFlat = 0xe666,
     .endBlast = Blast::kFireball,
     .passSound = "fireball.voc"},
};

constexpr uint32_t kNever = 0xffffffff;
constexpr Fixed kGravity = 120 * kOne; // a second, each second
constexpr Fixed kFlyByRange = 15 * kOne;
constexpr const char *kBeep = "beep-10.voc";

constexpr Fixed kMineRange = 15 * kOne;
constexpr int kMineTicks = 0x91;
constexpr Fixed kLandMineRange = 20 * kOne;
constexpr int kLandMineTicks = 0x57;
constexpr Fixed kLandMineWait = 0x91a666; // in ticks, for each 64 the player is away

// Of a seeker, in angle units a second, and a second and a second.
constexpr int kFirstTurn = 0x1c7;
constexpr int kMostTurn = 0x238e;
constexpr Fixed kTurnGrows = 0x71c;
constexpr Fixed kSeekerNear = 8 * kOne;

constexpr int kStopsShots = 8; // in the third of a wall's flags
constexpr int kMagneticSeal = 4;
constexpr Fixed kBackFromWall = kOne + kHalf;
constexpr Fixed kLoudBounce = 7 * kOne;

const ShotKind &kindOf(const Shots::Flying &shot) {
    return kShots[size_t(shot.kind)];
}

} // namespace

bool Stage::carry(int object, Fixed dx, Fixed dz) {
    SceneObject &moved = this->object(object);
    const Level::Vertex to{add(moved.place.x, dx), add(moved.place.z, dz)};
    int sector = moved.sector;
    LinePath path(scene, {moved.place.x, moved.place.z}, to);
    for (int i = path.next(sector); i >= 0; i = path.next(sector)) {
        const int next = scene.sectors[size_t(sector)].walls[size_t(i)].next;
        if (next < 0)
            return false;
        sector = next;
    }
    moved.place.x = to.x;
    moved.place.z = to.z;
    machinery.enterSector(object, sector);
    return true;
}

Shots::Flying &Shots::make(int kind, int sector, const Vector3 &place) {
    const ShotKind &made = kShots[size_t(kind)];
    SceneObject body;
    if (made.look)
        _stage.scene.dress(body, _stage.scene.lookOf(made.look));
    body.type = kind == Shot::kLandMine ? SceneObject::kMine : SceneObject::kShot;
    if (kind == Shot::kLitMine || kind == Shot::kMine)
        body.type |= SceneObject::kThrownMine;
    body.shines = made.shines;
    body.lasts = kind != Shot::kMine;
    body.radius = 0;
    if (kind == Shot::kDetonator)
        body.height = kOne;
    if (kind == Shot::kSeeker)
        body.radius = body.height = kOne;
    body.place = place;

    Flying &shot = _flying.emplace_back();
    shot.kind = kind;
    shot.object = _stage.scene.addObject(std::move(body));
    shot.harm = made.harm;
    shot.nextLoss = _stage.clock + made.lossTicks;
    shot.speed = made.speed;
    shot.until = kind == Shot::kLandMine ? 0 : _stage.clock + made.life;
    shot.turn = kFirstTurn;
    shot.bounces = made.bounces;
    shot.endBlast = made.endBlast;
    _stage.machinery.enterSector(shot.object, sector);
    _animations.start(shot.object, 0);
    return shot;
}

void Shots::aim(Flying &shot) {
    const SceneObject &body = _stage.object(shot.object);
    aim(shot, body.pitch, body.yaw);
}

void Shots::aim(Flying &shot, int pitch, int yaw) {
    SceneObject &body = _stage.object(shot.object);
    body.pitch = pitch;
    body.yaw = yaw;
    body.roll = 0;
    send(shot, sine(pitch), cosine(pitch), sine(yaw), cosine(yaw));
}

void Shots::aimAt(Flying &shot, const Vector3 &place) {
    const Vector3 way = place - _stage.object(shot.object).place;
    const Heading to = headingOf(way.x, way.z);
    const Heading up = headingOf(-way.y, add(multiply(to.x, way.x), multiply(to.z, way.z)));
    send(shot, up.x, up.z, to.x, to.z);
}

void Shots::aimAhead(Flying &shot) {
    const SceneObject &body = _stage.object(shot.object);
    const SceneObject &player = _stage.object(_stage.state.object);
    const Vector3 way = player.place - body.place;
    const Fixed seconds = divide(roughDistance(way.x, way.z), shot.speed);
    const Vector3 &velocity = _stage.state.velocity;
    const Vector3 on{multiply(velocity.x, seconds), multiply(velocity.y, seconds), multiply(velocity.z, seconds)};
    Vector3 place = player.place + on;
    place.y = add(subtract(place.y, player.height), kOne);
    aimAt(shot, place);
}

void Shots::lob(Flying &shot, const Vector3 &place) {
    const SceneObject &body = _stage.object(shot.object);
    const Fixed distance = roughDistance(subtract(body.place.x, place.x), subtract(body.place.z, place.z));
    const Fixed seconds = divide(distance, shot.speed);
    if (seconds == 0)
        return;
    const Fixed up = subtract(body.place.y, place.y);
    const Fixed fall = multiply(kGravity, seconds >> 1);
    const int pitch = angleOf(up, distance) + arcsine(divide(fall, shot.speed));
    shot.speed = divide(add(up, distance), seconds);
    aim(shot, pitch, body.yaw);
}

void Shots::send(Flying &shot, Fixed sinPitch, Fixed cosPitch, Fixed directionX, Fixed directionZ) {
    shot.directionX = directionX;
    shot.directionZ = directionZ;
    Vector3 &velocity = shot.velocity;
    velocity.x = multiply(multiply(directionX, shot.speed), cosPitch);
    velocity.z = multiply(multiply(directionZ, shot.speed), cosPitch);
    velocity.y = multiply(-sinPitch, shot.speed);
    const Fixed along = distanceOf(velocity.x, velocity.z);
    shot.slope = along == 0 ? 0 : divide(velocity.y, along);

    SceneObject &body = _stage.object(shot.object);
    if (body.kind != SceneObject::Kind::kModel)
        return;
    // 0x59dd0. A bolt is as long as the frame, so that one ends where the next starts.
    const auto longer = [this](Fixed part) { return _stage.eachSecond(part); };
    body.turn.x = {directionZ, 0, -directionX};
    body.turn.y = {multiply(sinPitch, directionX), cosPitch, multiply(sinPitch, directionZ)};
    body.turn.z = {longer(multiply(cosPitch, directionX)), longer(-sinPitch), longer(multiply(cosPitch, directionZ))};
}

bool Shots::advance(Flying &shot, const Vector3 &by) {
    shot.move = by;
    return settle(shot, follow(shot));
}

void Shots::run(const Vector3 &ears) {
    // One that another sets off, as at a barrel, has its first turn in the same frame.
    for (Flying &shot : _flying) {
        if (shot.object < 0)
            continue;
        if (_stage.object(shot.object).sector < 0) { // a mine that was crushed
            _stage.scene.removeObject(shot.object);
            shot.object = -1;
            continue;
        }
        const End end = turnOf(shot);
        hear(shot, ears);
        settle(shot, end);
    }
    std::erase_if(_flying, [](const Flying &shot) { return shot.object < 0; });
}

void Shots::light(int object, int ticks) {
    const auto lit = std::ranges::find(_flying, object, &Flying::object);
    if (lit == _flying.end())
        return;
    lit->kind = Shot::kLitMine;
    lit->until = _stage.clock + uint32_t(ticks);
    _stage.object(object).lasts = true;
    _stage.host.playSoundAt(kBeep, _stage.object(object).place, false);
}

void Shots::forget(int object) {
    for (Flying &shot : _flying) {
        if (shot.object != object)
            continue;
        if (shot.sound != 0)
            _stage.host.stopSound(shot.sound);
        shot.object = -1;
    }
}

Vector3 Shots::pushOf(const Flying &shot) {
    const Fixed push = multiply(shot.speed, kindOf(shot).push);
    // Never up, and twice as hard down.
    return {multiply(push, shot.directionX), shot.slope < 0 ? 2 * multiply(push, shot.slope) : 0,
            multiply(push, shot.directionZ)};
}

Shots::End Shots::turnOf(Flying &shot) {
    const SceneObject &body = _stage.object(shot.object);
    if (_stage.clock >= shot.until) {
        if (shot.kind == Shot::kMine) {
            constexpr uint32_t kLightIt = SceneObject::kPlayer | SceneObject::kEnemy;
            if (!objectsInReach(_stage.scene, {body.sector, body.place, kMineRange}, kLightIt, shot.object).empty())
                light(shot.object, kMineTicks);
        } else if (shot.kind == Shot::kLandMine) {
            const Vector3 &player = _stage.object(_stage.state.object).place;
            const Fixed away = roughDistance(subtract(player.x, body.place.x), subtract(player.z, body.place.z));
            if (away > kLandMineRange)
                shot.until = _stage.clock + uint32_t(multiply(away / 64, kLandMineWait) >> 16);
            else if (std::abs(subtract(player.y, body.place.y)) <= kLandMineRange &&
                     !objectsInReach(_stage.scene, {body.sector, body.place, kLandMineRange}, SceneObject::kPlayer,
                                     shot.object)
                          .empty())
                light(shot.object, kLandMineTicks);
        } else {
            return End::kTimeOut;
        }
    } else if (const ShotKind &kind = kindOf(shot); kind.loss != 0 && _stage.clock > shot.nextLoss) {
        shot.harm -= kind.loss;
        shot.nextLoss += kind.lossTicks;
        if (shot.harm < kind.leastHarm) {
            shot.harm = kind.leastHarm;
            shot.nextLoss = kNever;
        }
    }
    const SceneSector &sector = _stage.scene.sectors[size_t(body.sector)];
    const bool onFloor = body.place.y == sector.floorHeight;
    if (onFloor || body.place.y == add(sector.floorHeight, sector.secondHeight)) {
        const Level::Vertex drift = _stage.machinery.drift(body.sector, onFloor);
        shot.velocity.x = add(shot.velocity.x, drift.x);
        shot.velocity.z = add(shot.velocity.z, drift.z);
    }
    return moveIt(shot);
}

// 0x49544, 0x49a20, 0x49aa0
Shots::End Shots::moveIt(Flying &shot) {
    const Mover mover = kindOf(shot).mover;
    const auto moveNow = [&] {
        shot.move = {_stage.eachSecond(shot.velocity.x), _stage.eachSecond(shot.velocity.y),
                     _stage.eachSecond(shot.velocity.z)};
    };
    if (mover == Mover::kSeeking)
        return seek(shot);
    if (mover == Mover::kLying) {
        const SceneObject &body = _stage.object(shot.object);
        if (_stage.scene.sectors[size_t(body.sector)].gapAt(body.place.y).floor <= body.place.y)
            return End::kNone;
        shot.velocity.y = add(shot.velocity.y, _stage.eachSecond(kGravity));
        shot.move.y = _stage.eachSecond(shot.velocity.y);
        return follow(shot);
    }
    if (mover == Mover::kFalling) {
        shot.velocity.y = add(shot.velocity.y, _stage.eachSecond(kGravity));
        const Fixed along = distanceOf(shot.velocity.x, shot.velocity.z);
        shot.slope = along == 0 ? 0 : divide(shot.velocity.y, along);
    }
    moveNow();
    return follow(shot);
}

// 0x49b04
Shots::End Shots::seek(Flying &shot) {
    SceneObject &body = _stage.object(shot.object);
    const SceneObject &player = _stage.object(_stage.state.object);
    const int most = _stage.eachSecond(shot.turn);
    const Vector3 way = player.place - body.place;
    body.yaw = int16_t(body.yaw + std::clamp(turnBetween(body.yaw, angleOf(way.x, way.z)), -most, most));

    const Fixed ahead = add(multiply(sine(body.yaw), way.x), multiply(cosine(body.yaw), way.z));
    const Fixed under = subtract(body.place.y, add(subtract(player.place.y, player.height), kOne));
    int pitch = angleOf(under, ahead);
    constexpr int kSteepest = 0x7ff;
    if (pitch > kSteepest && pitch < kFullTurn - 1 - kSteepest)
        pitch = 0;
    body.pitch = int16_t(body.pitch + std::clamp(turnBetween(body.pitch, pitch), -most, most));
    if (shot.turn < kMostTurn)
        shot.turn += _stage.eachSecond(kTurnGrows);

    aim(shot);
    shot.move = {_stage.eachSecond(shot.velocity.x), _stage.eachSecond(shot.velocity.y),
                 _stage.eachSecond(shot.velocity.z)};
    const End end = follow(shot);
    // Sooner or later, one that has come so near strikes whether it touches or not.
    const Fixed away = roughDistance(subtract(body.place.x, player.place.x), subtract(body.place.z, player.place.z));
    return end == End::kNone && away < kSeekerNear && (_stage.clock & 1) ? End::kStruck : end;
}

Shots::End Shots::follow(Flying &shot) {
    SceneObject &body = _stage.object(shot.object);
    Path path = trace(shot);
    const Strike strike = findStruck(shot, path);
    if (strike.object >= 0) {
        body.place.y = strike.place.y;
        _stage.carry(shot.object, subtract(strike.place.x, body.place.x), subtract(strike.place.z, body.place.z));
        const SceneObject &struck = _stage.object(strike.object);
        if (shot.bounces == kAlways) {
            shot.speed = multiply(shot.speed, kindOf(shot).offWall);
            const int side = body.yaw + kQuarterTurn;
            body.yaw = int16_t(turnBetween(body.yaw, side) + side);
            scatter(shot);
            bounce(shot);
            _stage.carry(shot.object, multiply(shot.directionX, kHalf), multiply(shot.directionZ, kHalf));
            shot.move = {};
        } else {
            if (shot.kind == Shot::kFist) // and once more as it ends
                _blasts.start(shot.endBlast, body.sector, strike.place, shot.by);
            if (struck.type & SceneObject::kShot) {
                const auto other = std::ranges::find(_flying, strike.object, &Flying::object);
                if (shot.kind != Shot::kSeeker && other != _flying.end() && other->kind == Shot::kSeeker) {
                    other->until = 0;
                    return End::kStruck;
                }
            } else {
                std::optional<int> thrownBack;
                if (shot.harm != 0) {
                    Notice hit;
                    hit.kind = Notice::Kind::kHit;
                    hit.harm = shot.harm;
                    hit.push = pushOf(shot);
                    hit.yaw = body.yaw;
                    hit.byEnemy = shot.from >= 0 && (_stage.object(shot.from).type & SceneObject::kEnemy);
                    hit.isFist = shot.kind == Shot::kFist;
                    hit.center = body.place;
                    thrownBack = _stage.tell(strike.object, hit);
                }
                if (!thrownBack)
                    return End::kStruck;
                body.yaw = int16_t(turnBetween(body.yaw, *thrownBack) + *thrownBack);
                scatter(shot);
                bounce(shot);
                return End::kNone;
            }
        }
    }
    if (!path.stopped) {
        body.place.y = add(body.place.y, shot.move.y);
        _stage.carry(shot.object, shot.move.x, shot.move.z);
        return End::kNone;
    }
    body.place.y = path.aim.y;
    _stage.carry(shot.object, subtract(path.aim.x, body.place.x), subtract(path.aim.z, body.place.z));
    if (path.wall.wall < 0)
        return path.water ? End::kInWater : End::kStruck;
    const SceneSector &sector = _stage.scene.sectors[size_t(path.wall.sector)];
    const Level::Vertex &left = sector.vertices[size_t(sector.walls[size_t(path.wall.wall)].left)];
    const Fixed along = distanceOf(subtract(path.aim.x, left.x), subtract(path.aim.z, left.z));
    _stage.machinery.useWall(path.wall, body.type, Machinery::kShoot, along, path.aim.y);
    return sector.flags[0] & Level::kSectorLevelSky ? End::kGone : End::kStruck;
}

// 0x49d50. What bounces has done so by the time it returns, and doesn't move any more.
Shots::Path Shots::trace(Flying &shot) {
    const SceneObject &body = _stage.object(shot.object);
    const std::vector<SceneSector> &sectors = _stage.scene.sectors;
    const Vector3 from = body.place;
    // Only a detonator has a height here.
    const Fixed height = shot.kind == Shot::kDetonator ? body.height : 0;
    Path path;
    path.sectors.push_back(body.sector);
    path.aim = from + shot.move;
    LinePath line(_stage.scene, {from.x, from.z}, {path.aim.x, path.aim.z});
    const auto gapIn = [&](const SceneSector &sector) {
        SceneSector::Gap gap = sector.gapAt(from.y);
        if (sector.secondHeight > 0)
            gap.floor = sector.floorHeight;
        return gap;
    };
    for (int i = line.next(path.sector()); i >= 0; i = line.next(path.sector())) {
        const SceneSector &own = sectors[size_t(path.sector())];
        const SceneWall &wall = own.walls[size_t(i)];
        Fixed floor = -Stand::kFar;
        Fixed ceiling = Stand::kFar;
        if (wall.next >= 0 && !(wall.flags[2] & kStopsShots)) {
            const SceneSector &next = sectors[size_t(wall.next)];
            floor = std::min(own.solidFloor(), next.solidFloor());
            ceiling = std::max(own.solidCeiling(), next.solidCeiling());
        }
        const auto fits = [&](Fixed y) { return y <= floor && y - height >= ceiling; };
        if (!fits(from.y) || !fits(path.aim.y)) {
            path.aim.x = line.place().x;
            path.aim.z = line.place().z;
            const Fixed along = distanceOf(subtract(path.aim.x, from.x), subtract(path.aim.z, from.z));
            const Fixed y = add(from.y, multiply(along, shot.slope));
            const SceneSector::Gap gap = gapIn(own);
            const Fixed inside = y > gap.floor ? gap.floor : std::max(y, gap.ceiling);
            if (!fits(inside)) {
                hitWall(shot, path, {path.sector(), i}, inside);
                return path;
            }
            if (y >= gap.floor || y <= gap.ceiling) {
                const bool isFloor = y >= gap.floor;
                hitFlat(shot, path, isFloor ? gap.floor : gap.ceiling, isFloor);
                return path;
            }
        }
        path.sectors.push_back(wall.next);
    }
    const SceneSector::Gap gap = gapIn(sectors[size_t(path.sector())]);
    if (path.aim.y > gap.floor)
        hitFlat(shot, path, gap.floor, true);
    else if (path.aim.y < gap.ceiling)
        hitFlat(shot, path, gap.ceiling, false);
    return path;
}

void Shots::hitWall(Flying &shot, Path &path, const WallPlace &wall, Fixed y) {
    SceneObject &body = _stage.object(shot.object);
    const SceneSector &sector = _stage.scene.sectors[size_t(wall.sector)];
    const int angle = sector.walls[size_t(wall.wall)].angle;
    path.aim.x = subtract(path.aim.x, multiply(kBackFromWall, shot.directionX));
    path.aim.z = subtract(path.aim.z, multiply(kBackFromWall, shot.directionZ));
    path.aim.y = y;
    shot.move = path.aim - body.place;
    const bool isSky = y < sector.ceilingHeight;
    const bool bouncesAlways = shot.bounces == kAlways;
    const bool isSealed = (sector.flags[0] & kMagneticSeal) && !isSky && !bouncesAlways && shot.bounces-- > 0;
    if (bouncesAlways && !isSky) {
        shot.speed = multiply(shot.speed, kindOf(shot).offWall);
        body.pitch = int16_t(turnBetween(body.pitch, 0));
    } else if (isSealed) {
        _blasts.start(kindOf(shot).bounceBlast, path.sector(), path.aim, shot.by);
    } else {
        path.wall = wall;
        path.stopped = true;
        return;
    }
    body.yaw = int16_t(turnBetween(body.yaw, angle) + angle);
    scatter(shot);
    bounce(shot);
    finishBounce(shot, path);
}

void Shots::hitFlat(Flying &shot, Path &path, Fixed height, bool isFloor) {
    SceneObject &body = _stage.object(shot.object);
    const SceneSector &sector = _stage.scene.sectors[size_t(path.sector())];
    const Fixed part = divide(subtract(height, body.place.y), shot.move.y);
    path.aim = {add(body.place.x, multiply(shot.move.x, part)), height, add(body.place.z, multiply(shot.move.z, part))};
    if (isFloor && sector.secondHeight > 0) {
        path.water = path.stopped = true;
        return;
    }
    const char *sound = kindOf(shot).bounceSound;
    if (shot.kind == Shot::kDetonator && std::abs(shot.speed) > kLoudBounce)
        _stage.host.playSoundAt(sound, body.place, false);
    if (shot.bounces == kAlways) {
        body.pitch = int16_t(-body.pitch);
        shot.speed = multiply(shot.speed, kindOf(shot).offFlat);
    } else if ((sector.flags[0] & kMagneticSeal) && shot.bounces-- > 0) {
        _blasts.start(kindOf(shot).bounceBlast, path.sector(), path.aim, shot.by);
        body.pitch = int16_t(-body.pitch);
        scatter(shot);
    } else {
        path.stopped = true;
        return;
    }
    shot.ignored = shot.by = -1;
    aim(shot);
    finishBounce(shot, path);
}

void Shots::finishBounce(Flying &shot, Path &path) {
    _stage.object(shot.object).place.y = path.aim.y;
    _stage.carry(shot.object, shot.move.x, shot.move.z);
    shot.move = {};
}

void Shots::scatter(Flying &shot) {
    const int most = kindOf(shot).scatter;
    if (most == 0)
        return;
    SceneObject &body = _stage.object(shot.object);
    body.yaw = int16_t(body.yaw + _stage.dice.about(most));
    body.pitch = int16_t(body.pitch + _stage.dice.about(most));
}

// Whoever sent it off can be hit by it from now on.
void Shots::bounce(Flying &shot) {
    shot.ignored = shot.by = -1;
    aim(shot);
    if (const char *sound = kindOf(shot).bounceSound)
        _stage.host.playSoundAt(sound, _stage.object(shot.object).place, false);
    shot.mayFlyBy = true;
}

Shots::Strike Shots::findStruck(Flying &shot, const Path &path) {
    if (shot.speed == 0)
        return {};
    const Scene &scene = _stage.scene;
    const SceneObject &body = _stage.object(shot.object);
    const Vector3 from = body.place;
    const Fixed reach = _stage.eachSecond(shot.speed);
    const auto [highest, lowest] = std::minmax({from.y, path.aim.y});
    Fixed distance = 0;
    const auto isStruck = [&](int i) {
        const SceneObject &object = scene.objects[size_t(i)];
        if (i == shot.ignored || object.radius == 0)
            return false;
        const Fixed top = subtract(object.place.y, object.height);
        const auto [upper, lower] = std::minmax({object.place.y, top});
        if (highest > lower || upper > lowest)
            return false;
        const Fixed dx = subtract(object.place.x, from.x);
        const Fixed dz = subtract(object.place.z, from.z);
        const Fixed aside = subtract(multiply(dx, shot.directionZ), multiply(dz, shot.directionX));
        const Fixed along = add(multiply(dx, shot.directionX), multiply(dz, shot.directionZ));
        if (std::abs(aside) > object.radius || add(reach, object.radius) < along || -object.radius > along)
            return false;
        distance = subtract(along, object.radius);
        return true;
    };
    for (size_t s = path.sectors.size(); s-- > 0;) {
        const std::vector<int> &objects = scene.sectors[size_t(path.sectors[s])].objects;
        const auto struck = std::ranges::find_if(objects, isStruck);
        if (struck == objects.end())
            continue;
        Strike strike;
        strike.place = {add(from.x, multiply(shot.directionX, distance)), add(from.y, multiply(shot.slope, distance)),
                        add(from.z, multiply(shot.directionZ, distance))};
        LinePath line(scene, {from.x, from.z}, {strike.place.x, strike.place.z});
        int sector = body.sector;
        for (int i = line.next(sector); i >= 0; i = line.next(sector)) {
            sector = scene.sectors[size_t(sector)].walls[size_t(i)].next;
            if (sector < 0)
                return {}; // nor is anything nearer struck
        }
        const SceneSector &there = scene.sectors[size_t(sector)];
        strike.place.y = std::min(std::max(strike.place.y, there.ceilingHeight), there.floorHeight);
        if (shot.kind == Shot::kConcussion)
            shot.endBlast = Blast::kConcussionHit;
        strike.object = *struck;
        return strike;
    }
    return {};
}

void Shots::hear(Flying &shot, const Vector3 &ears) {
    const ShotKind &kind = kindOf(shot);
    const Vector3 &place = _stage.object(shot.object).place;
    if (kind.flightSound) {
        if (shot.sound == 0)
            shot.sound = _stage.host.playSoundAt(kind.flightSound, place, true);
        else
            _stage.host.moveSound(shot.sound, place, kOne);
    }
    if (!kind.passSound)
        return;
    if (shot.mayFlyBy) {
        const Fixed away = roughDistance(subtract(ears.x, place.x), subtract(ears.z, place.z));
        if (add(away, std::abs(subtract(place.y, ears.y))) >= kFlyByRange)
            return;
        shot.sound = _stage.host.playSoundAt(kind.passSound, place, false);
        shot.mayFlyBy = false;
    } else if (shot.sound != 0) {
        _stage.host.moveSound(shot.sound, place, kOne);
        shot.sound = 0;
    }
}

bool Shots::settle(Flying &shot, End end) {
    if (end == End::kNone)
        return true;
    const SceneObject &body = _stage.object(shot.object);
    const SceneSector &sector = _stage.scene.sectors[size_t(body.sector)];
    const bool isInside = body.place.y <= sector.floorHeight && body.place.y >= sector.ceilingHeight;
    const bool goesOff = end == End::kStruck || (end == End::kTimeOut && kindOf(shot).goesOff);
    if (end == End::kInWater)
        _blasts.start(Blast::kSplash, body.sector, body.place, shot.by);
    else if (goesOff && isInside)
        _blasts.start(shot.endBlast, body.sector, body.place, shot.by);
    remove(shot);
    return false;
}

void Shots::remove(Flying &shot) const {
    _stage.remove(shot.object);
}

} // namespace reluva::jedi

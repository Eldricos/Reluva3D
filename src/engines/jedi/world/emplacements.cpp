// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/emplacements.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr int kAllAbout = 0x4000;
constexpr int kSteepest = 0x71c; // 40 degrees
constexpr int kAngleMask = kFullTurn - 1;

} // namespace

Emplacement::Emplacement(Stage &stage, const Arms &arms, int number, Fixed health, const Size &size, int turnSpeed)
    : LoneEnemy(stage, arms, number, health), _homePitch(object().pitch), _homeYaw(object().yaw) {
    object().type &= ~SceneObject::kSmart;
    object().radius = size.radius;
    object().height = size.height;
    _drive.setRadius(size.radius);
    _drive.setHeight(add(size.height, kHalf));
    _drive.body = {.step = 0, .drop = 0, .isOnGround = false, .falls = false};
    course() = {};
    course().pitch = _homePitch;
    course().yaw = _homeYaw;
    course().roll = object().roll;
    course().turnSpeed = turnSpeed;
}

Task Emplacement::suffer() {
    if (_isTold && !lose(_notice.harm, dying()))
        beHurt();
    co_return;
}

void Emplacement::turnTo(int pitch, int yaw) {
    course().pitch = pitch;
    course().yaw = yaw;
    course().turns = true;
}

void Emplacement::explode() {
    _arms.blasts.start(Blast::kGeneratorSmall, object().sector, object().place, _number);
}

Turret::Turret(Stage &stage, const Arms &arms, int number)
    : Emplacement(stage, arms, number, 60 * kOne, {3 * kOne, -2 * kOne}, 0x1e38) {
}

Task Turret::act() {
    switch (_state) {
    case kShooting:
        shoot();
        _state = kAiming;
        break;
    case kAiming:
        co_await aim();
        break;
    case kGoingHome:
        co_await goHome();
        break;
    case kRaving:
        co_await rave();
        break;
    case kExploding:
        explode();
        co_await rest(0);
        _isAlive = false;
        break;
    default:
        co_await sleep();
    }
}

void Turret::beHurt() {
    if (_health >= 8 * kOne)
        return;
    _state = kRaving;
    _isTold = false;
}

bool Turret::isNoticing() {
    constexpr Fixed kNear = 70 * kOne;
    return !_stage.state.dead && Actor::notices(_stage, _number, kAllAbout, kNear);
}

constexpr Fixed kTurretReach = 140 * kOne;

// 0x34408
Task Turret::sleep() {
    while (_state == kAsleep) {
        co_await doze(kAiming);
        if (_state == kAsleep && isNoticing() && distanceToPlayer() <= kTurretReach)
            _state = kAiming;
    }
}

void Turret::aimAtPlayer() {
    constexpr uint32_t kPatience = 0x1b4;
    const int yaw = angleToPlayer() & kAngleMask;
    const Fixed up = subtract(object().place.y, add(_stage.eye.y, kOne));
    const int by = std::clamp(turnBetween(_homePitch, angleOf(up, flatDistanceToPlayer())), -kSteepest, kSteepest);
    turnTo((by + _homePitch) & kAngleMask, yaw);
    _givesUpAt = _stage.clock + kPatience;
}

bool Turret::isAimed() const {
    return _drive.course().yaw == object().yaw && _drive.course().pitch == object().pitch;
}

// 0x3451c
Task Turret::aim() {
    constexpr uint32_t kBetween = 0x48;
    constexpr int kAhead = 0xc71; // 70 degrees
    aimAtPlayer();
    while (_state == kAiming) {
        co_await pause(kBetween);
        if (_state != kAiming || !isAimed())
            continue;
        if (!isNoticing()) {
            if (_stage.clock >= _givesUpAt)
                _state = kGoingHome;
        } else if (distanceToPlayer() <= kTurretReach) {
            if ((turnBetween(object().yaw, angleToPlayer()) & kAngleMask) < kAhead)
                _state = kShooting;
            else
                aimAtPlayer();
        }
    }
}

Shots::Flying &Turret::fire() {
    constexpr Fixed kMuzzle = 0x4ccc;
    const Vector3 from = object().place + fromLook({0, 0, kMuzzle}, object().pitch, object().yaw);
    Shots::Flying &shot = _arms.shots.make(Shot::kTurret, object().sector, from);
    _stage.host.playSoundAt("turret-1.voc", from, false);
    shot.from = shot.by = shot.ignored = _number;
    return shot;
}

// 0x347bc
void Turret::shoot() {
    constexpr Fixed kAside = 5 * kOne;
    Shots::Flying &shot = fire();
    _stage.object(shot.object).pitch = object().pitch;
    _stage.object(shot.object).yaw = object().yaw;
    _arms.shots.aimAt(shot, {_stage.eye.x, add(_stage.eye.y, kOne), _stage.eye.z});
    for (Fixed *speed : {&shot.velocity.x, &shot.velocity.y, &shot.velocity.z})
        *speed = add(*speed, _stage.dice.about(kAside));
}

// 0x34a70
Task Turret::goHome() {
    turnTo(_homePitch, _homeYaw);
    while (_state == kGoingHome) {
        co_await pause(0);
        if (_state == kGoingHome && isAimed())
            _state = kAsleep;
    }
}

// 0x348f0
Task Turret::rave() {
    constexpr int kRavingSpeed = 0x3000;
    while (_state == kRaving) {
        co_await pause(0);
        if (_state != kRaving || !isAimed())
            continue;
        _arms.shots.aim(fire(), object().pitch, object().yaw);
        const int yaw = _stage.dice.upTo(kFullTurn);
        turnTo(-_stage.dice.upTo(kSteepest) & kAngleMask, yaw);
        course().turnSpeed = kRavingSpeed;
    }
}

Welder::Welder(Stage &stage, const Arms &arms, int number)
    : Emplacement(stage, arms, number, 130 * kOne, {10 * kOne, 4 * kOne}, 0x11c7) {
}

Task Welder::act() {
    switch (_state) {
    case kWelding:
        co_await weld();
        break;
    case kGoingHome:
        co_await goHome();
        break;
    case kDying:
        co_await die();
        break;
    default:
        co_await sleep();
    }
}

void Welder::beHurt() {
    if (_crying != 0)
        _stage.host.stopSound(_crying);
    _crying = play("weldhrt.voc");
}

constexpr Fixed kWelderReach = 40 * kOne;
constexpr Fixed kWelderNear = 25 * kOne;

bool Welder::isPlayerNear() {
    return distanceToPlayer() <= kWelderReach && Actor::notices(_stage, _number, kAllAbout, kWelderNear);
}

// 0x3b6a0
Task Welder::sleep() {
    while (_state == kAsleep) {
        co_await doze(kWelding);
        if (_state == kAsleep && !_stage.state.dead && Actor::notices(_stage, _number, kAllAbout, kWelderNear) &&
            distanceToPlayer() <= kWelderReach)
            _state = kWelding;
    }
}

constexpr Fixed kArm = 19 * kOne;
constexpr const char *kTurnSound = "weld-2.voc";
constexpr const char *kStopSound = "weld-1.voc";

// 0x3b7b4
Task Welder::weld() {
    constexpr uint32_t kBetween = 0x48;
    bool hasTurned = false;
    while (_state == kWelding) {
        co_await pause(0);
        if (_state != kWelding || !isTurned())
            continue;
        _stage.host.stopSound(_turning);
        if (hasTurned)
            play(kStopSound);
        if (!isPlayerNear()) {
            _state = kGoingHome;
            continue;
        }
        if (hasTurned)
            spark();
        co_await pause(kBetween);
        const int yaw = angleToPlayer();
        const int pitch = angleOf(add(subtract(object().place.y, _stage.eye.y), kOne), kArm);
        course().yaw = yaw;
        course().pitch = pitch;
        hasTurned = yaw != object().yaw || pitch != object().pitch;
        course().turns = hasTurned;
        if (hasTurned)
            _turning = play(kTurnSound);
    }
}

void Welder::spark() {
    constexpr Fixed kReach = 35 * kOne;
    constexpr Fixed kLower = 3 * kOne;
    const Vector3 place{add(object().place.x, multiply(kArm, sine(object().yaw))),
                        add(add(object().place.y, multiply(kArm, sine(object().pitch))), kLower),
                        add(object().place.z, multiply(kArm, cosine(object().yaw)))};
    SceneObject spark;
    _stage.scene.dress(spark, _stage.scene.lookOf("SPARK.WAX"));
    spark.place = place;
    spark.radius = 0;
    spark.shines = true;
    const int number = _stage.scene.addObject(std::move(spark));
    _stage.machinery.enterSector(number, object().sector);
    _arms.animations.start(number, 1);
    _stage.host.playSoundAt("weldsht1.voc", place, false);
    const Vector3 way = player().place - place;
    if (add(roughDistance(way.x, way.z), std::abs(way.y)) <= kReach)
        hitPlayer();
}

// 0x3bb24
Task Welder::goHome() {
    turnTo(_homePitch, _homeYaw);
    _turning = play(kTurnSound);
    while (_state == kGoingHome) {
        co_await pause(0);
        if (_state != kGoingHome || course().yaw != object().yaw)
            continue;
        _stage.host.stopSound(_turning);
        play(kStopSound);
        _state = kAsleep;
    }
}

Task Welder::die() {
    constexpr int kDrops = 0x555;
    course().stays = true;
    _stage.host.stopSound(_turning);
    play("weld-die.voc");
    course().pitch = -kDrops;
    course().yaw = object().yaw;
    do
        co_await rest(0);
    while (!isTurned() || _isTold);
    explode();
    _isAlive = false;
}

} // namespace reluva::jedi

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/mousebot.h"

#include <algorithm>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr const char *kSqueak = "eeek-1.voc";
constexpr const char *kHurt = "eeek-2.voc";
constexpr const char *kDie = "eeek-3.voc";
constexpr uint32_t kLookEvery = 0x91;
constexpr uint32_t kForgets = 0x2d8;
constexpr int kView = 0x4000;
constexpr Fixed kNear = 25 * kOne;
constexpr Fixed kSpeed = 22 * kOne;
constexpr int kFirstTurnSpeed = 0xc71;

} // namespace

Mousebot::Mousebot(Stage &stage, const Arms &arms, int number)
    : Loner(stage, arms, number), _drive(stage, number), _health(10 * kOne) {
    SceneObject &body = object();
    _drive.body = {.step = 0, .drop = 0};
    body.radius = add(_stage.scene.models[size_t(body.data)].radius, kOne);
    body.height = body.radius / 2;
    _drive.setHeight(add(body.height, kHalf));
    Course &course = _drive.course();
    course.speed = kSpeed;
    course.turnSpeed = kFirstTurnSpeed;
    course.pitch = body.pitch;
    course.yaw = body.yaw;
    course.roll = body.roll;
}

void Mousebot::think() {
    const bool isStill = _stage.state.cheats.isStill;
    if (_next > _stage.clock)
        return;
    if (_isHeld && isStill) {
        _next = _stage.clock + Turns::kHeldTicks;
        return;
    }
    switch (_state) {
    case State::kNew:
        _state = State::kAsleep;
        _next = _stage.clock + kLookEvery;
        break;
    case State::kAsleep:
        _isStartled = false;
        if (_isWoken) {
            startDash();
        } else if (Actor::notices(_stage, number(), kView, kNear)) {
            play(kSqueak);
            startDash();
        } else {
            _next = _stage.clock + kLookEvery;
        }
        break;
    case State::kDashing:
        dash();
        break;
    case State::kDying:
        die();
        break;
    }
    _isHeld = isStill;
    if (isStill)
        _next = _stage.clock + Turns::kHeldTicks;
}

void Mousebot::startDash() {
    const SceneObject &body = object();
    _state = State::kDashing;
    _isWoken = false;
    _seenAt = _stage.clock;
    // It drops the way it was still going as it fell asleep.
    _drive.course().place = body.place;
    _drive.course().yaw = body.yaw;
}

// 0x3abd4
void Mousebot::dash() {
    if (Actor::notices(_stage, number(), kView, kNear)) {
        _seenAt = _stage.clock;
    } else if (_stage.clock - _seenAt > kForgets) {
        _state = State::kAsleep;
        _next = _stage.clock + kLookEvery;
        return;
    }
    chooseWay();
    const SceneObject &body = object();
    const Fixed speed = _isReversing ? -kSpeed : kSpeed;
    _drive.course().place.x = add(body.place.x, multiply(sine(body.yaw), speed));
    _drive.course().place.z = add(body.place.z, multiply(cosine(body.yaw), speed));
    _drive.course().goes = true;
}

void Mousebot::chooseWay() {
    constexpr int kMostTurnSpeed = 0x3555;
    if (object().yaw == (_drive.course().yaw & (kFullTurn - 1))) {
        constexpr int kMostTurn = 0x3fd2;
        constexpr int kLeastTurnSpeed = 0x555;
        _turnsRight = (_stage.clock & 1) != 0;
        const int by = _stage.dice.upTo(kMostTurn);
        _drive.course().yaw += _turnsRight ? by : -by;
        _drive.course().turnSpeed = _stage.dice.upTo(kMostTurnSpeed) + kLeastTurnSpeed;
        _drive.course().turns = true;
        _isReversing = false;
    }
    if (!_drive.hitWall())
        return;
    constexpr int kHundred = 100;
    constexpr int kSeldom = 10;
    if (_stage.dice.upTo(kHundred) <= kSeldom)
        play(kSqueak);
    _drive.course().yaw += _turnsRight ? kQuarterTurn : -kQuarterTurn;
    _drive.course().turnSpeed = _stage.dice.upTo(kMostTurnSpeed);
    _isReversing = !_isReversing;
}

// 0x3afe8
void Mousebot::die() {
    if (!std::exchange(_hasCried, true)) {
        _drive.stay();
        play(kDie);
        return;
    }
    if (!_drive.isSettled())
        return;
    const SceneObject &body = object();
    const int sector = body.sector;
    _arms.blasts.start(Blast::kSpark, sector, body.place, number());
    if (_stage.scene.sectors[size_t(sector)].secondHeight <= 0) {
        SceneObject remains;
        _stage.scene.dress(remains, _stage.scene.lookOf("DEDMOUSE.FME"));
        remains.place = body.place;
        remains.radius = remains.height = 0;
        remains.type = SceneObject::kRemains;
        _stage.machinery.enterSector(_stage.scene.addObject(std::move(remains)), sector);
        const int battery = _arms.items.make(Item::kBattery);
        _stage.object(battery).place = body.place;
        _stage.machinery.enterSector(battery, sector);
    }
    leave();
}

std::optional<int> Mousebot::heed(const Notice &notice) {
    const bool isAsleep = _state == State::kNew || _state == State::kAsleep;
    const bool isBlast = notice.kind == Notice::Kind::kBlast;
    if ((!isBlast && notice.kind != Notice::Kind::kHit) || _state == State::kDying)
        return std::nullopt;
    if (isAsleep && std::exchange(_isStartled, false)) {
        _next = _stage.clock + kLookEvery;
        return std::nullopt;
    }
    // 0x3aa6c, 0x3aecc
    _health = subtract(_health, notice.harm);
    const bool isDead = _health <= 0;
    if (isBlast) {
        const Vector3 by = thrownBy(notice, object());
        const int part = isDead ? 1 : 2;
        _drive.knock = {by.x / part, by.y / part, by.z / part};
    }
    if (isDead) {
        _state = State::kDying;
        die();
    } else {
        play(kHurt);
        if (isAsleep)
            _isWoken = _isStartled = true;
    }
    _next = _stage.clock;
    _isHeld = _stage.state.cheats.isStill;
    return std::nullopt;
}

} // namespace reluva::jedi

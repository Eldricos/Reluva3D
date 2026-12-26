// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/kell_dragon.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::jedi {

namespace {

constexpr Fixed kHealth = 180 * kOne;
constexpr Fixed kReach = 20 * kOne;
constexpr int kTurnSpeed = 0x1aaa;
constexpr int kWalk = 0;
constexpr int kBiteAction = 1;
constexpr int kLeap = 9;
constexpr int kLand = 11;
constexpr int kFlinchAction = 12;
constexpr int kRate = 8;

struct Pace {
    int rate; // of its walk
    Fixed speed;
};
constexpr std::array<Pace, 4> kPaces = {{{5, 9 * kOne}, {7, 12 * kOne}, {8, 16 * kOne}, {10, 24 * kOne}}};

} // namespace

KellDragon::KellDragon(Stage &stage, const Arms &arms, int number) : Hunter(stage, arms, number, kHealth) {
    _drive.body = {.step = 6 * kOne, .drop = 8 * kOne, .slides = true};
    _drive.setHeight(add(object().height, kHalf));
    course().speed = 10 * kOne;
    course().turnSpeed = kTurnSpeed;
    begin(5, false);
}

Task KellDragon::act() {
    switch (_state) {
    case kChasing:
        co_await chase();
        break;
    case kRetreating:
        co_await retreat();
        break;
    case kJumping:
        co_await jump();
        break;
    case kBiting:
        co_await bite();
        break;
    case kDying:
        beginFall("kell-7.voc");
        _playing.rate = kRate;
        co_await endure();
        co_await settle();
        _isAlive = false;
        announceDeath();
        break;
    case kSearching:
        co_await search();
        break;
    default:
        co_await sleep();
    }
}

// 0x3a3c0
Task KellDragon::suffer() {
    if (!_isTold)
        co_return;
    const bool isBlast = _notice.kind == Notice::Kind::kBlast;
    const Fixed angrier = (isBlast ? 40 : 20) * kOne;
    _anger = std::min(add(_anger, angrier), 100 * kOne);
    const bool isDead = lose(_notice.harm, kDying);
    if (isBlast)
        beThrown(isDead ? 1 : 2);
    if (isDead)
        co_return;
    cry("kell-8.voc");
    if (!happens(20))
        co_return;
    course().stays = true;
    co_await stagger(kFlinchAction, kRate);
    course().stays = false;
}

// 0x39230
Task KellDragon::sleep() {
    while (_state == kAsleep) {
        co_await doze(kChasing);
        if (_state == kAsleep && sees()) {
            play("kell-1.voc");
            _state = kChasing;
        }
    }
}

// 0x39108
void KellDragon::setPace(int more) {
    constexpr std::array<Fixed, 3> kFar = {25 * kOne, 45 * kOne, 60 * kOne};
    const Fixed distance = flatDistanceToPlayer();
    const auto isPast = [distance](Fixed far) { return distance >= far; };
    const Fixed steps = fromWhole(int(std::ranges::count_if(kFar, isPast)));
    const Fixed anger = multiply(divide(_anger, 100 * kOne), 4 * kOne);
    const Fixed weakness = multiply(divide(subtract(kHealth, _health), kHealth), 4 * kOne);
    const Fixed roused = divide(add(anger, weakness), 2 * kOne);
    const int pace = std::min((add(add(roused, steps), kHalf) >> 16) + more, int(kPaces.size()) - 1);
    if (pace == _pace)
        return;
    _pace = pace;
    Actor::setRate(_playing, kPaces[size_t(pace)].rate, _stage.clock);
    course().speed = speed();
}

Fixed KellDragon::speed() const {
    return kPaces[size_t(_pace)].speed;
}

bool KellDragon::isPlayerInReach() const {
    return distanceToPlayer() <= kReach;
}

// 0x39328
Task KellDragon::chase() {
    constexpr Fixed kLeapsFrom = 55 * kOne;
    constexpr Fixed kLeapsUp = 10 * kOne;
    begin(kWalk, false);
    setPace(happens(60) ? 3 : 0);
    bool wasFacing = false;
    bool isToLeap = false;
    while (_state == kChasing) {
        co_await pause(0);
        if (_state != kChasing)
            break;
        if (!_stage.state.dead && sees()) {
            const bool isFacingNow = isFacing();
            if (isFacingNow && !wasFacing)
                isToLeap = happens(50);
            wasFacing = isFacingNow;
            const Fixed up = std::abs(subtract(object().place.y, player().place.y));
            if (isPlayerInReach() && isFacingNow)
                _state = kBiting;
            else if (isToLeap && distanceToPlayer() <= kLeapsFrom && isFacingNow && up <= kLeapsUp)
                _state = kJumping;
        } else if (!_stage.state.dead) {
            _state = kSearching;
        }
        if (_state != kChasing)
            break;
        setPace(0);
        approach();
    }
    _playing.isOver = true;
}

void KellDragon::approach() {
    constexpr int kQuickTurn = 0x2c71;
    constexpr uint32_t kGoesAside = 0x48;
    course().stays = false;
    if (_drive.isBlocked(course())) {
        _drive.turnAside(course(), _wasAside);
        _isAside = true;
        course().turnSpeed = kQuickTurn;
        _asideTill = _stage.clock + kGoesAside;
        return;
    }
    if (!_isAside) {
        charge(kTurnSpeed, speed());
        return;
    }
    if (_stage.clock < _asideTill)
        return;
    _isAside = false;
    head(angleToPlayer(), kTurnSpeed, speed());
}

// 0x39848
Task KellDragon::retreat() {
    constexpr uint32_t kFor = 0x48;
    begin(kWalk, false);
    setPace(happens(60) ? 3 : 0);
    _isAside = false;
    bool hasTurned = false;
    uint32_t until = 0;
    while (_state == kRetreating) {
        co_await pause(0);
        if (_state != kRetreating)
            break;
        if (!hasTurned) {
            hasTurned = true;
            course().yaw = (angleToPlayer() + kFullTurn / 2) & (kFullTurn - 1);
            course().turnSpeed = 0;
            course().turns = true;
            course().place.x = add(object().place.x, multiply(speed(), sine(course().yaw)));
            course().place.z = add(object().place.z, multiply(speed(), cosine(course().yaw)));
            course().goes = true;
            until = _stage.clock + kFor;
        } else if (_stage.clock >= until) {
            _state = kChasing;
        }
    }
    _playing.isOver = true;
}

// 0x39d68
Task KellDragon::jump() {
    co_await pause(0);
    if (_state != kJumping)
        co_return;
    begin(kLeap, true);
    _playing.rate = kRate;
    play("kelljump.voc");
    co_await pauseTillPlayed();
    const Vector3 target = player().place;
    course().place = target;
    course().goes = true;
    course().yaw = object().yaw = angleToPlayer();
    course().turns = true;
    _drive.leap(target, 100 * kOne, -0x1c7);
    do
        co_await pause(0);
    while (_drive.knock.y != 0);
    course().stays = true;
    _drive.knock.x = _drive.knock.z = 0;
    begin(kLand, true);
    _playing.rate = kRate;
    play("kell-5.voc");
    co_await pauseTillPlayed();
    if (isPlayerInReach())
        hitPlayer();
    _state = kChasing;
}

// 0x3a018
Task KellDragon::bite() {
    course().stays = true;
    while (_state == kBiting) {
        co_await pause(0);
        if (_state != kBiting)
            break;
        if (_stage.state.dead) {
            _state = kChasing;
            break;
        }
        begin(kBiteAction, true);
        _playing.rate = kRate;
        co_await pauseTillPlayed();
        play("kell-5.voc");
        if (!isPlayerInReach()) {
            _state = kChasing;
            break;
        }
        hitPlayer();
        if (happens(30))
            _state = kRetreating;
    }
    course().stays = false;
}

// 0x39a80
Task KellDragon::search() {
    constexpr int kQuickTurn = 0x3000;
    const int turnSpeed = course().turnSpeed;
    course().turnSpeed = kQuickTurn;
    begin(kWalk, false);
    Search search = newSearch(0x48, 0x48d);
    while (_state == kSearching) {
        co_await pause(0);
        if (_state != kSearching || _stage.state.dead)
            continue;
        if (sees()) {
            _state = kChasing;
            break;
        }
        goOn(search);
    }
    course().turnSpeed = turnSpeed;
    _playing.isOver = true;
}

} // namespace reluva::jedi

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/boba_fett.h"

#include "engines/jedi/world/collision.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr int kHover = 0;
constexpr int kFlinchAction = 12;
constexpr uint32_t kNever = Part::kNever;

/** The nearer of two turns to `most` either way, as the original's 16 bits have it. */
int within(int turn, int most) {
    return std::clamp(int(int16_t(turn)), -most, most);
}

} // namespace

BobaFett::BobaFett(Stage &stage, const Arms &arms, int number) : Hunter(stage, arms, number, 200 * kOne) {
    object().height = 7 * kOne;
    _drive.setRadius(2 * kOne);
    _drive.setHeight(object().height);
    _drive.body = {.step = 0, .drop = 9999 * kOne, .isOnGround = false, .slides = true};
    course().turnSpeed = 0x1aaa;
    begin(5, false);
}

Task BobaFett::act() {
    switch (_state) {
    case kAttacking:
        co_await attack();
        break;
    case kDying:
        _stage.host.stopSound(_engine);
        beginFall("boba-4.voc");
        co_await endure();
        lieDead();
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

// 0x3887c, 0x389a8
Task BobaFett::suffer() {
    if (!_isTold || lose(_notice.harm, kDying))
        co_return;
    cry("boba-3.voc");
    co_await stagger(kFlinchAction);
}

// 0x38084
Task BobaFett::sleep() {
    while (_state == kAsleep) {
        co_await doze(kAttacking);
        if (_state == kAsleep && hasSightOfPlayer()) {
            play("boba-1.voc");
            _state = kSearching;
            begin(kHover, _playing.isOnce);
        }
    }
}

// 0x3819c
Task BobaFett::attack() {
    constexpr int kBetweenShots = 0x123;
    constexpr int kAhead = 0x638; // 35 degrees
    Attack attack;
    attack.nextShot = uint32_t(_stage.dice.upTo(fromWhole(kBetweenShots)) >> 16);
    attack.nextShot += _stage.clock;
    while (_state == kAttacking) {
        co_await pause(0);
        if (_state != kAttacking)
            break;
        const int angle = angleToPlayer();
        follow(attack, angle);
        fly();
        _sideways = 0;
        if (_stage.clock > attack.until)
            attack = {.nextFlip = attack.nextFlip,
                      .side = attack.side,
                      .height = attack.height,
                      .nextHeight = attack.nextHeight,
                      .nextShot = attack.nextShot,
                      .nextClose = attack.nextClose};
        if (turnBetween(angle, object().yaw) < kAhead)
            shoot(attack, angle);
        chooseHeight(attack);
    }
}

void BobaFett::follow(Attack &attack, int angle) {
    constexpr uint32_t kDashes = 0x2d8;
    constexpr uint32_t kStaysAbove = 0x5b0;
    constexpr uint32_t kGoesAround = 0x888;
    constexpr uint32_t kBetweenFlips = 0x123;
    constexpr Fixed kDrift = 15 * kOne;
    constexpr Fixed kCircling = 50 * kOne;
    const bool isNew = std::exchange(attack.isNew, false);
    const Vector3 &player = this->player().place;
    switch (attack.way) {
    case Way::kDash:
        if (isNew) {
            attack.until = _stage.clock + kDashes;
            dash(angle);
        }
        turnTo(angle);
        _target.x = add(player.x, multiply(10 * kOne, sine(object().yaw)));
        _target.z = add(player.z, multiply(10 * kOne, cosine(object().yaw)));
        _target.y = subtract(player.y, 5 * kOne);
        break;
    case Way::kAbove:
        if (isNew)
            attack.until = _stage.clock + kStaysAbove;
        _sideways = kDrift;
        _target = {player.x, attack.height, player.z};
        break;
    case Way::kAround:
        if (isNew) {
            attack.until = _stage.clock + kGoesAround;
            attack.nextFlip = _stage.clock + kBetweenFlips;
            attack.side = kCircling;
        }
        _sideways = attack.side;
        _target = {player.x, attack.height, player.z};
        if (_stage.clock > attack.nextFlip) {
            attack.nextFlip = _stage.clock + kBetweenFlips;
            attack.side = -attack.side;
        }
        break;
    case Way::kChoose:
        attack.way = (_stage.clock & 1) ? Way::kDash : Way(_stage.dice.upTo(3 * kOne) >> 16);
        attack.isNew = true;
        attack.until = kNever;
        break;
    }
}

void BobaFett::dash(int angle) {
    constexpr Fixed kUp = 15 * kOne;
    constexpr Fixed kAlong = 80 * kOne;
    _tilt = 0;
    _thrust = kOne;
    turnTo(angle);
    _drive.knock.y = subtract(_drive.knock.y, kUp);
    _drive.knock.x = add(_drive.knock.x, multiply(kAlong, sine(object().yaw)));
    _drive.knock.z = add(_drive.knock.z, multiply(kAlong, cosine(object().yaw)));
}

void BobaFett::turnTo(int angle) {
    course().yaw = angle;
    course().turns = true;
}

Shots::Flying &BobaFett::fire(int angle) {
    constexpr Fixed kMuzzle = 4 * kOne;
    Vector3 from = object().place;
    from.y = subtract(from.y, kMuzzle);
    Shots::Flying &shot = _arms.shots.make(Shot::kFireball, object().sector, from);
    play("boba-2.voc");
    shot.from = shot.by = shot.ignored = number();
    _stage.object(shot.object).yaw = angle;
    return shot;
}

void BobaFett::shoot(Attack &attack, int angle) {
    constexpr int kBetweenShots = 0x123;
    constexpr uint32_t kBetweenClose = 0x24;
    constexpr uint32_t kCloseLasts = 0x91;
    constexpr Fixed kClose = 25 * kOne;
    if (_stage.clock > attack.nextShot && hasSightOfPlayer()) {
        const int wait = _stage.dice.upTo(fromWhole(kBetweenShots)) >> 16;
        attack.nextShot = _stage.clock + uint32_t(wait);
        _arms.shots.aimAhead(fire(angle));
    }
    if (flatDistanceToPlayer() < kClose && _stage.clock > attack.nextClose && hasSightOfPlayer()) {
        attack.nextClose = _stage.clock + kBetweenClose;
        Shots::Flying &shot = fire(angle);
        _arms.shots.aimAt(shot, player().place);
        shot.until = _stage.clock + kCloseLasts;
    }
}

void BobaFett::chooseHeight(Attack &attack) {
    constexpr int kBetween = 0x2d8;
    constexpr Fixed kMostAbove = 25 * kOne;
    if (_stage.clock > attack.nextHeight) {
        const int wait = _stage.dice.upTo(fromWhole(kBetween)) >> 16;
        attack.nextHeight = _stage.clock + uint32_t(wait);
        const SceneSector &sector = _stage.scene.sectors[size_t(object().sector)];
        const Fixed up = _stage.dice.upTo(subtract(sector.floorHeight, sector.ceilingHeight));
        attack.height = subtract(sector.floorHeight, up);
    }
    const Fixed feet = player().place.y;
    attack.height = std::max(std::min(attack.height, subtract(feet, player().height)), subtract(feet, kMostAbove));
}

// 0x386cc
Task BobaFett::search() {
    constexpr uint32_t kSearches = 0x2223;
    constexpr uint32_t kBetweenPlaces = 0x5b0;
    enum class Goal { kPlayer, kElsewhere, kKept };
    const uint32_t end = _stage.clock + kSearches;
    uint32_t next = _stage.clock + kBetweenPlaces;
    uint32_t nextLook = 0;
    Goal goal = Goal::kPlayer;
    while (_state == kSearching) {
        co_await pause(0);
        if (_state != kSearching)
            break;
        if (goal == Goal::kPlayer) {
            _target = {player().place.x, add(_stage.eye.y, 3 * kOne), player().place.z};
        } else if (goal == Goal::kElsewhere) {
            constexpr int kSpread = 0x1fff;
            int angle = int16_t(_stage.dice.roll());
            angle += _stage.dice.about(fromWhole(kSpread)) >> 16;
            const Fixed distance = add(80 * kOne, _stage.dice.about(40 * kOne));
            _target.x = add(object().place.x, multiply(distance, sine(angle)));
            _target.z = add(object().place.z, multiply(distance, cosine(angle)));
            goal = Goal::kKept;
        }
        fly();
        if (next < _stage.clock) {
            goal = (_stage.clock & 1) ? Goal::kPlayer : Goal::kElsewhere;
            next = _stage.clock + kBetweenPlaces;
        }
        if (nextLook < _stage.clock) {
            if (!_stage.state.dead && hasSightOfPlayer())
                _state = kAttacking;
            else
                nextLook = _stage.clock + kLookEvery;
        }
        if (_stage.clock > end)
            _state = kAsleep;
    }
}

// 0x25988
void BobaFett::fly() {
    const std::vector<SceneSector> &sectors = _stage.scene.sectors;
    const SceneObject &body = object();
    Fixed highest = add(sectors[size_t(body.sector)].ceilingHeight, body.height);
    Fixed lowest = sectors[size_t(body.sector)].floorHeight;
    LinePath path(_stage.scene, {body.place.x, body.place.z}, {_target.x, _target.z});
    if (const int wall = path.next(body.sector); wall >= 0) {
        const int next = sectors[size_t(body.sector)].walls[size_t(wall)].next;
        if (next >= 0) {
            highest = std::max(highest, add(sectors[size_t(next)].ceilingHeight, body.height));
            lowest = std::min(lowest, sectors[size_t(next)].floorHeight);
        }
    }
    _target.y = std::min(std::max(_target.y, highest), lowest);

    constexpr int kTurnSpeed = 0x11c7;
    constexpr int kTiltSpeed = 0x555;
    constexpr Fixed kFastest = 100 * kOne;
    constexpr int kMostTilt = 0x800;
    Vector3 &knock = _drive.knock;
    const int way = angleOf(subtract(_target.x, body.place.x), subtract(_target.z, body.place.z));
    const int goes = angleOf(knock.x, knock.z);
    if (int16_t(way - goes) != 0) {
        const int most = _stage.eachSecond(fromWhole(kTurnSpeed)) >> 16;
        const int turn = within(turnBetween(body.yaw, way), most);
        object().yaw = (body.yaw + turn) & (kFullTurn - 1);
    }
    const Fixed far = roughDistance(subtract(body.place.x, _target.x), subtract(body.place.z, _target.z));
    const Fixed wanted = multiply(std::min(far / 128, kOne), kFastest);
    const Fixed along = add(multiply(knock.x, sine(goes)), multiply(knock.z, cosine(goes)));
    const Fixed lacks = std::clamp(divide(subtract(wanted, along), kFastest), -_mostTilt, _mostTilt);
    const int goal = multiply(fromWhole(kMostTilt), lacks) >> 16;
    _tilt += within(goal - _tilt, _stage.eachSecond(fromWhole(kTiltSpeed)) >> 16);
    setThrust();
    if (_sideways != 0) {
        const Fixed by = _stage.eachSecond(_sideways);
        knock.x = add(knock.x, multiply(by, sine(body.yaw + kQuarterTurn - 1)));
        knock.z = add(knock.z, multiply(by, cosine(body.yaw + kQuarterTurn - 1)));
    }
    push();
}

void BobaFett::setThrust() {
    constexpr Fixed kFalls = 150 * kOne;
    constexpr Fixed kEnough = 0x13333; // 1.2
    const Fixed up = subtract(object().place.y, _target.y);
    const Fixed rises = subtract(_stage.eachSecond(kFalls), _drive.knock.y);
    if (up == 0 || up == rises) {
        _thrust = 0;
        return;
    }
    const Fixed lacks = std::max(subtract(up, rises), 0);
    _mostTilt = std::clamp(subtract(kOne, subtract(lacks, kEnough)), 0, kOne);
    const Fixed most = _stage.eachSecond(add(std::abs(up), 4 * kOne));
    _thrust = add(_thrust, std::clamp(subtract(std::min(lacks, kOne), _thrust), -most, most));
}

// 0x2583c
void BobaFett::push() {
    constexpr Fixed kStrongest = 220 * kOne;
    if (_thrust == 0) {
        if (_engine != 0)
            _stage.host.stopSound(std::exchange(_engine, 0));
        return;
    }
    if (_engine == 0)
        _engine = _stage.host.playSoundAt("rocket-2.voc", object().place, true);
    _stage.host.moveSound(_engine, object().place, multiply(_thrust, _thrust));
    const Fixed by = _stage.eachSecond(multiply(_thrust, kStrongest));
    const Fixed ahead = multiply(by, sine(_tilt));
    Vector3 &knock = _drive.knock;
    knock.x = add(knock.x, multiply(ahead, sine(object().yaw)));
    knock.y = subtract(knock.y, multiply(by, cosine(_tilt)));
    knock.z = add(knock.z, multiply(ahead, cosine(object().yaw)));
}

} // namespace reluva::jedi

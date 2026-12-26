// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/mousebots.h"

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

void Mousebots::make(int number) {
    Mousebot &bot = _bots.emplace_front(_stage, number);
    SceneObject &object = _stage.object(number);
    bot.health = 10 * kOne;
    bot.drive.body = {.step = 0, .drop = 0};
    object.radius = add(_stage.scene.models[size_t(object.data)].radius, kOne);
    object.height = object.radius / 2;
    bot.drive.setHeight(add(object.height, kHalf));
    bot.course.speed = kSpeed;
    bot.course.turnSpeed = kFirstTurnSpeed;
    bot.course.pitch = object.pitch;
    bot.course.yaw = object.yaw;
    bot.course.roll = object.roll;
}

void Mousebots::squeak(const Mousebot &bot, const char *sound) {
    _stage.host.playSoundAt(sound, _stage.object(bot.object).place, false);
}

void Mousebots::think() {
    for (Mousebot &bot : _bots) {
        if (bot.next > _stage.clock)
            continue;
        switch (bot.state) {
        case State::kNew:
            bot.state = State::kAsleep;
            bot.next = _stage.clock + kLookEvery;
            break;
        case State::kAsleep:
            if (Actor::notices(_stage, bot.object, kView, kNear)) {
                squeak(bot, kSqueak);
                startDash(bot);
            } else {
                bot.next = _stage.clock + kLookEvery;
            }
            break;
        case State::kDashing:
            dash(bot);
            break;
        case State::kDying:
            die(bot);
            break;
        case State::kGone:
            break;
        }
    }
    std::erase_if(_bots, [](const Mousebot &bot) { return bot.state == State::kGone; });
}

void Mousebots::startDash(Mousebot &bot) {
    const SceneObject &object = _stage.object(bot.object);
    bot.state = State::kDashing;
    bot.seenAt = _stage.clock;
    // It drops the way it was still going as it fell asleep.
    bot.course.place = object.place;
    bot.course.yaw = object.yaw;
    bot.drive.take(bot.course);
}

// 0x3abd4
void Mousebots::dash(Mousebot &bot) {
    if (Actor::notices(_stage, bot.object, kView, kNear)) {
        bot.seenAt = _stage.clock;
    } else if (_stage.clock - bot.seenAt > kForgets) {
        bot.state = State::kAsleep;
        bot.next = _stage.clock + kLookEvery;
        return;
    }
    chooseWay(bot);
    const SceneObject &object = _stage.object(bot.object);
    const Fixed speed = bot.isReversing ? -kSpeed : kSpeed;
    bot.course.place.x = add(object.place.x, multiply(sine(object.yaw), speed));
    bot.course.place.z = add(object.place.z, multiply(cosine(object.yaw), speed));
    bot.course.goes = true;
    bot.drive.take(bot.course);
}

void Mousebots::chooseWay(Mousebot &bot) {
    constexpr int kMostTurnSpeed = 0x3555;
    if (_stage.object(bot.object).yaw == (bot.course.yaw & (kFullTurn - 1))) {
        constexpr int kMostTurn = 0x3fd2;
        constexpr int kLeastTurnSpeed = 0x555;
        bot.turnsRight = (_stage.clock & 1) != 0;
        const int by = _stage.dice.upTo(kMostTurn);
        bot.course.yaw += bot.turnsRight ? by : -by;
        bot.course.turnSpeed = _stage.dice.upTo(kMostTurnSpeed) + kLeastTurnSpeed;
        bot.course.turns = true;
        bot.isReversing = false;
    }
    if (!bot.drive.hitWall())
        return;
    constexpr int kHundred = 100;
    constexpr int kSeldom = 10;
    if (_stage.dice.upTo(kHundred) <= kSeldom)
        squeak(bot, kSqueak);
    bot.course.yaw += bot.turnsRight ? kQuarterTurn : -kQuarterTurn;
    bot.course.turnSpeed = _stage.dice.upTo(kMostTurnSpeed);
    bot.isReversing = !bot.isReversing;
}

// 0x3afe8
void Mousebots::die(Mousebot &bot) {
    if (!std::exchange(bot.hasCried, true)) {
        bot.drive.stay();
        squeak(bot, kDie);
        return;
    }
    if (!bot.drive.isSettled())
        return;
    const SceneObject &object = _stage.object(bot.object);
    const int sector = object.sector;
    _arms.blasts.start(Blast::kSpark, sector, object.place, bot.object);
    if (_stage.scene.sectors[size_t(sector)].secondHeight <= 0) {
        SceneObject remains;
        _stage.scene.dress(remains, _stage.scene.lookOf("DEDMOUSE.FME"));
        remains.place = object.place;
        remains.radius = remains.height = 0;
        remains.type = SceneObject::kRemains;
        _stage.machinery.enterSector(_stage.scene.addObject(std::move(remains)), sector);
        const int battery = _arms.items.make(Item::kBattery);
        _stage.object(battery).place = object.place;
        _stage.machinery.enterSector(battery, sector);
    }
    _stage.remove(bot.object);
    bot.state = State::kGone;
}

void Mousebots::move() {
    for (Mousebot &bot : _bots)
        bot.drive.runLoose();
}

bool Mousebots::tell(int object, const Notice &notice) {
    const auto told = std::ranges::find(_bots, object, &Mousebot::object);
    if (told == _bots.end())
        return false;
    Mousebot &bot = *told;
    const bool isAsleep = bot.state == State::kNew || bot.state == State::kAsleep;
    const bool isBlast = notice.kind == Notice::Kind::kBlast;
    if ((!isBlast && notice.kind != Notice::Kind::kHit) || bot.state == State::kDying)
        return true;
    // 0x3aa6c, 0x3aecc
    bot.health = subtract(bot.health, notice.harm);
    const bool isDead = bot.health <= 0;
    if (isBlast) {
        const SceneObject &hurt = _stage.object(object);
        const Vector3 head{hurt.place.x, subtract(hurt.place.y, hurt.height), hurt.place.z};
        const Vector3 way = outward(head - notice.center);
        const Fixed force = isDead ? notice.force : notice.force / 2;
        bot.drive.knock = {multiply(way.x, force), multiply(way.y, force), multiply(way.z, force)};
    }
    if (isDead) {
        bot.state = State::kDying;
        die(bot);
    } else {
        squeak(bot, kHurt);
        if (isAsleep)
            startDash(bot);
    }
    bot.next = _stage.clock;
    return true;
}

} // namespace reluva::jedi

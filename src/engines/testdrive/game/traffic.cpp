// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The other cars, the radar traps and the police car (0x428d to 0x4790).

#include "engines/testdrive/game/driving.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::testdrive {

namespace {

// The speed limits are 30, 55 and 65 miles an hour, by their signs.
constexpr std::array kTrafficSpeed = {25, 50, 60}; // DS:0xa1b
constexpr std::array kRadarSpeed = {35, 65, 75};   // DS:0xa15, in miles an hour there too

constexpr int kReach = 40; // how far behind us, in stretches, things are forgotten
constexpr int kPoliceTime = 60;
constexpr int kLaneChange = 48; // how long the police car takes to go round a car

// Goes on by `speed` miles an hour for a step: two stretches at most.
void advance(int &place, int &into, int speed) {
    into -= speed;
    for (int i = 0; i < 2 && into < 0; ++i) {
        into += Driving::kStretch;
        place++;
    }
}

// How far over the police car is, of 16, at a time of its lane change: out and back (DS:0xa46).
int laneChange(int time) {
    return (4 * std::min(time, kLaneChange - time) + 3) / 6;
}

} // namespace

bool Driving::isPulledOver() const {
    return _s.police == Police::kPassing || _s.police == Police::kStopping || _s.police == Police::kTicket;
}

// Something the road says may be there: its top two bits are how seldom,
// but for an obstacle, which is always there, and has its place across the
// road in them. By 0x467d.
void Driving::bringIntoPlay(uint8_t object) {
    constexpr int kRadar = 1;
    constexpr int kOncoming = 0x10;
    constexpr int kSameWay = 0x18;
    constexpr int kObstacle = 0x20;
    constexpr int kCarKinds = 5;
    constexpr int kObstacleKinds = 4;
    constexpr int kMostOncoming = 2;
    constexpr int kCarFurther = 15;
    const int kind = object & 0x3f;
    const uint8_t chance = object & 0xc0;
    const int place = _s.place + kAhead;
    const auto among = [&](int first, int count) { return kind >= first && kind < first + count; };
    // Puts a car before the others in its part of the list, the last of which it drops.
    const auto addCar = [&](size_t part, int carKind) {
        const auto first = _s.things.begin() + std::ptrdiff_t(part);
        std::copy_backward(first, first + kCarKinds - 1, first + kCarKinds);
        *first = {place + kCarFurther, 0, carKind, 0};
    };
    if (kind == kRadar) {
        if (_s.police == Police::kNone && nextRandom() >= chance)
            _s.things[DrivingState::kRadar].place = place + kAhead;
    } else if (among(kOncoming, kCarKinds)) {
        if (_s.oncomingCars == kMostOncoming || _s.police != Police::kNone || nextRandom() < chance)
            return;
        addCar(DrivingState::kOncoming, kind - kOncoming);
        _s.oncomingCars++;
    } else if (among(kSameWay, kCarKinds)) {
        if (_s.sameWayCars == DrivingState::kMostSameWay || isPulledOver() || _s.police == Police::kAlerted ||
            _s.demonstration || nextRandom() < chance)
            return;
        addCar(DrivingState::kSameWay, kind - kSameWay + kCarKinds);
        _s.sameWayCars++;
        _s.carsBetween++;
    } else if (among(kObstacle, kObstacleKinds)) {
        // It's drawn, and nothing else: no code looks whether the car hits it.
        _s.things[DrivingState::kObstacle] = {place, 0, kind - kObstacle, chance >> 6};
    }
}

// By 0x428d, from the furthest to the nearest.
void Driving::moveOncomingCars() {
    constexpr int kOurSide = 37; // of our place across: nearer the middle than that, they pass
    constexpr int kApart = 8;
    for (int i = 0; i < _s.oncomingCars; ++i) {
        RoadThing &car = _s.things[DrivingState::kOncoming + size_t(i)];
        const int before = car.place - _placeBefore;
        car.into -= kTrafficSpeed[_s.limit];
        if (car.into < 0) {
            car.into += kStretch;
            car.place--;
        }
        const int now = _s.place - car.place;
        const bool met = now == 0 || (now < 0) == (before < 0);
        if (met && _s.across >= kOurSide) {
            car.place = _s.place + 1;
            car.into = _s.into;
            _s.outcome = Outcome::kWrecked;
        }
        if (i + 1 < _s.oncomingCars)
            car.place = std::max(car.place, _s.things[DrivingState::kOncoming + size_t(i) + 1].place + kApart);
    }
}

// By 0x42f1, from the furthest ahead to the furthest behind.
void Driving::moveSameWayCars() {
    constexpr int kInLane = 108; // of our place across: further over than that, we pass
    constexpr int kApart = 6;
    constexpr int kFromPolice = 120;
    const int speed = isPulledOver() ? kFromPolice : kTrafficSpeed[_s.limit];
    for (int i = 0; i < _s.sameWayCars; ++i) {
        RoadThing &car = sameWayCar(size_t(i));
        const bool ahead = car.place > _placeBefore;
        advance(car.place, car.into, speed);
        if (i > 0)
            car.place = std::min(car.place, sameWayCar(size_t(i) - 1).place - kApart);
        const int past = _s.place - car.place;
        if (!ahead) {
            // One behind us stays there.
            if (past <= kApart)
                car.place = _s.place - kApart;
        } else if (past >= -1 && _s.across <= kInLane) {
            car.place = _s.place + 1;
            car.into = _s.into;
            _s.outcome = Outcome::kWrecked;
        }
    }
}

// By 0x438a.
void Driving::movePolice() {
    constexpr int kTopSpeed = 120;
    constexpr int kBehind = 3;
    constexpr uint8_t kPatience = 120;
    constexpr int kLostBehind = -36;
    constexpr int kLostAhead = 60;
    switch (_s.police) {
    case Police::kNone:
    case Police::kAlerted:
        return;
    case Police::kChasing:
        advance(_s.policePlace, _s.policeInto, _s.policeSpeed);
        if (_s.policeSpeed + 2 < kTopSpeed)
            _s.policeSpeed += 2;
        if (_s.carsBetween != 0 && carBeforePolice().place - kBehind <= _s.policePlace) {
            _s.policePlace = carBeforePolice().place - kBehind;
            _s.police = Police::kOvertaking;
        }
        if (_s.place - kBehind > _s.policePlace) {
            _s.policePatience = kPatience;
            break;
        }
        _s.policePlace = _s.place - kBehind;
        _s.policeInto = _s.into;
        if (_s.speed == 0 || --_s.policePatience == 0)
            _s.police = Police::kPassing;
        break;
    case Police::kOvertaking: {
        if (_s.oncomingCars != 0)
            break;
        const RoadThing car = carBeforePolice();
        goRound(car.place, car.into, 2);
        if (_s.policeTimer == kLaneChange) {
            _s.police = Police::kChasing;
            _s.policeTimer = 0;
            _s.carsBetween--;
        }
        break;
    }
    case Police::kPassing: {
        constexpr int kFasterBy = 5;
        goRound(_s.place, _s.into, 1);
        if (_s.policeTimer == kLaneChange) {
            _s.police = Police::kStopping;
            _s.policeTimer = kPoliceTime;
            _s.policeSpeed = uint8_t(mph() + kFasterBy);
        }
        break;
    }
    case Police::kStopping:
        movePoliceAhead();
        break;
    case Police::kTicket:
        if (_s.policeTimer != 0) {
            _s.policeTimer--;
            break;
        }
        _s.policeSpeed++;
        advance(_s.policePlace, _s.policeInto, _s.policeSpeed);
        break;
    }
    const int ahead = _s.policePlace - _s.place;
    if (ahead < kLostBehind || ahead > kLostAhead)
        _s.police = Police::kNone;
}

// From three stretches behind a car to three in front of it.
void Driving::goRound(int place, int into, int step) {
    constexpr int kBehind = 3;
    _s.policeTimer += step;
    _s.policeAcross = laneChange(_s.policeTimer);
    _s.policePlace = place + _s.policeTimer / 8 - kBehind;
    _s.policeInto = into;
}

// The car the police car is to go round next. Its count of them isn't put
// right when one ahead gets away, and may then say a place in the list
// without a car. That's far away, and so the police car is lost. So it is
// when no car is left, for which the original looks outside the list.
RoadThing Driving::carBeforePolice() const {
    const size_t place = DrivingState::kSameWay + _s.carsBetween - 1;
    return _s.sameWayCars != 0 && place < _s.things.size() ? _s.things[place] : RoadThing();
}

// It slows down in front of us, and we with it, or into it. By 0x44a8.
void Driving::movePoliceAhead() {
    constexpr int kFurthest = 13;
    if (_s.policeTimer != 0) {
        _s.policeTimer--;
    } else if (--_s.policeSpeed <= 0) {
        _s.police = Police::kTicket;
        _s.policeTimer = kPoliceTime;
        _s.speed = 0;
        _s.policeSpeed = 0;
    }
    advance(_s.policePlace, _s.policeInto, _s.policeSpeed);
    if (_s.policePlace <= _s.place) {
        // Running into the police ends the game, whatever cars are left.
        _s.outcome = Outcome::kWrecked;
        _s.carsLeft = 1;
        _s.policePlace = _s.place + 1;
        _s.policeInto = _s.into;
    } else if (_s.policePlace >= _s.place + kFurthest) {
        _s.policePlace = _s.place + kFurthest;
        _s.policeInto = _s.into;
        // It waits for us. The original takes these for signed bytes, so
        // that from 128 miles an hour up it speeds up to ours instead.
        if (int8_t(mph()) <= int8_t(_s.policeSpeed))
            _s.policeSpeed = mph();
    }
}

// By 0x455f.
void Driving::dropCars() {
    constexpr int kFurthestAhead = 60;
    if (_s.oncomingCars != 0) {
        RoadThing &nearest = _s.things[DrivingState::kOncoming + size_t(_s.oncomingCars) - 1];
        if (_s.place - nearest.place > kReach) {
            nearest.place = 0;
            _s.oncomingCars--;
        }
    }
    if (_s.sameWayCars != 0) {
        RoadThing &last = sameWayCar(size_t(_s.sameWayCars) - 1);
        if (_s.place - last.place > kReach) {
            last.place = 0;
            _s.sameWayCars--;
        }
    }
    if (_s.sameWayCars != 0 && sameWayCar(0).place - _s.place > kFurthestAhead)
        dropFirstCar();
}

// By 0x45c9, which moves up twice as many things as there are cars left. So
// with four left, the radar trap goes where the obstacle was, and with
// three it's gone. What comes in at the list's end is an oncoming car, from
// the copy that the original draws from.
void Driving::dropFirstCar() {
    _s.sameWayCars--;
    const size_t moved = size_t(_s.sameWayCars) * 2;
    const auto from = [&](size_t i) { return i < _s.things.size() ? _s.things[i] : _oncomingDrawn; };
    size_t at = DrivingState::kSameWay;
    for (size_t i = 0; i < moved; ++i, ++at)
        _s.things[at] = from(at + 1);
    if (at < _s.things.size())
        _s.things[at].place = 0;
}

// By 0x45e2.
void Driving::watchRadar() {
    constexpr int kSees = 8;
    RoadThing &radar = _s.things[DrivingState::kRadar];
    if (radar.place != 0) {
        const int ahead = radar.place - _s.place;
        if (ahead < 0) {
            radar.place = 0;
            if (_s.police != Police::kNone)
                sendPolice();
        } else if (ahead <= kSees && _s.speed >= kRadarSpeed[_s.limit] * 256) {
            _s.police = Police::kAlerted;
        }
    }
    RoadThing &obstacle = _s.things[DrivingState::kObstacle];
    if (obstacle.place != 0 && obstacle.place < _s.place)
        obstacle.place = 0;
}

// By 0x4616.
void Driving::sendPolice() {
    constexpr int kBehind = 10;
    _s.policePlace = _s.place - kBehind;
    _s.policeInto = 0;
    _s.police = Police::kChasing;
    _s.policeSpeed = 60;
    _s.policeAcross = 0;
    _s.policeTimer = 0;
    _s.policeSent = true;
    _s.carsBetween = 0;
    while (_s.carsBetween < _s.sameWayCars && sameWayCar(_s.carsBetween).place >= _s.policePlace)
        _s.carsBetween++;
}

} // namespace reluva::testdrive

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The player's car: its controls, its engine and the road under it. The
// numbers are the original's (0x3b1f to 0x4792), and so is their order, on
// which its random numbers and its roundings depend.

#include "engines/testdrive/game/driving.h"

#include "common/maths.h"

#include <algorithm>
#include <cstdlib>
#include <numbers>

namespace reluva::testdrive {

namespace {

constexpr int kIdleRevs = 800;
constexpr int kPerMile = 256; // DrivingState::speed's
constexpr int kBraking = 772;
constexpr int kLeverInSight = 13; // steps after it's worked

// A change of gear jerks the car when the revs jump by this much.
constexpr int kLugging = -2500;
constexpr int kRacing = 3500;

// 256 times the sine of an angle up to 76 degrees, in 1/256ths of one: by
// the original's table for whole degrees (DS:0x2297), and between them by
// its rounding, which overshoots a little (0x416f to 0x41c7).
int sine(int angle) {
    static const std::array<int, 77> kDegrees = [] {
        std::array<int, 77> out{};
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = int(256 * maths::sin(double(i) * std::numbers::pi / 180) + 0.5);
        return out;
    }();
    const size_t degree = std::min(size_t(angle >> 8), kDegrees.size() - 2);
    const int rise = kDegrees[degree + 1] - kDegrees[degree];
    return kDegrees[degree] + ((rise + 1) * (angle & 0xff) >> 8);
}

// The parts of a direction (Controls::direction): 1, 0 or -1.
int forwards(int direction) {
    if (direction == 1 || direction == 2 || direction == 8)
        return 1;
    return direction >= 4 && direction <= 6 ? -1 : 0;
}

int leftwards(int direction) {
    if (direction >= 6)
        return 1;
    return direction >= 2 && direction <= 4 ? -1 : 0;
}

} // namespace

Driving::Driving(const Program &program) : _program(program) {
    _s.randoms = program.randoms;
}

// By 0x1f4e.
void Driving::startStage(const CarFigures &car, size_t stage, bool demonstration) {
    _car = &car;
    _s.stage = stage;
    _s.demonstration = demonstration;
    _s.place = kStart;
    _s.into = 0;
    _s.time = 0;
    _s.limit = 0;
    resetCar();
}

// By 0x1ec0.
bool Driving::nextCar() {
    constexpr int kPenalty = 240;
    _s.started = false;
    _s.time += kPenalty;
    _s.carsLeft--;
    if (_s.carsLeft == 0)
        return false;
    resetCar();
    return true;
}

// By 0x1f93. What isn't here stays as it was: a lever that was moving goes on.
void Driving::resetCar() {
    constexpr int kOurLane = -117;
    _s.leverMoved = true;
    _s.leverInSightFor = kLeverInSight;
    _s.instrumentsMoved = true;
    _s.speed = 0;
    _s.across = kOurLane;
    _s.revs = kIdleRevs;
    _s.noteRevs = kIdleRevs;
    _s.steering = 0;
    _s.heading = 0;
    _s.view = 0;
    _s.outcome = Outcome::kDriving;
    _s.gear = 0;
    _s.skidding = false;
    _s.started = false;
    _s.police = Police::kNone;
    _s.policeSent = false;
    _s.oncomingCars = 0;
    _s.sameWayCars = 0;
    _s.wheelspin = 0;
    _s.noise = TyreNoise::kNone;
    for (RoadThing &thing : _s.things)
        thing.place = 0;
    _s.lever = _car->leverInGear[0];
    _s.leverPlace = 1;
}

bool Driving::tick(const Controls &controls) {
    constexpr int kNoteStep = 64;
    if (_s.outcome == Outcome::kWrecked)
        return false;
    _s.noteRevs += std::clamp(_s.revs - _s.noteRevs, -kNoteStep, kNoteStep);
    _s.ticks++;
    if (_s.ticks % kTicksPerStep != 0)
        return false;
    step(controls);
    return true;
}

void Driving::step(const Controls &controls) {
    _oncomingDrawn = _s.things[DrivingState::kOncoming];
    if (_s.started)
        _s.time++;
    _s.speedChange = 0;
    _s.leverMoved = false;
    _s.leverInSightFor = 0;
    _s.instrumentsMoved = false;
    _s.policeSent = false;
    const bool touched = controls.direction != 0 || controls.button || controls.switchLever || controls.showLever ||
                         controls.strayKey != 0;
    if (controls.leave || (_s.demonstration && touched)) {
        _s.outcome = Outcome::kLeft;
    } else {
        if (controls.switchLever)
            switchLever();
        if (controls.showLever)
            _s.leverShown = !_s.leverShown;
        work(controls);
    }
    move();
    if (_s.outcome != Outcome::kRoadEnd && _s.wheelspin != 0) {
        _s.wheelspin--;
        _s.noise = TyreNoise::kSpinning;
    }
    moveOncomingCars();
    moveSameWayCars();
    movePolice();
    dropCars();
    watchRadar();
    // The original takes a number each time it draws the road (0x1e50), as
    // often as the computer can. Here it's as though it drew once a step.
    nextRandom();
}

// By 0x8baf: a bit goes round each number as it's used, and is turned over.
uint8_t Driving::nextRandom() {
    uint8_t &number = _s.randoms[--_s.randomPlace];
    number = uint8_t(number << 1 | (number < 0x80 ? 1 : 0));
    return number;
}

// By 0x3bcb: the lever's place is the first with the gear it's in, or the last of all.
void Driving::switchLever() {
    _s.leverByPlace = !_s.leverByPlace;
    if (_s.leverByPlace)
        _s.leverPlace = leverPlaceInGear();
}

uint8_t Driving::leverPlaceInGear() const {
    if (_s.gear == 0)
        return 1;
    return uint8_t(std::min(size_t(std::ranges::find(_car->gearAt, _s.gear) - _car->gearAt.begin()),
                            CarFigures::kLeverPlaces - 1));
}

// Ours. The lever can turn back on its way, as a shifter goes through
// neutral from one gear to another. Returns whether there was a change.
bool Driving::shiftTo(int gear) {
    if (gear == _s.gear || gear < 0 || gear > _car->gears || _s.outcome != Outcome::kDriving || _s.demonstration)
        return false;
    _s.gear = gear;
    _s.leverPlace = leverPlaceInGear();
    _s.leverTo = _car->leverInGear[size_t(gear)];
    _s.leverMoving = true;
    _s.clutchDown = true;
    _s.leverInSightFor = kLeverInSight;
    return true;
}

// By 0x3c10 to 0x3d7d.
void Driving::work(const Controls &controls) {
    int direction = controls.direction;
    bool button = controls.button;
    if (_s.outcome == Outcome::kRoadEnd) {
        // The car stops by itself.
        constexpr int kChangeDownBelow = 3000;
        _s.time--;
        direction = 5;
        button = _s.revs <= kChangeDownBelow && !_s.leverMoving && _s.gear > 1;
    } else if (_s.demonstration) {
        constexpr int kChangeUpWithin = 1000;
        constexpr int kInSight = 10;
        _s.leverInSightFor = kInSight;
        direction = 1;
        button = _s.revs + kChangeUpWithin >= _car->redLine && !_s.leverMoving;
    }

    int wheel = 0;
    int pedal = 0;
    if (controls.gear && shiftTo(*controls.gear)) {
        _s.leverHeld = false;
    } else if (button) {
        _s.clutchDown = true;
        _s.leverMoved = true;
        _s.leverInSightFor = kLeverInSight;
        moveLeverFrom(direction, controls.joystick);
    } else if (_s.clutchDown && !_s.leverMoving) {
        letClutchUp(controls.strayKey);
    } else {
        _s.leverHeld = false;
        if (!_s.leverMoving) {
            wheel = leftwards(direction);
            pedal = forwards(direction);
        }
    }
    steer(wheel);
    if (!_s.leverMoving || !moveLever())
        runEngine(pedal);
}

// The change of speed when the clutch meets an engine that isn't at the
// revs for the car's speed. By 0x3c30, and by 0x3e55 after a change of gear.
bool Driving::jerk(int revsBefore, int revsNow) {
    constexpr int kSlower = 5 * kPerMile;
    constexpr int kFaster = 30 * kPerMile;
    constexpr int kChirp = 3;
    constexpr int kWheelspin = 18;
    const int fall = int16_t(revsBefore - revsNow);
    if (fall < kLugging) {
        _s.wheelspin = kChirp;
        _s.speed = uint16_t(_s.speed - kSlower);
        return true;
    }
    if (fall <= kRacing)
        return false;
    if (_s.gear == 1) {
        _s.wheelspin = kWheelspin;
        _s.speed = uint16_t(_s.speed + kFaster);
    }
    return true;
}

// The clutch let up without a change of gear. In neutral there are no revs
// for the speed, and the original compares with what's left in a register:
// the last key typed. One whose code is high enough takes 5 miles an hour
// from a car that's standing, and so has it going at 251.
void Driving::letClutchUp(uint16_t strayKey) {
    _s.clutchDown = false;
    const int before = _s.revs;
    matchRevs();
    jerk(before, _s.gear == 0 ? strayKey : _s.revs);
}

// By 0x3cb8 to 0x3d56.
void Driving::moveLeverFrom(int direction, bool joystick) {
    if (joystick && _s.leverByPlace && _s.outcome == Outcome::kDriving) {
        _s.leverHeld = direction != 0;
        if (direction == 0)
            return;
        _s.leverPlace = _car->leverMoves[size_t(direction)][_s.leverPlace];
        _s.gear = _car->gearAt[_s.leverPlace];
        _s.leverTo = _car->leverAt[_s.leverPlace];
        _s.leverMoving = true;
        return;
    }
    const int gear = _s.gear + forwards(direction);
    const bool wasHeld = _s.leverHeld;
    _s.leverHeld = gear != _s.gear && gear >= 0 && gear <= _car->gears;
    if (!_s.leverHeld || wasHeld || _s.leverMoving)
        return;
    _s.gear = gear;
    _s.leverTo = _car->leverInGear[size_t(gear)];
    _s.leverMoving = true;
}

// By 0x3d7d. The wheel goes quickly to where the car follows the road, and
// from there at half that.
void Driving::steer(int way) {
    constexpr int kQuick = 230;
    constexpr int kSlow = kQuick / 2;
    constexpr int kFurthest = 3776;
    if (way == 0)
        return;
    const int along = -_s.curve;
    if (way * (along - _s.steering) > 0)
        _s.steering = way > 0 ? std::min(_s.steering + kQuick, along) : std::max(_s.steering - kQuick, along);
    else
        _s.steering = std::clamp(_s.steering + way * kSlow, -kFurthest, kFurthest);
}

// The lever goes along to neutral's row, across it, and on to its place. By
// 0x3de5. Returns whether it got into a gear, and the engine is seen to.
bool Driving::moveLever() {
    constexpr int kStep = 6;
    _s.started = true;
    _s.leverMoved = true;
    const int row = _car->leverInGear[0].y;
    if (_s.lever.x == _s.leverTo.x)
        _s.lever.y += _s.lever.y < _s.leverTo.y ? kStep : -kStep;
    else if (_s.lever.y != row)
        _s.lever.y += _s.lever.y < row ? kStep : -kStep;
    else
        _s.lever.x += _s.lever.x < _s.leverTo.x ? kStep : -kStep;
    if (_s.lever.x != _s.leverTo.x || _s.lever.y != _s.leverTo.y)
        return false;
    _s.leverMoving = false;
    _s.clutchDown = false;
    if (_s.gear == 0)
        return false;
    _s.ratio = uint16_t(_car->ratios[size_t(_s.gear)]);
    const int before = _s.revs;
    matchRevs();
    if (jerk(before, _s.revs))
        loseSpeed(kBraking);
    return true;
}

// By 0x3eaa. `pedal` is 1 for the throttle and -1 for the brake.
void Driving::runEngine(int pedal) {
    constexpr int kFall = 300;
    constexpr int kSkidding = 48;
    constexpr int kRevUp = 800;
    if ((_s.clutchDown || _s.gear == 0) && _s.revs != kIdleRevs) {
        _s.revs = std::max(_s.revs - kFall, kIdleRevs);
        _s.instrumentsMoved = true;
    }
    if (_s.skidding) {
        loseSpeed(kSkidding);
        return;
    }
    if (pedal < 0) {
        loseSpeed(kBraking);
        return;
    }
    int push = 0;
    if (pedal > 0) {
        if (isPulledOver())
            return;
        if (_s.gear == 0) {
            _s.revs += kRevUp;
            if (_s.revs > _car->redLine)
                _s.outcome = Outcome::kWrecked;
        } else {
            // The original reads one past the torque's last value, but no
            // engine has the revs for it.
            const size_t revs = std::min(size_t(_s.revs) >> 7, _car->torque.size() - 1);
            const int gearing = uint8_t((_s.ratio + 0x80) >> 8);
            push = _car->torque[revs] * gearing;
            if (_s.gear == 1)
                push += push / 2;
        }
    } else if (!_s.clutchDown && _s.gear != 0) {
        return; // it neither pulls nor slows
    }
    // The air holds the car back by the square of its speed (DS:0xac5).
    const int quarter = mph() / 4;
    const int drag = quarter * quarter / 22;
    // In 16 bits, one of them the sign's: at 4,900 revs in first gear the
    // Lotus's push is too much for them, and holds it back for a step.
    const int change = int16_t(push - drag * 64) >> 6;
    _s.speed = uint16_t(_s.speed + change);
    _s.speedChange = std::abs(change);
    matchRevs();
}

// By 0x3f1c.
void Driving::loseSpeed(int amount) {
    _s.speedChange = amount;
    _s.speed = uint16_t(std::max(_s.speed - amount, 0));
    matchRevs();
}

// By 0x3fad: in gear, the engine turns as the wheels do.
void Driving::matchRevs() {
    _s.instrumentsMoved = true;
    if (_s.gear == 0 || _s.clutchDown)
        return;
    _s.revs = std::max(int(uint32_t(_s.ratio) * _s.speed >> 16), kIdleRevs);
    if (_s.revs > _car->redLine)
        _s.outcome = Outcome::kWrecked;
}

const RoadKind &Driving::roadKind(int place) const {
    const std::vector<uint8_t> &road = _program.roads[_s.stage];
    return _program.roadKinds[size_t(place) < road.size() ? road[size_t(place)] : 0];
}

// By 0x3fe8.
void Driving::move() {
    _placeBefore = _s.place;
    _s.into -= ((_s.speed + kPerMile / 2) >> 8) & 0xff;
    if (_s.into >= 0)
        return;
    _s.noise = TyreNoise::kNone;
    _s.skidding = false;
    testGrip();
    const bool byItself = _s.outcome == Outcome::kRoadEnd || isPulledOver();
    if (byItself && !_s.demonstration)
        pullOver();
    if (byItself || _s.demonstration) {
        _s.skidding = false;
        _s.heading = 0;
        _s.steering = -_s.curve;
    }
    do {
        enterStretch();
    } while (!lookAhead() && _s.into < 0);
}

// By 0x4021. A wheel that's within a degree of straight never skids.
void Driving::testGrip() {
    const int turn = std::abs(_s.steering);
    if (turn >> 8 == 0)
        return;
    const int pull = uint16_t(sine(turn) * mph() * 2 + _s.speedChange * 2);
    // Of 16 bits, and one the sign's: a pull that's too much for them holds.
    if (int16_t(pull + pull / 4) < _car->grip)
        return;
    _s.skidding = true;
    _s.noise = TyreNoise::kSkidding;
}

// By 0x4094: over to the road's edge.
void Driving::pullOver() {
    constexpr int kStep = 40;
    constexpr int kEdge = -100;
    constexpr int kTooFar = -150;
    if (_s.across >= kEdge)
        _s.across -= kStep;
    else if (_s.across <= kTooFar)
        _s.across += kStep;
}

// By 0x40fe: across the road by where the car is going, and on to the next stretch.
void Driving::enterStretch() {
    constexpr int kFurthest = 75 * 256;
    constexpr int kLeftEdge = 612;
    constexpr int kRightEdge = -566;
    _s.into += kStretch;
    if (_s.skidding) {
        const int slide = _car->slide * 256 / 8;
        _s.view = _s.steering + _s.curve + (_s.steering < 0 ? -slide : slide);
        _s.heading = (_s.curve * 2 + _s.steering) >> 1;
    } else {
        _s.heading = _s.steering + _s.curve;
        _s.view = _s.heading;
    }
    if (_s.heading >> 8 != 0) {
        // Below 0 the original turns over the two bytes one at a time, and
        // so takes the angle for a degree more, unless it's a whole one.
        const int whole = std::abs(_s.heading >> 8);
        const int part = (_s.heading < 0 ? -_s.heading : _s.heading) & 0xff;
        const int step = sine(whole * 256 + part) * 2;
        _s.across += _s.heading < 0 ? -step : step;
        if (_s.across > kLeftEdge || _s.across < kRightEdge)
            _s.outcome = Outcome::kWrecked;
    }
    _s.heading = std::clamp(_s.heading, -kFurthest, kFurthest);

    constexpr int kFirstLimit = 5;
    constexpr int kLimits = 3;
    _s.place++;
    const RoadKind &kind = roadKind(_s.place);
    _s.curve = kind.curve * 64;
    if (kind.object >= kFirstLimit && kind.object < kFirstLimit + kLimits)
        _s.limit = size_t(kind.object - kFirstLimit);
    _s.stretchCount++;
}

// By 0x4239: brings what's further on into play. True as the road's end
// comes into sight. The original looks only for that one stretch, so that
// after a wreck past it, its road goes on into the next stage's; here a new
// car finds the end again.
bool Driving::lookAhead() {
    const int ahead = _s.place + kAhead;
    const int end = int(_program.roads[_s.stage].size());
    if (_s.outcome == Outcome::kRoadEnd)
        return false;
    if (ahead == end || (ahead > end && _s.outcome == Outcome::kDriving)) {
        _s.outcome = Outcome::kRoadEnd;
        return true;
    }
    if (const int object = roadKind(ahead).object; object != 0)
        bringIntoPlay(uint8_t(object));
    return false;
}

} // namespace reluva::testdrive

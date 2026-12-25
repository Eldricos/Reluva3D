// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/dashboard.h"

#include "common/maths.h"

#include <algorithm>
#include <cstdlib>
#include <numbers>
#include <string>

namespace reluva::testdrive {

namespace {

constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 200;

// The radar detector's lights go off for 8 steps in 16.
bool isRadarLit(const DrivingState &state) {
    constexpr int kBlink = 8;
    return (state.time & kBlink) != 0;
}

} // namespace

// By 0x4792, whose names are at DS:0xefd and 0xf62.
Error Dashboard::load(size_t car) {
    ShapeFinder finder(_data);
    const std::string file = _data.cars[car].name + ".PES";
    const auto find = [&](const std::string &name) { return finder.find(file, name); };
    _car = car;
    _figures = &_data.cars[car].figures;
    _dash = find("dash");
    _roof = find("roof");
    _wheelLeft = find("whl1");
    _wheelRight = find("whl3");
    _wheelMark = {find("dot"), find("dota")};
    _instruments = find("inst");
    for (size_t i = 0; i < kWheels; ++i)
        _wheelOverInstruments[i] = {find("inl" + std::to_string(i + 1)), find("ina" + std::to_string(i + 1))};
    _leverBox = find("gbox");
    _noLeverBox = find("gbo0");
    _leverKnob = {find("gnob"), find("gnab")};
    _radarOff = find("radb");
    _radarOn = find("rad0");
    for (size_t i = 0; i < kRadarLights; ++i)
        _radarNear[i] = find("rad" + std::to_string(kRadarLights - i));
    if (!_figures->hasNeedles) {
        for (size_t i = 0; i < _digits.size(); ++i)
            _digits[i] = find(std::to_string(i));
        _speedBar = find("spdo");
        _revsBars = {find("tach"), find("tac1"), find("tac2"), find("tac3")};
    }
    return finder.error();
}

// By 0x1dd8.
void Dashboard::start(Canvas &screen) {
    constexpr uint8_t kBlack = 8;
    _wheel = Wheel::kStraight;
    _underMark.reset();
    screen.setWindow({0, RoadPicture::kTop, kScreenWidth, kScreenHeight});
    screen.fill(kBlack);
    screen.openWindow();
    screen.drawInPlace(*_dash, Canvas::Way::kCopy);
    screen.drawInPlace(*_roof, Canvas::Way::kCopy);
}

// By 0x35c6 and 0x351a.
void Dashboard::draw(Canvas &screen, const DrivingState &state) {
    screen.openWindow();
    drawRadar(screen, state);
    turnWheel(screen, state.steering);
    moveWheelMark(screen, state.steering);
    if (state.instrumentsMoved)
        drawInstruments(screen, state);
    drawLever(screen, state);
}

bool Dashboard::isRadarNear(const DrivingState &state) {
    const RoadThing &radar = state.things[DrivingState::kRadar];
    return isRadarLit(state) && radar.place != 0 && radar.place > state.place;
}

// More of its lights are lit the nearer the radar is.
void Dashboard::drawRadar(Canvas &screen, const DrivingState &state) const {
    constexpr int kStretchesPerLight = 16;
    const Shape *shape = isRadarLit(state) ? _radarOn : _radarOff;
    if (isRadarNear(state)) {
        const int away = state.things[DrivingState::kRadar].place - 1 - state.place;
        shape = _radarNear[size_t(std::min(away / kStretchesPerLight, int(kRadarLights) - 1))];
    }
    screen.drawInPlace(*shape, Canvas::Way::kCopy);
}

// By 0x3615: the wheel has three ways to be, and goes from left to right
// through the one between, which takes it a step more.
void Dashboard::turnWheel(Canvas &screen, int steering) {
    Wheel to = steering > 0 ? Wheel::kLeft : steering < 0 ? Wheel::kRight : Wheel::kStraight;
    if (to == _wheel)
        return;
    if (to != Wheel::kStraight && _wheel != Wheel::kStraight)
        to = Wheel::kStraight;
    const bool isRight = to == Wheel::kRight || _wheel == Wheel::kRight;
    screen.drawInPlace(isRight ? *_wheelRight : *_wheelLeft, Canvas::Way::kXor);
    _wheel = to;
}

// By 0x3655: a mark on the wheel's rim, which shows how far it's turned.
void Dashboard::moveWheelMark(Canvas &screen, int steering) {
    constexpr int kRadius = 90;
    constexpr int kFurthest = 59; // degrees; the car's own limit
    constexpr int kKeptWidth = 16;
    constexpr int kKeptHeight = 4;
    const double angle = std::min((std::abs(steering) * 4) >> 8, kFurthest) * std::numbers::pi / 180;
    const int across = int(kRadius * maths::sin(angle) + 0.5);
    const int up = int(kRadius * maths::cos(angle) + 0.5);
    const Point at(_figures->steeringMark.x + (steering < 0 ? across : -across), _figures->steeringMark.y - up);
    if (_underMark)
        screen.copy(_underMark->pixels, _underMark->at);
    Kept kept{Canvas(kKeptWidth, kKeptHeight), Point((at.x - 2) & ~7, at.y - 2)};
    kept.pixels.copy(screen, {-kept.at.x, -kept.at.y});
    _underMark = std::move(kept);
    screen.draw(*_wheelMark.outline, *_wheelMark.shape, at);
}

// By 0x36e8.
void Dashboard::drawInstruments(Canvas &screen, const DrivingState &state) const {
    Canvas canvas(_instruments->width, _instruments->height);
    canvas.draw(*_instruments, {}, Canvas::Way::kCopy);
    if (_figures->hasNeedles)
        drawNeedles(canvas, state);
    else
        drawNumbers(canvas, state);
    screen.copy(canvas, _instruments->place);
}

void Dashboard::drawNeedles(Canvas &canvas, const DrivingState &state) const {
    constexpr size_t kThirdCar = 2;
    constexpr int kThirdCarFrom = 18; // its speedometer's lowest
    constexpr int kFastest = 160;
    constexpr int kRevsPerPosition = 64;
    const auto draw = [&](const Needle &needle, int position) {
        const Point place = _instruments->place;
        const Point end = needle.end[size_t(position)];
        canvas.drawLine({{needle.pivot.x - place.x, needle.pivot.y - place.y}, {end.x - place.x, end.y - place.y}});
    };
    const int mph = state.speed >> 8;
    draw(_figures->speedometer, std::clamp(mph - (_car == kThirdCar ? kThirdCarFrom : 0), 0, kFastest));
    draw(_figures->tachometer, std::min(state.revs, _figures->redLine) / kRevsPerPosition);
    // Which the numbers don't get to (0x38ca).
    const OutlinedShape &wheel = _wheelOverInstruments[size_t(_wheel)];
    canvas.drawInPlace(*wheel.outline, *wheel.shape);
}

// By 0x37dd. The speed's bar rises, and the revs' goes along by parts:
// four are shapes of their own, and between them the first is cut short.
void Dashboard::drawNumbers(Canvas &canvas, const DrivingState &state) const {
    constexpr int kHighestBar = 86; // miles an hour
    constexpr int kMostRevs = 7200;
    constexpr int kRevsPerPart = 800;
    constexpr int kColumn = 8;
    const Rect all(0, 0, canvas.width(), canvas.height());
    const int mph = state.speed >> 8;
    canvas.setWindow({0, all.bottom - std::min(mph, kHighestBar) * 2 / 5 - 1, all.right, all.bottom});
    canvas.drawInPlace(*_speedBar, Canvas::Way::kOr);

    const int parts = std::min(state.revs, kMostRevs) / kRevsPerPart;
    const size_t bar = size_t(parts / 2);
    const bool isWhole = parts % 2 == 0 && bar > 0 && bar < _revsBars.size();
    canvas.setWindow(isWhole ? all : Rect(0, 0, all.right + (parts / 2 - 4) * kColumn, all.bottom));
    canvas.drawInPlace(*_revsBars[isWhole ? bar : 0], Canvas::Way::kOr);
    canvas.setWindow(all);

    constexpr int kSpeedAt = 88; // across the screen
    constexpr int kRevsAt = 191;
    constexpr int kMostHundreds = 99;
    drawNumber(canvas, mph, kSpeedAt);
    drawNumber(canvas, std::min(state.revs / 100, kMostHundreds), kRevsAt);
}

// By 0x38cd. The original hasn't the pictures for 200 miles an hour and
// more, which a mistake can take the car to (Driving::letClutchUp), and
// draws others (0x3870).
void Dashboard::drawNumber(Canvas &canvas, int value, int unitsAt) const {
    constexpr int kDigitWidth = 6;
    constexpr int kRow = 32;
    int x = unitsAt - _instruments->place.x;
    do {
        canvas.draw(*_digits[size_t(value % 10)], {x, kRow}, Canvas::Way::kOr);
        x -= kDigitWidth;
        value /= 10;
    } while (value != 0);
}

// By 0x351a: the lever comes into sight while it's used, and for a second
// after, or for as long as the player likes.
void Dashboard::drawLever(Canvas &screen, const DrivingState &state) {
    const auto hide = [&] { screen.drawInPlace(*_noLeverBox, Canvas::Way::kCopy); };
    if (state.leverInSightFor != 0)
        _leverFor = state.leverInSightFor;
    _hasLeverMoved = _hasLeverMoved || state.leverMoved;
    if (state.leverShown != _isLeverKept) {
        _isLeverKept = state.leverShown;
        if (!_isLeverKept) {
            hide();
            return;
        }
    } else {
        if (!state.leverShown) {
            if (_leverFor == 0)
                return;
            if (--_leverFor == 0) {
                hide();
                return;
            }
        }
        if (!_hasLeverMoved)
            return;
    }
    _hasLeverMoved = false;
    Canvas canvas(_leverBox->width, _leverBox->height);
    canvas.draw(*_leverBox, {}, Canvas::Way::kCopy);
    canvas.draw(*_leverKnob.outline, *_leverKnob.shape,
                {state.lever.x - _leverBox->place.x, state.lever.y - _leverBox->place.y});
    screen.copy(canvas, _leverBox->place);
}

} // namespace reluva::testdrive

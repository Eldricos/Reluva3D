// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/intro.h"

#include "engines/testdrive/game/shape_finder.h"

#include <string>
#include <string_view>

namespace reluva::testdrive {

namespace {

constexpr int kDissolveSteps = 8;

} // namespace

// The names of the car's are at DS:0x11c.
Error Intro::load() {
    ShapeFinder finder(_data);
    const auto maker = [&](const char *name) { return finder.find("ACCOLADE.PES", name); };
    const auto title = [&](const std::string &name) { return finder.find("TESTDRV.PES", name); };
    _maker = maker("acc");
    _presents = maker("pres");
    _copyright = maker("copy");
    _ball = maker("bull");
    _title = title("tdrv");
    _carKeys = title("fob");
    _trademark = title("tmar");

    // The driver looks out for a moment longer in the fourth, and stays gone after the last.
    constexpr std::string_view kWindows = "1234456789ABCDEFGHIJKLMNOPQRRRRRR";
    constexpr size_t kLeavesAfter = 26;
    constexpr int kTicks = 4;
    constexpr int kTicksBefore = 20;
    _car = {};
    _car.car = title("car");
    _car.leavesAfter = kLeavesAfter;
    _car.ticksBefore = kTicksBefore;
    _car.ticksAfter = kTicks;
    _car.ticksWithout = kTicks;
    _car.part = {0, 100, Display::kWidth, Display::kHeight};
    _car.isWiped = true;
    for (const char turn : std::string_view("12345")) {
        _car.frontWheel.push_back(title(std::string("frm") + turn));
        _car.rearWheel.push_back(title(std::string("rrm") + turn));
    }
    for (const char window : kWindows)
        _car.window.push_back(title(std::string("wnd") + window));
    return finder.error();
}

// By 0x37a.
DosKey Intro::play() {
    _display.screen().clear();
    for (const auto part : {&Intro::showMaker, &Intro::showCar, &Intro::dropTitle, &Intro::showKeys})
        if (const DosKey key = (this->*part)(); key != doskey::kNone)
            return key;
    return doskey::kNone;
}

DosKey Intro::dissolveTo(const Canvas &picture, int ticks) {
    for (int step = 0; step < kDissolveSteps; ++step) {
        _display.startWait(ticks);
        _display.screen().dissolveTo(picture, step);
        if (const DosKey key = _display.waitForKey(); key != doskey::kNone)
            return key;
    }
    return doskey::kNone;
}

// By 0x3f4. The ball rolls through the name, which it's drawn over with its own ground.
DosKey Intro::showMaker() {
    constexpr int kRoll = 2;
    constexpr int kTicksAfter = 100;
    Canvas picture(Display::kWidth, Display::kHeight);
    for (const Shape *shape : {_maker, _presents, _copyright})
        picture.drawInPlace(*shape, Canvas::Way::kCopy);
    if (const DosKey key = dissolveTo(picture, 1); key != doskey::kNone)
        return key;
    for (int x = 0; x < _ball->place.x; x += kRoll) {
        _display.startWait(1);
        _display.screen().drawFrom(*_ball, {x, _ball->place.y}, Canvas::Way::kCopy);
        if (const DosKey key = _display.waitForKey(); key != doskey::kNone)
            return key;
    }
    _display.startWait(kTicksAfter);
    return _display.waitForKey();
}

// By 0x51b.
DosKey Intro::showCar() {
    constexpr int kTicks = 10;
    Canvas picture(Display::kWidth, Display::kHeight);
    picture.drawInPlace(*_car.car, Canvas::Way::kCopy);
    if (const DosKey key = dissolveTo(picture, kTicks); key != doskey::kNone)
        return key;
    return driveOff(_display, _car, true);
}

// By 0x792: the title falls to its place, and swings about it as on a
// spring, less far each time it passes.
DosKey Intro::dropTitle() {
    constexpr int kTicks = 10;
    constexpr int kSpeedBits = 12; // below a pixel
    constexpr int kGravity = 780;
    constexpr int kSpring = 7; // times as strong as that
    constexpr int kStillSpeed = 3500;
    constexpr int kLastSteps = 6;
    int above = -195;
    int speed = 0;
    int pull = kGravity;
    int slowing = 7;
    bool isFalling = true;
    int stepsAtRest = 0;
    _display.screen().openWindow();
    while (stepsAtRest < kLastSteps) {
        if (stepsAtRest > 0 || (!isFalling && above == 0 && speed > -kStillSpeed && speed < kStillSpeed)) {
            above = 0;
            stepsAtRest++;
        } else {
            const bool wasAbove = above < 0;
            above += speed >> kSpeedBits;
            speed += pull;
            if (isFalling && above > 0) {
                isFalling = false;
                pull *= -kSpring;
                speed = -speed;
            } else if (!isFalling && (above < 0) != wasAbove) {
                speed /= slowing;
                slowing++;
                pull = -pull;
            }
        }
        _display.startWait(kTicks);
        _display.screen().drawFrom(*_title, {_title->place.x, _title->place.y + above}, Canvas::Way::kCopy);
        if (const DosKey key = _display.waitForKey(); key != doskey::kNone)
            return key;
    }
    return doskey::kNone;
}

// By 0x92c.
DosKey Intro::showKeys() {
    constexpr uint8_t kWhite = 15;
    constexpr int kTicks = 1000;
    Canvas &screen = _display.screen();
    screen.drawInPlace(*_carKeys, Canvas::Way::kCopy);
    screen.drawInPlace(*_trademark, Canvas::Way::kCopy);
    const CentredLine &line = _data.program.texts.joystickKeys;
    screen.drawCentred(_data.program, line.text, line.y, kWhite, 0);
    _display.startWait(kTicks);
    return _display.waitForKey();
}

} // namespace reluva::testdrive

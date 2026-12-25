// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/leaving_car.h"

namespace reluva::testdrive {

// By 0x5e3, and 0xd75 after it. Ended by a key, it leaves the window as it
// is, which hides the maker's ball if the intro comes next.
DosKey driveOff(Display &display, const LeavingCar &leaving, bool isEndedByKey) {
    constexpr int kFaster = 10;
    constexpr int kSpeedUnits = 16; // to a pixel
    constexpr int kFrontBehind = 4; // the front wheel's picture changes every fifth pixel
    constexpr int kFrontPixels = 5;
    Canvas picture(Display::kWidth, Display::kHeight);
    Canvas &screen = display.screen();
    picture.drawInPlace(*leaving.car, Canvas::Way::kCopy);
    size_t windows = 0;
    int distance = 0;
    int speed = 0;
    while (distance < Display::kWidth) {
        const bool isLeaving = windows >= leaving.leavesAfter;
        if (isLeaving) {
            const auto draw = [&](const std::vector<const Shape *> &wheel, int turn) {
                picture.drawInPlace(*wheel[size_t(turn) % wheel.size()], Canvas::Way::kCopy);
            };
            draw(leaving.rearWheel, distance);
            draw(leaving.frontWheel, (distance + kFrontBehind) / kFrontPixels);
            distance += speed / kSpeedUnits;
            speed += kFaster;
        }
        int ticks = leaving.ticksWithout;
        if (windows < leaving.window.size()) {
            picture.drawInPlace(*leaving.window[windows], Canvas::Way::kCopy);
            windows++;
            ticks = windows < leaving.leavesAfter ? leaving.ticksBefore : leaving.ticksAfter;
        }
        display.startWait(ticks);
        screen.setWindow(leaving.part);
        if (leaving.isWiped)
            screen.fill({Display::kWidth - distance, leaving.part.top, Display::kWidth, leaving.part.bottom}, 0);
        screen.copy(picture, {-distance, 0});
        if (!isEndedByKey)
            display.waitOut();
        else if (const DosKey key = display.waitForKey(); key != doskey::kNone)
            return key;
    }
    screen.openWindow();
    return doskey::kNone;
}

} // namespace reluva::testdrive

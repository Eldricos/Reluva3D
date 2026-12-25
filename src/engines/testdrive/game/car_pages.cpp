// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/car_pages.h"

#include "common/random.h"
#include "engines/testdrive/game/shape_finder.h"

#include <string>

namespace reluva::testdrive {

namespace {

constexpr int kCarRows = 88; // the figures are below

} // namespace

Error CarPages::load() {
    constexpr int kTicksForWindow = 30;
    constexpr int kTicks = 6;
    ShapeFinder finder(_data);
    _pages.clear();
    for (const GameData::Car &car : _data.cars) {
        const auto find = [&](const std::string &name) { return finder.find(car.name + "SB.PES", name); };
        const auto findAll = [&](const std::vector<std::string> &names) {
            std::vector<const Shape *> out;
            for (const std::string &name : names)
                out.push_back(find(name));
            return out;
        };
        Page page{find("name"), find("stat"), {}};
        page.car = {.car = find("car"),
                    .frontWheel = findAll(car.page.frontWheel),
                    .rearWheel = findAll(car.page.rearWheel),
                    .window = findAll(car.page.window),
                    .leavesAfter = size_t(car.page.leavesAfter),
                    .ticksBefore = kTicksForWindow,
                    .ticksAfter = kTicksForWindow,
                    .ticksWithout = kTicks,
                    .part = {0, 0, Display::kWidth, kCarRows}};
        page.car.window.resize(size_t(car.page.windowSteps));
        _pages.push_back(page);
    }
    return finder.error();
}

// By 0x98c.
CarPages::Choice CarPages::choose(bool isDemonstration, uint32_t &seed) {
    constexpr int kTicks = 12000;
    constexpr int kTicksAfter = 100;
    size_t car = 0;
    _display.screen().clear();
    show(car, From::kNowhere);
    while (true) {
        _display.startWait(kTicks);
        _display.dropKeys();
        const DosKey key = isDemonstration ? turnPages(car, seed) : _display.waitForKey();
        isDemonstration = false;
        switch (key) {
        case doskey::kNone:
        case doskey::kEnter:
            driveOff(_display, _pages[car].car, false);
            _display.pause(kTicksAfter);
            return {car, key};
        case doskey::kEscape:
        case doskey::kClosed:
            return {car, key};
        case doskey::kUp:
            car = (car + 1) % _pages.size();
            show(car, From::kBelow);
            break;
        case doskey::kDown:
            car = (car + _pages.size() - 1) % _pages.size();
            show(car, From::kAbove);
            break;
        default:
            break;
        }
    }
}

// By 0x9ce.
DosKey CarPages::turnPages(size_t &car, uint32_t &seed) {
    constexpr int kLeast = 5;
    constexpr int kOneIn = 4;
    constexpr int kTicks = 400;
    const int pages = kLeast + random::msvcRand(seed) % kOneIn;
    for (int i = 0; i < pages; ++i) {
        _display.startWait(kTicks);
        if (const DosKey key = _display.waitForKey(); key != doskey::kNone)
            return key;
        car = (car + 1) % _pages.size();
        show(car, From::kBelow);
    }
    return doskey::kNone;
}

// By 0xab2. The figures change once the car is there.
void CarPages::show(size_t car, From from) {
    const Page &page = _pages[car];
    Canvas picture(Display::kWidth, Display::kHeight);
    picture.drawInPlace(*page.car.car, Canvas::Way::kCopy);
    picture.drawInPlace(*page.name, Canvas::Way::kCopy);
    _display.screen().openWindow();
    if (from == From::kNowhere) {
        _display.screen().copy(picture, {});
    } else {
        move(from, nullptr);
        move(from, &picture);
    }
    _display.screen().drawInPlace(*page.figures, Canvas::Way::kCopy);
}

// By 0x91cf, a row a tick. Without a picture to bring in, the row it would
// go in stays as it is.
void CarPages::move(From from, const Canvas *in) {
    Canvas &screen = _display.screen();
    for (int row = 0; row < kCarRows; ++row) {
        const int last = kCarRows - 1;
        _display.startWait(1);
        if (from == From::kBelow)
            screen.moveUp(0, kCarRows);
        else
            screen.moveDown(0, kCarRows);
        if (in)
            screen.copyRow(*in, from == From::kBelow ? row : last - row, from == From::kBelow ? last : 0);
        _display.waitOut();
    }
}

} // namespace reluva::testdrive

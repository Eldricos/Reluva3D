// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part2/dream.h"

#include "common/random.h"
#include "engines/paganitzu/ui/boxes.h"

#include <algorithm>
#include <utility>

namespace reluva::paganitzu::part2 {

namespace {

/** The numbers of the scene's own tiles. */
namespace tile {
constexpr int kAl = 0;
constexpr int kAlLeft = 2;
constexpr int kAlFalls = 4; // three, and then the last of it
constexpr int kAlLies = 7;
constexpr int kHatFalls = 8; // four
constexpr int kHatHeld = 10;
constexpr int kHat = 11;
constexpr int kPost = 12;
constexpr int kSign = 13;    // two, side by side
constexpr int kVisitor = 15; // two each, from here on
constexpr int kVisitorGoesRight = 17;
constexpr int kHatBrought = 19;
constexpr int kHatTaken = 21;
constexpr int kVisitorSpeaks = 23;
constexpr int kFloor = 99;
} // namespace tile

constexpr int kHalfTicks = 2;

// Where Al slips to, and his hat; and where the visitor comes to beside it, and at last stands.
constexpr int kAlsCell = 120;
constexpr int kHatCell = 121;
constexpr int kVisitorCell = 122;
constexpr int kLedgeCell = 102; // over the way it comes down
constexpr int kSignCell = 118;  // once it's up
constexpr int kLastBoxCell = 64;

constexpr int kSignWidth = 2 * kCellSize;
constexpr int kSignSteps = kCellSize;

Point signAt() {
    const Point at = Painter::placeOf(kSignCell);
    return {at.x - 3, at.y};
}

} // namespace

Dream::End Dream::play(const std::function<void()> &closeBox) {
    _end = End::kWoken;
    if (alSlips() && signRises() && visitorComes() && visitorTakesHat() && signSinks())
        tell(closeBox);
    return _end;
}

void Dream::draw(int number, Point at) {
    _painter.picture(_painter.art().dreamTiles, size_t(number), at);
}

void Dream::drawTop(int number, Point at, int rows) {
    const auto &tiles = _painter.art().dreamTiles;
    if (size_t(number) < tiles.size())
        _painter.part(tiles[size_t(number)], {0, 0, kCellSize, rows}, at);
}

// The original writes the height into the picture before it draws it (0x1de6, 0x1ea6).
void Dream::drawSign(int out) {
    const int y = signAt().y + kSignSteps - out;
    const int rows = std::min(out, kSignSteps);
    const int left = signAt().x;
    drawTop(tile::kSign, {left, y}, rows);
    drawTop(tile::kSign + 1, {left + kCellSize, y}, rows);
    if (out > kSignSteps) {
        _painter.fill({left, y + kCellSize, left + kSignWidth, y + kCellSize + 1}, ega::kBlack);
        drawTop(tile::kPost, {left + 8, y + kCellSize}, out - kSignSteps);
    }
}

void Dream::toggle(int firstTile, Point at) {
    _second = !_second;
    draw(firstTile + (_second ? 1 : 0), at);
}

bool Dream::wait(int ticks) {
    const uint64_t until = _start + uint64_t(ticks);
    while (!_console.isLeaving() && _console.tick() < until)
        if (_console.waitOnForKey(int(until - _console.tick())) == Console::Answer::kBack) {
            _end = End::kSkipped;
            return false;
        }
    return !_console.isLeaving();
}

bool Dream::half() {
    _start = _console.tick();
    if (_half())
        return true;
    _end = End::kInterrupted;
    return false;
}

// 0x1c0a
bool Dream::alSlips() {
    const Point hat = Painter::placeOf(kHatCell);
    const Point al = Painter::placeOf(kAlsCell);
    draw(tile::kAlLeft, hat);
    _console.delay(2);
    draw(tile::kFloor, hat);
    for (int i = 0; i < 3; ++i) {
        _start = _console.tick();
        draw(tile::kAlFalls + i, {hat.x - 10 - 2 * i, al.y});
        if (!wait(1))
            return false;
    }
    _console.delay(4);
    for (int i = 0; i < 4; ++i) {
        draw(tile::kHatFalls + i, hat);
        if (i == 0)
            _console.play(SoundEffect::kStop);
        draw(tile::kAlLies, al);
        _console.delay(2);
    }
    return true;
}

// Out of the floor, and then its post after it (0x1dc2, 0x1e92).
bool Dream::signRises() {
    for (int i = 1; i <= 2 * kSignSteps; ++i) {
        if (!half())
            return false;
        drawSign(i);
        if (!wait(kHalfTicks))
            return false;
    }
    return true;
}

// Down from the top, a step to the left, down again, and to the hat (0x1fc6 to 0x236e).
bool Dream::visitorComes() {
    constexpr int kStep = 3;
    constexpr int kFirstX = 261;
    const Point ledge = Painter::placeOf(kLedgeCell);
    const Point last = Painter::placeOf(kLastCell);
    _second = false;
    for (int y = 0; y <= ledge.y; y += kStep) {
        if (!half())
            return false;
        toggle(tile::kVisitor, {kFirstX, y});
        _painter.fill({kFirstX, y - kStep, kFirstX + kCellSize, y}, ega::kBlack);
        if (!wait(kHalfTicks))
            return false;
    }
    if (!walk(kFirstX, last.x, -kStep, tile::kVisitor, ledge.y))
        return false;
    for (int y = ledge.y + 1; y <= last.y; y += kStep) {
        if (!half())
            return false;
        toggle(tile::kVisitor, {last.x, y});
        if (y > ledge.y + 1)
            _painter.fill({last.x, y - kStep, last.x + kCellSize + 1, y}, ega::kBlack);
        if (!wait(kHalfTicks))
            return false;
    }
    return walk(last.x, Painter::placeOf(kVisitorCell).x, -kStep, tile::kVisitor, last.y);
}

bool Dream::walk(int from, int to, int step, int firstTile, int y) {
    for (int x = from; step > 0 ? x <= to : x >= to; x += step) {
        if (!half())
            return false;
        toggle(firstTile, {x, y});
        if (!wait(kHalfTicks))
            return false;
    }
    return true;
}

// 0x2384
bool Dream::visitorTakesHat() {
    constexpr int kUp = 10;
    constexpr int kStep = 2;
    const Point hat = Painter::placeOf(kHatCell);
    const Point visitor = Painter::placeOf(kVisitorCell);
    for (int i = 1; i < kUp; ++i) {
        _start = _console.tick();
        draw(tile::kHatHeld, {hat.x, hat.y - i});
        _painter.fill({hat.x, hat.y - i + kCellSize, hat.x + kCellSize, hat.y - i + kCellSize + 1}, ega::kBlack);
        if (!_half()) {
            _end = End::kInterrupted;
            return false;
        }
        if (!wait(1))
            return false;
    }
    draw(tile::kHat, {hat.x, hat.y - kUp});
    _console.delay(1);
    draw(tile::kHatBrought, visitor);
    draw(tile::kFloor, {hat.x, hat.y - kUp / 2});
    for (int i = 0; i < 2; ++i) {
        const int away = Painter::placeOf(kVisitorCell + 1).x + 7;
        if (!walk(visitor.x, away, kStep, tile::kHatTaken, visitor.y) ||
            !walk(away, visitor.x, -kStep, tile::kHatBrought, visitor.y))
            return false;
    }
    draw(tile::kVisitor, visitor);
    draw(tile::kHat, {hat.x, hat.y - kUp});
    _console.delay(1);
    draw(tile::kHatHeld, {hat.x, hat.y - kUp / 2});
    _console.delay(1);
    draw(tile::kHat, hat);
    return true;
}

// 0x2778, 0x28a2
bool Dream::signSinks() {
    const Point up = signAt();
    for (int i = 2 * kSignSteps; i > 0; --i) {
        if (!half())
            return false;
        drawSign(i);
        const int y = up.y + kSignSteps - i;
        _painter.fill({up.x, y, up.x + kSignWidth, y + 1}, ega::kBlack);
        if (!wait(kHalfTicks))
            return false;
    }
    draw(tile::kFloor, Painter::placeOf(kHatCell));
    draw(tile::kAlLeft, Painter::placeOf(kAlsCell));
    return true;
}

// 0x29eb
bool Dream::tell(const std::function<void()> &closeBox) {
    constexpr int kStep = 5;
    constexpr int kSeconds = 10;
    constexpr int kLastSeconds = 4;
    const Rect box = Painter::areaOf(1, kLastBoxCell);
    const Point last = Painter::placeOf(kLastCell);
    const ProgramTexts &texts = _painter.art().program;
    openBox(_painter, _console, box);
    _painter.text(texts.text(ProgramText::kDreamt));
    for (int x = Painter::placeOf(kVisitorCell).x; x <= last.x; x += kStep) {
        _start = _console.tick();
        toggle(tile::kVisitorGoesRight, {x, last.y});
        _painter.fill({x - kStep, last.y, x, last.y + kCellSize}, ega::kBlack);
        if (!wait(kHalfTicks))
            return false;
    }
    draw(tile::kVisitor, last);
    for (const auto &[text, seconds] : {std::pair(ProgramText::kDreamt, kSeconds),
                                        {ProgramText::kDreamtOf, kSeconds},
                                        {ProgramText::kOnlyADream, kSeconds},
                                        {ProgramText::kAwake, kLastSeconds}}) {
        _painter.text(texts.text(text));
        if (!playAbout(seconds))
            return false;
        openBox(_painter, _console, box);
    }
    closeBox();
    draw(tile::kAl, Painter::placeOf(kAlsCell));
    lookAround();
    lookAround();
    leap();
    return true;
}

// 0x302e
bool Dream::playAbout(int seconds) {
    constexpr int kTicksIn1000Seconds = 18207;
    const uint64_t until = _console.tick() + uint64_t(seconds * kTicksIn1000Seconds / 1000 + 1);
    while (_console.tick() < until) {
        if (random::below(_random, 2))
            leap();
        else
            lookAround();
        _start = _console.tick();
        if (!wait(kHalfTicks))
            return false;
    }
    return true;
}

// 0x3108
void Dream::leap() {
    constexpr int kFastest = 4; // pixels a tick
    const Point ground = Painter::placeOf(kLastCell);
    const int top = Painter::placeOf(kLedgeCell).y;
    int y = ground.y;
    for (int speed = kFastest; speed >= 0; --speed) {
        y -= speed;
        draw(tile::kVisitor + 1, {ground.x, y});
        _painter.fill({ground.x, y + kCellSize, ground.x + kCellSize, ground.y + kCellSize}, ega::kBlack);
        _console.delay(1);
    }
    for (int speed = 0; speed <= kFastest; ++speed) {
        y += speed;
        draw(tile::kVisitor + 1, {ground.x, y});
        _painter.fill({ground.x, top, ground.x + kCellSize, y}, ega::kBlack);
        _console.delay(1);
    }
    draw(tile::kVisitor, ground);
}

// 0x3274
void Dream::lookAround() {
    constexpr int kTimes = 5;
    for (int i = 0; i < kTimes; ++i)
        for (const int number : {tile::kVisitorSpeaks, tile::kVisitorSpeaks + 1}) {
            draw(number, Painter::placeOf(kLastCell));
            _console.delay(1);
        }
}

} // namespace reluva::paganitzu::part2

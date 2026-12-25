// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/stage.h"

#include "common/random.h"
#include "engines/paganitzu/game/rules.h"
#include "engines/paganitzu/ui/boxes.h"

#include <algorithm>
#include <array>

namespace reluva::paganitzu {

namespace {

// Hints open over the top of the room, and one over its middle (0x0ccc, 0x1ee2).
constexpr int kHintFirst = 2;
constexpr int kHintLast = 31;
constexpr int kMiddleFirst = 50;
constexpr int kMiddleLast = 79;

// How long a message stays when no key is pressed, in ticks of 1/18.2 second: 20, 16 and 15 seconds.
constexpr int kHintTicks = 365;
constexpr int kDoorTicks = 292;
constexpr int kHairTicks = 274;

// The kPauseMs below are for what the original does as fast as the PC manages: as on DOSBox at 8,000 cycles
// (docs/engines/paganitzu/systems/game-loop.md#in-reluva).

constexpr int kPointsDigits = 5;
constexpr Point kPointsAt(192, 80);

constexpr int kPart = 1;

bool isFlowing(int what) {
    return (what >= thing::kFirstWater && what <= thing::kLastWater) ||
           (what >= thing::kFirstPipeEnd && what <= thing::kLastPipeEnd);
}

} // namespace

Stage::Stage(Painter &painter, Console &console, const State &state, uint32_t seed)
    : _painter(painter), _console(console), _state(state), _random(seed) {
}

void Stage::stateLoaded() {
    _look = {};
    _sparkles.clear();
}

void Stage::openPanel() {
    draw::fill(_painter.screen(), ega::kBlack);
    openBox(_painter, _console, {1, 0, 51, 192});
    _painter.panel();
    _painter.numbers(_state);
}

void Stage::redraw() {
    _painter.numbers(_state);
    _painter.room(_state, _look);
}

void Stage::endPass() {
    constexpr int kArrowRoom = 1;
    constexpr int kLitSteps = 4; // of the creatures' 6
    if (_state.roomNumber != kArrowRoom || _state.cell(_state.exit) != thing::kOpenDoor ||
        _state.cell(_state.exit + kStepUp) != thing::kFloor)
        return;
    _painter.arrowDown({172, 171}, _creatureStep < kLitSteps ? ega::kYellow : ega::kBlack);
}

void Stage::roomVanishes() {
    constexpr int kAtOnce = 4;
    constexpr int kPauseMs = 6;
    stateLoaded();
    _appeared = 0;
    const Room &order = _painter.art().rooms.drawOrder();
    int count = 0;
    for (auto cell = order.rbegin(); cell != order.rend(); ++cell) {
        _painter.tile(tile::kGlow, *cell + 1);
        if (++count % kAtOnce == 0)
            _console.pause(kPauseMs);
    }
}

void Stage::cellAppears(int cell) {
    constexpr int kAtOnce = 4;
    constexpr int kPauseMs = 12;
    _painter.cell(_state, cell);
    if (++_appeared % kAtOnce == 0)
        _console.pause(kPauseMs);
}

void Stage::roomWarmsUp() {
    sparkle(true);
    _console.delay(2);
}

void Stage::alAppears() {
    puff(_state.al);
    alStands(_state.al);
}

// 0x3e76
void Stage::sparkle(bool another) {
    constexpr std::array<int, 8> kTiles{
        tile::kFirstSparkle,     tile::kFirstSparkle + 1, tile::kFirstSparkle + 2, tile::kFirstSparkle + 3,
        tile::kFirstSparkle + 4, tile::kFirstSparkle + 5, tile::kFirstSparkle + 4, tile::kGem};
    if (another && _state.gemCount > 0) {
        const int cell = _state.gems.at(size_t(random::below(_random, _state.gemCount)));
        if (std::ranges::none_of(_sparkles, [&](const Sparkle &s) { return s.cell == cell; }))
            _sparkles.push_back({cell});
    }
    for (Sparkle &gem : _sparkles) {
        if (_state.cell(gem.cell) != thing::kGem)
            gem.step = int(kTiles.size());
        else
            _painter.tile(kTiles.at(size_t(gem.step++)), gem.cell);
    }
    std::erase_if(_sparkles, [&](const Sparkle &s) { return size_t(s.step) >= kTiles.size(); });
}

// 0x418b
void Stage::waterFlows(int first, int second) {
    for (const int cell : {first, second})
        if (const int what = _state.cell(cell); isFlowing(what))
            _painter.tile(*tileOf(kPart, what) + int(_secondWaterTile), cell);
    _secondWaterTile = !_secondWaterTile;
}

void Stage::alStands(int cell) {
    _painter.tile((_state.hair == Hair::kBald ? tile::kBaldAl : tile::kAl) + (_state.looksRight ? 0 : 2), cell);
}

void Stage::alSetsOff(int from) {
    _painter.tile(tile::kFloor, from);
    _console.play(SoundEffect::kStep);
    _look.halfWay = true;
    if (_state.al != from)
        _painter.al(_state, _look);
}

void Stage::alArrives() {
    _painter.clearHalfWay(_state, _state.al, _state.step);
    _look.halfWay = false;
    alStands(_state.al);
}

void Stage::crumble(int firstTile, int count) {
    constexpr int kTicks = 2;
    for (int i = 0; i < count; ++i) {
        _console.delay(kTicks);
        _painter.tile(firstTile + i, _state.al);
    }
}

void Stage::lieDead() {
    sparkle(false);
    if (!_look.turnedToStone)
        return;
    // Smoke rises from what's left, each new pixel of it a little to one side of the last (0x2691, 0x28e9).
    constexpr int kSmokeLeft = 7;
    constexpr int kSmokeRight = 9;
    constexpr int kSmokeDown = 10;
    Surface &screen = _painter.screen();
    const Point at = Painter::placeOf(_state.al);
    std::fill_n(draw::at(screen, at.x + kSmokeLeft, at.y + kSmokeDown), kSmokeRight - kSmokeLeft + 1, ega::kBlack);
    *draw::at(screen, at.x + _smokeAt, at.y + kSmokeDown) = ega::kGray;
    for (int y = at.y; y < at.y + kSmokeDown; ++y)
        std::copy_n(draw::at(screen, at.x, y + 1), kCellSize, draw::at(screen, at.x, y));
    if (_smokeAt + _smokeStep < kSmokeLeft || _smokeAt + _smokeStep > kSmokeRight)
        _smokeStep = -_smokeStep;
    else
        _smokeAt += _smokeStep;
}

// 0986:1eb6
void Stage::puff(int cell) {
    _console.play(SoundEffect::kPush);
    for (int number = tile::kFirstPuff; number <= tile::kLastPuff; ++number) {
        _painter.tile(number, cell);
        _console.delay(1);
    }
    _painter.tile(tile::kFloor, cell);
}

void Stage::wallBreaks(int cell) {
    _painter.tile(tile::kWallCrumbles, cell);
    _console.delay(1);
    _painter.tile(tile::kWallCrumbles + 1, cell);
    _console.play(SoundEffect::kBreak);
    _console.delay(1);
    _painter.cell(_state, cell);
}

void Stage::boulderMoves(int /*from*/, int to) {
    if (!_state.dark) { // 1.01 shows it all the same; 1.02 doesn't
        _painter.halfWay(tile::kFloor, to, _state.step);
        _painter.tile(tile::kBoulder, to);
    }
    _console.play(SoundEffect::kPush);
}

void Stage::boulderSinks(int from, int to) {
    _painter.tile(tile::kFloor, from);
    _painter.tile(tile::kSunkBoulder, to);
    _console.play(SoundEffect::kSplash);
    _console.delay(1);
    _painter.cell(_state, to);
}

void Stage::doorOpens() {
    _painter.tile(tile::kDoor, _state.exit);
    _painter.invert(Painter::areaOf(_state.exit, _state.exit));
    _console.play(SoundEffect::kDoorOpens);
    _console.delay(1);
    _painter.tile(tile::kDoor, _state.exit);
}

void Stage::padMovesAl(int from) {
    puff(from);
    puff(_state.al);
    _painter.tile((_state.hair == Hair::kBald ? tile::kBaldAl : tile::kAl) + 2, _state.al);
}

void Stage::wigFlies(int cell) {
    constexpr int kTiles = 4;
    _painter.tile(tile::kBaldAl, _state.al);
    for (int i = 0; i < kTiles; ++i) {
        _painter.tile(tile::kFlyingWig + i, cell);
        if (i + 1 < kTiles)
            _console.delay(1);
    }
    _console.play(SoundEffect::kThud);
}

void Stage::alLooksBack() {
    _console.delay(1);
    _painter.tile(tile::kBaldAl + 2, _state.al);
}

void Stage::alLeaves() {
    puff(_state.exit);
    _painter.tile(tile::kFloor, _state.al);
    alStands(_state.exit);
}

// 0x6fc3
void Stage::pointsWon(int points) {
    constexpr int kFirstCell = 69;
    constexpr int kLastCell = 108;
    constexpr int kFlashTicks = 28; // a second and a half
    const Point topLeft = Painter::placeOf(kFirstCell);
    const Point end = Painter::placeOf(kLastCell);
    openBox(_painter, _console, {topLeft.x + 10, topLeft.y + 10, end.x + 6, end.y + 6});
    _painter.number(points, kPointsDigits, kPointsAt);
    for (int i = 0; i < kFlashTicks; ++i) {
        _painter.text(_painter.art().program.text(ProgramText::kBonusPoints), i % 2 ? ega::kRed : ega::kYellow);
        _console.delay(1);
    }
}

void Stage::pointsLeft(int points) {
    constexpr int kPauseMs = 6;
    _painter.number(points, kPointsDigits, kPointsAt);
    _console.play(SoundEffect::kCount);
    _console.pause(kPauseMs);
}

void Stage::pointsCounted() {
    _console.delay(2);
}

// 0x632a
void Stage::lifeWon() {
    constexpr Rect kPicture(6, 79, 22, 95);
    _painter.invert(kPicture);
    _console.play(SoundEffect::kFanfare);
    _painter.numbers(_state);
    _console.delay(1);
    _painter.invert(kPicture);
}

void Stage::creaturesTurn() {
    constexpr int kSteps = 6;
    _creatureStep = (_creatureStep + 1) % kSteps;
}

void Stage::spiderSetsOff(const Creature &spider, int from) {
    if (_state.cell(from) == thing::kFloor)
        _painter.tile(tile::kFloor, from);
    if (!_state.dark)
        _painter.halfWay(tile::kSpiderHalfWay, spider.cell, spider.way);
}

void Stage::spiderArrives(const Creature &spider) {
    _painter.clearHalfWay(_state, spider.cell, spider.way);
    _painter.cell(_state, spider.cell);
}

void Stage::gemAppears(int cell) {
    puff(cell);
    _painter.tile(tile::kGem, cell);
}

void Stage::snakeSways(int cell, bool looksRight) {
    constexpr std::array<int, 6> kTiles{0, 1, 2, 3, 2, 1};
    _painter.tile((looksRight ? tile::kSnakeRight : tile::kSnakeLeft) + kTiles.at(size_t(_creatureStep)), cell);
}

// 0x5dc2
void Stage::snakeSpits(int cell, bool looksRight) {
    const int step = looksRight ? kStepRight : kStepLeft;
    _painter.tile(tile::kAl, _state.al);
    for (int shot = cell + step; shot != _state.al; shot += step) {
        _painter.tile(tile::kShot, shot);
        _console.delay(1);
        _painter.tile(tile::kFloor, shot);
    }
}

void Stage::spearRises(int cell) {
    _painter.tile(tile::kSpearPoint, cell);
    _painter.tile(tile::kFloor, cell + kStepDown);
    _painter.shaft(cell + kStepDown, 0, kCellSize - 1);
}

void Stage::bleed(int left, int width, int top, int rows, int drops) {
    for (int y = top; y < top + rows; ++y)
        for (int i = 0; i < drops; ++i) {
            const int x = left + int(random::below(_random, width));
            if (y >= 0 && x >= 0 && x < _painter.screen().w)
                *draw::at(_painter.screen(), x, y) = ega::kRed;
        }
}

// 0x55ab
void Stage::spearLiftsAl(int from) {
    constexpr int kPauseMs = 7;
    const Point at = Painter::placeOf(from);
    if (rowOf(from) + 1 < kRoomRows)
        _painter.tile(tile::kFloor, from + kStepDown);
    _painter.tile(tile::kAlStruck, from);
    _painter.shaft(from, 10, 2 * kCellSize - 1);
    bleed(at.x - 2, 20, at.y, 10, 4);
    _console.pause(kPauseMs);
}

void Stage::turnToStone() {
    constexpr int kBurns = 20;
    constexpr int kSecond = 19; // in ticks
    _painter.tile(tile::kAlStruck, _state.al);
    _console.delay(1);
    for (int i = 0; i < kBurns; ++i)
        for (const int number : {tile::kBurning + 1, tile::kBurning}) {
            _painter.tile(number, _state.al);
            _console.play(SoundEffect::kDying);
        }
    _painter.tile(tile::kStone, _state.al);
    _console.delay(kSecond);
    crumble(tile::kStoneCrumbles, 4);
    _console.play(SoundEffect::kThud);
    _console.delay(1);
    _look.turnedToStone = true;
    _smokeAt = 7;
    _smokeStep = 1;
}

void Stage::alDies(Death death) {
    constexpr int kTurns = 25;
    _look = {};
    switch (death) {
    case Death::kSpider:
        for (int i = 0; i < kTurns; ++i)
            for (const int number : {tile::kAl + 1, tile::kAl + 3}) {
                _painter.tile(number, _state.al);
                _console.play(SoundEffect::kDying);
            }
        _painter.tile(tile::kAlStruck, _state.al);
        _console.delay(2);
        crumble(tile::kAlCrumbles, 6);
        _console.play(SoundEffect::kThud);
        break;
    case Death::kSnake:
        turnToStone();
        break;
    case Death::kSpear: {
        const Point at = Painter::placeOf(_state.al);
        _console.play(SoundEffect::kStop);
        bleed(at.x - 10, 40, at.y - 2, 2, 15);
        break;
    }
    case Death::kWall:
        break;
    }
}

// 0x1faf
void Stage::pipeBreaks() {
    constexpr int kAtOnce = 8;
    constexpr int kPauseMs = 1;
    const Rect along = Painter::areaOf(147, 154);
    const Rect up = Painter::areaOf(99, 131);
    Surface &screen = _painter.screen();
    _painter.tile(tile::kBrokenPipe, 155);
    // It empties away from the break: first every other pixel, then all of them.
    for (const bool all : {false, true}) {
        const auto drain = [&](int x, int y) {
            if (all || (x + y) % 2)
                *draw::at(screen, x, y) = ega::kBlack;
        };
        for (int x = along.right - 1; x >= along.left; --x) {
            for (int y = along.top; y < along.bottom; ++y)
                drain(x, y);
            if (x % kAtOnce == 0)
                _console.pause(kPauseMs);
        }
        for (int y = up.bottom - 1; y >= up.top; --y) {
            for (int x = up.left; x < up.right; ++x)
                drain(x, y);
            if (y % kAtOnce == 0)
                _console.pause(kPauseMs);
        }
    }
    _console.play(SoundEffect::kSplash);
}

// Each step leaves a black column behind, or `dragged` more to be drawn over by the next.
void Stage::slideRight(Rect wall, int steps, int right, int dragged) {
    Surface &screen = _painter.screen();
    Surface moved;
    draw::create(moved, wall.width(), wall.height());
    draw::blit(moved, screen, -wall.left, -wall.top);
    for (int i = 1; i <= steps; ++i) {
        const int behind = wall.left + i - 1 - dragged;
        for (int y = wall.top; y < wall.bottom; ++y) {
            if (behind >= wall.left)
                *draw::at(screen, behind, y) = ega::kBlack;
            for (int x = wall.left + i; x < std::min(wall.right + i, right); ++x)
                *draw::at(screen, x, y) = *draw::at(moved, x - wall.left - i, y - wall.top);
        }
        _console.play(SoundEffect::kSlide);
        _console.delay(1);
    }
    _console.play(SoundEffect::kStop);
}

// 0x15f4
void Stage::wallCrushesAl() {
    _painter.clearHalfWay(_state, _state.al, _state.step);
    _look.halfWay = false;
    _painter.tile(tile::kAl, _state.al);
    const Rect wall = Painter::areaOf(_state.al - 2, _state.al - 1);
    slideRight(wall, kCellSize, wall.right + kCellSize);
}

// 0x18c5
void Stage::wallsOpen() {
    const int right = kRoomLeft + kRoomColumns * kCellSize;
    for (const int first : {67, 70, 73, 76})
        slideRight(Painter::areaOf(first, first + 1), kCellSize - 1, right);
    // The fifth drags its first column along twice, and loses both at the end.
    const Rect fifth = Painter::areaOf(79, 80);
    slideRight(fifth, kCellSize, right, 1);
    const int end = fifth.left + kCellSize;
    _painter.fill({end - 1, fifth.top, end + 1, fifth.bottom}, ega::kBlack);

    // The last goes down, into the wall below.
    const Rect cell = Painter::areaOf(26, 26);
    Surface &screen = _painter.screen();
    const Surface wall = _painter.art().tiles.at(size_t(*tileOf(kPart, _state.cell(26))));
    for (int i = 1; i <= kCellSize; ++i) {
        _console.play(SoundEffect::kSlide);
        for (int y = cell.top + i; y < cell.bottom; ++y)
            std::copy_n(draw::at(wall, 0, y - cell.top - i), kCellSize, draw::at(screen, cell.left, y));
        std::fill_n(draw::at(screen, cell.left, cell.top + i - 1), kCellSize, ega::kBlack);
        _console.delay(1);
    }
}

void Stage::openMessage(int first, int last) {
    _boxFirst = first;
    _boxLast = last;
    _console.controls().setInBox(true);
    openBox(_painter, _console, Painter::areaOf(first, last));
}

void Stage::message(int number) {
    openMessage(kHintFirst, kHintLast);
    _painter.message(number);
    _console.waitForKey(kHintTicks);
}

void Stage::messageInMiddle(int number) {
    openMessage(kMiddleFirst, kMiddleLast);
    _painter.message(number);
    _console.waitForKey(kHintTicks);
}

void Stage::message(ProgramText text) {
    openMessage(kHintFirst, kHintLast);
    _painter.text(_painter.art().program.text(text));
    _console.waitForKey(text == ProgramText::kDoorShut    ? kDoorTicks
                        : text == ProgramText::kHairGrows ? kHairTicks
                                                          : kHintTicks);
}

void Stage::messagesEnd() {
    _console.controls().setInBox(false);
    _painter.cells(_state, _boxFirst, _boxLast);
    if (_state.al >= _boxFirst && _state.al <= _boxLast)
        _painter.al(_state, _look);
}

// 0x6c60
void Stage::inscriptionFound(int number) {
    constexpr int kHeading = 93;
    constexpr Rect kStoneArea(87, 3, 279, 131);
    _console.controls().setInBox(true);
    openBox(_painter, _console, Painter::areaOf(1, kCells));
    _painter.columns(_painter.art().inscriptionTiles, 0, kStoneArea);
    _painter.message(kHeading);
    _painter.message(number);
}

void Stage::inscriptionRead() {
    _console.waitForKey();
    _console.controls().setInBox(false);
}

} // namespace reluva::paganitzu

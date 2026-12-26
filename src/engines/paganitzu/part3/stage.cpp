// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part3/stage.h"

#include "audio/pc_speaker.h"
#include "common/random.h"
#include "engines/paganitzu/part3/warble.h"
#include "engines/paganitzu/render/basic_draw.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace reluva::paganitzu::part3 {

namespace {

/** The numbers of the room tiles that a room's cells alone don't call for. */
namespace tile {
constexpr int kShooter = 4; // five
constexpr int kRunner = 9;  // a worm or a devil four ways, half way and then whole
constexpr int kTail = 17;   // likewise
constexpr int kGem = 25;
constexpr int kBoulder = 49;
constexpr int kDevil = 50; // two
constexpr int kLight = 52; // of a statue's ball
constexpr int kFaintBlock = 53;
constexpr int kBlueStatue = 57;
constexpr int kStruckRight = 76;
constexpr int kStruckLeft = 77;
constexpr int kFirstVanishing = 78;
constexpr int kLastVanishing = 82;
constexpr int kHalfBlock = 83;
constexpr int kGlow = 85;
constexpr int kDoor = 94; // two
constexpr int kShotUp = 94;
constexpr int kShotAcross = 95;
constexpr int kFloor = 99;
} // namespace tile

constexpr std::array<int, 7> kSparkle{27, 28, 29, 28, 27, 26, tile::kGem};

constexpr PartLook kLook{.part = 3,
                         .panel = {.left = 0, .message = 213, .color = {ega::kCyan, cga::kRed}, .key = tile::kGem},
                         .gem = thing::kGem,
                         .floor = tile::kFloor,
                         .door = tile::kDoor,
                         .glow = tile::kGlow,
                         .boulder = tile::kBoulder,
                         .sunkBoulder = tile::kFloor,
                         .sparkle = kSparkle,
                         .flows = 1,
                         .flowsInBothHalves = true,
                         .flowsWhenDead = false};

constexpr int kMarginLeft = 309; // beside the room, where the ball Al carries is shown

/** A box for one of the game's messages: the cells it's over, and the statue that speaks it, if one does. */
struct Box {
    int message;
    int first;
    int last;
    int seconds; ///< Till it's gone if no key is pressed.
    int speaker = 0;
    int tile = 0; ///< Its two pictures.
    int otherTile = 0;
};
constexpr std::array<Box, 13> kBoxes{{{251, 2, 31, 20},
                                      {254, 25, 176, 30, 88, 93, 96},
                                      {268, 25, 176, 30, 88, 93, 96},
                                      {285, 4, 77, 20, 89, 98, 97},
                                      {290, 4, 77, 20, 89, 98, 97},
                                      {295, 1, 32, 20},
                                      {297, 99, 176, 35, 162, 57, 55},
                                      {305, 129, 192, 35, -1, 97, 98},
                                      {311, 2, 31, 20},
                                      {314, 2, 31, 20},
                                      {317, 2, 31, 25, 100, 98, 97},
                                      {319, 1, 32, 20},
                                      {321, 3, 30, 15}}};

/** The first of a creature's two tiles for its way. */
int facing(int tiles, int way) {
    const int place = way == kStepUp ? 0 : way == kStepLeft ? 1 : way == kStepDown ? 2 : 3;
    return tiles + place * 2;
}

/** The way out's picture for what its cell holds (0x8d36). */
int doorTile(int what) {
    constexpr std::array kTiles{78, 79, 80, 81, 82, 81, 80, 79, 78, tile::kDoor, tile::kDoor + 1};
    return kTiles.at(size_t(what - thing::kFirstOpenDoor));
}

} // namespace

Stage::Stage(Painter &painter, Console &console, const State &state, uint32_t seed)
    : PartStage(painter, console, state, kLook, seed), _painter(painter), _console(console), _state(state) {
}

void Stage::stateLoaded() {
    PartStage::stateLoaded();
    _glint = 0;
    _painter.showOtherTiles(_state.world == World::kOther);
}

void Stage::drawNumbers() {
    PartStage::drawNumbers();
    drawBall();
}

void Stage::drawBall() {
    Surface &screen = _painter.screen();
    _painter.fill({kMarginLeft, 0, screen.w, screen.h}, ega::kBlack);
    if (!_state.hasRedBall && !_state.hasBlueBall)
        return;
    const auto drawing = _state.hasRedBall ? ProgramText::kRedBallDrawing : ProgramText::kBlueBallDrawing;
    for (const MessageLine &line : _painter.art().program.text(drawing))
        basicDraw(screen, line.text, {}, _painter.art().display);
}

void Stage::drawCell(int cell) {
    if (const int what = _state.cell(cell); thing::isOpenDoor(what))
        _painter.tile(doorTile(what), cell);
    else
        PartStage::drawCell(cell);
}

void Stage::drawAl() {
    if (_state.isDevil() && !_state.dead)
        _painter.tile(tile::kDevil + (_state.curse == Curse::kStruck ? 0 : 1), _state.al);
    else
        PartStage::drawAl();
}

int Stage::remainsTile() const {
    return tile::kFloor;
}

// The two worlds' rooms appear over one another, and so does room 20's second half (0x0618).
bool Stage::vanishes() const {
    constexpr int kSecondHalf = 100;
    return _state.world != World::kOther && _state.world != World::kBack && _state.event != kSecondHalf;
}

ProgramText Stage::pointsTitle() const {
    return _state.world == World::kWon ? ProgramText::kWarpBonus : ProgramText::kBonusPoints;
}

void Stage::sparkle(bool another) {
    PartStage::sparkle(another);
    if (!another && _glint) {
        drawCell(_glint);
        _glint = 0;
    }
}

// 0x6930
void Stage::linger(bool second) {
    if (!second || !_state.statueCount || _state.world != World::kOrdinary)
        return;
    const int cell = _state.statues.at(size_t(random::below(generator(), uint32_t(_state.statueCount))));
    const int what = _state.cell(cell);
    const bool hasBall =
        (what >= thing::kDoor && what <= thing::kLastOneWay) || what == thing::kLooseRed || what == thing::kLooseBlue;
    if (cell == _state.al || !hasBall)
        return;
    _glint = cell;
    _painter.tile(tile::kLight, cell, Put::kOr);
}

// 0x8a7a
void Stage::alAppears() {
    for (int number = tile::kLastVanishing; number >= tile::kFirstVanishing; --number) {
        _painter.tile(number, _state.al);
        _console.delay(1);
    }
    _painter.tile(tile::kStruckRight, _state.al);
    _console.delay(1);
    _console.play(SoundEffect::kThud);
    alStands(_state.al);
}

void Stage::alVanishes(int cell) {
    if (_state.dead)
        return;
    _console.play(SoundEffect::kThud);
    for (int number = tile::kFirstVanishing; number <= tile::kLastVanishing; ++number) {
        _painter.tile(number, cell);
        _console.delay(1);
    }
    _painter.tile(tile::kFloor, cell);
}

// 0x490f
void Stage::alLeaves() {
    _painter.tile(tile::kFloor, _state.al);
    _console.play(SoundEffect::kStep);
    alStands(_state.exit);
}

// 0x2b10
void Stage::alDies() {
    constexpr int kFlashes = 7;
    for (int i = 0; i < kFlashes; ++i) {
        _painter.tile(_state.looksRight ? tile::kStruckRight : tile::kStruckLeft, _state.al);
        _console.delay(1);
        _console.play(SoundEffect::kThud);
        alStands(_state.al);
        _console.delay(1);
        _console.play(SoundEffect::kThud);
    }
    _console.play(SoundEffect::kThud);
    for (int number = tile::kFirstVanishing; number <= tile::kLastVanishing; ++number) {
        _painter.tile(number, _state.al);
        _console.delay(1);
    }
    _painter.tile(tile::kFloor, _state.al);
}

void Stage::alShoved(int from) {
    _painter.tile(tile::kFloor, from);
    _console.play(SoundEffect::kPush);
    alStands(_state.al);
}

void Stage::alJumps(int from) {
    _painter.tile(tile::kFloor, from);
    _console.play(SoundEffect::kStep);
}

// 0x967f, 0x978d
void Stage::curseTurns() {
    constexpr int kTicks = 10;
    constexpr int kPauseMs = 2;
    _console.play(warble(!_state.isDevil(), generator()));
    const int before = _state.isDevil() ? int(kAlTile) : tile::kDevil;
    const int after = _state.isDevil() ? tile::kDevil : int(kAlTile);
    for (const uint64_t end = _console.tick() + kTicks; _console.tick() < end && !_console.isLeaving();) {
        _painter.tile(before, _state.al);
        _console.pause(kPauseMs);
        _painter.tile(after, _state.al, Put::kAnd);
        _console.pause(kPauseMs);
        _painter.tile(after, _state.al);
        _console.pause(kPauseMs);
    }
}

void Stage::ballTaken(int cell) {
    _console.play(SoundEffect::kPutDown);
    drawCell(cell);
    drawBall();
}

// 0x409c
void Stage::oozeGoes(int cell) {
    constexpr int kSteps = kCellSize / 2;
    constexpr int kPauseMs = 2;
    drawBall();
    _console.play(SoundEffect::kBreak);
    const Rect area = Painter::areaOf(cell, cell);
    for (int i = 0; i < kSteps; ++i) {
        _painter.outline({area.left + i, area.top + i, area.right - i, area.bottom - i}, ega::kBlack);
        _console.pause(kPauseMs);
    }
}

void Stage::oneWayTurns(int cell) {
    _painter.tile(tile::kBlueStatue, cell);
    drawBall();
    _console.play(SoundEffect::kStop);
    _console.delay(2);
}

void Stage::statueMoves(int from, int to) {
    _painter.tile(tile::kFloor, from);
    drawCell(to);
}

// 0x714e
void Stage::statuesBreak(std::span<const int> cells) {
    _console.play(SoundEffect::kBreak);
    for (int number = tile::kFirstVanishing; number <= tile::kLastVanishing; ++number) {
        for (const int cell : cells)
            _painter.tile(number, cell);
        _console.delay(1);
    }
    for (const int cell : cells)
        _painter.tile(tile::kFloor, cell);
}

void Stage::doorMoves(int was) {
    _painter.tile(doorTile(was), _state.exit);
}

// 0x6a3d
void Stage::flows(int first, int second) {
    for (const int shown : _state.flowShown)
        if (shown == 1) // it has been round
            _secondOozeTile = !_secondOozeTile;
    for (const int cell : {first, second})
        if (const int what = _state.cell(cell); isFlowing(what))
            _painter.tile(*tileOf(kLook.part, what) + int(_secondOozeTile), cell);
}

void Stage::creaturesTurn() {
    constexpr int kLast = 5;
    _shooterPicture += _shooterStep;
    if (_shooterPicture == kLast || _shooterPicture == 1)
        _shooterStep = -_shooterStep;
}

void Stage::shooterMoves(int cell) {
    _painter.tile(tile::kShooter + _shooterPicture - 1, cell);
}

// 0x61f5
void Stage::shooterFires(int cell) {
    const bool isAcross = rowOf(cell) == rowOf(_state.al);
    const int step = (isAcross ? 1 : kRoomColumns) * (cell < _state.al ? 1 : -1);
    const int number = isAcross ? tile::kShotAcross : tile::kShotUp;
    _console.play(SoundEffect::kShot);
    for (int at = cell; at != _state.al;) {
        at += step;
        _painter.tile(number, at, Put::kXor);
        _console.delay(1);
        _painter.tile(number, at, Put::kXor);
    }
}

void Stage::creatureSetsOff(const Creature &creature, int from) {
    if (creature.kind == Creature::Kind::kDevil)
        _painter.tile(tile::kFloor, from);
    drawHalfWay(facing(tile::kRunner, creature.way), creature.cell, creature.way);
    drawTail(creature);
}

void Stage::creatureArrives(const Creature &creature) {
    if (creature.kind == Creature::Kind::kDevil)
        clearHalfWay(creature.cell, creature.way);
    _painter.tile(facing(tile::kRunner, creature.way) + 1, creature.cell);
    drawTail(creature);
}

// 0x5861
void Stage::drawTail(const Creature &worm) {
    if (worm.kind != Creature::Kind::kWorm || !worm.was[0])
        return;
    _painter.tile(tile::kFloor, worm.was[0]);
    _painter.tile(facing(tile::kTail, worm.way) + (worm.halfWay ? 0 : 1), worm.was[1]);
}

// 0x5b48
void Stage::wormWriggles(const Creature &worm) {
    constexpr int kRound = 16;
    constexpr int kDrawnIn = 10; // for so many of them
    _wriggles = (_wriggles + 1) % kRound;
    const int stretched = _wriggles < kDrawnIn ? 0 : 1;
    _painter.tile(facing(tile::kTail, worm.way) + stretched, worm.cell - worm.way);
    _painter.tile(facing(tile::kRunner, worm.way) + stretched, worm.cell);
}

// 0x8fd5, 0x91fd, 0x950f
void Stage::worldTurns() {
    constexpr int kSecond = 19; // in ticks
    constexpr int kHalf = 8;    // of the colours, the dark ones or the bright ones
    const bool isOther = _state.world == World::kOther;
    _painter.showOtherTiles(isOther);
    if (_state.world == World::kWon)
        _console.delay(kSecond);
    _console.play(warble(isOther, generator()));
    if (_painter.isCga()) {
        flicker();
        return;
    }
    Console::Colors colors = Console::kOwnColors;
    for (size_t i = 0; i < kHalf; ++i)
        colors.at(i) = uint8_t(i + kHalf);
    _console.setColors(colors);
    _console.delay(2);
    colors.at(0) = ega::kGray;
    std::fill(colors.begin() + kHalf, colors.end(), ega::kWhite);
    _console.setColors(colors);
    _console.delay(2);
    colors.fill(ega::kWhite);
    _console.setColors(colors);
}

/** The background is white and black by turns, which is all that CGA shows of it (0x9135). */
void Stage::flicker() {
    constexpr uint64_t kLength = audio::kPcTimerClock / 2;
    constexpr int kFrameMs = 14; // the original turns it far faster than a screen shows
    const uint64_t end = _console.clock() + kLength;
    for (bool isLit = true; _console.clock() < end && !_console.isLeaving(); isLit = !isLit) {
        _console.lightUp(isLit);
        _console.pause(kFrameMs);
    }
    _console.lightUp(false);
}

// 0x0c38
void Stage::worldSettles() {
    if (_painter.isCga())
        return;
    constexpr int kHalf = 8;
    Console::Colors colors;
    colors.fill(ega::kWhite);
    colors.at(0) = ega::kGray;
    for (size_t i = 1; i < kHalf; ++i)
        colors.at(i) = uint8_t(i + kHalf);
    _console.setColors(colors);
    _console.delay(2);
    for (size_t i = 0; i < kHalf; ++i)
        colors.at(i) = uint8_t(i ? i : kHalf);
    _console.setColors(colors);
    _console.delay(2);
    _console.setColors(Console::kOwnColors);
}

// 0x8e96
void Stage::waitForReader(int seconds, int cell, int tile, int otherTile) {
    constexpr int kTicksOf100Seconds = 1821;
    // It turns every other time, by lot: as often as the original in DOSBox at 8000 cycles.
    constexpr int kGlintMs = 17;
    constexpr int kOdds = 2;
    const int ticks = seconds * kTicksOf100Seconds / 100 + 1;
    Controls &controls = _console.controls();
    controls.forget();
    if (!cell) {
        _console.waitForKey(ticks);
        return;
    }
    const uint64_t until = _console.tick() + uint64_t(ticks);
    while (_console.tick() < until && !_console.isLeaving()) {
        if (random::below(generator(), kOdds) == 0) {
            std::swap(tile, otherTile);
            _painter.tile(tile, cell);
        }
        _console.pause(kGlintMs);
        if (controls.take(Command::kBack) || controls.take(Command::kSelect))
            return;
    }
}

void Stage::message(ProgramText text) {
    struct Page {
        ProgramText text;
        int first;
        int last;
        int seconds;
    };
    constexpr int kSleeper = 52;
    constexpr int kLastBoxCell = 32;
    constexpr std::array<Page, 1> kSleeps{{{ProgramText::kSleeper, 35, 37, 1}}};
    const auto lines = _painter.art().program.text(text);
    if (text == ProgramText::kDoorShut) {
        constexpr int kSeconds = 15;
        openMessage(2, 31);
        _painter.text(lines);
        waitForReader(kSeconds, _state.exit > kLastBoxCell ? _state.exit : 0, 86, 87);
        return;
    }
    const Page page = text == ProgramText::kSleeper ? kSleeps[0] : Page{text, 18, 47, 20};
    openMessage(page.first, page.last);
    _painter.text(lines);
    waitForReader(page.seconds, kSleeper, 98, 97);
}

void Stage::message(int number) {
    const auto box = std::ranges::find(kBoxes, number, &Box::message);
    if (box == kBoxes.end())
        return;
    // Room 1's two go past the room's right edge (0x1269).
    constexpr int kWideRight = 319;
    Rect area = Painter::areaOf(box->first, box->last);
    if (box->last - box->first > kCells / 2)
        area = {Painter::placeOf(box->first).x, area.top, kWideRight, area.bottom};
    openMessage(box->first, box->last, area);
    _painter.message(number);
    int speaker = box->speaker;
    if (speaker < 0) { // the statue whose ball he has just taken
        speaker = 0;
        for (int i = 0; i < _state.statueCount; ++i)
            if (const int cell = _state.statues.at(size_t(i)); _state.cell(cell) == thing::kFixedEmpty)
                speaker = cell;
    }
    waitForReader(box->seconds, speaker, box->tile, box->otherTile);
}

void Stage::messagesEnd() {
    PartStage::messagesEnd();
    drawBall();
}

// 0x1b33
void Stage::wallsVanish(std::span<const int> cells) {
    constexpr int kWait = 5; // a quarter of a second
    constexpr int kEnd = 48; // of the wall that's left
    for (const int cell : cells) {
        _painter.tile(tile::kFloor, cell);
        if (cell != cells.back())
            _painter.tile(kEnd, cell - 1);
        _console.play(SoundEffect::kSlide);
        _console.delay(kWait);
    }
}

// 0x1e35
void Stage::oozeDrains() {
    constexpr int kLeftColumn = 4;
    constexpr int kRightColumn = 11;
    constexpr int kFirstOfFloor = 53;
    constexpr int kMiddleOfFloor = 57;
    constexpr int kLastOfFloor = 60;
    constexpr int kGrate = 89;
    constexpr int kFirstBlock = 5;
    constexpr int kLastBlock = 12;
    const auto drawRow = [&](int row, int left, int middle, int right) {
        for (int column = kLeftColumn; column <= kRightColumn; ++column)
            _painter.tile(column == kLeftColumn    ? left
                          : column == kRightColumn ? right
                                                   : middle,
                          row * kRoomColumns + column + 1);
    };
    const auto moveFloor = [&](int cell, int number) {
        _painter.tile(number, cell);
        _painter.tile(number, kFirstOfFloor + kLastOfFloor - cell);
        _console.play(SoundEffect::kStop);
        _console.delay(2);
    };
    for (int cell = kMiddleOfFloor; cell <= kLastOfFloor; ++cell)
        moveFloor(cell, tile::kFloor);
    for (int row = 2; row < kRoomRows; ++row) {
        drawRow(row - 1, 62, 74, 71);
        drawRow(row, 64, 67, 69);
        _console.play(SoundEffect::kThud);
        _console.delay(2);
    }
    for (int row = 1; row < kRoomRows; ++row) {
        if (row == 2)
            drawCells(kFirstBlock, kLastBlock);
        if (row > 1)
            drawRow(row - 1, tile::kFloor, tile::kFloor, tile::kFloor);
        drawRow(row, 61, 59, 72);
        _console.play(SoundEffect::kThud);
        _console.delay(2);
    }
    for (int cell = kLastOfFloor; cell >= kMiddleOfFloor; --cell)
        moveFloor(cell, kGrate);
}

void Stage::doorHops(int from) {
    _painter.tile(tile::kFloor, from);
    _console.play(SoundEffect::kLever);
}

// 0x2537
void Stage::blocksMove(int step) {
    constexpr std::array kGoing{tile::kHalfBlock, tile::kFaintBlock, tile::kFloor};
    constexpr std::array kComing{tile::kFaintBlock, tile::kHalfBlock};
    for (size_t i = 0; i < _state.blocks.size(); ++i) {
        if (const int old = _state.oldBlocks.at(i))
            _painter.tile(kGoing.at(size_t(step)), old);
        const int cell = _state.blocks.at(i);
        if (!cell)
            continue;
        if (size_t(step) < kComing.size())
            _painter.tile(kComing.at(size_t(step)), cell);
        else
            drawCell(cell);
    }
    if (size_t(step) == kComing.size())
        _console.play(SoundEffect::kThud);
}

} // namespace reluva::paganitzu::part3

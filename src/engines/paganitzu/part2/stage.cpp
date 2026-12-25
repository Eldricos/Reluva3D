// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part2/stage.h"

#include "common/random.h"
#include "engines/paganitzu/part2/dream.h"
#include "engines/paganitzu/part2/hint_scene.h"
#include "engines/paganitzu/render/basic_draw.h"

#include <array>
#include <cstddef>

namespace reluva::paganitzu::part2 {

namespace {

/** The numbers of the room tiles that a room's cells alone don't call for. */
namespace tile {
constexpr int kWraith = 4;     // four ways, half way and then whole
constexpr int kCrawler = 12;   // likewise
constexpr int kTail = 24;      // likewise
constexpr int kFlameUp = 38;   // two
constexpr int kFlameDown = 40; // two
constexpr int kNewWall = 45;
constexpr int kGem = 46;
constexpr int kBoulder = 49;
constexpr int kSunkBoulder = 50;
constexpr int kAmulet = 51;
constexpr int kFirstSpark = 52;
constexpr int kLastSpark = 57;
constexpr int kKey = 76;
constexpr int kStruckRight = 81;
constexpr int kStruckLeft = 82;
constexpr int kFirstAsh = 83;
constexpr int kLastAsh = 87;
constexpr int kWallCrumbles = 88;
constexpr int kDoor = 89; // three, as it opens
constexpr int kGlow = 93;
constexpr int kCeilingLever = 94; // up, and down; and so the other
constexpr int kFloorLever = 96;
constexpr int kFloor = 99;
} // namespace tile

constexpr std::array<int, 11> kSparkle{21, 22, 23, 47, 48, 32, 33, 34, 48, 47, tile::kGem};

constexpr PartLook kLook{.part = 2,
                         .panel = {.left = 0, .message = 222, .color = {ega::kBrown, cga::kRed}, .key = tile::kKey},
                         .gem = thing::kGem,
                         .floor = tile::kFloor,
                         .door = tile::kDoor,
                         .glow = tile::kGlow,
                         .boulder = tile::kBoulder,
                         .sunkBoulder = tile::kSunkBoulder,
                         .sparkle = kSparkle,
                         .flows = 1,
                         .flowsInBothHalves = false,
                         .flowsWhenDead = false};

// How long a message stays when no key is pressed, in ticks: 25 and 16 seconds.
constexpr int kAmuletTicks = 456;
constexpr int kDoorTicks = 292;

/** The first of a creature's two tiles for its way. */
int facing(int tiles, int way) {
    const int place = way == kStepUp ? 0 : way == kStepLeft ? 1 : way == kStepDown ? 2 : 3;
    return tiles + place * 2;
}

int tilesOf(const Creature &creature) {
    return creature.kind == Creature::Kind::kWraith ? tile::kWraith : tile::kCrawler;
}

} // namespace

Stage::Stage(Painter &painter, Console &console, const State &state, uint32_t seed)
    : PartStage(painter, console, state, kLook, seed), _painter(painter), _console(console), _state(state) {
}

void Stage::drawNumbers() {
    PartStage::drawNumbers();
    drawAmulets();
}

void Stage::roomVanishes() {
    drawAmulets();
    PartStage::roomVanishes();
}

// A column of small ones at the right edge (0x75c9).
void Stage::drawAmulets() {
    constexpr int kLeft = 312;
    constexpr int kApart = 10;
    Surface &screen = _painter.screen();
    _painter.fill({kLeft, 0, screen.w, screen.h}, ega::kBlack);
    for (const MessageLine &line : _painter.art().program.text(ProgramText::kAmuletDrawing))
        for (int i = 0; i < _state.amulets; ++i)
            basicDraw(screen, line.text, {kLeft, i * kApart}, _painter.art().display);
}

void Stage::drawCell(int cell) {
    const int what = _state.cell(cell);
    const auto drawLever = [&](const State::Levers &levers, int first, int firstTile) {
        _painter.tile(firstTile + (levers.at(size_t(what - first)) ? 0 : 1), cell);
    };
    if (what >= thing::kFirstCeilingLever && what <= thing::kLastCeilingLever)
        drawLever(_state.ceilingLevers, thing::kFirstCeilingLever, tile::kCeilingLever);
    else if (what >= thing::kFirstFloorLever && what <= thing::kLastFloorLever)
        drawLever(_state.floorLevers, thing::kFirstFloorLever, tile::kFloorLever);
    else
        PartStage::drawCell(cell);
}

int Stage::remainsTile() const {
    return tile::kLastAsh;
}

bool Stage::isFlowing(int what) const {
    return what >= thing::kFirstLava && what <= thing::kLastLava;
}

void Stage::sparks(std::span<const int> cells, bool crackle) {
    constexpr int kLowest = 40; // in Hz, and as the program's sound 19 has it (0cee:1ec9)
    constexpr int kRange = 1000;
    constexpr float kTicks = .05F;
    for (int number = tile::kFirstSpark; number <= tile::kLastSpark; ++number) {
        for (const int cell : cells)
            _painter.tile(number, cell);
        if (crackle)
            _console.play(std::array{Beep{kLowest + int(random::below(generator(), kRange)), kTicks}});
        _console.delay(1);
    }
}

// 0xa359
void Stage::cellsTurn(std::span<const int> cells) {
    sparks(cells, true);
    for (const int cell : cells)
        drawCell(cell);
}

void Stage::alVanishes(int cell) {
    _console.play(SoundEffect::kThud);
    sparks(std::array{cell}, false);
    _painter.tile(tile::kFloor, cell);
}

void Stage::alAppears() {
    alVanishes(_state.al);
    alStands(_state.al);
}

// 0x4b78
void Stage::alLeaves() {
    constexpr int kTiles = 3;
    for (int i = 0; i < kTiles; ++i) {
        _painter.tile(tile::kDoor + i, _state.exit);
        _console.play(SoundEffect::kSlide);
        _console.delay(1);
    }
    _painter.tile(tile::kFloor, _state.exit);
    _console.delay(2);
    _painter.tile(tile::kFloor, _state.al);
    alStands(_state.exit);
}

// 0x3675
void Stage::alDies() {
    constexpr int kSecond = 19; // in ticks
    setHalfWay(false);
    _painter.tile(_state.looksRight ? tile::kStruckRight : tile::kStruckLeft, _state.al);
    _console.delay(kSecond);
    for (int number = tile::kFirstAsh; number <= tile::kLastAsh; ++number) {
        _console.delay(2);
        _painter.tile(number, _state.al);
    }
    _console.play(SoundEffect::kThud);
    _console.delay(2);
}

void Stage::wallBreaks(int cell) {
    _painter.tile(tile::kWallCrumbles, cell);
    _console.play(SoundEffect::kBreak);
    _console.delay(2);
    drawCell(cell);
}

void Stage::leverMoves(int cell) {
    drawCell(cell);
    _console.play(SoundEffect::kLever);
}

void Stage::burnerFlames(int cell, bool up) {
    _painter.tile((up ? tile::kFlameUp : tile::kFlameDown) + (_flicker ? 0 : 1), cell);
}

void Stage::burnerGoesOut(int cell) {
    if (_state.cell(cell) == thing::kFloor)
        _painter.tile(tile::kFloor, cell);
}

void Stage::amuletLies(int cell, bool soon) {
    if (soon)
        _painter.tile(_flicker ? tile::kFloor : tile::kAmulet, cell);
    else if (_state.cell(cell) == thing::kFloor)
        _painter.tile(tile::kAmulet, cell);
}

void Stage::creatureSetsOff(const Creature &creature, int from) {
    if (creature.kind == Creature::Kind::kWraith && _state.cell(from) == thing::kFloor)
        _painter.tile(tile::kFloor, from);
    drawHalfWay(facing(tilesOf(creature), creature.way), creature.cell, creature.way);
    drawTail(creature);
}

void Stage::creatureArrives(const Creature &creature) {
    if (creature.kind == Creature::Kind::kWraith)
        clearHalfWay(creature.cell, creature.way);
    _painter.tile(facing(tilesOf(creature), creature.way) + 1, creature.cell);
    drawTail(creature);
}

// 0x5bd1
void Stage::drawTail(const Creature &crawler) {
    if (crawler.kind != Creature::Kind::kCrawler || !crawler.was[0])
        return;
    _painter.tile(tile::kFloor, crawler.was[0]);
    _painter.tile(facing(tile::kTail, crawler.way) + (crawler.halfWay ? 0 : 1), crawler.was[1]);
}

// 0x5eb6
void Stage::crawlerWriggles(const Creature &crawler) {
    constexpr int kRound = 16;
    constexpr int kStretched = 10; // for so many of them
    _wriggles = (_wriggles + 1) % kRound;
    const int stretched = _wriggles < kStretched ? 1 : 0;
    _painter.tile(facing(tile::kTail, crawler.way) + stretched, crawler.cell - crawler.way);
    _painter.tile(facing(tile::kCrawler, crawler.way) + stretched, crawler.cell);
}

void Stage::message(ProgramText text) {
    constexpr int kLastAmuletCell = 64;
    const bool isShort = text == ProgramText::kDoorShut;
    openMessage(isShort ? 2 : 1, isShort ? 31 : kLastAmuletCell);
    _painter.text(_painter.art().program.text(text));
    _console.waitForKey(isShort ? kDoorTicks : kAmuletTicks);
}

void Stage::hintFound(int room) {
    _console.controls().setInBox(true);
    showHint(_painter, _console, generator(), room);
    _console.controls().setInBox(false);
    openPanel();
    leaveBonusOut(); // as the original does (0x84f2)
    drawNumbers();
}

void Stage::wallCloses(int cell) {
    _painter.tile(tile::kNewWall, cell);
    _console.play(SoundEffect::kStop);
}

// 0x1a48
void Stage::wallsSlide() {
    constexpr int kStep = 2;
    const Rect upper = Painter::areaOf(100, 109);
    const Rect lower = Painter::areaOf(116, 125);
    for (int x = upper.right - kCellSize; x >= upper.left; x -= kStep) {
        _painter.tile(tile::kNewWall, Point(x, upper.top));
        _painter.tile(tile::kNewWall, Point(x, lower.top));
        _painter.fill({x + kCellSize, upper.top, x + kCellSize + kStep + 1, lower.bottom}, ega::kBlack);
        _console.play(SoundEffect::kSlide);
    }
    _console.play(SoundEffect::kStop);
}

void Stage::alDreams(const std::function<bool()> &half) {
    constexpr int kLastBoxCell = 64;
    _console.controls().setInBox(true);
    const Dream::End end = Dream(_painter, _console, generator(), half).play([&] { drawCells(1, kLastBoxCell); });
    _console.controls().setInBox(false);
    if (end == Dream::End::kWoken)
        cellsTurn(std::array{Dream::kLastCell}); // and the visitor is gone (0x2f4a)
    else if (end == Dream::End::kSkipped)
        roomChanged();
}

void Stage::wayOutMoves() {
    drawCell(176);
    drawCell(_state.exit);
    _console.play(SoundEffect::kStop);
}

} // namespace reluva::paganitzu::part2

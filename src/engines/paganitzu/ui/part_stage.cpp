// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/part_stage.h"

#include "common/random.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/ui/boxes.h"

#include <algorithm>

namespace reluva::paganitzu {

namespace {

// The kPauseMs below are for what the original does as fast as the PC manages: as on DOSBox at 8,000 cycles
// (docs/engines/paganitzu/systems/game-loop.md#in-reluva).

constexpr int kPointsDigits = 5;
constexpr Point kPointsAt(192, 80);

/** Where a tile short of the cell goes, on the way there by the step. */
Point shortOf(int cell, int step) {
    constexpr int kShort = 7; // (0x2f54 in paga1.002)
    Point at = Painter::placeOf(cell);
    if (step == kStepRight || step == kStepLeft)
        at.x -= step * kShort;
    else if (step)
        at.y -= (step > 0 ? 1 : -1) * kShort;
    return at;
}

} // namespace

PartStage::PartStage(Painter &painter, Console &console, const PartState &state, const PartLook &look, uint32_t seed)
    : _painter(painter), _console(console), _state(state), _look(look), _random(seed) {
}

void PartStage::stateLoaded() {
    _bonusLeftOut.reset();
    _alIsHalfWay = false;
    _sparkles.clear();
}

void PartStage::openPanel() {
    _painter.clear();
    openBox(_painter, _console, {_look.panel.left, 0, 51, 192});
    _painter.panel(_look.panel);
}

void PartStage::drawNumbers() {
    using enum PanelNumber;
    for (const PanelNumber which : {kRoom, kScore, kLives, kBonus, kKeys})
        if (which != kBonus || _bonusLeftOut != _state.bonus)
            _painter.number(which, _state);
}

void PartStage::redraw() {
    drawNumbers();
    drawRoom();
}

void PartStage::drawCell(int cell) {
    const int what = _state.cell(cell);
    if (what == thing::kOpenDoor)
        _painter.tile(_look.door, cell);
    else if (const auto number = tileOf(_look.part, what)) // what it has no tile for is left as it is
        _painter.tile(*number, cell);
}

void PartStage::drawCells(int first, int last) {
    for (int cell = first; cell <= last; ++cell)
        drawCell(cell);
}

void PartStage::drawAl() {
    if (_state.dead)
        _painter.tile(remainsTile(), _state.al);
    else if (_alIsHalfWay)
        drawHalfWay(alsTile() + (_state.looksRight ? 1 : 3), _state.al, _state.step);
    else
        alStands(_state.al);
}

void PartStage::drawRoom() {
    for (const uint16_t index : _painter.art().rooms.drawOrder())
        drawCell(index + 1);
    drawAl();
}

void PartStage::alStands(int cell) {
    _painter.tile(alsTile() + (_state.looksRight ? 0 : 2), cell);
}

void PartStage::drawHalfWay(int tile, int cell, int step) {
    if (step)
        _painter.tile(tile, shortOf(cell, step));
}

void PartStage::clearHalfWay(int cell, int step) {
    if (step && _state.cell(cell - step) == thing::kFloor)
        _painter.tile(_look.floor, shortOf(cell, step));
}

void PartStage::pause() {
    // (0x6a06 in paga1.002, 0x7d36 in paga2.002)
    openMessage(6, 11);
    _painter.text(_painter.art().program.text(ProgramText::kPaused));
    _console.waitForKey();
    messagesEnd();
}

// The rest of the panel's numbers follow once the room is covered, and the keys' once it's all there (0x0537 and on in
// paga1.002, 0x08ab and on in paga2.002).
void PartStage::roomVanishes() {
    constexpr int kAtOnce = 4;
    constexpr int kPauseMs = 6;
    stateLoaded();
    _painter.number(PanelNumber::kRoom, _state);
    _painter.number(PanelNumber::kBonus, _state);
    _appeared = 0;
    const Room &order = _painter.art().rooms.drawOrder();
    int count = 0;
    for (auto cell = order.rbegin(); cell != order.rend() && vanishes(); ++cell) {
        _painter.tile(_look.glow, *cell + 1);
        if (++count % kAtOnce == 0)
            _console.pause(kPauseMs);
    }
    _painter.number(PanelNumber::kScore, _state);
    _painter.number(PanelNumber::kLives, _state);
}

void PartStage::cellAppears(int cell) {
    constexpr int kAtOnce = 4;
    constexpr int kPauseMs = 12;
    drawNewCell(cell);
    if (++_appeared % kAtOnce == 0)
        _console.pause(kPauseMs);
}

// 0x3e76 in paga1.002, 0x6cd6 in paga2.002
void PartStage::sparkle(bool another) {
    if (another && _state.gemCount > 0) {
        const int cell = _state.gems.at(size_t(random::below(_random, _state.gemCount)));
        if (std::ranges::none_of(_sparkles, [&](const Sparkle &s) { return s.cell == cell; }))
            _sparkles.push_back({cell});
    }
    for (Sparkle &gem : _sparkles) {
        if (_state.cell(gem.cell) != _look.gem)
            gem.step = int(_look.sparkle.size());
        else
            _painter.tile(_look.sparkle[size_t(gem.step++)], gem.cell);
    }
    std::erase_if(_sparkles, [&](const Sparkle &s) { return size_t(s.step) >= _look.sparkle.size(); });
}

// 0x418b in paga1.002, 0x70f0 in paga2.002
void PartStage::flows(int first, int second) {
    _secondFlowTile = !_secondFlowTile;
    for (const int cell : {first, second})
        if (const int what = _state.cell(cell); isFlowing(what))
            _painter.tile(*tileOf(_look.part, what) + int(_secondFlowTile), cell);
}

void PartStage::alSetsOff(int from) {
    _painter.tile(_look.floor, from);
    _console.play(SoundEffect::kStep);
    _alIsHalfWay = true;
    if (_state.al != from)
        drawAl();
}

void PartStage::alArrives() {
    clearHalfWay(_state.al, _state.step);
    _alIsHalfWay = false;
    alStands(_state.al);
}

void PartStage::boulderMoves(int /*from*/, int to) {
    drawHalfWay(_look.floor, to, _state.step);
    _painter.tile(_look.boulder, to);
    _console.play(SoundEffect::kPush);
}

void PartStage::boulderSinks(int from, int to) {
    _painter.tile(_look.floor, from);
    _painter.tile(_look.sunkBoulder, to);
    _console.play(SoundEffect::kSplash);
}

void PartStage::doorOpens() {
    _painter.tile(_look.door, _state.exit);
    _painter.invert(Painter::areaOf(_state.exit, _state.exit));
    _console.play(SoundEffect::kDoorOpens);
    _console.delay(1);
    _painter.tile(_look.door, _state.exit);
}

// 0x6fc3 in paga1.002, 0x93c1 in paga2.002
void PartStage::pointsWon(int points) {
    constexpr int kFirstCell = 69;
    constexpr int kLastCell = 108;
    constexpr int kFlashTicks = 28; // a second and a half
    const Point topLeft = Painter::placeOf(kFirstCell);
    const Point end = Painter::placeOf(kLastCell);
    openBox(_painter, _console, {topLeft.x + 10, topLeft.y + 10, end.x + 6, end.y + 6});
    const Ink lit(ega::kYellow, _look.part == 1 ? cga::kBrown : cga::kGreen);
    constexpr Ink kDim(ega::kRed, cga::kRed);
    _painter.number(points, kPointsDigits, kPointsAt);
    for (int i = 0; i < kFlashTicks; ++i) {
        _painter.text(_painter.art().program.text(pointsTitle()), i % 2 ? kDim : lit);
        _console.delay(1);
    }
}

void PartStage::pointsLeft(int points) {
    constexpr int kPauseMs = 6;
    _painter.number(points, kPointsDigits, kPointsAt);
    _console.play(SoundEffect::kCount);
    _console.pause(kPauseMs);
}

void PartStage::pointsCounted() {
    _console.delay(2);
}

// 0x632a in paga1.002, 0x7536 in paga2.002
void PartStage::lifeWon() {
    _painter.invert(Painter::kLivesPicture);
    _console.play(SoundEffect::kFanfare);
    drawNumbers();
    _console.delay(1);
    _painter.invert(Painter::kLivesPicture);
}

void PartStage::openMessage(int first, int last, Rect box) {
    _boxFirst = first;
    _boxLast = last;
    _console.controls().setInBox(true);
    openBox(_painter, _console, box);
}

void PartStage::messagesEnd() {
    _console.controls().setInBox(false);
    drawCells(_boxFirst, _boxLast);
    if (_state.al >= _boxFirst && _state.al <= _boxLast)
        drawAl();
}

} // namespace reluva::paganitzu

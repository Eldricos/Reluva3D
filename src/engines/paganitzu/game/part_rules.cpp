// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/game/part_rules.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kFirstRoom = 1;
constexpr int kMostLives = 99;
constexpr int kBonusAtStart = 500;
constexpr int kPassesPerBonus = 3;
constexpr int kMostScore = 999999;

constexpr int kKeyPoints = 10;
constexpr int kGemPoints = 50;
constexpr int kRoomPoints = 1000;
constexpr int kLastRoomPoints = 15000;
constexpr int kMostCountedAtOnce = 35;

// The codes the menu takes (docs/engines/paganitzu/systems/menu.md#codes).
constexpr int kFirstRoomCode = 701;
constexpr int kLivesCode = 325;
constexpr int kUnkillableCode = 642;
constexpr int kKillableCode = 643;
constexpr int kDoubleCode = 822;
constexpr int kEndingCode = 589;

} // namespace

void PartRules::startGame() {
    _state.roomNumber = kFirstRoom;
    _state.score = 0;
    _state.lives = _numbers.lives;
    _unkillable = false;
    _worth = 1;
    prepareGame();
    startRoom();
}

void PartRules::startRoom() {
    _halfWay = false;
    _state.bonus = kBonusAtStart;
    _state.keys = 0;
    _state.gemCount = 0;
    _state.flowCount = 0;
    _state.moved = false;
    _state.dead = false;
    _state.hintStage = 0;
    if (const Room *room = _rooms.room(size_t(_state.roomNumber)))
        _state.setRoom(*room);
    prepareRoom();
    _show.roomVanishes();
    Room order = _rooms.drawOrder();
    if (_numbers.lastCellFirst)
        std::ranges::reverse(order);
    for (const uint16_t index : order) {
        const int cell = index + 1;
        _show.cellAppears(cell);
        placeThing(cell, _state.cell(cell));
    }
    _show.panelChanged();

    _state.flowShown = {1, _state.flowCount / 2};
    warmUp();
    _state.passes = 0;
    _state.looksRight = true;
    _state.setCell(_state.al, _numbers.al);
    _show.alAppears();
}

void PartRules::startAfterScene() {
    const auto [room, score, lives] = std::array{_state.roomNumber, _state.score, _state.lives};
    _state.clear();
    _state.roomNumber = room;
    _state.score = score;
    _state.lives = lives;
    startRoom();
}

void PartRules::resume() {
    _halfWay = false;
    _state.bonus = std::max(_state.bonus - 1, 0); // (0x6b0b in paga1.002, 0x7e5f in paga2.002)
    _show.panelChanged();
    _show.roomChanged();
}

void PartRules::beginPass() {
    ++_state.passes;
}

Outcome PartRules::firstHalf(int step) {
    if (const Outcome outcome = alTurn(step); outcome != Outcome::kGoesOn)
        return outcome;
    closeAlsCell();
    return creaturesTurn();
}

Outcome PartRules::secondHalf(int step) {
    if (const Outcome outcome = alTurn(step); outcome != Outcome::kGoesOn)
        return outcome;
    return creaturesTurn();
}

Outcome PartRules::endPass() {
    if (_state.passes >= kPassesPerBonus) {
        _state.passes = 0;
        _state.bonus = std::max(_state.bonus - 1, 0);
        _show.panelChanged();
    }
    return roomEvent();
}

void PartRules::flow() {
    if (!_state.flowCount)
        return;
    for (int &shown : _state.flowShown)
        shown = shown >= _state.flowCount || shown < 0 ? 1 : shown + 1;
    const auto cellOf = [&](int shown) { return _state.flows.at(size_t(shown - 1)); };
    _show.flows(cellOf(_state.flowShown[1]), cellOf(_state.flowShown[0]));
}

void PartRules::deadHalf() {
    creaturesTurn();
}

bool PartRules::startAgain() {
    finishStep();
    _show.alVanishes(_state.al);
    --_state.lives;
    if (_state.lives < 0)
        return false;
    startRoom();
    return true;
}

Outcome PartRules::enterCode(int code) {
    if (code >= kFirstRoomCode && code < kFirstRoomCode + kLastRoom) {
        _show.sound(SoundEffect::kFanfare);
        _state.roomNumber = kFirstRoom + code - kFirstRoomCode;
        leaveThingsBehind();
        startRoom();
        return Outcome::kRoomStarts;
    }
    if (code == kLivesCode) {
        _state.lives = kMostLives;
        _show.panelChanged();
    } else if (code == kUnkillableCode || code == kKillableCode) {
        _unkillable = code == kUnkillableCode;
    } else if (code == kDoubleCode || code == _numbers.singleCode) {
        _worth = code == kDoubleCode ? 2 : 1;
    } else if (code != kEndingCode) {
        return Outcome::kGoesOn;
    }
    _show.sound(SoundEffect::kFanfare);
    return code == kEndingCode ? Outcome::kWon : Outcome::kGoesOn;
}

Outcome PartRules::alTurn(int step) {
    if (_state.dead)
        return Outcome::kGoesOn;
    if (_halfWay) {
        finishStep();
        return Outcome::kGoesOn;
    }
    if (!step)
        return Outcome::kGoesOn;
    _state.step = step;
    if (step == kStepRight || step == kStepLeft)
        _state.looksRight = step == kStepRight;
    _state.moved = false;

    const int to = _state.al + step;
    const int what = _state.cell(to);
    if (isOpenDoor(what))
        return leaveRoom();
    if (what == thing::kFloor || (what == _numbers.boulder && pushBoulder(to)))
        setOff();
    else if (what != _numbers.boulder)
        return meet(to, what);
    return Outcome::kGoesOn;
}

void PartRules::closeAlsCell() {
    _state.setCell(_state.al, _numbers.alStands);
}

void PartRules::setOff() {
    const int from = _state.al;
    _state.setCell(from, thing::kFloor);
    _state.al += _state.step;
    _state.setCell(_state.al, _numbers.al);
    _halfWay = true;
    _show.alSetsOff(from);
}

void PartRules::finishStep() {
    if (!_halfWay)
        return;
    _halfWay = false;
    _show.alArrives();
}

bool PartRules::pushBoulder(int from) {
    const int to = from + _state.step;
    const int behind = _state.cell(to);
    // Water or lava in the top or bottom row takes none, and nor does a corner
    // (0x36b4 in paga1.002, 0x4214 in paga2.002).
    const bool sinks = behind >= _numbers.firstFlowing && behind <= _numbers.lastFlowing && to > kRoomColumns &&
                       to < kCells - kRoomColumns;
    if (to <= 1 || to >= kCells || (behind != thing::kFloor && !sinks))
        return false;
    // Al steps on the spot (0x44de in paga1.002, 0x71fd in paga2.002).
    if (hasCreature(to)) {
        _state.step = 0;
        return true;
    }
    if (sinks) {
        sinkBoulder(from, to);
        return true;
    }
    _state.setCell(to, _numbers.boulder);
    _show.boulderMoves(from, to);
    return true;
}

bool PartRules::findWay(int cell, int &way, int &side) const {
    const auto isOpen = [&](int step) { return _state.cell(cell + step) == thing::kFloor; };
    const int before = way;
    if (isOpen(side)) {
        way = std::exchange(side, -before);
    } else if (isOpen(way)) {
        // straight on
    } else if (isOpen(-side)) {
        way = -side;
        side = before;
    } else {
        return false;
    }
    return true;
}

void PartRules::addGem(int cell) {
    if (_state.gemCount < int(_state.gems.size()))
        _state.gems.at(size_t(_state.gemCount++)) = cell;
}

void PartRules::addFlow(int cell) {
    if (_state.flowCount < int(_state.flows.size()))
        _state.flows.at(size_t(_state.flowCount++)) = cell;
}

void PartRules::takeGem() {
    _show.sound(SoundEffect::kGem); // before an extra life's, which the points can bring
    addScore(kGemPoints);
}

void PartRules::takeKey() {
    --_state.keys;
    _show.panelChanged();
    if (_state.keys == 0) {
        _state.setCell(_state.exit, thing::kOpenDoor);
        _show.doorOpens();
    }
    _show.sound(SoundEffect::kKey);
    addScore(kKeyPoints);
}

void PartRules::hint(ProgramText text) {
    _show.message(text);
    _show.messagesEnd();
}

Outcome PartRules::leaveRoom() {
    _show.alLeaves();
    leaveThingsBehind();
    const bool last = _state.roomNumber == kLastRoom;
    if (last)
        leaveLastRoom();
    count((last ? kLastRoomPoints : kRoomPoints) + _state.bonus);
    ++_state.roomNumber; // only now, as the panel gives the old one till the next room comes
    _show.alVanishes(_state.exit);
    if (last)
        return Outcome::kWon;
    if (_state.roomNumber == _numbers.middleScene)
        return Outcome::kMiddleScene;
    startRoom();
    return Outcome::kRoomStarts;
}

void PartRules::addScore(int points) {
    add(points * _worth);
}

void PartRules::countPoints(int points) {
    count(points * _worth);
}

void PartRules::add(int points) {
    const int thousands = _state.score / 1000;
    _state.score += points;
    // The programs look for the 10,000s too, at a digit that isn't carried yet and so never 0
    // (0x6421 in paga1.002, 0x7737 in paga2.002).
    if (_state.score / 1000 != thousands && _state.score / 1000 % 10 == 5)
        addLife();
    if (_state.score > kMostScore)
        _state.score = 0;
    _show.panelChanged();
}

void PartRules::count(int points) {
    constexpr int kThousand = 1000;
    constexpr int kTenThousand = 10000;
    _show.pointsWon(points);
    int tenThousands = points / kTenThousand;
    int rest = points % kTenThousand;
    while (tenThousands || rest) {
        const int counted = tenThousands || rest >= kMostCountedAtOnce ? kMostCountedAtOnce : 1;
        rest -= counted;
        if (rest < 0) {
            // The programs borrow a thousand too many, and one more for each ten thousand still left
            // (0x71dc in paga1.002, 0x95ee in paga2.002, 0x80ea in paga3.002).
            --tenThousands;
            rest += kTenThousand + (tenThousands + 1) * kThousand;
        }
        add(counted);
        // A digit past 9 isn't drawn, and the 0 before it stays.
        _show.pointsLeft(tenThousands * kTenThousand + (rest < kTenThousand ? rest : rest % kThousand));
    }
    _show.pointsCounted();
}

void PartRules::addLife() {
    _state.lives = std::min(_state.lives + 1, kMostLives);
    _show.lifeWon();
}

} // namespace reluva::paganitzu

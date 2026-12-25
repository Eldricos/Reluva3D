// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 1's rules: a room's start and end, and what Al does. The creatures
// are in creatures.cpp and the rooms' own events in room_events.cpp.

#include "engines/paganitzu/game/rules.h"

#include "common/random.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <tuple>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kFirstRoom = 1;
constexpr int kLastRoom = 20;
constexpr int kDarkRoom = 17;
constexpr int kLivesAtStart = 4;
constexpr int kMostLives = 99;
constexpr int kBonusAtStart = 500;
constexpr int kPassesPerBonus = 3;
constexpr int kMostScore = 999999;
constexpr int kWarmUps = 3; // the half steps creatures take before Al comes

constexpr int kKeyPoints = 10;
constexpr int kGemPoints = 50;
constexpr int kWigPoints = 500;
constexpr int kRoomPoints = 1000;
// The program means 15,000, and its borrowing from digit to digit makes it a thousand more (0x71dc).
constexpr int kLastRoomPoints = 16000;
constexpr int kMostCountedAtOnce = 35;

constexpr int kWigOdds = 75; // one step in so many

constexpr bool isBetween(int what, int first, int last) {
    return what >= first && what <= last;
}

/** Where the spiders of the rooms file go as they start, and which side they turn to. */
constexpr std::array<std::pair<int, int>, 4> kSpiderStarts{
    {{kStepRight, kStepDown}, {kStepRight, kStepUp}, {kStepLeft, kStepUp}, {kStepLeft, kStepDown}}};

} // namespace

Rules::Rules(State &state, const Rooms &rooms, Show &show, uint32_t seed)
    : _state(state), _rooms(rooms), _show(show), _random(seed) {
}

void Rules::startGame() {
    _state.roomNumber = kFirstRoom;
    _state.score = 0;
    _state.lives = kLivesAtStart;
    _state.hair = Hair::kOwn;
    _state.wigCell = 0;
    for (Creature &creature : _state.creatures)
        creature.halfWay = false;
    _unkillable = false;
    _worth = 1;
    startRoom();
}

void Rules::startRoom() {
    _halfWay = false;
    _speared = false;
    _state.bonus = kBonusAtStart;
    _state.keys = 0;
    _state.gemCount = 0;
    _state.waterCount = 0;
    _state.creatureCount = 0;
    _state.dark = _state.roomNumber == kDarkRoom;
    // A spider's half step is left as the last room's was, as in the original.
    for (Creature &creature : _state.creatures) {
        creature.kind = Creature::Kind::kNone;
        creature.cell = 1;
        creature.spearRising = false;
    }
    _state.pads.fill({});
    _state.moved = false;
    _state.dead = false;
    if (const Room *room = _rooms.room(size_t(_state.roomNumber)))
        _state.setRoom(*room);
    if (_state.wigCell)
        _state.setCell(_state.wigCell, thing::kWig);
    _show.roomVanishes();

    const auto addCreature = [&](int cell, Creature::Kind kind) -> Creature & {
        Creature &creature = _state.creatures.at(std::min(size_t(_state.creatureCount), State::kMostCreatures - 1));
        _state.creatureCount = std::min(_state.creatureCount + 1, int(State::kMostCreatures));
        creature.cell = cell;
        creature.kind = kind;
        return creature;
    };
    for (const uint16_t index : _rooms.drawOrder()) {
        const int cell = index + 1;
        const int what = _state.cell(cell);
        if (what == thing::kKey) {
            ++_state.keys;
        } else if (what == thing::kGem) {
            _state.gems.at(size_t(_state.gemCount++)) = cell;
        } else if (isBetween(what, thing::kFirstWater, thing::kLastWater) ||
                   isBetween(what, thing::kFirstPipeEnd, thing::kLastPipeEnd)) {
            _state.waters.at(size_t(_state.waterCount++)) = cell;
        } else if (isBetween(what, thing::kFirstSpider, thing::kLastSpider)) {
            Creature &spider = addCreature(cell, Creature::Kind::kSpider);
            std::tie(spider.way, spider.side) = kSpiderStarts.at(size_t(what - thing::kFirstSpider));
        } else if (what == thing::kDoor) {
            _state.exit = cell;
        } else if (what == thing::kSpikes) {
            addCreature(cell, Creature::Kind::kSpikes);
        } else if (what == thing::kSnake) {
            addCreature(cell, Creature::Kind::kSnake);
        } else if (what == thing::kAl) {
            _state.al = cell;
        } else if (isBetween(what, thing::kFirstPad, thing::kLastPad)) {
            Pads &pads = _state.pads.at(size_t(what - thing::kFirstPad));
            (pads.first ? pads.second : pads.first) = cell;
            _state.setCell(cell, thing::kFloor);
        }
        _show.cellAppears(cell);
    }
    _show.panelChanged();

    _state.inscriptionStage = 0;
    _state.hintStage = 0;
    _state.waterShown = {1, _state.waterCount / 2};
    for (int i = 0; i < kWarmUps; ++i) {
        creaturesTurn();
        flowWater();
        _show.roomWarmsUp();
    }
    _state.passes = 0;
    _state.looksRight = true;
    _state.setCell(_state.al, thing::kAl);
    _show.alAppears();
}

void Rules::resume() {
    _halfWay = false;
    _speared = _state.dead;                       // perhaps: a saved game doesn't tell what killed him
    _state.bonus = std::max(_state.bonus - 1, 0); // (0x6b0b)
    _show.panelChanged();
    _show.roomChanged();
}

void Rules::beginPass() {
    ++_state.passes;
}

Outcome Rules::firstHalf(int step) {
    if (const Outcome outcome = alTurn(step); outcome != Outcome::kGoesOn)
        return outcome;
    _state.setCell(_state.al, thing::kAlStands);
    return creaturesTurn();
}

Outcome Rules::secondHalf(int step) {
    if (const Outcome outcome = alTurn(step); outcome != Outcome::kGoesOn)
        return outcome;
    return creaturesTurn();
}

Outcome Rules::endPass() {
    if (_state.passes >= kPassesPerBonus) {
        _state.passes = 0;
        _state.bonus = std::max(_state.bonus - 1, 0);
        _show.panelChanged();
    }
    return roomEvent();
}

void Rules::flowWater() {
    if (!_state.waterCount)
        return;
    for (int &shown : _state.waterShown)
        shown = shown >= _state.waterCount || shown < 0 ? 1 : shown + 1;
    const auto cellOf = [&](int shown) { return _state.waters.at(size_t(shown - 1)); };
    _show.waterFlows(cellOf(_state.waterShown[1]), cellOf(_state.waterShown[0]));
}

void Rules::deadHalf() {
    creaturesTurn();
}

bool Rules::startAgain() {
    finishStep();
    _show.alVanishes(_state.al);
    --_state.lives;
    if (_state.lives < 0)
        return false;
    startRoom();
    return true;
}

Outcome Rules::enterCode(int code) {
    constexpr int kRoomCodes = 700;
    if (code > kRoomCodes && code <= kRoomCodes + kLastRoom) {
        _show.sound(SoundEffect::kFanfare);
        _state.roomNumber = code - kRoomCodes;
        if (_state.hair == Hair::kBald) {
            _state.hair = Hair::kWig;
            _state.wigCell = 0;
        }
        startRoom();
        return Outcome::kRoomStarts;
    }
    switch (code) {
    case 325:
        _state.lives = kMostLives;
        _show.panelChanged();
        break;
    case 642:
        _unkillable = true;
        break;
    case 643:
        _unkillable = false;
        break;
    case 822:
        _worth = 2;
        break;
    case 723:
        _worth = 1;
        break;
    case 589:
        _show.sound(SoundEffect::kFanfare);
        return Outcome::kWon;
    default:
        return Outcome::kGoesOn;
    }
    _show.sound(SoundEffect::kFanfare);
    return Outcome::kGoesOn;
}

Outcome Rules::alTurn(int step) {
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
    if (what == thing::kFloor || what == thing::kRubble) {
        setOff();
    } else if (what == thing::kGem) {
        addScore(kGemPoints * _worth);
        _show.sound(SoundEffect::kGem);
        setOff();
    } else if (what == thing::kKey) {
        takeKey();
        setOff();
    } else if (what == thing::kBoulder) {
        if (pushBoulder(to))
            setOff();
    } else if (isBetween(what, thing::kFirstGemWall, thing::kLastWeakWall)) {
        _state.setCell(to, what <= thing::kLastGemWall ? thing::kGem : thing::kFloor);
        _show.wallBreaks(to);
    } else if (what == thing::kWig) {
        _state.wigCell = 0;
        _state.hair = Hair::kWig;
        _show.sound(SoundEffect::kKey);
        addScore(kWigPoints * _worth);
        setOff();
    } else if (what == thing::kDoor) {
        hint(ProgramText::kDoorShut);
    } else if (what == thing::kOpenDoor) {
        return leaveRoom();
    }
    return Outcome::kGoesOn;
}

void Rules::setOff() {
    const int from = _state.al;
    _state.setCell(from, thing::kFloor);
    _state.al += _state.step;
    _state.setCell(_state.al, thing::kAl);
    _halfWay = true;
    _show.alSetsOff(from);
    // Whichever way he goes, as long as he looks to the right (0x32c0).
    if (_state.hair == Hair::kWig && _state.looksRight && _state.cell(_state.al - 1) == thing::kFloor &&
        random::below(_random, kWigOdds) == 0) {
        _state.hair = Hair::kBald;
        _state.wigCell = _state.al - 1;
        _state.setCell(_state.wigCell, thing::kWig);
        _show.wigFlies(_state.wigCell);
    }
}

void Rules::finishStep() {
    if (!_halfWay)
        return;
    _halfWay = false;
    _show.alArrives();
}

bool Rules::pushBoulder(int from) {
    const int to = from + _state.step;
    const int behind = _state.cell(to);
    // Water in the top or bottom row takes none, and nor does a corner (0x36b4).
    const bool intoWater =
        isBetween(behind, thing::kFirstWater, thing::kLastWater) && to > kRoomColumns && to < kCells - kRoomColumns;
    if (to <= 1 || to >= kCells || (behind != thing::kFloor && !intoWater))
        return false;
    // A creature is there though the cell is empty: Al steps on the spot (0x44de).
    if (std::ranges::any_of(_state.creatures, [&](const Creature &creature) {
            return creature.kind != Creature::Kind::kNone && creature.cell == to;
        })) {
        _state.step = 0;
        return true;
    }
    if (!intoWater) {
        _state.setCell(to, thing::kBoulder);
        _show.boulderMoves(from, to);
        return true;
    }
    if (columnOf(to) != 0 && columnOf(to) != kRoomColumns - 1)
        _state.setCell(to, thing::kFloor);
    _show.boulderSinks(from, to);
    return true;
}

void Rules::takeKey() {
    --_state.keys;
    _show.panelChanged();
    if (_state.keys == 0) {
        _state.setCell(_state.exit, thing::kOpenDoor);
        _show.doorOpens();
    }
    _show.sound(SoundEffect::kKey);
    addScore(kKeyPoints * _worth);
}

Outcome Rules::leaveRoom() {
    _show.alLeaves();
    if (_state.hair != Hair::kOwn) {
        _state.hair = Hair::kWig;
        _state.wigCell = 0;
    }
    ++_state.roomNumber;
    const bool last = _state.roomNumber > kLastRoom;
    if (last && _state.hair != Hair::kOwn)
        hint(ProgramText::kHairGrows);
    countPoints((last ? kLastRoomPoints : kRoomPoints) + _state.bonus);
    _show.alVanishes(_state.exit);
    if (last)
        return Outcome::kWon;
    startRoom();
    return Outcome::kRoomStarts;
}

void Rules::addScore(int points) {
    const int thousands = _state.score / 1000;
    _state.score += points;
    // The program looks for the 10,000s too, at a digit that isn't carried yet and so never 0 (0x6421).
    if (_state.score / 1000 != thousands && _state.score / 1000 % 10 == 5)
        addLife();
    if (_state.score > kMostScore)
        _state.score = 0;
    _show.panelChanged();
}

void Rules::countPoints(int points) {
    _show.pointsWon(points);
    while (points > 0) {
        const int counted = points >= kMostCountedAtOnce ? kMostCountedAtOnce : 1;
        points -= counted;
        addScore(counted);
        _show.pointsLeft(points);
    }
    _show.pointsCounted();
}

void Rules::addLife() {
    _state.lives = std::min(_state.lives + 1, kMostLives);
    _show.lifeWon();
}

} // namespace reluva::paganitzu

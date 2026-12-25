// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 3's rules for a room's start, for what Al meets and carries, and for
// his curse and the other world. The creatures are in creatures.cpp and the
// rooms' own events in room_events.cpp.

#include "engines/paganitzu/part3/rules.h"

#include "common/random.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::paganitzu::part3 {

namespace {

constexpr PartNumbers kNumbers{.al = thing::kAl,
                               .alStands = thing::kAl,
                               .lives = State::kLivesAtStart,
                               .boulder = thing::kBoulder,
                               .firstFlowing = thing::kFirstOoze,
                               .lastFlowing = thing::kLastOoze,
                               .lastCellFirst = true,
                               .middleScene = 0,
                               .firstCode = 801,
                               .singleCode = 923};

constexpr int kGemPoints = 30;
constexpr int kOtherGemPoints = 50;

constexpr int kSleepersRoom = 14;
constexpr int kTouchesToWake = 2; // and the next does

constexpr int kCurseHalves = 100;
constexpr int kCurseOdds = 260;

constexpr int kRoomInTwo = 20; // it has another set of cells for its second half
constexpr int kSecondHalf = 100;
constexpr size_t kSecondHalfsRoom = 29;

constexpr bool isBetween(int what, int first, int last) {
    return what >= first && what <= last;
}

constexpr bool isStatue(int what) {
    return isBetween(what, thing::kDoor, thing::kLastOneWay) || isBetween(what, thing::kFixedEmpty, thing::kLooseEmpty);
}

/** The step that a one-way passage doesn't let Al in by (0x38f7). */
constexpr int barredStep(int what) {
    constexpr std::array kBarred{kStepDown, kStepRight, kStepUp, kStepLeft};
    return kBarred.at(size_t(what - thing::kFirstOneWay));
}

/** Where the runners of the rooms file go as they start, and which side they turn to (0x092a). */
constexpr std::array<std::pair<int, int>, 8> kStarts{{{kStepUp, kStepLeft},
                                                      {kStepUp, kStepRight},
                                                      {kStepDown, kStepLeft},
                                                      {kStepDown, kStepRight},
                                                      {kStepRight, kStepUp},
                                                      {kStepLeft, kStepUp},
                                                      {kStepRight, kStepDown},
                                                      {kStepLeft, kStepDown}}};

/** The other world's cells, by the room it's entered from (0x916f). */
constexpr size_t otherWorldOf(int room) {
    return room == 13 ? 27 : room == 19 ? 28 : room == 20 ? 26 : 25;
}

} // namespace

Rules::Rules(State &state, const Rooms &rooms, Show &show, uint32_t seed)
    : PartRules(state, rooms, show, kNumbers), _state(state), _rooms(rooms), _show(show), _random(seed) {
}

void Rules::prepareGame() {
    _state.world = World::kOrdinary;
    _state.event = 0;
    _state.curse = Curse::kNone;
}

void Rules::prepareRoom() {
    std::optional<size_t> cells;
    if (_state.world == World::kOther)
        cells = otherWorldOf(_state.roomNumber);
    else if (_state.event == kSecondHalf)
        cells = kSecondHalfsRoom;
    if (cells)
        if (const Room *room = _rooms.room(*cells))
            _state.setRoom(*room);

    _state.creatureCount = 0;
    // Their ways are left as the last room's were, as in the original.
    for (Creature &creature : _state.creatures)
        creature = {.way = creature.way, .side = creature.side};
    _state.statueCount = 0;
    _state.oneWayCount = 0;
    _state.hasRedBall = false;
    _state.hasBlueBall = false;
    if (_state.curse != Curse::kNone)
        _state.curse = Curse::kWaiting;
    _state.curseCount = 0;
    _state.blocks.fill(0);
    _state.oldBlocks.fill(0);
    _shove = 0;
    _blockPasses = 0;
}

void Rules::warmUp() {
    _state.event = _state.roomNumber == kRoomInTwo && _state.event == kSecondHalf ? 1 : 0;
    if (_state.world != World::kOrdinary)
        _show.worldSettles();
    if (_state.world != World::kOther)
        _state.world = World::kOrdinary;
}

void Rules::leaveThingsBehind() {
    _state.world = World::kOrdinary;
}

void Rules::resume() {
    _shove = 0;
    _blockPasses = 0;
    PartRules::resume();
}

// In the other world Al only goes back, at no cost (0x31a6).
bool Rules::startAgain() {
    if (_state.world != World::kOther || _state.dead)
        return PartRules::startAgain();
    leaveOtherWorld();
    return true;
}

void Rules::addStatue(int cell) {
    if (_state.statueCount < int(_state.statues.size()))
        _state.statues.at(size_t(_state.statueCount++)) = cell;
}

void Rules::addRunner(int cell, int number) {
    _state.setCell(cell, thing::kFloor);
    if (_state.creatureCount >= int(State::kMostCreatures))
        return;
    Creature &runner = _state.creatures.at(size_t(_state.creatureCount++));
    runner.kind = _state.world == World::kOther ? Creature::Kind::kDevil : Creature::Kind::kWorm;
    runner.cell = cell;
    std::tie(runner.way, runner.side) = kStarts.at(size_t(number));
}

void Rules::placeThing(int cell, int what) {
    if (what == thing::kGem) {
        ++_state.keys;
        addGem(cell);
    } else if (thing::isOoze(what)) {
        addFlow(cell);
    } else if (isBetween(what, thing::kFirstRunner, thing::kLastRunner)) {
        addRunner(cell, what - thing::kFirstRunner);
    } else if (what == thing::kShooter) {
        if (_state.creatureCount < int(State::kMostCreatures)) {
            Creature &shooter = _state.creatures.at(size_t(_state.creatureCount++));
            shooter.kind = Creature::Kind::kShooter;
            shooter.cell = cell;
        }
    } else if (thing::isOneWay(what)) {
        if (_state.oneWayCount < int(_state.oneWays.size()))
            _state.oneWays.at(size_t(_state.oneWayCount++)) = {cell, what - thing::kFirstOneWay + 1};
        addStatue(cell);
    } else if (isStatue(what) && what != thing::kFixedEmpty && what != thing::kLooseEmpty) {
        if (what == thing::kDoor)
            _state.exit = cell;
        addStatue(cell);
    } else if (what == thing::kAl) {
        _state.al = cell;
    }
}

Outcome Rules::alTurn(int step) {
    Outcome outcome = Outcome::kGoesOn;
    if (!_state.isDevil() || _state.dead) {
        outcome = PartRules::alTurn(_shove && step == -_shove ? 0 : step);
    } else if (step) {
        _state.step = step;
        if (step == kStepRight || step == kStepLeft)
            _state.looksRight = step == kStepRight;
        jump();
    }
    if (_state.isDevil() && !_state.dead) { // it may have struck just now
        _show.alFlickers();
        _state.curse = _state.curse == Curse::kStruck ? Curse::kStruckToo : Curse::kStruck;
    }
    _shove = 0;
    return outcome;
}

void Rules::closeAlsCell() {
    if (!_state.dead)
        PartRules::closeAlsCell();
}

Outcome Rules::meet(int cell, int what) {
    if (what == thing::kRubble) {
        setOff();
    } else if (what == thing::kGem) {
        return takeGem();
    } else if (thing::isOneWay(what)) {
        if (_state.step != barredStep(what))
            setOff();
        else if (_state.hasBlueBall && !_shove)
            turnOneWay(cell);
    } else if (what == thing::kLooseEmpty) {
        pushStatue(cell);
    } else if (what == thing::kFixedRed || what == thing::kLooseRed) {
        takeBall(cell, true);
    } else if (what == thing::kFixedBlue || what == thing::kLooseBlue) {
        takeBall(cell, false);
    } else if (thing::isOoze(what)) {
        if (_state.hasRedBall) {
            _state.hasRedBall = false;
            _state.setCell(cell, thing::kFloor);
            _show.oozeGoes(cell);
        }
    } else if (what == thing::kFixedEmpty) {
        if (_state.roomNumber == kSleepersRoom && _state.curse == Curse::kNone)
            wakeSleeper();
    } else if (what == thing::kDoor) {
        hint(ProgramText::kDoorShut);
    }
    return Outcome::kGoesOn;
}

Outcome Rules::takeGem() {
    --_state.keys;
    _show.panelChanged();
    if (_state.keys == 0) {
        if (_state.world == World::kOther)
            return winOtherWorld();
        // Its statue may have been broken (0x787f).
        if (_state.cell(_state.exit) == thing::kDoor) {
            _state.setCell(_state.exit, thing::kFirstOpenDoor);
            _show.sound(SoundEffect::kDoorOpens);
        }
    }
    _show.sound(SoundEffect::kGem);
    addScore(_state.world == World::kOther ? kOtherGemPoints : kGemPoints);
    setOff();
    return Outcome::kGoesOn;
}

void Rules::turnOneWay(int cell) {
    constexpr int kWays = 4;
    _state.hasBlueBall = false;
    for (int i = 0; i < _state.oneWayCount; ++i)
        if (OneWay &passage = _state.oneWays.at(size_t(i)); passage.cell == cell)
            passage.way = passage.way == 1 ? kWays : passage.way - 1;
    _state.setCell(cell, thing::kFloor); // till the creatures' turn
    _show.oneWayTurns(cell);
}

void Rules::takeBall(int cell, bool isRed) {
    if (_state.hasRedBall || _state.hasBlueBall)
        return;
    (isRed ? _state.hasRedBall : _state.hasBlueBall) = true;
    const int what = _state.cell(cell);
    const bool isFixed = what == thing::kFixedRed || what == thing::kFixedBlue;
    _state.setCell(cell, isFixed ? thing::kFixedEmpty : thing::kLooseEmpty);
    _show.ballTaken(cell);
}

// 0x6bb2
bool Rules::pushBoulder(int from) {
    const int to = from + _state.step;
    const int behind = _state.cell(to);
    if (to <= 1 || to >= kCells || (behind != thing::kFloor && !thing::isOneWay(behind)))
        return false;
    if (hasCreature(to) || (thing::isOneWay(behind) && barredStep(behind) == _state.step)) {
        _state.step = 0;
        return false;
    }
    _state.setCell(to, thing::kBoulder);
    _show.boulderMoves(from, to);
    return true;
}

// 0x6e27
void Rules::pushStatue(int from) {
    const int to = from + _state.step;
    if (to <= 1 || to >= kCells || _state.cell(to) != thing::kFloor)
        return;
    if (hasCreature(to)) {
        _state.step = 0; // he steps on the spot
    } else {
        _state.setCell(to, thing::kLooseEmpty);
        _state.setCell(from, thing::kFloor);
        _show.statueMoves(from, to);
        breakStatues(to);
    }
    setOff();
}

/** One just pushed to a cell beside others, the way out's among them, is gone and they with it. */
void Rules::breakStatues(int cell) {
    std::vector<int> broken{cell};
    for (const int step : {kStepUp, kStepRight, kStepLeft, kStepDown})
        if (isStatue(_state.cell(cell + step)))
            broken.push_back(cell + step);
    if (broken.size() == 1)
        return;
    for (const int gone : broken) {
        _state.setCell(gone, thing::kFloor);
        for (int i = 0; i < _state.oneWayCount; ++i)
            if (OneWay &passage = _state.oneWays.at(size_t(i)); passage.cell == gone)
                passage.cell = 1; // where there's always a wall
    }
    _show.statuesBreak(broken);
}

// 0x419b
void Rules::wakeSleeper() {
    if (_state.curseCount < kTouchesToWake) {
        ++_state.curseCount;
        hint(ProgramText::kSleeper);
        return;
    }
    for (const ProgramText text : {ProgramText::kWoken, ProgramText::kPunished, ProgramText::kCursed,
                                   ProgramText::kBecomesDevil, ProgramText::kBegone})
        _show.message(text);
    _show.messagesEnd();
    turnCurse(Curse::kStruck);
}

// 0x8fd5
Outcome Rules::enterOtherWorld() {
    _state.world = World::kOther;
    _show.worldTurns();
    startRoom();
    return Outcome::kRoomStarts;
}

// 0x91fd
Outcome Rules::leaveOtherWorld() {
    _state.world = World::kBack;
    _show.worldTurns();
    startRoom();
    return Outcome::kRoomStarts;
}

// 0x93c9
Outcome Rules::winOtherWorld() {
    constexpr int kLives = 3;
    // The program means 5,000, twice that for a code, and 20,000 more after the last room, and its borrowing from
    // digit to digit makes it more (0x94a6, 0x80db).
    constexpr int kPoints = 5000;
    constexpr int kDoublePoints = 11000;
    constexpr int kLastPoints = 28000;
    constexpr int kLastDoublePoints = 23000;
    setOff();
    ++_state.roomNumber;
    _state.world = World::kWon;
    _show.worldWon();
    finishStep();
    for (int i = 0; i < kLives; ++i)
        addLife();
    const bool last = _state.roomNumber > kLastRoom;
    const int points = last ? (isDouble() ? kLastDoublePoints : kLastPoints) : isDouble() ? kDoublePoints : kPoints;
    count(points + _state.bonus);
    if (last)
        return Outcome::kWon;
    _show.worldTurns();
    startRoom();
    return Outcome::kRoomStarts;
}

// 0x967f, 0x978d
void Rules::turnCurse(Curse curse) {
    finishStep();
    _state.curse = curse;
    if (_state.isDevil())
        _state.curseCount = 0;
    _show.curseTurns();
}

/** At the end of each half step it may strike, and in time it lets go. */
void Rules::curseTurn() {
    if (_state.curse == Curse::kWaiting && random::below(_random, kCurseOdds) == 0 &&
        _state.world == World::kOrdinary && !_state.dead)
        turnCurse(Curse::kStruck);
    if (_state.isDevil() && ++_state.curseCount > kCurseHalves)
        turnCurse(Curse::kWaiting);
}

/** As a devil, Al goes anywhere but where he's told to (0x3617). */
void Rules::jump() {
    const int from = _state.al;
    _state.setCell(from, thing::kFloor);
    _state.al = randomFloor(from, true);
    _state.setCell(_state.al, thing::kAl);
    _show.alJumps(from);
}

} // namespace reluva::paganitzu::part3

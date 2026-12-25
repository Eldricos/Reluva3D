// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The creatures' part of Part 3's rules: worms, shooters, and the other
// world's devils (docs/engines/paganitzu/systems/creatures.md).

#include "engines/paganitzu/part3/rules.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace reluva::paganitzu::part3 {

namespace {

bool isWorm(const Creature &creature) {
    return creature.kind == Creature::Kind::kWorm || creature.kind == Creature::Kind::kStuckWorm;
}

} // namespace

bool Rules::hasCreature(int cell) const {
    return std::ranges::any_of(_state.creatures, [&](const Creature &creature) {
        return creature.kind != Creature::Kind::kNone && creature.cell == cell;
    });
}

Outcome Rules::creaturesTurn() {
    _show.creaturesTurn();
    openOneWays();
    for (int i = 0; i < _state.creatureCount; ++i) {
        Creature &creature = _state.creatures.at(size_t(i));
        Outcome outcome = Outcome::kGoesOn;
        switch (creature.kind) {
        case Creature::Kind::kNone:
            break;
        case Creature::Kind::kShooter:
            outcome = shoot(creature);
            break;
        case Creature::Kind::kWorm:
        case Creature::Kind::kStuckWorm:
        case Creature::Kind::kDevil:
            outcome = move(creature);
            break;
        }
        if (outcome != Outcome::kGoesOn)
            return outcome; // those after it miss their turn
    }
    moveDoor();
    curseTurn();
    return Outcome::kGoesOn;
}

/** A one-way passage is there again once whatever was in it has gone (0x4a6f). */
void Rules::openOneWays() {
    for (int i = 0; i < _state.oneWayCount; ++i) {
        const OneWay &passage = _state.oneWays.at(size_t(i));
        if (_state.cell(passage.cell) != thing::kFloor)
            continue;
        _state.setCell(passage.cell, passage.what());
        _show.oneWayShows(passage);
    }
}

// 0x8d36
void Rules::moveDoor() {
    const int was = _state.cell(_state.exit);
    if (!thing::isOpenDoor(was))
        return;
    _state.setCell(_state.exit, was == thing::kOpenDoorB ? thing::kOpenDoorA : was + 1);
    _show.doorMoves(was);
}

Outcome Rules::move(Creature &creature) {
    if (creature.kind != Creature::Kind::kStuckWorm) {
        creature.was = {creature.was[1], creature.was[2], creature.cell};
        if (creature.halfWay)
            creature.tail = {creature.cell, creature.tail[0], creature.tail[1]};
    }
    if (!creature.halfWay && !turn(creature))
        return Outcome::kGoesOn;

    const bool isStuck = creature.kind == Creature::Kind::kStuckWorm;
    if (isWorm(creature)) {
        if (creature.halfWay || isStuck)
            shoveAl(creature);
    } else if (const int apart = std::abs(_state.al - creature.cell);
               !_state.dead && (apart == 1 || apart == kRoomColumns)) {
        return leaveOtherWorld();
    }
    if (!creature.halfWay && !isStuck) {
        setsOff(creature);
    } else {
        creature.halfWay = false;
        if (!isStuck) {
            _show.creatureArrives(creature);
        } else if (creature.was[0]) {
            _show.wormWriggles(creature);
            return Outcome::kGoesOn;
        }
    }
    if (isWorm(creature))
        dragTail(creature);
    return Outcome::kGoesOn;
}

/** Has it look for where it goes next; false for one that turns back, and does so only the next time. */
bool Rules::turn(Creature &creature) {
    if (findWay(creature.cell, creature.way, creature.side)) {
        if (creature.kind == Creature::Kind::kStuckWorm)
            creature.kind = Creature::Kind::kWorm;
        return true;
    }
    if (isWorm(creature)) {
        creature.kind = Creature::Kind::kStuckWorm;
        return true;
    }
    creature.way = -creature.way;
    creature.side = -creature.side;
    return false;
}

void Rules::setsOff(Creature &creature) {
    const bool isDevil = creature.kind == Creature::Kind::kDevil;
    const int from = creature.cell;
    if (isDevil && _state.cell(from) == thing::kDevil)
        _state.setCell(from, thing::kFloor);
    creature.cell += creature.way;
    if (isDevil)
        _state.setCell(creature.cell, thing::kDevil);
    creature.halfWay = true;
    _show.creatureSetsOff(creature, from);
}

/** The cells a worm's in and has just been in are closed to all, till it has left them behind. */
void Rules::dragTail(const Creature &worm) {
    _state.setCell(worm.tail[0], thing::kTail);
    if (_state.cell(worm.tail[1]) == thing::kTail)
        _state.setCell(worm.tail[1], thing::kTailEnd);
    if (_state.cell(worm.tail[2]) == thing::kTailEnd)
        _state.setCell(worm.tail[2], thing::kFloor);
}

/** A worm come to Al, or stuck beside him, pushes him a cell on if there's room; one of them in a half (0x4f48, 0x6544). */
void Rules::shoveAl(const Creature &worm) {
    if (_shove || _state.dead || _state.isDevil())
        return;
    if (worm.cell == _state.al) {
        _shove = worm.way;
    } else {
        for (const int step : {kStepRight, kStepUp, kStepDown, kStepLeft})
            if (worm.cell + step == _state.al && (worm.way == step || worm.kind == Creature::Kind::kStuckWorm)) {
                _shove = step;
                break;
            }
    }
    if (!_shove)
        return;
    const int from = _state.al;
    if (_state.cell(from + _shove) != thing::kFloor) {
        _shove = 0;
        return;
    }
    finishStep();
    _state.setCell(from, thing::kFloor);
    _state.al += _shove;
    _state.setCell(_state.al, thing::kAl);
    _show.alShoved(from);
}

// 0x5ed3
Outcome Rules::shoot(const Creature &shooter) {
    _show.shooterMoves(shooter.cell);
    if (_state.dead || _state.isDevil() || isUnkillable())
        return Outcome::kGoesOn;
    const int apart = std::abs(_state.al - shooter.cell);
    if (apart != 1 && apart != kRoomColumns) {
        if (!hasInSight(shooter))
            return Outcome::kGoesOn;
        finishStep();
        _show.shooterFires(shooter.cell);
    }
    return die();
}

/** Whether nothing but floor and ooze is between it and Al, in one line. */
bool Rules::hasInSight(const Creature &shooter) const {
    int step = 0;
    if (columnOf(shooter.cell) == columnOf(_state.al))
        step = kRoomColumns;
    else if (rowOf(shooter.cell) == rowOf(_state.al))
        step = 1;
    else
        return false;
    if (shooter.cell > _state.al)
        step = -step;
    for (int cell = shooter.cell + step; cell != _state.al; cell += step)
        if (const int what = _state.cell(cell); what != thing::kFloor && !thing::isOoze(what))
            return false;
    return true;
}

// 0x2b10
Outcome Rules::die() {
    finishStep();
    _state.setCell(_state.al, thing::kFloor);
    _state.dead = true;
    _show.alDies();
    return Outcome::kDied;
}

} // namespace reluva::paganitzu::part3

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The creatures' part of Part 2's rules: crawlers, wraiths and burners
// (docs/engines/paganitzu/systems/creatures.md).

#include "engines/paganitzu/part2/rules.h"

#include <cstddef>
#include <cstdlib>

namespace reluva::paganitzu::part2 {

namespace {

constexpr int kUnseenWraithsRoom = 20; // where they leave no mark in the room

} // namespace

Outcome Rules::creaturesTurn() {
    _show.creaturesTurn();
    if (const Outcome outcome = amuletTurn(); outcome != Outcome::kGoesOn)
        return outcome;
    for (int i = 0; i < _state.creatureCount; ++i) {
        Creature &creature = _state.creatures.at(size_t(i));
        Outcome outcome = Outcome::kGoesOn;
        switch (creature.kind) {
        case Creature::Kind::kNone:
            break;
        case Creature::Kind::kBurner:
            outcome = burn(creature);
            break;
        case Creature::Kind::kCrawler:
        case Creature::Kind::kStuckCrawler:
        case Creature::Kind::kWraith:
            outcome = move(creature);
            break;
        }
        if (outcome != Outcome::kGoesOn)
            return outcome; // those after it miss their turn
    }
    return Outcome::kGoesOn;
}

Outcome Rules::move(Creature &creature) {
    if (creature.kind != Creature::Kind::kStuckCrawler) {
        creature.was = {creature.was[1], creature.was[2], creature.cell};
        if (creature.halfWay)
            creature.tail = {creature.cell, creature.tail[0], creature.tail[1]};
    }
    if (!creature.halfWay && !turn(creature))
        return Outcome::kGoesOn;

    const bool isStuck = creature.kind == Creature::Kind::kStuckCrawler;
    const bool goes = !creature.halfWay && !isStuck;
    const int apart = std::abs(_state.al - creature.cell);
    if (!_state.dead && !isUnkillable() && (apart == 1 || apart == kRoomColumns || (goes && apart == 0))) {
        creature.kind = Creature::Kind::kNone;
        return die();
    }
    if (goes) {
        setsOff(creature);
    } else {
        creature.halfWay = false;
        if (!isStuck)
            _show.creatureArrives(creature);
        else if (creature.was[0]) {
            _show.crawlerWriggles(creature);
            return Outcome::kGoesOn;
        }
    }
    if (creature.kind != Creature::Kind::kWraith)
        dragTail(creature);
    return Outcome::kGoesOn;
}

/** Has it look for where it goes next; false for one that turns back, and does so only the next time. */
bool Rules::turn(Creature &creature) {
    if (findWay(creature.cell, creature.way, creature.side)) {
        if (creature.kind == Creature::Kind::kStuckCrawler)
            creature.kind = Creature::Kind::kCrawler;
        return true;
    }
    if (creature.kind != Creature::Kind::kWraith) {
        creature.kind = Creature::Kind::kStuckCrawler;
        return true;
    }
    creature.way = -creature.way;
    creature.side = -creature.side;
    return false;
}

void Rules::setsOff(Creature &creature) {
    const bool isWraith = creature.kind == Creature::Kind::kWraith;
    const int from = creature.cell;
    if (isWraith && _state.cell(from) == thing::kWraith)
        _state.setCell(from, thing::kFloor);
    creature.cell += creature.way;
    if (isWraith && _state.roomNumber < kUnseenWraithsRoom)
        _state.setCell(creature.cell, thing::kWraith);
    creature.halfWay = true;
    _show.creatureSetsOff(creature, from);
    if (isWraith)
        for (const int step : {creature.way, -creature.way, creature.side, -creature.side})
            if (moveLever(creature.cell + step))
                break;
}

/** The cells a crawler's in and has just been in are closed to all, till it has left them behind. */
void Rules::dragTail(const Creature &crawler) {
    _state.setCell(crawler.tail[0], thing::kTail);
    if (_state.cell(crawler.tail[1]) == thing::kTail)
        _state.setCell(crawler.tail[1], thing::kTailEnd);
    if (_state.cell(crawler.tail[2]) == thing::kTailEnd)
        _state.setCell(crawler.tail[2], thing::kFloor);
}

// 0x6241
Outcome Rules::burn(const Creature &burner) {
    const int what = _state.cell(burner.cell);
    const bool up = what >= thing::kFirstFloorBurner && what <= thing::kLastFloorBurner;
    if (!up && (what < thing::kFirstCeilingBurner || what > thing::kLastCeilingBurner))
        return Outcome::kGoesOn;
    const size_t number = size_t(what - (up ? thing::kFirstFloorBurner : thing::kFirstCeilingBurner));
    const bool lever = (up ? _state.ceilingLevers : _state.floorLevers).at(number);
    bool &lit = (up ? _state.floorBurners : _state.ceilingBurners).at(number);
    const int flame = burner.cell + (up ? kStepUp : kStepDown);
    if (lit && !lever)
        _show.burnerGoesOut(flame);
    lit = lever;
    if (!lit)
        return Outcome::kGoesOn;
    _show.burnerFlames(flame, up);
    if (flame != _state.al || _state.dead || isUnkillable())
        return Outcome::kGoesOn;
    _state.setCell(_state.al, thing::kFloor);
    return die();
}

// 0x3675
Outcome Rules::die() {
    finishStep();
    if (_state.cell(_state.al) != thing::kFloor) {
        _state.setCell(_state.al, thing::kFloor);
        _show.alVanishes(_state.al);
    }
    _state.dead = true;
    _show.alDies();
    return Outcome::kDied;
}

} // namespace reluva::paganitzu::part2

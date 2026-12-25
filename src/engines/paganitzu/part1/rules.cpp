// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 1's rules for a room's start and end, and for what Al meets. The
// creatures are in creatures.cpp and the rooms' own events in
// room_events.cpp.

#include "engines/paganitzu/part1/rules.h"

#include "common/random.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <tuple>
#include <utility>

namespace reluva::paganitzu::part1 {

namespace {

constexpr PartNumbers kNumbers{.al = thing::kAl,
                               .alStands = paganitzu::thing::kAlStands,
                               .lives = 4,
                               .boulder = thing::kBoulder,
                               .firstFlowing = thing::kFirstWater,
                               .lastFlowing = thing::kLastWater,
                               .lastCellFirst = false,
                               .middleScene = 0,
                               .firstCode = 701,
                               .singleCode = 723};

constexpr int kDarkRoom = 17;
constexpr int kWarmUps = 3; // the half steps creatures take before Al comes
constexpr int kWigPoints = 500;
constexpr int kWigOdds = 75; // one step in so many

constexpr bool isBetween(int what, int first, int last) {
    return what >= first && what <= last;
}

/** Where the spiders of the rooms file go as they start, and which side they turn to. */
constexpr std::array<std::pair<int, int>, 4> kSpiderStarts{
    {{kStepRight, kStepDown}, {kStepRight, kStepUp}, {kStepLeft, kStepUp}, {kStepLeft, kStepDown}}};

} // namespace

Rules::Rules(State &state, const Rooms &rooms, Show &show, uint32_t seed)
    : PartRules(state, rooms, show, kNumbers), _state(state), _show(show), _random(seed) {
}

void Rules::prepareGame() {
    _state.hair = Hair::kOwn;
    _state.wigCell = 0;
    for (Creature &creature : _state.creatures)
        creature.halfWay = false;
}

void Rules::prepareRoom() {
    _speared = false;
    _state.creatureCount = 0;
    _state.dark = _state.roomNumber == kDarkRoom;
    _state.inscriptionStage = 0;
    // A spider's half step is left as the last room's was, as in the original.
    for (Creature &creature : _state.creatures) {
        creature.kind = Creature::Kind::kNone;
        creature.cell = 1;
        creature.spearRising = false;
    }
    _state.pads.fill({});
    if (_state.wigCell)
        _state.setCell(_state.wigCell, thing::kWig);
}

Creature &Rules::addCreature(int cell, Creature::Kind kind) {
    Creature &creature = _state.creatures.at(std::min(size_t(_state.creatureCount), State::kMostCreatures - 1));
    _state.creatureCount = std::min(_state.creatureCount + 1, int(State::kMostCreatures));
    creature.cell = cell;
    creature.kind = kind;
    return creature;
}

void Rules::placeThing(int cell, int what) {
    if (what == thing::kKey) {
        ++_state.keys;
    } else if (what == thing::kGem) {
        addGem(cell);
    } else if (isBetween(what, thing::kFirstWater, thing::kLastWater) ||
               isBetween(what, thing::kFirstPipeEnd, thing::kLastPipeEnd)) {
        addFlow(cell);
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
}

void Rules::warmUp() {
    for (int i = 0; i < kWarmUps; ++i) {
        creaturesTurn();
        flow();
        _show.roomWarmsUp();
    }
}

void Rules::resume() {
    _speared = _state.dead; // perhaps: a saved game doesn't tell what killed him
    PartRules::resume();
}

void Rules::leaveThingsBehind() {
    if (_state.hair == Hair::kOwn)
        return;
    _state.hair = Hair::kWig;
    _state.wigCell = 0;
}

void Rules::leaveLastRoom() {
    if (_state.hair != Hair::kOwn)
        hint(ProgramText::kHairGrows);
}

Outcome Rules::meet(int cell, int what) {
    if (what == thing::kRubble) {
        setOff();
    } else if (what == thing::kGem) {
        takeGem();
        setOff();
    } else if (what == thing::kKey) {
        takeKey();
        setOff();
    } else if (isBetween(what, thing::kFirstGemWall, thing::kLastWeakWall)) {
        _state.setCell(cell, what <= thing::kLastGemWall ? thing::kGem : thing::kFloor);
        _show.wallBreaks(cell);
    } else if (what == thing::kWig) {
        _state.wigCell = 0;
        _state.hair = Hair::kWig;
        _show.sound(SoundEffect::kKey);
        addScore(kWigPoints);
        setOff();
    } else if (what == thing::kDoor) {
        hint(ProgramText::kDoorShut);
    }
    return Outcome::kGoesOn;
}

void Rules::setOff() {
    PartRules::setOff();
    // Whichever way he goes, as long as he looks to the right (0x32c0).
    if (_state.hair == Hair::kWig && _state.looksRight && _state.cell(_state.al - 1) == thing::kFloor &&
        random::below(_random, kWigOdds) == 0) {
        _state.hair = Hair::kBald;
        _state.wigCell = _state.al - 1;
        _state.setCell(_state.wigCell, thing::kWig);
        _show.wigFlies(_state.wigCell);
    }
}

bool Rules::hasCreature(int cell) const {
    return std::ranges::any_of(_state.creatures, [&](const Creature &creature) {
        return creature.kind != Creature::Kind::kNone && creature.cell == cell;
    });
}

void Rules::sinkBoulder(int from, int to) {
    if (columnOf(to) != 0 && columnOf(to) != kRoomColumns - 1)
        _state.setCell(to, thing::kFloor);
    _show.boulderSinks(from, to);
}

} // namespace reluva::paganitzu::part1

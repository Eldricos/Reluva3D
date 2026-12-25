// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 2's rules for a room's start, and for what Al meets and carries.
// The creatures are in creatures.cpp and the rooms' own events in
// room_events.cpp.

#include "engines/paganitzu/part2/rules.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace reluva::paganitzu::part2 {

namespace {

constexpr PartNumbers kNumbers{.al = thing::kAl,
                               .alStands = paganitzu::thing::kAlStands,
                               .lives = 4,
                               .boulder = thing::kBoulder,
                               .firstFlowing = thing::kFirstLava,
                               .lastFlowing = thing::kLastLava,
                               .lastCellFirst = false,
                               .middleScene = 11,
                               .firstCode = 701,
                               .singleCode = 823};

constexpr int kAmuletPoints = 20;

// The first five of each kind of lever start up, and the first five burners lit; the last burner of each kind is
// never one (0x0add on).
constexpr int kStartingOn = 5;
constexpr int kBurners = 9;

// When an amulet starts to blink, and when it goes off: 0.99 and 2 seconds (0x6987, 0x69b8).
constexpr uint64_t kSoonTicks = 19;
constexpr uint64_t kGoesOffTicks = 37;

constexpr bool isBetween(int what, int first, int last) {
    return what >= first && what <= last;
}

/** Where the crawlers and wraiths of the rooms file go as they start, and which side they turn to (0x0ca5). */
constexpr std::array<std::pair<int, int>, 4> kStarts{
    {{kStepUp, kStepRight}, {kStepDown, kStepRight}, {kStepLeft, kStepUp}, {kStepRight, kStepUp}}};

/** What an amulet takes with it (0x6be4). */
constexpr bool isBlownAway(int what) {
    return what == thing::kFloor || isBetween(what, thing::kFirstFullWall, thing::kLastWeakWall) ||
           isBetween(what, thing::kRubble, thing::kBoulder) || what == thing::kAl;
}

} // namespace

Rules::Rules(State &state, const Rooms &rooms, Show &show)
    : PartRules(state, rooms, show, kNumbers), _state(state), _show(show) {
}

void Rules::prepareGame() {
    _state.masksDealt = false;
}

void Rules::prepareRoom() {
    _state.creatureCount = 0;
    // Their ways are left as the last room's were, as in the original.
    for (Creature &creature : _state.creatures)
        creature = {.way = creature.way, .side = creature.side};
    _state.ceilingLevers.fill(false);
    _state.floorLevers.fill(false);
    _state.floorBurners.fill(false);
    _state.ceilingBurners.fill(false);
    _state.amulets = 0;
    _state.amuletCell = 0;
    _state.events.fill(0);
    _wraithsCarried = 0;
}

void Rules::resume() {
    // The clock's time that a saved game has for an amulet is another hour's: it goes off at once, as in the original.
    _amuletPutAt.reset();
    _wraithsCarried = 0;
    PartRules::resume();
}

void Rules::addCreature(int cell, Creature::Kind kind, int way, int side) {
    if (_state.creatureCount >= int(State::kMostCreatures))
        return;
    Creature &creature = _state.creatures.at(size_t(_state.creatureCount++));
    creature.cell = cell;
    creature.kind = kind;
    if (way) {
        creature.way = way;
        creature.side = side;
    }
}

void Rules::placeThing(int cell, int what) {
    const auto start = [&](State::Levers &on, int first) { on.at(size_t(what - first)) = what - first < kStartingOn; };
    const auto startBurner = [&](State::Levers &lit, int first) {
        if (what - first >= kBurners)
            return;
        addCreature(cell, Creature::Kind::kBurner);
        start(lit, first);
    };
    const auto startCreature = [&](Creature::Kind kind, int first) {
        const auto [way, side] = kStarts.at(size_t(what - first));
        addCreature(cell, kind, way, side);
        _state.setCell(cell, thing::kFloor);
    };
    const bool isFull = isBetween(what, thing::kFirstFullWall, thing::kLastFullWall);
    if (what == thing::kKey || (isFull && (what - thing::kFirstFullWall) % 4 == thing::kKey - thing::kGem)) {
        ++_state.keys;
    } else if (what == thing::kGem) {
        addGem(cell);
    } else if (isBetween(what, thing::kFirstLava, thing::kLastLava)) {
        addFlow(cell);
    } else if (isBetween(what, thing::kFirstCrawler, thing::kLastCrawler)) {
        startCreature(Creature::Kind::kCrawler, thing::kFirstCrawler);
    } else if (isBetween(what, thing::kFirstWraith, thing::kLastWraith)) {
        startCreature(Creature::Kind::kWraith, thing::kFirstWraith);
    } else if (isBetween(what, thing::kFirstFloorBurner, thing::kLastFloorBurner)) {
        startBurner(_state.floorBurners, thing::kFirstFloorBurner);
    } else if (isBetween(what, thing::kFirstCeilingBurner, thing::kLastCeilingBurner)) {
        startBurner(_state.ceilingBurners, thing::kFirstCeilingBurner);
    } else if (isBetween(what, thing::kFirstCeilingLever, thing::kLastCeilingLever)) {
        start(_state.ceilingLevers, thing::kFirstCeilingLever);
    } else if (isBetween(what, thing::kFirstFloorLever, thing::kLastFloorLever)) {
        start(_state.floorLevers, thing::kFirstFloorLever);
    } else if (what == thing::kDoor) {
        _state.exit = cell;
    } else if (what == thing::kAl) {
        _state.al = cell;
    }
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
    } else if (what == thing::kAmulet || what == thing::kHauntedAmulet) {
        _show.sound(SoundEffect::kAmulet);
        ++_state.amulets;
        if (what == thing::kHauntedAmulet)
            ++_wraithsCarried;
        addScore(kAmuletPoints);
        setOff();
    } else if (what == thing::kMask) {
        addLife();
        setOff();
    } else if (isBetween(what, thing::kFirstFullWall, thing::kLastWeakWall)) {
        const int left = thing::kGem + (what - thing::kFirstFullWall) % 4;
        _state.setCell(cell, what <= thing::kLastFullWall ? left : thing::kFloor);
        _show.wallBreaks(cell);
    } else if (isBetween(what, thing::kFirstDoor, thing::kDoor)) {
        hint(ProgramText::kDoorShut);
    } else {
        moveLever(cell);
    }
    return Outcome::kGoesOn;
}

/** False if there's no lever in the cell. */
bool Rules::moveLever(int cell) {
    const int what = _state.cell(cell);
    bool *lever = nullptr;
    if (isBetween(what, thing::kFirstCeilingLever, thing::kLastCeilingLever))
        lever = &_state.ceilingLevers.at(size_t(what - thing::kFirstCeilingLever));
    else if (isBetween(what, thing::kFirstFloorLever, thing::kLastFloorLever))
        lever = &_state.floorLevers.at(size_t(what - thing::kFirstFloorLever));
    if (!lever)
        return false;
    *lever = !*lever;
    _show.leverMoves(cell);
    return true;
}

bool Rules::hasCreature(int cell) const {
    return std::ranges::any_of(_state.creatures, [&](const Creature &creature) {
        return creature.kind != Creature::Kind::kNone && creature.cell == cell;
    });
}

void Rules::sinkBoulder(int from, int to) {
    _show.boulderSinks(from, to); // and the lava stays
}

bool Rules::useThing() {
    if (_state.dead || alIsHalfWay() || _state.amulets <= 0 || _state.amuletCell)
        return false;
    _state.amuletCell = _state.al;
    _amuletPutAt = _show.tick();
    --_state.amulets;
    _show.sound(SoundEffect::kPutDown);
    _show.panelChanged();
    return true;
}

Outcome Rules::amuletTurn() {
    if (!_state.amuletCell)
        return Outcome::kGoesOn;
    const uint64_t lain = _amuletPutAt ? _show.tick() - *_amuletPutAt : kGoesOffTicks;
    if (lain >= kGoesOffTicks)
        return goOff();
    _show.amuletLies(_state.amuletCell, lain >= kSoonTicks);
    return Outcome::kGoesOn;
}

// 0x6a61
Outcome Rules::goOff() {
    while (_state.amuletCell) {
        const int middle = std::exchange(_state.amuletCell, 0);
        std::vector<int> gone;
        for (const int row : {kStepUp, 0, kStepDown})
            for (const int column : {kStepLeft, 0, kStepRight}) {
                const int cell = middle + row + column;
                if (!isCell(cell) || !isBlownAway(_state.cell(cell)))
                    continue;
                gone.push_back(cell);
                if (_state.cell(cell) == thing::kAmulet)
                    _state.amuletCell = cell; // goes off next
            }
        for (const int cell : gone)
            _state.setCell(cell, thing::kFloor);
        _show.cellsTurn(gone);
        if (_wraithsCarried > 0) {
            --_wraithsCarried;
            addCreature(middle, Creature::Kind::kWraith, kStepLeft, kStepUp);
        }
        if (_state.cell(_state.al) != thing::kFloor)
            continue;
        if (!isUnkillable()) {
            _state.amuletCell = 0;
            return die();
        }
        _state.setCell(_state.al, thing::kAl);
        _show.alWithstands();
    }
    return Outcome::kGoesOn;
}

} // namespace reluva::paganitzu::part2

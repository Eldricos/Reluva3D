// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 2's rooms' own events, at the end of a pass
// (docs/engines/paganitzu/systems/room-events.md).

#include "engines/paganitzu/part2/rules.h"

#include <array>
#include <cstddef>
#include <vector>

namespace reluva::paganitzu::part2 {

namespace {

constexpr int kHintPoints = 500;

/** The cell in each room where Al finds its hint. */
constexpr std::array<int, 20> kHintCells{175, 168, 119, 128, 33, 82,  169, 48,  159, 64,
                                         167, 106, 19,  155, 67, 113, 52,  126, 64,  159};

} // namespace

// Al may be dead: the events go on, and a hint is found all the same.
Outcome Rules::roomEvent() {
    const auto lever = [](const State::Levers &levers, int number) { return levers.at(size_t(number - 1)); };
    if (_state.roomNumber == 16)
        leversOfRoom16();
    if (findHint())
        return Outcome::kGoesOn;
    switch (_state.roomNumber) {
    case 3:
        if (_state.amulets > 0 && _state.events[0] == 0) {
            _state.events[0] = 1;
            hint(ProgramText::kAmulets);
        }
        break;
    case 6:
        leversOfRoom6();
        break;
    case 11:
        if (lever(_state.floorLevers, 6) && !_state.masksDealt) {
            _state.masksDealt = true;
            turnAll(thing::kGem, thing::kMask);
        }
        break;
    case 15:
        leversOfRoom15();
        break;
    case 16:
        spreadBoulders();
        break;
    case 17:
        if (lever(_state.floorLevers, 6) && _state.events[0] == 0) {
            _state.events[0] = 1;
            _state.exit = 178;
            _state.setCell(_state.exit, thing::kDoor);
            _state.setCell(176, 2);
            _show.wayOutMoves();
        }
        break;
    default:
        break;
    }
    return Outcome::kGoesOn;
}

bool Rules::findHint() {
    const int room = _state.roomNumber;
    if (room < 1 || room > int(kHintCells.size()) || _state.al != kHintCells.at(size_t(room - 1)) || _state.hintStage)
        return false;
    _state.hintStage = 1;
    _state.setCell(_state.al, thing::kAl);
    _show.hintFound(room);
    countPoints(kHintPoints);
    _show.roomChanged();
    return true;
}

/** Everything of one kind in the room turns into another (0xa359). */
void Rules::turnAll(int from, int to) {
    std::vector<int> cells;
    for (int cell = 1; cell <= kCells; ++cell)
        if (_state.cell(cell) == from)
            cells.push_back(cell);
    if (cells.empty())
        return;
    for (const int cell : cells)
        _state.setCell(cell, to);
    _show.cellsTurn(cells);
}

/**
 * The first lever starts up and the sixth down; once one is moved to be like
 * the other a wall closes behind Al, and moving the other lets the wraiths loose.
 */
void Rules::leversOfRoom6() {
    constexpr int kWallCell = 135;
    constexpr int kWraithsCell = 23;
    constexpr int kLoose = 3; // from here on it counts nine wraiths
    constexpr int kAllOut = 12;
    const bool first = _state.ceilingLevers[0];
    const bool sixth = _state.ceilingLevers[5];
    int &stage = _state.events[0];
    if (stage == 0 && first == sixth) {
        stage = first ? 1 : 2;
        _state.setCell(kWallCell, thing::kLastWall);
        _show.wallCloses(kWallCell);
    }
    if ((stage == 1 && !first) || (stage == 2 && sixth))
        stage = kLoose;
    if (stage >= kLoose && stage < kAllOut) {
        ++stage;
        _state.setCell(kWraithsCell, thing::kFloor);
        _show.cellsTurn(std::array{kWraithsCell});
        addCreature(kWraithsCell, Creature::Kind::kWraith, kStepLeft, kStepUp);
    }
}

void Rules::leversOfRoom15() {
    constexpr int kUpperRow = 100;
    constexpr int kLowerRow = 116;
    constexpr int kCorridor = 9; // cells of each row that the walls leave empty
    constexpr int kSafeCell = 106;
    constexpr int kDreamCell = 121;
    int &stage = _state.events[0];
    if (_state.ceilingLevers[9] && stage == 0) {
        stage = 1;
        _state.creatures[0].kind = Creature::Kind::kNone;
        _state.creatures[6].kind = Creature::Kind::kNone;
        for (const int row : {kUpperRow, kLowerRow}) {
            _state.setCell(row, thing::kLastWall);
            for (int cell = row + 1; cell <= row + kCorridor; ++cell)
                _state.setCell(cell, thing::kFloor);
        }
        _show.wallsSlide();
    }
    if (stage != 1)
        return;
    if (_state.al == kSafeCell) {
        stage = 2;
    } else if (_state.al == kDreamCell) {
        stage = 2;
        finishStep();
        _show.alDreams([&] {
            const Outcome outcome = creaturesTurn();
            flow();
            return outcome == Outcome::kGoesOn;
        });
        if (_state.dead) // by an amulet put down before
            return;
        _state.al = kDreamCell - 1;
        _state.setCell(kDreamCell - 1, thing::kFloor);
        _state.setCell(kDreamCell, thing::kFloor);
    }
}

void Rules::leversOfRoom16() {
    const State::Levers &levers = _state.floorLevers;
    auto &[first, second, sixth, seventh] = _state.events;
    if (!levers[0] && first == 0) {
        first = 1;
        turnAll(thing::kRubble, thing::kFirstWall);
    }
    if (!levers[1] && second == 0) {
        second = 1;
        turnAll(thing::kFirstWall, thing::kRubble);
        turnAll(thing::kFloor, thing::kBoulder);
    }
    if (levers[5] && sixth == 0) {
        sixth = 1;
        turnAll(thing::kAmulet, thing::kBoulder);
    }
    if (levers[6] && seventh == 0) {
        seventh = 1;
        turnAll(thing::kGem, 3);
        turnAll(thing::kBoulder, thing::kFirstWall);
    }
}

/** With the way out open, room 16's sixth lever makes gems of nearly all, and boulders wherever Al leaves floor. */
void Rules::spreadBoulders() {
    constexpr int kWayOut = 33;
    constexpr int kSpreading = 2;
    constexpr int kSpent = 3;
    int &stage = _state.events[2];
    if (_state.floorLevers[5] && stage == 1) {
        stage = _state.cell(kWayOut) == thing::kOpenDoor ? kSpreading : kSpent;
        if (stage == kSpreading)
            for (const int from : {thing::kBoulder, thing::kFloor, thing::kRubble})
                turnAll(from, thing::kGem);
    }
    if (stage == kSpreading)
        turnAll(thing::kFloor, thing::kBoulder);
}

} // namespace reluva::paganitzu::part2

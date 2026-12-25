// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Part 3's rooms' own events, at the end of a pass
// (docs/engines/paganitzu/systems/room-events.md).

#include "engines/paganitzu/part3/rules.h"

#include "common/random.h"

#include <array>
#include <cstddef>

namespace reluva::paganitzu::part3 {

namespace {

/** The original draws for ever in a room with no place left, which only a damaged saved game has. */
constexpr int kMostDraws = 10'000;

} // namespace

void Rules::tell(std::initializer_list<int> messages) {
    for (const int number : messages)
        _show.message(number);
    _show.messagesEnd();
}

/** A cell with nothing in it, away from the room's top and bottom rows; `from` if none turns up. */
int Rules::randomFloor(int from, bool orOneWay) {
    constexpr int kFirst = 16;
    constexpr int kCount = 160;
    for (int i = 0; i < kMostDraws; ++i) {
        const int cell = kFirst + int(random::below(_random, kCount));
        const int what = _state.cell(cell);
        if (what == thing::kFloor || (orOneWay && thing::isOneWay(what)))
            return cell;
    }
    return from;
}

// Al may be dead: the events go on, but he goes nowhere.
Outcome Rules::roomEvent() {
    if (_state.world != World::kOrdinary)
        return Outcome::kGoesOn;
    const int al = _state.al;
    const bool isAble = !_state.isDevil();
    const bool enters = isAble && !_state.dead;
    int &event = _state.event;
    // The way out's own cell, its statue broken.
    if (al == _state.exit && enters)
        return enterOtherWorld();
    switch (_state.roomNumber) {
    case 1:
        if (event == 0 && isAble) {
            event = 1;
            tell({251});
        }
        if (event == 1 && isAble && al == 71) {
            event = 2;
            _state.setCell(88, thing::kFloor); // the statue they're about, back at once unless something hides it
            tell({254, 268});
        }
        break;
    case 4:
        if (event == 0 && isAble && (al == 104 || al == 105)) {
            event = 1;
            tell({285, 290});
        }
        break;
    case 5:
        if (event == 0 && isAble) {
            event = 1;
            tell({295});
        }
        if (event == 1 && isAble && (al == 146 || al == 163)) {
            event = 2;
            tell({297});
        }
        break;
    case 6:
        if (event == 0 && isAble && _state.hasRedBall) {
            event = 1;
            tell({305});
        }
        break;
    case 8:
        if (event == 0) {
            event = 1;
            tell({311, 314});
        }
        break;
    case 13:
        if (isAble)
            room13();
        if (enters && al == 81)
            return enterOtherWorld();
        break;
    case 14:
        if (isAble)
            room14();
        break;
    case 15:
        room15();
        break;
    case 19:
        if (event == 0 && isAble && _state.cell(173) == thing::kFloor && _state.cell(35) == thing::kGem)
            event = 1;
        if (event == 1 && enters && al == 35)
            return enterOtherWorld();
        break;
    case 20:
        return room20();
    default:
        break;
    }
    return Outcome::kGoesOn;
}

/** Al's second visit to a cell takes the walls away from a way to the other world. */
void Rules::room13() {
    constexpr int kVisited = 164;
    constexpr std::array kWalls{83, 82, 81};
    int &event = _state.event;
    if (event == 0 && _state.al == kVisited)
        event = 1;
    if (event == 1 && _state.cell(kVisited) == thing::kFloor)
        event = 2;
    if (event == 2 && _state.al == kVisited) {
        event = 3;
        for (const int cell : kWalls)
            _state.setCell(cell, thing::kFloor);
        _show.wallsVanish(kWalls);
    }
}

/** A statue pushed into a gap in the ooze's floor lets it out, and there's a way across. */
void Rules::room14() {
    constexpr int kGap = 61;
    int &event = _state.event;
    if (const int al = _state.al; event == 0 && (al == 84 || al == 99 || al == 101 || al == 116)) {
        event = 1;
        tell({317});
    }
    if (event != 1 || _state.cell(kGap) != thing::kLooseEmpty)
        return;
    event = 2;
    constexpr int kWide = 8;
    constexpr int kTop = 5;
    for (int i = 0; i < kWide; ++i) {
        _state.setCell(kTop + i, thing::kBlock);
        _state.setCell(kTop + kStepDown + i, thing::kFloor);
        _state.setCell(kTop + 2 * kStepDown + i, thing::kFloor);
        _state.flows.at(size_t(i)) = kTop + i;
    }
    _state.flowCount = 0;
    _show.oozeDrains();
}

/** The way out, once open, goes elsewhere every so often. */
void Rules::room15() {
    constexpr int kPasses = 15;
    int &event = _state.event;
    const int door = _state.cell(_state.exit);
    if (event == 0 && thing::isOpenDoor(door)) {
        const int from = _state.exit;
        _state.setCell(from, thing::kFloor);
        _state.exit = randomFloor(from, false);
        _state.setCell(_state.exit, door);
        event = kPasses;
        _show.doorHops(from);
    }
    if (event > 0)
        --event;
}

/** Its blocks move about till Al has found a cell once the way out's open: the room is then another. */
Outcome Rules::room20() {
    constexpr int kSecondHalf = 100;
    constexpr int kFound = 163;
    constexpr std::array kPlaced{10, 12, 14}; // passes since the last ones, for each step
    int &event = _state.event;
    const bool isAble = !_state.isDevil();
    ++_blockPasses;
    if (event == 0) {
        for (size_t step = 0; step < kPlaced.size(); ++step) {
            if (_blockPasses != kPlaced.at(step))
                continue;
            if (step == 0)
                placeBlocks();
            if (step == kPlaced.size() - 1) {
                _blockPasses = 0;
                for (size_t i = 0; i < _state.blocks.size(); ++i) {
                    _state.setCell(_state.oldBlocks.at(i), thing::kFloor);
                    _state.setCell(_state.blocks.at(i), thing::kBlock);
                }
            }
            _show.blocksMove(int(step));
            break;
        }
        if (_state.al == kFound && thing::isOpenDoor(_state.cell(_state.exit)) && isAble && !_state.dead) {
            event = kSecondHalf;
            tell({319});
            startRoom();
            return Outcome::kRoomStarts;
        }
    }
    if (event == 1) {
        event = 2;
        tell({321});
    }
    if (event == 2 && isAble && !_state.dead && (_state.al == 136 || _state.al == 137))
        return enterOtherWorld();
    return Outcome::kGoesOn;
}

/** One in each row but the outer ones; that of the row above Al keeps to one side of him (0x2568). */
void Rules::placeBlocks() {
    constexpr int kRows = 8;
    constexpr int kFirstRow = 2;
    constexpr int kFirstColumn = 2;
    constexpr int kColumns = 12;
    const int alsColumn = columnOf(_state.al);
    for (int i = 0; i < kRows; ++i) {
        int &block = _state.blocks.at(size_t(i));
        if (block && _state.cell(block) == thing::kBlock)
            _state.oldBlocks.at(size_t(i)) = block;
        const int row = kFirstRow + i;
        const bool isAboveAl = rowOf(_state.al) == row + 1;
        const auto isFree = [&](int column, int what) {
            if (!isAboveAl)
                return what == thing::kFloor;
            if (what == thing::kGem)
                return false;
            // The original has the first exception alone, and hangs with Al further right than the last column.
            return i % 2 == 0 ? column <= alsColumn || column == kFirstColumn
                              : column >= alsColumn || column == kFirstColumn + kColumns - 1;
        };
        for (int draw = 0; draw < kMostDraws; ++draw) {
            const int column = kFirstColumn + int(random::below(_random, kColumns));
            const int cell = row * kRoomColumns + column + 1;
            if (!isFree(column, _state.cell(cell)))
                continue;
            block = cell;
            _state.setCell(block, thing::kBlock);
            break;
        }
    }
}

} // namespace reluva::paganitzu::part3

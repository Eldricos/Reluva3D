// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The rooms' own events, Rules' part at the end of a pass
// (docs/engines/paganitzu/systems/room-events.md).

#include "engines/paganitzu/game/rules.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace reluva::paganitzu {

namespace {

constexpr int kInscriptionPoints = 500;

/** An inscription, found by standing on a cell. */
struct Inscription {
    int room;
    int cell;
    int message;
    int standsOn = 0; ///< In room 8, where Al is put as the cell turns to wall; so it's never found twice.
};

constexpr std::array<Inscription, 11> kInscriptions{{{1, 117, 96},
                                                     {2, 105, 99},
                                                     {4, 84, 419},
                                                     {7, 24, 103},
                                                     {8, 48, 106, 47},
                                                     {8, 117, 109, 118},
                                                     {8, 145, 112, 146},
                                                     {8, 85, 115, 84},
                                                     {11, 110, 117},
                                                     {14, 28, 123},
                                                     {15, 49, 120}}};

constexpr std::array<int, 4> kPadRooms{8, 9, 14, 18};
constexpr std::array<int, 4> kCrushingCells{69, 72, 75, 78}; // room 16's

} // namespace

Outcome Rules::roomEvent() {
    const int room = _state.roomNumber;
    const auto hintOnce = [&](int number) {
        if (_state.hintStage != 0)
            return false;
        _state.hintStage = 1;
        hint(number);
        return true;
    };
    if (std::ranges::find(kPadRooms, room) != kPadRooms.end() && usePads())
        return Outcome::kGoesOn;
    if (room == 7 && _state.hintStage == 0) {
        _state.hintStage = 1;
        _show.message(65);
        hint(68);
    }
    if (const Inscription *found = std::ranges::find_if(
            kInscriptions, [&](const Inscription &i) { return i.room == room && i.cell == _state.al; });
        found != kInscriptions.end() && (found->standsOn || _state.inscriptionStage == 0)) {
        readInscription(found->message, found->standsOn);
        return Outcome::kGoesOn;
    }

    switch (room) {
    case 1:
        hintOnce(62);
        break;
    case 4:
    case 5:
        if (_state.hintStage == 0) {
            _state.hintStage = 1;
            hint(room == 4 ? ProgramText::kTrapSpiders : ProgramText::kUseBoulders);
        }
        break;
    case 11:
        if (hintOnce(71) || _state.al != 18 || _state.hintStage != 1)
            break;
        _state.hintStage = 2;
        if (_state.cell(31) == thing::kFloor) {
            _show.message(74);
            hint(77);
        } else {
            hint(79);
        }
        break;
    case 14:
        return wigRoom();
    case 15:
        if (_state.cell(156) == thing::kGem && _state.hintStage == 0)
            breakPipe();
        break;
    case 16:
        return slidingWalls();
    case 17:
        if (!hintOnce(83) && _state.cell(162) == thing::kFloor && _state.dark)
            lightRoom();
        break;
    case 19:
        hintOnce(89);
        // A step begun in the pass's first half has left 67 there by now, and shows nothing (0x24d1).
        if (_state.cell(86) == thing::kAl && _state.hintStage == 1) {
            _state.hintStage = 2;
            hint(91);
        }
        break;
    default:
        break;
    }
    return Outcome::kGoesOn;
}

void Rules::hint(int number) {
    _show.message(number);
    _show.messagesEnd();
}

void Rules::hint(ProgramText text) {
    _show.message(text);
    _show.messagesEnd();
}

bool Rules::usePads() {
    if (_state.moved)
        return false;
    // Each pair's first, then each one's second: rooms 9, 14 and 18 have one pair (0x1138).
    for (const bool fromFirst : {true, false})
        for (const Pads &pads : _state.pads) {
            const int from = fromFirst ? pads.first : pads.second;
            const int to = fromFirst ? pads.second : pads.first;
            if (from != _state.al || to < 1 || to > kCells)
                continue;
            finishStep();
            _state.setCell(from, thing::kFloor);
            _state.al = to;
            _state.moved = true;
            _show.padMovesAl(from);
            return true;
        }
    return false;
}

void Rules::readInscription(int message, int standsOn) {
    _state.setCell(_state.al, thing::kAl);
    _show.inscriptionFound(message);
    if (standsOn) {
        _state.setCell(_state.al, thing::kLastWall);
        _state.al = standsOn;
    } else {
        _state.inscriptionStage = 1;
    }
    if (_state.roomNumber == 11)
        addLife();
    if (_state.roomNumber == 15)
        for (int i = 0; i < 3; ++i)
            addLife();
    if (_state.roomNumber == 14)
        _state.hair = Hair::kWig;
    _show.inscriptionRead();
    countPoints(kInscriptionPoints * _worth);
    _show.roomChanged();
}

Outcome Rules::wigRoom() {
    if (_state.inscriptionStage == 1) {
        _state.setCell(_state.al, thing::kFloor);
        _state.inscriptionStage = 2;
        hint(80);
        return Outcome::kGoesOn;
    }
    if (_state.inscriptionStage == 2 && _state.al == 29) {
        _state.inscriptionStage = 3;
        finishStep();
        // Where it lies isn't noted, so it's lost if the room is started again (0x1e92).
        _state.hair = Hair::kBald;
        _state.setCell(28, thing::kWig);
        _show.wigFlies(28);
        _show.alLooksBack();
        _show.messageInMiddle(82);
        _show.messagesEnd();
        return Outcome::kGoesOn;
    }
    if (_state.al != 31 && _state.al != 145)
        _state.hintStage = 0;
    return Outcome::kGoesOn;
}

void Rules::breakPipe() {
    _state.hintStage = 1;
    _state.setCell(155, thing::kBrokenPipe);
    _show.pipeBreaks();
    for (int cell = 147; cell <= 154; ++cell)
        _state.setCell(cell, thing::kFloor);
    for (const int cell : {131, 115, 99})
        _state.setCell(cell, thing::kFloor);
    _state.setCell(83, 35); // the water ends here now
}

Outcome Rules::slidingWalls() {
    if (std::ranges::find(kCrushingCells, _state.al) != kCrushingCells.end()) {
        _show.wallCrushesAl();
        _state.setCell(_state.al - 2, thing::kFloor);
        die(Death::kWall);
        return Outcome::kDied;
    }
    if (_state.cell(66) != thing::kBoulder || _state.cell(67) != 3)
        return Outcome::kGoesOn;
    _show.wallsOpen();
    for (const int cell : {67, 70, 73, 76, 79, 26})
        _state.setCell(cell, thing::kFloor);
    for (const int cell : kCrushingCells)
        _state.setCell(cell, thing::kFirstWall);
    return Outcome::kGoesOn;
}

void Rules::lightRoom() {
    hint(86);
    _state.dark = false;
    _state.setCell(_state.al, thing::kAlLit);
    _show.roomChanged();
}

} // namespace reluva::paganitzu

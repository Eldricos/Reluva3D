// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::paganitzu {

/**
 * What a cell of Part 1's rooms holds, as the rooms file and saved games
 * number it (docs/engines/paganitzu/formats/rooms.md#part-1s-things).
 */
namespace thing {
constexpr int kFloor = 0;
constexpr int kFirstWall = 1;
constexpr int kLastWall = 4;
constexpr int kFirstGemWall = 5; ///< Breaks, and leaves a gem.
constexpr int kLastGemWall = 6;
constexpr int kFirstWeakWall = 7; ///< Breaks, and leaves nothing.
constexpr int kLastWeakWall = 8;
constexpr int kKey = 9;
constexpr int kGem = 10;
constexpr int kBoulder = 11;
constexpr int kFirstStraightPipe = 19;
constexpr int kLastStraightPipe = 20;
constexpr int kFirstPipeEnd = 25;
constexpr int kLastPipeEnd = 26;
constexpr int kBrokenPipe = 27;
constexpr int kFirstWater = 29;
constexpr int kLastWater = 37;
constexpr int kFirstSpider = 38;
constexpr int kSpider = 40; ///< Any spider, once it has moved.
constexpr int kLastSpider = 41;
constexpr int kDoor = 42; ///< The way out, shut.
constexpr int kSpikes = 43;
constexpr int kSnake = 44;
constexpr int kUnseenWall = 45;
constexpr int kRubble = 46;
constexpr int kAl = 47; ///< As he sets off, and where he starts.
constexpr int kWig = 48;
constexpr int kSpearShaft = 49;
constexpr int kAlLit = 50;    ///< Al, when room 17's light has just come on.
constexpr int kAlStands = 67; ///< Al, as the creatures move.
constexpr int kFirstPad = 71;
constexpr int kLastPad = 82;
constexpr int kOpenDoor = 100;
} // namespace thing

/** The cells are numbered from 1 at the top left, 16 to a row, as in the original and its pages. */
///@{
constexpr int kCells = kRoomColumns * kRoomRows;
constexpr int columnOf(int cell) {
    return (cell - 1) % kRoomColumns;
}
constexpr int rowOf(int cell) {
    return (cell - 1) / kRoomColumns;
}
///@}

/** One of a room's spiders, snakes and spikes. */
struct Creature {
    enum class Kind : uint8_t { kNone = 0, kSpider = 1, kSnake = 3, kSpikes = 4 };
    Kind kind = Kind::kNone;
    int cell = 1;
    int way = 0;  ///< A spider's: from its cell to the one it goes for, 1, -1, 16 or -16.
    int side = 0; ///< A spider's: to the one on the side it turns to.
    bool halfWay = false;
    bool spearRising = false;
    int spear = 0; ///< The cell its spear has come to.
};

/** What became of Al's hair in room 14. */
enum class Hair { kOwn = 0, kWig = 1, kBald = 2 };

/** Two pads, each taking Al to the other; 0 where the room has none. */
struct Pads {
    int first = 0;
    int second = 0;
};

/**
 * Part 1's game as it stands: what a saved game keeps
 * (docs/engines/paganitzu/formats/saves.md). Lists keep what an earlier
 * room left in them past their counts, as the original's do.
 */
struct State {
    static constexpr size_t kMostCreatures = 15;
    static constexpr size_t kMostSpikes = 12; ///< The spears a saved game has places for.

    int roomNumber = 1;
    int al = 1;
    int exit = 1;
    int score = 0;
    int lives = 4;   ///< Those after the one being played.
    int bonus = 500; ///< Left of the room's.
    int keys = 0;    ///< Still to find.

    int creatureCount = 0;
    std::array<Creature, kMostCreatures> creatures;
    int gemCount = 0;
    std::array<int, kCells> gems{}; ///< Their cells, taken ones too.
    int waterCount = 0;
    std::array<int, kCells> waters{};
    std::array<int, 2> waterShown{1, 0}; ///< Places in `waters`, from 1, that were drawn last.
    std::array<Pads, thing::kLastPad - thing::kFirstPad + 1> pads;

    Hair hair = Hair::kOwn;
    int wigCell = 0; ///< Where the wig lies; 0 for nowhere.
    bool dark = false;
    bool moved = false; ///< By a pad, which then doesn't work until he tries to move.
    bool dead = false;
    bool looksRight = true;
    int step = 0;             ///< The last one Al took: 1, -1, 16 or -16.
    int hintStage = 0;        ///< How far the room's hints have come.
    int inscriptionStage = 0; ///< How far its inscription has.
    int passes = 0;           ///< Since the bonus last fell.

    /** What a cell holds; a wall for one outside the room. */
    int cell(int number) const { return number >= 1 && number <= kCells ? _cells.at(size_t(number - 1)) : 1; }
    void setCell(int number, int what) {
        if (number >= 1 && number <= kCells)
            _cells.at(size_t(number - 1)) = uint16_t(what);
    }
    const Room &room() const { return _cells; }
    void setRoom(const Room &room) { _cells = room; }

private:
    Room _cells{};
};

} // namespace reluva::paganitzu

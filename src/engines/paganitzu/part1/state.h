// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu::part1 {

/**
 * What a cell of Part 1's rooms holds, as the rooms file and saved games
 * number it (docs/engines/paganitzu/formats/rooms.md#part-1s-things).
 */
namespace thing {
using paganitzu::thing::kAlStands;
using paganitzu::thing::kFloor;
using paganitzu::thing::kOpenDoor;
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
constexpr int kAlLit = 50; ///< Al, when room 17's light has just come on.
constexpr int kFirstPad = 71;
constexpr int kLastPad = 82;
} // namespace thing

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

/** Part 1's game as it stands. */
struct State : PartState {
    static constexpr size_t kMostCreatures = 15;
    static constexpr size_t kMostSpikes = 12; ///< The spears a saved game has places for.

    void clear() override { *this = {}; }
    std::vector<uint8_t> save() const override;
    Error load(std::span<const uint8_t> file) override;

    int creatureCount = 0;
    std::array<Creature, kMostCreatures> creatures;
    std::array<Pads, thing::kLastPad - thing::kFirstPad + 1> pads;

    Hair hair = Hair::kOwn;
    int wigCell = 0; ///< Where the wig lies; 0 for nowhere.
    bool dark = false;
    int inscriptionStage = 0; ///< How far the room's inscription has come.
};

} // namespace reluva::paganitzu::part1

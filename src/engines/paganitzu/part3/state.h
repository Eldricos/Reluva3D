// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu::part3 {

/**
 * What a cell of Part 3's rooms holds, as the rooms file and saved games
 * number it (docs/engines/paganitzu/formats/rooms.md#part-3s-things).
 */
namespace thing {
using paganitzu::thing::kFloor;
constexpr int kFirstOoze = 20;
constexpr int kLastOoze = 28;
constexpr int kGem = 29;
constexpr int kBoulder = 30;
constexpr int kDoor = 31; ///< The statue that the way out is behind.
/** Statues that hold a ball, and may not be pushed. */
///@{
constexpr int kFixedRed = 32;
constexpr int kFixedBlue = 33;
///@}
constexpr int kFirstOneWay = 34; ///< Four ways: up, left, down and right (OneWay).
constexpr int kLastOneWay = 37;
constexpr int kAl = 39;
constexpr int kShooter = 40;     ///< As a room starts, and as long as it stays.
constexpr int kFirstRunner = 41; ///< Worms, or in the other world devils, eight ways; only as a room starts.
constexpr int kLastRunner = 48;
constexpr int kBlock = 49; ///< A wall like any other, that room 20 moves about.
constexpr int kRubble = 50;
constexpr int kFixedEmpty = 51;
/** Statues that hold a ball, and may be pushed once it's taken. */
///@{
constexpr int kLooseRed = 52;
constexpr int kLooseBlue = 53;
///@}
constexpr int kLooseEmpty = 54;
/** The way out, open: a number for each picture as it opens, and then these two in turn. */
///@{
constexpr int kFirstOpenDoor = 90;
constexpr int kOpenDoorA = 99;
constexpr int kOpenDoorB = 100;
///@}

/** What creatures leave in the cells they're in, as they go. */
///@{
constexpr int kTailEnd = 42;
constexpr int kTail = 43;
constexpr int kDevil = 40;
///@}

constexpr bool isOneWay(int what) {
    return what >= kFirstOneWay && what <= kLastOneWay;
}
constexpr bool isOoze(int what) {
    return what >= kFirstOoze && what <= kLastOoze;
}
constexpr bool isOpenDoor(int what) {
    return what >= kFirstOpenDoor && what <= kOpenDoorB;
}
} // namespace thing

/** One of a room's worms, devils and shooters. */
struct Creature {
    enum class Kind : uint8_t { kNone = 0, kWorm = 1, kShooter = 2, kDevil = 3, kStuckWorm = 5 };
    Kind kind = Kind::kNone;
    int cell = 1;
    int way = 0;  ///< From its cell to the one it goes for, 1, -1, 16 or -16.
    int side = 0; ///< To the one on the side it turns to.
    bool halfWay = false;
    std::array<int, 3> was{};  ///< Its cells in the last three half steps, the oldest first; 0 for none yet.
    std::array<int, 3> tail{}; ///< The cells it last came to, the newest first; likewise.
};

/** A cell that can be entered from three sides only. */
struct OneWay {
    int cell = 0;
    int way = 0; ///< 1 to 4: up, left, down and right, the way it lets go; what the cell holds is as far from
                 ///< the first of them.
    int what() const { return thing::kFirstOneWay + way - 1; }
};

/** Where Al is: the room, or its other world. */
enum class World : uint8_t {
    kOrdinary = 0,
    kOther = 1,
    kBack = 2, ///< As a room starts again after its other world,
    kWon = 3,  ///< and as the next does, the other world's gems all found.
};

/** The sleeper's curse. */
enum class Curse : uint8_t {
    kNone = 0,
    kWaiting = 1, ///< It strikes by chance.
    /** Al is a devil, as one of its two pictures. */
    ///@{
    kStruck = 2,
    kStruckToo = 3,
    ///@}
};

/** Part 3's game as it stands. */
struct State : PartState {
    static constexpr size_t kMostCreatures = 15;
    static constexpr int kLivesAtStart = 5;
    static constexpr size_t kMovingBlocks = 10;

    State() { lives = kLivesAtStart; }

    void clear() override { *this = {}; }
    std::vector<uint8_t> save() const override;
    Error load(std::span<const uint8_t> file) override;

    bool isDevil() const { return curse >= Curse::kStruck; }

    int creatureCount = 0;
    std::array<Creature, kMostCreatures> creatures;
    int statueCount = 0;
    std::array<int, kCells> statues{}; ///< The cells of all that had a statue as the room started, but for empty ones.
    int oneWayCount = 0;
    std::array<OneWay, kCells> oneWays{}; ///< Broken ones too, in cell 1.

    World world = World::kOrdinary;
    int event = 0; ///< How far the room's own events have come.
    bool hasRedBall = false;
    bool hasBlueBall = false;
    Curse curse = Curse::kNone;
    int curseCount = 0; ///< The half steps it has lasted, or how often the sleeper has been touched.
    /** Room 20's: where each is, and was before; 0 for nowhere yet. */
    ///@{
    std::array<int, kMovingBlocks> blocks{};
    std::array<int, kMovingBlocks> oldBlocks{};
    ///@}
};

} // namespace reluva::paganitzu::part3

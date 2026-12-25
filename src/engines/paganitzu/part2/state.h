// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu::part2 {

/**
 * What a cell of Part 2's rooms holds, as the rooms file and saved games
 * number it (docs/engines/paganitzu/formats/rooms.md#part-2s-things).
 */
namespace thing {
using paganitzu::thing::kFloor;
using paganitzu::thing::kOpenDoor;
constexpr int kAl = paganitzu::thing::kAlStands;
constexpr int kFirstWall = 1;
constexpr int kLastWall = 4;
/** Break, and leave a gem, a key, an amulet or a mask, in turn. */
///@{
constexpr int kFirstFullWall = 5;
constexpr int kLastFullWall = 12;
///@}
constexpr int kFirstWeakWall = 13; ///< Breaks, and leaves nothing.
constexpr int kLastWeakWall = 16;
constexpr int kFirstLava = 17;
constexpr int kLastLava = 25;
constexpr int kRubble = 26;
constexpr int kGem = 27;
constexpr int kKey = 28;
constexpr int kAmulet = 29;
constexpr int kMask = 30;
constexpr int kBoulder = 31;
constexpr int kFirstCrawler = 32; ///< Four ways, only as a room starts.
constexpr int kLastCrawler = 35;
constexpr int kHauntedAmulet = 36; ///< A wraith comes of it once it goes off.
constexpr int kFirstWraith = 40;   ///< Four ways, as a room starts.
constexpr int kLastWraith = 43;
constexpr int kFirstFloorBurner = 44; ///< Ten, each worked by the lever on the ceiling of the same place.
constexpr int kLastFloorBurner = 53;
constexpr int kFirstCeilingLever = 54;
constexpr int kLastCeilingLever = 63;
constexpr int kFirstDoor = 64; ///< The way out, shut.
constexpr int kDoor = 65;
constexpr int kFirstCeilingBurner = 68; ///< Ten, worked by those on the floor.
constexpr int kLastCeilingBurner = 77;
constexpr int kFirstFloorLever = 78;
constexpr int kLastFloorLever = 87;

/** What creatures leave in the cells they're in, as they go. */
///@{
constexpr int kTailEnd = 32;
constexpr int kTail = 33;
constexpr int kWraith = 40;
///@}
} // namespace thing

/** One of a room's crawlers, wraiths and burners. */
struct Creature {
    enum class Kind : uint8_t { kNone = 0, kCrawler = 1, kBurner = 2, kWraith = 3, kStuckCrawler = 5 };
    Kind kind = Kind::kNone;
    int cell = 1;
    int way = 0;  ///< From its cell to the one it goes for, 1, -1, 16 or -16.
    int side = 0; ///< To the one on the side it turns to.
    bool halfWay = false;
    std::array<int, 3> was{};  ///< Its cells in the last three half steps, the oldest first; 0 for none yet.
    std::array<int, 3> tail{}; ///< The cells it last came to, the newest first; likewise.
};

/** Part 2's game as it stands. */
struct State : PartState {
    static constexpr size_t kMostCreatures = 15;
    static constexpr size_t kLevers = 10; ///< Of each kind.
    using Levers = std::array<bool, kLevers>;

    void clear() override { *this = {}; }
    std::vector<uint8_t> save() const override;
    Error load(std::span<const uint8_t> file) override;

    int creatureCount = 0;
    std::array<Creature, kMostCreatures> creatures;
    /** Whether each lever is up, and each burner lit, in the order of their numbers. */
    ///@{
    Levers ceilingLevers{};
    Levers floorLevers{};
    Levers floorBurners{};
    Levers ceilingBurners{};
    ///@}
    int amulets = 0;             ///< That Al carries.
    int amuletCell = 0;          ///< Where one lies about to go off; 0 for nowhere.
    std::array<int, 4> events{}; ///< How far the room's own events have come.
    bool masksDealt = false;     ///< Room 11's gems have turned to masks, which they do once a game.
};

} // namespace reluva::paganitzu::part2

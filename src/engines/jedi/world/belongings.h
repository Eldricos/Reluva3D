// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/fixed_math.h"

#include <array>
#include <cstddef>

namespace reluva::jedi {

/** What the player can have or not, in the order of the agents' file. */
enum class Thing : size_t {
    kPistol,
    kRifle,
    kDetonators, // the skill of throwing them, which the player always has
    kRepeater,
    kMortar,
    kFusionCutter,
    kMines, // the same as with detonators
    kConcussionRifle,
    kCannon,
    kRedKey,
    kYellowKey,
    kBlueKey,
    kGoggles,
    kCleats,
    kMask,
    kPlans,
    kPhrik,
    kNava,
    kDataTape,
    kUnknown,
    kDarkTrooperWeapon,
    kFirstCode, // of nine
    kCount = kFirstCode + 9,
};

/** What the player has more or less of, in the same file's order. */
enum class Supply : size_t {
    kEnergy,
    kPower,
    kPlasma,
    kDetonators,
    kShells,
    kMines,
    kMissiles,
    kShields,
    kHealth,
    kBattery, // in 65536ths; full at 2
    kCount,
};

/** All that the player carries. */
struct Belongings {
    static constexpr int kFullBattery = 2 * kOne;
    static constexpr int kMostShields = 200;
    static constexpr int kFullHealth = 100;
    static constexpr int kMostLives = 9;
    /** The most there can be of each. */
    static constexpr std::array<int, size_t(Supply::kCount)> kMost{500, 500, 400,          50,          50,
                                                                   30,  20,  kMostShields, kFullHealth, kFullBattery};

    std::array<bool, size_t(Thing::kCount)> things{};
    std::array<int, size_t(Supply::kCount)> supplies{};
    int weapon = 1;        // in hand
    int highestWeapon = 0; // by its number, of those that the player has had in hand and put away
    int lives = 3;

    bool has(Thing thing) const { return things[size_t(thing)]; }
    void give(Thing thing) { things[size_t(thing)] = true; }
    int count(Supply supply) const { return supplies[size_t(supply)]; }
    bool isFull(Supply supply) const { return count(supply) >= kMost[size_t(supply)]; }
    void set(Supply supply, int count) { supplies[size_t(supply)] = count; }
    /** Adds some or takes some, within what there can be (0x481d4). */
    void change(Supply supply, int by) {
        const int sum = count(supply) + by;
        set(supply, sum < 0 ? 0 : sum > kMost[size_t(supply)] ? kMost[size_t(supply)] : sum);
    }

    /** What a new agent has. */
    static Belongings first() {
        Belongings first;
        first.give(Thing::kPistol);
        first.give(Thing::kDetonators);
        first.give(Thing::kMines);
        first.set(Supply::kEnergy, 100);
        first.set(Supply::kShields, 100);
        first.set(Supply::kHealth, kFullHealth);
        first.set(Supply::kBattery, kFullBattery);
        return first;
    }
};

} // namespace reluva::jedi

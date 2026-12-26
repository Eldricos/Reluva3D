// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/blasts.h"
#include "engines/jedi/world/stage.h"

#include <functional>
#include <utility>
#include <vector>

namespace reluva::jedi {

/** All that can be picked up, by the original's numbers for it (0x30e8a). */
struct Item {
    enum Kind : int {
        kNone = -1,
        kPlans,
        kPhrik,
        kNava,
        kDarkTrooperWeapon,
        kDataTape,
        kRifle,
        kRepeater,
        kMortar,
        kFusionCutter,
        kConcussionRifle,
        kCannon,
        kEnergy,
        kPower,
        kPlasma,
        kDetonator,
        kDetonators,
        kShell,
        kShells,
        kMine,
        kMines,
        kMissile,
        kMissiles,
        kShield,
        kRedKey,
        kYellowKey,
        kBlueKey,
        kGoggles,
        kCleats,
        kMask,
        kBattery,
        kFirstCode, // of nine
        kInvincible = kFirstCode + 9,
        kSuperCharge,
        kRevive,
        kLife,
        kMedkit,
        kPile, // of what was taken from the player
        kKinds,
    };
};

/**
 * What lies about to be picked up
 * (docs/engines/jedi/games/darkforces/systems/fighting.md#items).
 */
class Items {
public:
    /** What an item can do that others see to. */
    struct Effects {
        std::function<void()> protect;
        std::function<void()> charge;
        std::function<void()> revive;
        std::function<void()> showAgain; // the weapon in hand, which had run out
    };

    Items(Stage &stage, Animations &animations, Effects effects)
        : _stage(stage), _animations(animations), _effects(std::move(effects)) {}

    /** Puts one in the scene, in no sector yet (0x3194b). @return The object. */
    int make(int item);
    /** Takes one out of the scene. */
    void remove(int object) const;
    /** Gives one to the player, who touches it, if they've any use for it (0x31a11). */
    void take(int object);
    /** The items' turn in a frame: those taken go. */
    void run();

private:
    bool isTaken(int item);
    void giveBack();

    Stage &_stage;
    Animations &_animations;
    Effects _effects;
    std::vector<int> _taken;
};

} // namespace reluva::jedi

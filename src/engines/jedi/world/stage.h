// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/fight_watch.h"
#include "engines/jedi/world/dice.h"
#include "engines/jedi/world/machinery.h"
#include "engines/jedi/world/mission_state.h"
#include "engines/jedi/world/reach.h"
#include "engines/jedi/world/scene.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace reluva::jedi {

/** What the player and the enemies hear of from what's about them. */
struct Notice {
    enum class Kind {
        kHit,   // by a shot
        kBlast, // by one near enough
        kBlow,  // of an enemy's hand, which no shield stops
        kFall,  // too hard a landing
        kNoise,
    };
    Kind kind = Kind::kNoise;
    Fixed harm = 0; // in health points
    Vector3 push;   // of a hit
    int yaw = 0;    // of a hit: the way what hit looked
    Vector3 center; // of a blast
    Fixed force = 0;
    bool byEnemy = false;
    bool isDetonator = false;
    bool isFist = false;
};

/** What everything that acts in a mission shares: where it is, when, and whom it tells. */
struct Stage {
    Scene &scene;
    Machinery &machinery;
    MissionState &state;
    MissionHost &host;
    Dice dice{};
    FightWatch fight{host};
    uint32_t clock = 0;
    Fixed seconds = 0;       // since the last frame
    Vector3 eye{};           // the player's, as the last frame left it
    int light = 0;           // of the player's own, whole light levels
    std::vector<int> seen{}; // the first of the objects drawn in the last frame
    /**
     * Sends one of them a notice, which it acts on at once. Others don't
     * hear it. @return For a hit that's thrown back, the angle of what it hit.
     */
    std::function<std::optional<int>(int object, const Notice &notice)> tell{};
    /** Takes an object out of the mission, and out of what moves by itself. */
    std::function<void(int object)> remove{};

    SceneObject &object(int i) { return scene.objects[size_t(i)]; }
    const SceneObject &object(int i) const { return scene.objects[size_t(i)]; }
    Fixed eachSecond(Fixed by) const { return multiply(by, seconds); }
    /**
     * Moves an object seen from above, through any opening but not past a
     * wall, where it stays as it was (0x8a538). @return Whether it moved.
     */
    bool carry(int object, Fixed dx, Fixed dz);
    /** Has the enemies about a place hear something (0x5c8f8). @param but Who made it. */
    void alarm(const Surroundings &about, int but) const;
};

} // namespace reluva::jedi

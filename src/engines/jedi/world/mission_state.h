// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/fixed_math.h"

#include <array>
#include <cstddef>
#include <string>

namespace reluva::jedi {

/** How many clock ticks there are to a second. */
constexpr int kClockRate = 145;

/** What the player and the level's machinery both use and change. */
struct MissionState {
    static constexpr size_t kGoals = 10;

    int object = -1; // the player's, in Scene::objects
    Fixed feet = 0;  // the player's height: the object's is behind it in a jump or on a step
    int yaw = 0;
    bool wallsMoved = false; // in the player's sector, since they last moved
    bool dead = false;
    bool complete = false;

    struct Keys {
        bool red = false;
        bool yellow = false;
        bool blue = false;
    };
    Keys keys;
    /** Which goals are met, by the numbers their machines and items have in the .gol. */
    ///@{
    std::array<bool, kGoals> triggerGoals{};
    std::array<bool, kGoals> itemGoals{};
    ///@}
};

/** What a mission asks of whoever runs it; all of it can be left out. */
class MissionHost {
public:
    virtual ~MissionHost() = default;

    /** @param sound A .voc's name. @return Its number, for stopSound; 0 for none. */
    virtual int playSound(const std::string &) { return 0; }
    /** The same for one that's heard from a place, once or until it's stopped. */
    virtual int playSoundAt(const std::string &, const Vector3 &, bool /*loops*/) { return 0; }
    virtual void stopSound(int) {}
    /** @param number A message's, in TEXT.MSG. */
    virtual void showMessage(int) {}
};

} // namespace reluva::jedi

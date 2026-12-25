// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battlefield.h"

#include <random>

namespace reluva::zero {

/** Which way to walk for a moment. */
struct Heading {
    gfx::Vec3 way{};   ///< Level, as long as 1; 0 to stand still.
    bool jump = false; ///< Something low is in the way.
};

/**
 * Finds the way across a map for one of the computer's soldiers: by its
 * plan from one open place to the next, and round what's in between
 * (docs/engines/zero/games/swbf/systems/computer-soldiers.md).
 */
class Navigator {
public:
    /** The field must outlive it. */
    explicit Navigator(const Battlefield &field) : _field(&field) {}

    /** Sets out for somewhere, unless it's on its way there already. */
    void setGoal(const gfx::Vec3 &goal);
    /** Goes on from where the soldier is now. */
    Heading update(float seconds, const gfx::Vec3 &place, std::mt19937 &random);
    /** Whether a soldier can take a few steps that way. */
    bool isOpen(const gfx::Vec3 &place, const gfx::Vec3 &way, float far) const;
    /** Whether the soldier has got nowhere for some time. */
    bool isLost() const { return _stuckTime > 10; }

private:
    void plan(const gfx::Vec3 &place, std::mt19937 &random);
    void headFor(int hub, std::mt19937 &random);
    int hubHolding(const gfx::Vec3 &place) const;
    int hubNearest(const gfx::Vec3 &place) const;
    int firstHub(const gfx::Vec3 &place, int goal) const;
    bool leadsBy(int from, int goal, int connection) const;
    void watch(float seconds, const gfx::Vec3 &place, std::mt19937 &random);
    gfx::Vec3 steer(float seconds, const gfx::Vec3 &place, const gfx::Vec3 &way);

    const Battlefield *_field;
    gfx::Vec3 _goal{};
    int _goalHub = -1;
    int _hub = -1; // the one it's going to; -1 straight for the goal
    int _by = -1;  // the connection it's going along
    bool _planned = false;
    gfx::Vec3 _point{};
    float _side = 1; // which way round things it goes: 1 left
    float _sideTime = 0;
    gfx::Vec3 _was{}; // the last place it got to
    float _stuckTime = 0;
    float _freeTime = 0; // while it goes any way that's open
    gfx::Vec3 _freeWay{};
};

} // namespace reluva::zero

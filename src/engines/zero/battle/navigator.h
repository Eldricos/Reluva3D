// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battlefield.h"

#include <random>
#include <vector>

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
    /** What it finds the way for. */
    struct Mover {
        MoverSize size = MoverSize::kSoldier;
        float radius = 0; ///< In metres, of a vehicle.
    };
    /** Everything given must outlive it. `world` is what's in the way: the field's own, or more. */
    Navigator(const Battlefield &field, const Obstacles &world, const Mover &mover)
        : _field(&field), _world(&world), _mover(mover) {}
    /** For a soldier, with only the map in the way. */
    explicit Navigator(const Battlefield &field) : Navigator(field, field.world(), {}) {}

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
    bool isClear(const gfx::Vec3 &from, const gfx::Vec3 &to) const;
    bool isTooSteep(const gfx::Vec3 &from, const RayHit &ground) const;
    bool isBarred(const gfx::Vec3 &from, const gfx::Vec3 &to) const;
    bool findWayRound(const gfx::Vec3 &place);
    float leanAt(const gfx::Vec3 &place, const gfx::Vec3 &way);
    void watch(float seconds, const gfx::Vec3 &place, std::mt19937 &random);
    gfx::Vec3 steer(float seconds, const gfx::Vec3 &place, const gfx::Vec3 &way);

    const Battlefield *_field;
    const Obstacles *_world;
    Mover _mover;
    gfx::Vec3 _goal{};
    int _goalHub = -1;
    int _hub = -1; // the one it's going to; -1 straight for the goal
    int _by = -1;  // the connection it's going along
    bool _planned = false;
    gfx::Vec3 _point{};
    float _side = 1; // which way round things it goes: 1 left
    float _sideTime = 0;
    float _lookIn = 0;
    float _lean = 0;  // radians, off its way, since it last looked
    gfx::Vec3 _was{}; // the last place it got to
    float _stuckTime = 0;
    float _freeTime = 0; // while it goes any way that's open
    gfx::Vec3 _freeWay{};
    float _nearest = 0; // to its point, in metres, so far
    float _noGainTime = 0;
    float _searchIn = 0;           // seconds before it may look for a way round again
    std::vector<gfx::Vec3> _round; // the places on its way round something, last first
};

} // namespace reluva::zero

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"

namespace reluva::zero {

/** Where a soldier is seen from, over their shoulder or by their own eyes. */
class SoldierCamera {
public:
    /** Moves it with a fighter; what's in the way of it brings it nearer. */
    void update(float seconds, const Fighter &fighter, const Obstacles &world, bool firstPerson);
    /** The same with what a fighter rides. */
    void ride(float seconds, const Vehicle &vehicle, const Seat &seat, const Obstacles &world, bool firstPerson);
    /** Puts it where it belongs at once the next time. */
    void reset() { _settled = false; }

    const gfx::Vec3 &eye() const { return _eye; }
    const gfx::Vec3 &right() const { return _right; }
    const gfx::Vec3 &up() const { return _up; }
    const gfx::Vec3 &back() const { return _back; }
    /** From side to side, in radians, zoom and all, as the classes give it. */
    float fov() const { return _fov; }

private:
    void settle(float seconds, const gfx::Vec3 &centre, const gfx::Vec3 &offset, float fov);
    void standBack(const Obstacles &world, float tilt);

    gfx::Vec3 _eye{};
    gfx::Vec3 _right{1, 0, 0};
    gfx::Vec3 _up{0, 1, 0};
    gfx::Vec3 _back{0, 0, 1};
    gfx::Vec3 _centre{}; // eased
    gfx::Vec3 _offset{};
    float _fov = 1;
    bool _settled = false;
};

} // namespace reluva::zero

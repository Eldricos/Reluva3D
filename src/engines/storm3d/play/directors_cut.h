// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/gfx3d.h"

#include <string_view>
#include <vector>

namespace reluva::storm3d {

/**
 * The Director's Cut's fights: the ships fighting gathered into centres
 * of combat by who attacks whom, each given a part, and how each part
 * steers. Only with the game's Director's Cut setting on; off, a ship
 * closes to its weapons' reach and stops. See
 * docs/engines/storm3d/games/armada/systems/movement.md.
 */
class DirectorsCut {
public:
    /** The parts a ship plays (the craft's +0x608). */
    enum Part : int {
        kNone = 0,
        kPursueSlow = 1, // pursuit at 0.6
        kPursue = 2,
        kPath = 3,    // flies one of its attack paths round its target
        kAnchor4 = 4, // found as a centre's anchor this update
        kAnchor5 = 5, // an anchor met by a chain, to become 7
        kPathDone = 6,
        kAnchor = 7,
        kStation = 10, // circles the station it attacks
    };

    /** RTS_CFG.h's: the ships' throttle for parts 1, 7 and 10, and on an attack path. */
    static constexpr float kSlowDown = 0.6f; // SCRIPTED_ATTACK_TARGET_SLOW_DOWN
    static constexpr float kSpeedUp = 1.2f;  // SCRIPTED_ATTACK_SPEED_UP
    /** Within this of what it attacks a ship stops following its way and fights (0x427750); 400 off. */
    static constexpr float kEngage = 600;

    /** A unit, as the centres see it. */
    struct Fighter {
        bool craft = false;    // a ship alive: a station, the dead and the rest are not
        int target = -1;       // the unit it attacks, -1 none
        bool hasPaths = false; // its definition lists attack_path0 and on
        gfx::Vec3 at{};
        int part = kNone;
        int centre = -1; // -1 in none
    };
    /** A centre of combat. */
    struct Centre {
        gfx::Vec3 at{};
        int anchor = -1;
        int count = 0;
    };

    /**
     * One update of the centres (0x422140): every ship fighting another
     * joined to its target's centre, the centres placed, each one's
     * anchor found, and the parts given out down each chain.
     * @param ships every unit, by index; parts and centres written
     */
    void update(std::vector<Fighter> &ships);
    const std::vector<Centre> &centres() const { return _centres; }
    void clear() { _centres.clear(); }

    /** How a part steers: the way, as long as the throttle it asks for (at most 1), and that throttle's share. */
    struct Steer {
        gfx::Vec3 way{};
        float throttle = 0; // of impulse speed
    };
    /**
     * Towards a point on the circle of `radius` round `centre` (0x42c2e0):
     * at the bearing from it to the ship, turned ANCHOR_PURSUIT_POINT_ANGLE
     * (30 degrees) back.
     */
    static Steer circle(const gfx::Vec3 &me, const gfx::Vec3 &centre, float radius, float throttle);
    /** A ship's and its target's state, for pursuit. */
    struct Pursuit {
        gfx::Vec3 me{};
        float heading = 0;
        gfx::Vec3 velocity{};
        gfx::Vec3 target{};
        float targetHeading = 0;
        gfx::Vec3 targetVelocity{};
        int climbing = 0; // the climb-and-dive latch: 0 climbing, 1 diving
    };
    /**
     * Pursuit (0x42ba50), parts 1, 2 and the others: straight at the
     * target ahead; broken away up or down and aside when in front of it;
     * turned to it when behind; laps of a square round one stopped.
     */
    static Steer pursue(Pursuit &p, float throttle);
    /** An attack path's step in its target's frame (0x5534f0): right, up and front, from its place. */
    static gfx::Vec3 pathPoint(const gfx::Vec3 &target, float targetHeading, const gfx::Vec3 &step);
    /** A `3D_Paths\<name>` file: a count, then that many "x y z". Empty if it can't be read. */
    static std::vector<gfx::Vec3> parsePath(std::string_view text);

private:
    std::vector<Centre> _centres;
};

} // namespace reluva::storm3d

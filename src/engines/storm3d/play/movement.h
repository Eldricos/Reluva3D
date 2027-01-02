// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/storm3d/formats/odf.h"
#include "graphics/gfx3d.h"

#include <memory>
#include <optional>
#include <vector>

namespace reluva::storm3d {

/**
 * How a ship flies to a point it's sent to, on the plane: it turns
 * towards it, gathers speed, slows for a sharp turn, and brakes to a stop
 * there. The rates are its physics file's and those fitted to the
 * original's tracks. See
 * docs/engines/storm3d/games/armada/systems/movement.md.
 */
class Movement {
public:
    /** A ship's way of flying, from its physics file (`physicsFile`, "cnstphys.odf"). */
    struct Physics {
        float topSpeed = 50;    // warpSpeed, units a second
        float cornerSpeed = 20; // impulseSpeed: its most while turning sharply
        float turnRate = 0.72f; // yawRotationRate, radians a second: turning in place, as when docking
        float warpFrom = 10;    // tooCloseForWarp: nearer its goal than this, no faster than impulse
        float turnFrom = 40;    // tooCloseToTurn: nearer its goal than this, it no longer turns
        float lead = 150;       // pathLeadDistance: a point on its way this near is passed (0x42c6ea, 0x42c891)
        bool borg = false;      // borgPhysics: held where it is, it isn't counted stopped (0x42cbe1)
        // How fast its speed closes on what it wants, a second: fastphys.odf's
        // impulseSpeed over its frontBackInertia, which every ship flies by
        // once it's moved (0x455ac0).
        float response = 20 / 7.5f;
        // Within tooCloseToTurn of its end, fastphys.odf's too (0x455ac0): the
        // spring that brings its middle to the point, braccelControlStiffness,
        // critically damped; its push at most impulseSpeed's, and braking at
        // most maxReverseSpeed times that.
        float spring = 1.5f;
        float drive = 20;
        float reverse = 4;
        /** How a physics file turns a ship under way: by banking, its turn rate in step with its bank (0x456a50, 0x45706f). */
        struct Bank {
            float most = 0.6981f;  // maxRoll, radians
            float top = 20 / 7.5f; // impulseSpeed over turnRadius: its turn, radians a second, at maxRoll
            float still = 0.3f;    // velocCoeffStill: the share of its bank it can reach when stopped
            float half = 14;       // velocWhenCoeffHalf times impulseSpeed: the speed it reaches half
            float corner = 20;     // impulseSpeed: where its full command banks it to maxRoll
            float angle = 1;       // sy_yawAngleCoeff: command per radian it's off the way it wants
            float rate = 0.15f;    // sy_yawVelocCoeff: command taken off per radian a second it's turning
        };
        /** By fastphys.odf's, as every ship flies once it's moved (0x455ac0). */
        Bank bank;
        /** By its own file's, while `own` is set. */
        Bank ownBank;
        // While set, it turns by ownBank: a freighter until it first docks
        // (mining.md).
        bool own = false;
    };
    /** A ship's physics from its definition, through its `physicsFile`; the defaults if it has none. */
    static Physics physicsOf(const Odf &unit, const Odf::Loader &loader);

    /** Where a ship is and what it's doing. */
    struct Ship {
        gfx::Vec3 at{};
        float heading = 0; // radians from +z towards +x; 0 as the game makes its ships
        float speed = 0;   // units a second, along its heading
        float turning = 0; // radians a second its heading is turning, + towards +x
        float bank = 0;    // radians, + turning it towards +x
        float banking = 0; // radians a second its bank is changing
        std::optional<gfx::Vec3> goal;
        std::vector<gfx::Vec3> route;    // the points it passes on its way, first first
        float waiting = 0;               // seconds before it sets off
        gfx::Vec3 avoiding{};            // the way avoid() chose for it last frame
        bool rounding = false;           // this frame's way is one of avoid()'s ten round others
        float most = 0;                  // a cap on its speed: impulse closing to fight, a formation's leader's; 0 none
        std::optional<size_t> leader;    // in a formation, the ship whose speed it keeps to
        std::optional<gfx::Vec3> ledTo;  // the goal it was sent to with it, for as long as it keeps that
        int moves = 0;                   // the moves it's been sent on, as its process's command serial
        int ledAt = 0;                   // its leader's moves when it was sent with it
        std::optional<gfx::Vec3> facing; // stopped, what it turns to face: its target
        bool undocking = false;          // sliding out of a dock, held from flying
        bool kept = false;               // once inside the map's edge, held to it from then on
        bool sliding = false;            // by borgPhysics, near its end: moving by `slide`, whichever way it faces
        gfx::Vec3 slide{};               // and how, units a second, in the plane
    };
    /** How long a ship sent somewhere waits before it sets off, in seconds. */
    static constexpr float kSetOff = 0.35f;
    /** Something to fly round: its middle, and how far from it a ship's middle must keep with its own radius added. */
    struct Obstacle {
        gfx::Vec3 middle{};
        float radius = 0;
    };
    /**
     * The way from `from` to `to` for a ship of `radius`: past each
     * obstacle the way comes too near, nearest first, on the side away
     * from it, and on from there; empty for the straight line.
     */
    static std::vector<gfx::Vec3> routeAround(const gfx::Vec3 &from, const gfx::Vec3 &to,
                                              const std::vector<Obstacle> &obstacles, float radius);
    /**
     * What it costs to fly over each part of the map, as the program's path
     * planner keeps it (0x4097c0): cells of HIGHEST_QUADTREE_GRID_RESOLUTION
     * (50) over the map and 500 past each edge, each DEFAULT_TERRAIN_VALUE
     * (100) but where something marks a square dearer, or impassable (-1).
     */
    struct Terrain {
        static constexpr float kCell = 50;
        static constexpr int kDefault = 100;
        static constexpr int kImpassable = -1;
        static constexpr int kCannotEnter =
            200; // CANNOT_PATH_INTO_COST: only a nebula's cost without its own, less one
        float x0 = 0;
        float z0 = 0;
        int across = 0;
        int down = 0;
        std::vector<int> cost; // by cell, row by row
        /**
         * Whether a wormhole pair has been linked: the leaf search's guess
         * is then the straight distance alone, else that times kDefault
         * (0x4094e6).
         */
        bool paired = false;
        /** The planner's quadtree over `cost`, made when a plan first wants it. */
        struct Tree;
        mutable std::shared_ptr<const Tree> tree;
        /**
         * One over the map's area (x from `x0` to `x1`, z from `z0` to
         * `z1`) and 500 past each edge, the outer 600 of it impassable.
         */
        static Terrain over(float x0, float z0, float x1, float z1);
        /**
         * The cells of a square `half` each way from `middle` marked at
         * `price` (0x40c5c0): over the default, or a cheaper cost, or as
         * impassable; never over impassable.
         */
        void mark(const gfx::Vec3 &middle, float half, int price) { mark(middle, half, half, price); }
        /** The same for a box `halfX` and `halfZ` each way. */
        void mark(const gfx::Vec3 &middle, float halfX, float halfZ, int price);
        /** The cost of the cell under a point; impassable off the grid. */
        int at(float x, float z) const;
    };
    /** A wormhole's link a way may take: in at one mouth, out at its partner. */
    struct Link {
        gfx::Vec3 in{};
        gfx::Vec3 out{};
    };
    /** What a link costs to take, as a step that long over open space. */
    static constexpr float kLinkCost = 500;
    /**
     * The way across `terrain` from `from` to `to`, as the program plans
     * it (0x40a1d0): an A* search over the quadtree's leaves, and through
     * any of `links`; then, unless it takes a link, a second search across
     * the openings between the leaves it passed (the rubber band,
     * 0x40ab40) and the corners that way can cut left out (0x40b780).
     * @param through set to the link the way takes first, if it takes one
     * @return the points it passes, `from` left out, `to` last, or the
     *         first link's mouth when it takes one; none when `to` is
     *         impassable, or impassable cells wall it off
     */
    static std::optional<std::vector<gfx::Vec3>> plan(const Terrain &terrain, const gfx::Vec3 &from,
                                                      const gfx::Vec3 &to, const std::vector<Link> &links = {},
                                                      std::optional<size_t> *through = nullptr);
    /** Another unit a ship may keep clear of. */
    struct Neighbour {
        gfx::Vec3 middle{};
        gfx::Vec3 velocity{}; // where it's going: mostly the way it's steering (0x423540), units a second
        float radius = 0;
        float speed = 0;
        int avoidanceClass = 5; // its definition's: a ship gives way to those of its own class or higher
        bool station = false;   // no climbing or diving past it
    };
    /**
     * The way a ship wants to go: its sphere's middle, `lift` from its
     * place, towards the next point on its way, in three dimensions;
     * nothing without a goal.
     */
    static gfx::Vec3 wanted(const Ship &ship, const gfx::Vec3 &lift = {});
    /**
     * The way a ship steers to keep clear of the others, as the program
     * chooses it (0x42d570): of those within four seconds at its speed,
     * those of its avoidanceClass or higher, or nearly still, that it'd
     * come nearest within four seconds; if any, the best of ten ways round
     * `want` (it, yawed 15, 30 and 60 degrees either side, its heading, and
     * pitched 15 up and down), each scored by how near it keeps to `want`,
     * less by how near it'd pass each, and more by how near it keeps to
     * last frame's choice. Its length is the share of its speed to fly at:
     * 0.75 if every way is bad. Kept in `ship.avoiding`.
     */
    static gfx::Vec3 avoid(Ship &ship, const gfx::Vec3 &middle, float radius, int avoidanceClass, const gfx::Vec3 &want,
                           const std::vector<Neighbour> &others);
    /**
     * Moves a ship on by `seconds` (a frame's, a tenth of a second or less),
     * steering the way `steer` says if given (avoid()'s), else straight for
     * its next point; `lift` is where its sphere's middle is from its place.
     */
    static void step(Ship &ship, const Physics &physics, double seconds, const gfx::Vec3 *steer = nullptr,
                     const gfx::Vec3 &lift = {});

    /** RTS_CFG.h's SHIP_COMBAT_FLOOR and SHIP_COMBAT_CEILING: the heights ships keep between. */
    static constexpr float kFloor = 10;
    static constexpr float kCeiling = 67;
    /** The height ships fly at, their goals' (the floor's and ceiling's middle, 38.5). */
    static constexpr float kPlane = (kFloor + kCeiling) / 2;
    /**
     * A ship's height after climbing or diving by `rise` (units, this
     * frame's), going no higher once above the ceiling nor lower once below
     * the floor (0x42c457).
     */
    static float climb(float height, float rise);
};

} // namespace reluva::storm3d

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/maps.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/routes.h"

#include <cstddef>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace reluva::gamepp {

class UnitRegister;

/** The words of a script's UnitMove that moving uses, as its members are. */
namespace unit {
enum Word : size_t {
    kWays = 0, ///< Resources.
    kHeights = 2,
    kGrades = 4,
    kWeights = 10, ///< By kind of ground.
    kGroupWeights = 20,
    kPlace = 33,  ///< Where it is, for its sounds.
    kTarget = 36, ///< The next place it walks to.
    kAsked = 39,  ///< Where it was last asked to go,
    kGoal = 42,   ///< and where it's asked to now.
    kVelocity = 45,
    kBeyond = 51, ///< Where it would slide towards, stopped by the ground.
    kRouteAt = 54,
    // Yes or no.
    kFlies = 56,
    kIsSeen = 57,
    kIsSensed = 58,
    kAlwaysSeen = 59,
    kNoCollision = 63,
    kInWay = 64,
    kBlocked = 65,
    kKeepsLook = 66, ///< Whether it's seen or not.
    kFades = 67,
    kPitches = 68,
    kHasShield = 69,
    kMoved = 70,
    kIsHidden = 73, ///< By what jams the others' sight.
    kStopped = 74,
    kHasGroup = 75,  ///< Its group's weights are known,
    kUsesGroup = 76, ///< and gone by, not its own.
    kStays = 77,
    kSounds = 78,
    kOnGround = 79,
    // Whole numbers.
    kTeam = 80,
    kStatus = 81,
    kEntry = 84,
    kHidden = 88, ///< Frames until it isn't.
    kHalted = 90,
    kSoundAt = 91,
    kSoundEvery = 92,
    kShieldLent = 93, ///< Frames that others' generators still help.
    // Angles: of each what's wanted, then how fast it gets there.
    kWantedPitch = 94,
    kWantedRoll = 95,
    kWantedYaw = 96,
    kPitchStep = 97,
    kRollStep = 98,
    kYawStep = 99,
    // Numbers.
    kWantedSpeed = 104,
    kSpeed = 105,
    kSpeedStep = 106,
    kFade = 107,
    kLift = 108,
    kWantedLift = 109,
    kShield = 110,
    kShieldStep = 111,
    kStrength = 112,
    kMoreStrength = 113,
    kAbove = 114, ///< How far above the ground it is.
    kRadius = 120,
    kLentShield = 122,
    // What changed: for the script to act on.
    kChanged = 126,
    kSeenChanged = 127,
    kModelChanged = 128,
    kShieldChanged = 129,
    kModelShown = 130,
    kFrameChanged = 131,
    kStops = 132,
    kSoundsNow = 133,
    kWaits = 134,
    kAvoidWait = 30, ///< How it's getting round another unit.
    kAvoidAim = 31,
    kAvoidSide = 32,
};
}

/** The words of a Position that moving uses. */
namespace position {
enum Word : size_t { kRoll = 9, kPitch = 13, kYaw = 17 };
}

/**
 * Moves the units: on every frame where each is to go next, and on every
 * step how far (docs/engines/gamepp/systems/movement.md).
 */
class UnitMotion {
public:
    /** The maps a unit goes by; any can be null. */
    struct Ground {
        const PassabilityMap *ways = nullptr;
        const HeightMap *heights = nullptr;
    };

    /** @param units Outlives this. */
    explicit UnitMotion(UnitRegister &units) : _units(units) {}

    /**
     * A frame of a unit's: what sees it, the next place on its way, how it
     * leans on the ground and what's left of its shield.
     * @param place Its Position's words.
     * @param move Its UnitMove's.
     * @param id The script object it's of, which its route is kept by.
     * @return Whether nothing changed, for a unit that then waits.
     */
    bool frame(uint32_t *place, uint32_t *move, uint32_t id, const Ground &ground);
    /** A step of its: turning, going on and keeping to the ground. */
    void step(uint32_t *place, uint32_t *move, const Ground &ground);

    /** Has a unit at a place go to another: the way it goes next, which frame() works out too. */
    void find(const std::array<float, 3> &here, uint32_t *move, uint32_t id, const PassabilityMap &map);
    /**
     * Where one of a group stands that goes from a place to another, next
     * to where the group is to be.
     * @param number Of the group's, from 0; there are 16 places.
     */
    std::array<float, 3> inFormation(const uint32_t *move, const std::array<float, 3> &here,
                                     const std::array<float, 3> &to, uint32_t number, float scale,
                                     const PassabilityMap &map);

    /** Drops what's kept for units that `isThere` says are gone. */
    template<typename IsThere>
    void forget(IsThere &&isThere) {
        std::erase_if(_ways, [&](const auto &w) { return !isThere(w.first); });
    }

    void keep(Snapshot &s) { s(_ways); }

private:
    const Routes &routesOf(const PassabilityMap &map);
    void lean(uint32_t *place, uint32_t *move, const HeightMap &heights);
    void see(const uint32_t *place, uint32_t *move);

    UnitRegister &_units;
    std::map<const PassabilityMap *, std::unique_ptr<Routes>> _routes;
    std::map<uint32_t, std::vector<uint16_t>> _ways; ///< The regions each unit goes through, by its object.
};

} // namespace reluva::gamepp

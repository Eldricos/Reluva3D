// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/battlefield.h"
#include "engines/zero/battle/conquest.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::zero {

/** Where a map has a vehicle come, for whoever holds its post (0x4fee90). */
struct VehicleSpawn {
    std::string post; ///< Its command post's name; empty without one.
    int team = 0;     ///< Whose it is without a post.
    /** By the side it's for: anyone's, those for team 1, and those for team 2. */
    std::array<std::array<std::string, 3>, kSides> classes;
    std::array<std::string, 3> historical; ///< The same, in historical battles, whichever side it is.
    float delay = 0;                       ///< Seconds from when one is gone to the next.
    float expireNear = 0;                  ///< One left where the enemy holds the post goes after this long,
    float expireField = 0;                 ///< and one left anywhere else after this.
    gfx::Mat4 place{};
};

/** Reads one from what a map places. */
VehicleSpawn readVehicleSpawn(const WorldObject &object);

/**
 * What a map places for a battle: guns, recharge droids, things to pick
 * up, and the vehicles that come
 * (docs/engines/zero/games/swbf/systems/vehicles.md).
 */
class Fixtures {
public:
    /** Puts it all in the battle. Everything given must outlive it. */
    Fixtures(Battle &battle, ClassBook &book, const Battlefield &field, Conquest &conquest, const MissionSetup &setup,
             size_t file);

    void update(float seconds);

    /** The classes of the vehicles that stand ready at a post. */
    std::vector<std::string> vehiclesAt(int post) const;

private:
    struct Bay {
        VehicleSpawn spawn;
        int post = -1;
        int moving = -1; // the post its vehicles are
        float left = 0;  // until the next comes
        int vehicle = -1;
        int team = 0;    // that it's for
        float alone = 0; // how long nobody has been near it
    };
    struct Station {
        int id;
        float left;
    };

    int teamOf(const Bay &bay) const;
    const VehicleClass *classOf(const Bay &bay) const;
    void updateBay(Bay &bay, float seconds);
    bool isFree(const Bay &bay) const;
    void expire(Bay &bay, float seconds);
    void setOff(Vehicle &what);

    Battle &_battle;
    ClassBook &_book;
    Conquest &_conquest;
    const MissionSetup &_setup;
    size_t _file;
    std::vector<Bay> _bays;
    std::vector<Station> _stations;
    std::vector<int> _movers; // traps and machines
};

} // namespace reluva::zero

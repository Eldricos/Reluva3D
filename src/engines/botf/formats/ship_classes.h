// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// shiplist.sst and shiptech.sst in stbof.res: the ship classes, with what
// the system screen's ship list shows of them and what building one needs
// (docs/engines/botf/formats/tables.md).

namespace reluva::botf {

/** A ship class's role, shiplist.sst's numbers. */
enum class ShipRole {
    kScout,
    kDestroyer,
    kCruiser,
    kStrikeCruiser,
    kCommandShip,
    kColonyShip,
    kOutpost,
    kStarbase,
    kMonster,
    kTroopTransport,
};

/** A ship class, as shiplist.sst and shiptech.sst describe it. */
struct ShipClass {
    int number = -1;       // its own number, as saves give it
    std::string name;      // "Colony Ship"
    std::string className; // "Edward"
    std::string model;     // its pictures' and models' name: "hc", whose 170-pixel picture is i_hc170.tga
    ShipRole role = ShipRole::kScout;
    int race = 0; // race.rst's number
    /** Its beam weapons and torpedoes, and the damage each does. */
    ///@{
    int beams = 0;
    int beamDamage = 0;
    int torpedoes = 0;
    int torpedoDamage = 0;
    ///@}
    int shields = 0;
    int hitPoints = 0;
    int range = 0; // 0 short, 1 medium, 2 long
    int speed = 0;
    int buildCost = 0;   // in industry
    int maintenance = 0; // in credits, a turn
    int upgradeOf = -1;  // the class it replaces, or -1
    /** The levels it needs in biotech, computers, construction, energy, propulsion and weapons. */
    std::array<int, 6> levels{};
};

/** The ship classes. */
class ShipClasses {
public:
    /**
     * Reads shiplist.sst and shiptech.sst; fails if either isn't whole
     * records. Without shiptech.sst, no class needs technology or
     * replaces another.
     */
    Error load(const std::vector<uint8_t> &list, const std::vector<uint8_t> &tech);
    /** The class with this number, or null. */
    const ShipClass *find(int number) const;
    /** Every class, by number. */
    const std::vector<ShipClass> &all() const { return _classes; }

private:
    std::vector<ShipClass> _classes;
};

} // namespace reluva::botf

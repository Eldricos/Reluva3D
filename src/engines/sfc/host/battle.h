// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::sfc {

/**
 * A battle as Starfleet Command II 1.0 keeps it in memory, read from the
 * running program (docs/engines/sfc/games/sfc2/systems/battle.md): the
 * world's objects by number, where each is, and which is the player's.
 */
class Battle {
public:
    /** One of the world's objects: a ship, a base, a planet, a shuttle. */
    struct Object {
        int id = -1;
        uint32_t address = 0;
        uint32_t kind = 0;  ///< the first word: its class's table of methods
        uint32_t flags = 0; ///< +0x18; bit 0 for an object that moves
        float x = 0;
        float y = 0;
        float z = 0;
        /** The way it faces, a unit vector in the plane (+0x98, +0xa0): as it moves from where it was (+0x40). */
        float headingX = 1;
        float headingY = 0;
        int target = -1;       ///< +0x28: the number of the object it has targeted
        int slot = -1;         ///< +0x60: its place among the mission's teams
        bool ship = false;     ///< of the ships' class (0x71bd3c)
        bool asteroid = false; ///< of the asteroids' class (0x71acf8, tEntityAsteroid)
        /** Of the map's edges' class (0x71b664, tEntity_Astral_Edge_O_Space): two, at opposite corners. */
        bool edge = false;
        /** A drone or other seeking weapon (tEntity_Seeker 0x71c654, tEntity_DriftingSeeker 0x71c824). */
        bool seeker = false;
        /**
         * +0x2c, read for all but asteroids: how far it reaches from where it
         * is, in the world's units, as seen (150 a planet, 11.8 a defense
         * satellite, 3.9 a destroyer).
         */
        float radius = 0;
        std::string name; ///< +0x13c, a ship's: "USS Berlin", "Organia"
        /**
         * Its systems' state, from the object at +0xac8 (the fields as the
         * game's own serializer names them, 0x443bec): how whole it is,
         * from 1 down (fHealth), its speed and the most it can make
         * (fCurrentSpeed), and its phasers' charge of the most they hold
         * (fPhaserCapacitor, fMaxPhaserCapacity).
         */
        float health = 0;
        float speed = 0;
        float maxSpeed = 0;
        float phaserCharge = 0;
        float phaserCapacity = 0;
        /**
         * Its six shield facings' strength and most, in 128ths of a box
         * (0x480 for nine boxes): forward first, then round to the right,
         * as hits pick them (0x44cff2).
         */
        int shield[6] = {};
        int shieldMax[6] = {};
        /** A weapon mount: what it holds and what its next shot takes, in the same units. */
        struct Mount {
            int weapon = 0;  ///< +0xc: its number in the shiplist's weapons (0 Phot ... 33 Ph1)
            float needs = 0; ///< +0x38; 0 for a weapon that doesn't arm this way
            float holds = 0; ///< +0x3c
            /** An ESG's sphere radius, 0 to 3, as the panel's radio sets it; -1 for other weapons. */
            int radius = -1;
            /** Whether it is online: +0x45, as its method at +0xf8 of the class's table reads it (0x431595). */
            bool online = true;
        };
        std::vector<Mount> mounts;
        /** Its photon tubes holding the energy their next shot takes. */
        int photonsArmed = 0;
        /** Its hellbore mounts, and those holding the energy their next shot takes. */
        int hellbores = 0;
        int hellboresArmed = 0;
        /** Its disruptors, and those holding the energy their next shot takes. */
        int disruptors = 0;
        int disruptorsArmed = 0;
        /** Its plasma torpedoes (PlaR to PlaD) and PPDs holding the energy their next shot takes. */
        int heavyArmed = 0;
        /** Those armed with an overloaded shot, which goes only within 9. */
        int disruptorsOverloaded = 0;
        /**
         * How its team stands to the player's, as the game reckons it
         * (0x424fbf): 1 the player's own, 2 allied, 5 neutral (a peace
         * conference's delegates), 6 enemy; 0 when there's no table.
         */
        int relation = 0;
        /** Whether the game counts it on the player's side, as the HUD's "Allied" (0x4a7b43). */
        bool friendly() const { return relation == 1 || relation == 2; }
        /** Whether the game counts it an enemy (seen: raiders, the ISC). */
        bool hostile() const { return relation == 6; }
        /**
         * Whether it goes by this name, or by "#" and its number: for
         * ships that share a name, as a mission's merchants do.
         */
        bool called(const std::string &n) const;
    };

    /** The battle of the program running on this CPU. */
    explicit Battle(const x86::Cpu &cpu) : _cpu(cpu) {}

    /** Whether a battle is going on: the world has a player's object. */
    bool running() const;
    /** The player's object's number, or -1. */
    int playerId() const;
    /** Every object in the world now. */
    std::vector<Object> objects() const;
    /** The object with this number; its address 0 when there's none. */
    Object object(int id) const;
    /** The range between two objects as the game shows it: a tenth of their distance (0x71be90). */
    static float range(const Object &a, const Object &b);
    /**
     * The farthest range a weapon fires at, by its number: the last of
     * its range brackets; 0 for the weapons whose brackets aren't known.
     */
    static float weaponRange(int weapon);

private:
    float readFloat(uint32_t address) const;
    int relation(int slot) const;

    const x86::Cpu &_cpu;
};

} // namespace reluva::sfc

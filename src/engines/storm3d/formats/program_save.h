// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/storm3d/formats/bzn.h"
#include "engines/storm3d/formats/odf.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::storm3d {

/**
 * A game saved by the program (`save\s<n>.sav`, `binarySave`), read
 * whole: each field the type and size the program's own reader asks for
 * (0x5431d0), in its order, to the file's end. What each part means is
 * kept where Reluva can use it; the rest is passed over field by field.
 * See docs/engines/storm3d/games/armada/formats/saved-game.md.
 */
struct ProgramSave {
    /** An object: its header, its class, and what it has left. */
    struct Object {
        BznMap::Object head;
        std::string classLabel; // its definition's: "wingman", "starbase"
        float health = 0;       // curHealth: its shields
        float maxHealth = 0;
        float energy = 0;                 // curSpecialEnergy
        float crew = 0;                   // a craft's curCrew
        std::array<int32_t, 5> systems{}; // a craft's systems' hit points
        bool craft = false;
        // A craft's craftSpeedState, how it moves for a shot's chance: 0
        // at warp, 1 slow, 2 stopped; and whether its engines are on.
        int32_t speedState = 1;
        bool enginesActive = true;
        bool specialForces = false; // a script holds it (SetSpecialForcesFlag): the computer player won't send it
        uint32_t address = 0;       // where it was when saved: what a process's owner names
        // A producer's: what it's building (empty for none), when it's
        // done, and the rest of its list.
        std::string building;
        float buildDone = 0; // buildDoneTime
        std::vector<std::string> queued;
        // A freighter's: its cargo, and the handles of its moon and station.
        float cargo = 0;
        int32_t moon = 0;
        int32_t station = 0;
        std::array<float, 3> site{}; // a construction ship's: where it builds (dropMat's position)
        // A pod's station's address, and a research station's pods'
        // addresses by its podHardpoints, 0 where none is.
        uint32_t podStation = 0;
        std::vector<uint32_t> pods;
        // Written, not read: what the file holds that Reluva keeps apart.
        uint32_t process = 0; // its AI process's address, 0 for none
        float maxEnergy = 0;
        uint32_t visible = 0; // isVisible: a bit a team that sees it now
        uint32_t seen = 0;    // a bit a team that has seen it
        std::array<float, 3> velocity{};
        std::string race;                   // raceString
        std::array<float, 3> place{};       // pos: where it is now, the header's being where it was put
        int32_t nameIndex = 0;              // m_nameIndex: its name's in its race's list
        std::array<float, 3> lightColour{}; // the directional light's
        // An asteroid field on a belt's: its path's name (empty for none),
        // its offset from it, where along it it was put and is now, and
        // its speed along it.
        std::string beltPath;
        std::array<float, 3> beltOffset{};
        float beltClosest = 0;
        float beltTime = 0;
        float beltSpeed = 0;
    };
    /**
     * A unit's AI process (0x424ea0): what it's doing. Its command is an
     * order's code (3 go, 5 attack, 7 the computer's attack, 0x18 mine...),
     * the points and targets those orders take.
     */
    struct Process {
        std::string kind = "CraftProcess"; // its class: CraftProcess, StarbaseProcess, SalvageProcess
        uint32_t address = 0;              // its own, what its unit's undefptr names
        uint32_t owner = 0;                // its unit's address
        int32_t serial = 0;                // m_this_command: its last order's number, counting all units' orders
        int32_t alert = 2;                 // AlertStatus: 0 red, 1 yellow, 2 green
        int32_t command = 0;               // PrimaryCommand
        int32_t target = 0;                // CommandedTarget: a handle, 0 none
        int32_t fireAt = 0;                // WhoToFireAt: what it fires at now, a handle, 0 none
        int32_t gotoObject = 0;            // GotoObject: a handle, 0 none
        int32_t returnTo = 0;              // ReturnToCommand: the order taken up again after this one
        int32_t queueDestination = 0;      // QueueDestination: the station whose queue it's in, a handle
        int32_t buildingState = 0;         // BuildingState: 0 on its way to its site, 1 there
        // Written, not read: where its unit is and faces, and its order's
        // route (an [AiPaths] address, 0 for none).
        std::array<float, 3> at{};
        float heading = 0;
        uint32_t route = 0;
        std::array<float, 3> destination{}; // CurrentCommandInfo's: its route's last point
        int32_t argument = 0;               // CurrentCommandInfo's ArgType: 1 a point, 2 an object, 0 none
    };
    /** A player's record (0x446850), slot 0 then 1 to 8. */
    struct Player {
        float dilithium = 0;
        float maxDilithium = 0;
        int32_t officers = 0;
        float crew = 0;
        float maxCrew = 0;
        int32_t teamColour = 0;
        int32_t mapColour = 0;
        /** Its stance to each player, slot 0 to 8: 0 an enemy, 1 neutral, 2 an ally. */
        std::array<int32_t, 9> relations{};
    };
    /** A computer player's (0x419680). */
    struct Computer {
        int32_t team = 0;
        bool computer = false; // AIControlled
        bool enabled = false;
        std::string personality;  // AIP_Name
        float weaponModifier = 1; // its special weapons' timer's multiplier, by the difficulty
        float specialTimer = 0;   // SpecialWeaponTimer: seconds to its next special weapon, 0 or less ready
    };

    std::string description;
    std::string map;              // msn_filename: "fad1.bzn"
    std::string terrain;          // TerrainName
    std::array<float, 6> area{};  // the map's bounds, as a map's
    std::array<float, 3> light{}; // AmbientRed, AmbientGreen, AmbientBlue
    std::string background;       // BackgroundArt
    int campaign = 0;
    int mission = 0;
    int runType = 0;
    float clock = 0; // start_time: the game's seconds when saved
    std::string techTree;
    std::string race;
    std::vector<Object> objects;
    std::vector<Player> players;
    std::string missionClass;    // "EmptyMission" in a campaign
    uint32_t missionAddress = 0; // what its processes' fMission names
    std::string scripts;         // "Federation1S.dsl"
    std::string rules;           // "Federation1R.drl"
    int processes = 0;           // the AI processes kept
    std::vector<Process> processList;
    bool done = false;
    bool failed = false;
    int areas = 0; // areas of interest
    std::vector<BznMap::Path> paths;
    std::vector<uint32_t> pathAddresses; // each path's old_ptr, what a route names it by
    int shots = 0;
    int explosions = 0;
    int effects = 0;
    std::vector<Computer> computers;
    std::string title; // missionTitle
    // The shroud (0x4453c0): a word a cell, a bit a team (bit 1 the
    // player's), row 0 along the map's far edge; ScannerResolution cells
    // across its longer side.
    int32_t shroudResolution = 0;
    std::vector<uint32_t> shroud;
    std::vector<BznMap::Field> scriptValues; // [CCA_Scripts]: the mission's DLLs' own, each as written
    int ghosts = 0;
    int difficulty = 0;
    std::string objectives; // the objectives' file: "F1OB1.txt"

    /**
     * Reads one, its definitions through `loader` for what the file doesn't
     * count: each object's class, its weapons, a research station's pods
     * and a shipyard's repair queues.
     * @return a failure where a field isn't what the program would read
     */
    Error parse(const std::vector<uint8_t> &file, const Odf::Loader &loader);
    /** parse, each field also put in `trace` as "its name: its value". */
    Error parse(const std::vector<uint8_t> &file, const Odf::Loader &loader, std::vector<std::string> &trace);
    /**
     * The file the program would read back as this: each field as parse
     * reads it, from what's here, else the program's own value for a unit
     * at rest, else 0. A unit's process is written where its `process`
     * names one in processList.
     */
    std::vector<uint8_t> write(const Odf::Loader &loader) const;
};

} // namespace reluva::storm3d

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// A saved game (game0.sav to game11.sav, one per slot, and auto.sav): what
// the load and save screens show of it, and its galaxy, the map the game is
// played on (docs/engines/botf/formats/sav.md).

namespace reluva::botf {

/** A saved game, as its slot shows it. */
struct SaveSummary {
    std::string name;        // up to 15 characters, UTF-8
    std::string description; // up to 50 characters, UTF-8
    int turn = 0;            // 0 is the first
    int empire = -1;         // the player's, 0 Cardassians to 4 Romulans; -1 not known
    bool multiplayer = false;
    /** The galaxy's shape, 0 irregular to 3 spiral, and size, 0 small to 2 large; -1 not known. */
    ///@{
    int galaxyShape = -1;
    int galaxySize = -1;
    ///@}
};

/** Reads `summary` from the saved game at `path`. */
Error readSaveSummary(const std::filesystem::path &path, SaveSummary &summary);

/** A planet of a star system, as the galaxy was made. */
struct SavedPlanet {
    std::string name;      // UTF-8: "Acamar I"
    std::string animation; // its picture's file in stbof.res: "vsal.ani"
    int size = 0;          // 0 small, 1 medium, 2 large
    int type = 0;          // the planet's type, a number (docs/engines/botf/formats/sav.md)
    int atmosphere = 0;    // its atmosphere, a number
    /**
     * Its food, energy and growth bonuses: 0 none, 310 some, 620 much
     * (docs/engines/botf/formats/sav.md).
     */
    ///@{
    int foodBonus = 0;
    int energyBonus = 0;
    int growthBonus = 0;
    ///@}
    /** Terraforming: the points it needs and those done; it's terraformed once done reaches needed. */
    ///@{
    int terraformNeeded = 0;
    int terraformDone = 0;
    ///@}
};

/** A kind of building in a system (strcInfo). */
struct SavedBuildings {
    int building = 0; // edifice.bst's number (its "number" field, not its place)
    int count = 0;
    int powered = 0; // how many of them are switched on
};

/**
 * An item of a player's system's production queue (systInfo's last 108
 * bytes): 24 bytes each, the building and ship words as the game left them
 * for the other kinds (docs/engines/botf/formats/sav.md).
 */
struct QueuedBuild {
    int buildOrder = 0; // 1 a building, 3 a ship, 5 trade goods
    int building = 0;   // edifice.bst's number, with build order 1
    int ship = 0;       // shiplist.sst's number, with build order 3
    int count = 1;      // how many to build
    bool operator==(const QueuedBuild &) const = default;
};

/** How many items a production queue holds. */
constexpr int kQueueItems = 4;

/** A star system: a sector's star and its planets. */
struct SavedSystem {
    std::string name;          // UTF-8: "Acamar"
    std::string starAnimation; // the star's pictures' name: "s-o-"
    int starType = 0;          // the star's type, a number (docs/engines/botf/formats/sav.md)
    int control = 0;           // 2 for the player's, 1 or 0 for the others (docs/engines/botf/formats/sav.md)
    int population = 0;        // as the system screen shows it: Sol 310 at the start
    int maxPopulation = 0;     // the same: Sol 335
    int residentRace = -1;     // race.rst's number of the people living there, or -1
    int controllingRace = -1;  // race.rst's number of who holds it, or -1 for none
    int dilithium = 0;         // natural dilithium, 0 to 5
    /**
     * The population working in industry, energy, food, research and
     * intelligence, in that order: 10 for each building manned.
     */
    std::array<int, 5> workers{};
    int buildOrder = 0;  // what it's building: 1 a building, 3 a ship, 5 trade goods (others not yet seen)
    int building = 0;    // with build order 1, the building's edifice.bst number
    int ship = 0;        // with build order 3, the ship's shiplist.sst number
    bool buying = false; // the player's: the item being built is to be bought this turn
    /**
     * The player's: the production queue, at most kQueueItems, the first
     * being built (its build order, building and ship as the fields above).
     */
    std::vector<QueuedBuild> queue;
    /**
     * What the last turn worked out, as the system screen shows it; all 0
     * in a save made before the first turn has passed.
     */
    ///@{
    int food = 0;
    int industry = 0;
    int energy = 0;     // made, before what the buildings use
    int energyUsed = 0; // by the buildings switched on
    int intelligence = 0;
    int research = 0;
    int taxes = 0; // credits: Sol's 76 at 335 people, Xerxes' 3 at 14 (not all the screen's credits)
    ///@}
    int morale = 0; // its people's: 100, "content", in every save seen
    /**
     * The building it builds in each main line, by edifice.bst's number:
     * food, energy, industry, intelligence and research; -1 where it has
     * none yet (Xerxes' Type 1 farms and nothing else).
     */
    std::array<int, 5> mainBuildings{-1, -1, -1, -1, -1};
    std::vector<SavedBuildings> buildings; // strcInfo's, by readSavedBuildings()
    /** Where it's drawn on the galaxy's small map, in its pixels: 5 a sector. */
    ///@{
    int mapX = 0;
    int mapY = 0;
    ///@}
    std::vector<SavedPlanet> planets;
};

/** A stellar object: a nebula, a black hole, a pulsar or a wormhole. */
struct SavedStellarObject {
    int type = 0;     // 0 black hole, 1 X-ray pulsar, 2 nebula, 3 neutron star, 10 wormhole, 11 radio pulsar
    std::string name; // UTF-8: "Black Hole C4", by its sector's column and row
    /** Where it's drawn on the galaxy's small map, as SavedSystem's. */
    ///@{
    int mapX = 0;
    int mapY = 0;
    ///@}
};

/** An outpost or starbase (starBaseInfo): the ship class it was built as, standing in its sector. */
struct SavedOutpost {
    std::string name;     // "Outpost" or "Starbase"
    int owner = 0;        // race.rst's number of the empire it's the outpost of
    int sector = 0;       // its sector's number: row by the galaxy's width, and column; one a sector
    int role = 6;         // its class's role, as shiplist.sst's: 6 an outpost, 7 a starbase
    int shipClass = 0;    // its class's shiplist.sst number: 28, the Federation's outpost
    double buildCost = 0; // its class's build cost, as it was when built
    /**
     * How much of it is built: 400 more each turn its construction ship
     * works; under construction until it reaches buildCost.
     */
    double constructed = 0;
    int hitPoints = 0; // its class's
    int unknown48 = 1; // a word not known: 1, and 2 for the one starbase seen
};

/** One square of the galaxy's grid. */
struct SavedSector {
    int system = -1;        // an index into SavedGalaxy::systems, or -1
    int stellarObject = -1; // into SavedGalaxy::stellarObjects, or -1
    int starbase =
        -1; // the sector's own number where an outpost or starbase is, else -1; written from SavedGalaxy::outposts
    uint16_t claims = 0;   // the empires claiming it: bit 0 Cardassians to bit 4 Romulans
    uint64_t explored = 0; // the races that have explored it, a bit each by race.rst's number
    uint64_t revealed = 0; // the races that have seen it, explored or not, a bit each
    /**
     * Each empire's scanners' strength there, Cardassians to Romulans: more
     * than 0 where they reach it now, less where something hides it.
     */
    std::array<int, 5> scanStrength{};
};

/** A saved game's galaxy: its grid of sectors, and what's in them. */
struct SavedGalaxy {
    int size = 0; // 0 small, 1 medium, 2 large
    /** The grid's size, in sectors. */
    ///@{
    int width = 0;
    int height = 0;
    ///@}
    std::vector<SavedSector> sectors; // row by row from the top left
    std::vector<SavedSystem> systems;
    std::vector<SavedStellarObject> stellarObjects;
    std::vector<SavedOutpost> outposts; // starBaseInfo's, by readSavedOutposts()

    /** The sector at column `x` and row `y`, which must be in the grid. */
    const SavedSector &at(int x, int y) const { return sectors[size_t(y * width + x)]; }
};

/**
 * Reads the galaxy of the saved game at `path`: its galInfo, sector.lst,
 * systInfo and stellInfo files.
 * @return An error if one is missing, or they don't agree with each other.
 */
Error readSavedGalaxy(const std::filesystem::path &path, SavedGalaxy &galaxy);

/** A major empire's state, as the galaxy screen's empire panel shows it. */
struct SavedEmpire {
    std::string name;   // UTF-8: "the United Federation of Planets"
    std::string leader; // UTF-8: "the Federation President"
    int credits = 0;    // its treasury now, after what's been bought this turn
    int creditsPerTurn = 0;
    int dilithiumPerTurn = 0;
    int researchPoints = 0; // a turn's research, all fields together
    int population = 0;     // all its systems'
    int supportCost = 0;    // a turn's upkeep, in credits
    int shipsBuilding = 0;
    int morale = 0;       // its morale level
    int intelligence = 0; // a turn's intelligence points
    /** Towards each empire, Cardassians to Romulans: its treaty's state, whether it may enter that empire's territory, and whether they trade. */
    ///@{
    std::array<int, 5> treatyStatus{};
    std::array<bool, 5> territoryAccess{};
    std::array<bool, 5> tradeAllowed{};
    ///@}
    uint64_t knownRaces = 0; // the races it has met, a bit each by race.rst's number
    int tradeRoutes = 0;
    std::vector<int> systems; // its provinces (provInfo#), by their number in systInfo
};

/**
 * Reads the five major empires, Cardassians to Romulans, from the saved game
 * at `path`: its empsInfo file, and provInfo0 to provInfo4 where it has them.
 */
Error readSavedEmpires(const std::filesystem::path &path, std::array<SavedEmpire, 5> &empires);

/** A task force: ships moving together, a single ship being one. */
struct SavedTaskForce {
    int id = 0;
    int owner = 0; // race.rst's number of the race it belongs to
    int ships = 0;
    std::vector<int> shipIds; // its ships, by SavedShip::id
    /** The sector it's in, column and row. */
    ///@{
    int x = 0;
    int y = 0;
    ///@}
    /** The sector it's ordered to, column and row; -1 for none. */
    ///@{
    int destinationX = -1;
    int destinationY = -1;
    ///@}
    int mission = 0; // its orders' number (docs/engines/botf/formats/sav.md)
    /**
     * What its ships add up to, kept with it: what they can do (a bit each),
     * the first colony ship's number or -1, the production and scan range
     * of the best of them, and their range and speed, the slowest's.
     */
    ///@{
    int abilities = 0;
    int firstColonyShip = -1;
    int production = 0;
    int scanRange = 0;
    double range = 0;
    double speed = 0;
    ///@}
    int control = 0; // 1 for the major empires', 2 or 3 for minor races' and monsters'
    int orderId = 0; // the order its mission came from, or 0
    bool cloaked = false;
    int unknown48 = -1; // a word not known, -1 in every task force seen
};

/** A ship. */
struct SavedShip {
    std::string name;   // UTF-8: "USS Martynov A"
    int id = 0;         // its number: ShipCntr counts them, so ships lost leave gaps
    int race = 0;       // race.rst's number of the race it belongs to
    int shipClass = 0;  // its class's shiplist.sst number: 35, the Oberth class Science Vessel
    int taskForce = 0;  // SavedTaskForce::id of the task force it's in
    int shields = 0;    // its class's shields when whole
    int hull = 0;       // its hit points, its class's when whole
    int experience = 0; // its crew's: 350 for the Klingons' at the start, 0 for the others'
    int experienceLevel = 0;
    /** Bonuses to its beams' and torpedoes' accuracy and to its defense. */
    ///@{
    int beamAccuracyBonus = 0;
    int torpedoAccuracyBonus = 0;
    int defenseBonus = 0;
    ///@}
    int cloak = 0; // 0, 1 or 4 in the saves seen; for battles
    /**
     * Figures its class sets (docs/engines/botf/formats/sav.md): agility,
     * interception and bombing, a troop transport's construction and
     * ground combat strength.
     */
    ///@{
    int agility = 0;
    int interception = 0;
    int bombing = 0;
    int construction = 0;
    int groundCombat = 0;
    ///@}
};

/** Reads the ships of the saved game at `path` (its GShipList file). */
Error readSavedShips(const std::filesystem::path &path, std::vector<SavedShip> &ships);

/**
 * Reads the task forces of the saved game at `path` (its GWTForce file),
 * placing their destinations on a grid `width` sectors wide (the galaxy's).
 */
Error readSavedTaskForces(const std::filesystem::path &path, int width, std::vector<SavedTaskForce> &taskForces);

/** An order given this turn, by the player or the computer, carried out when the turn ends. */
struct SavedOrder {
    /** What it orders; the numbers are the game's. */
    enum class Type { kEconomy = 0, kResearch = 1, kMilitary = 2, kDiplomacy = 5, kLabor = 7 };
    int id = 0;
    int turn = 0;       // the turn it was given, 0 the first
    int race = 0;       // race.rst's number of the race that gave it
    int type = 0;       // a Type, or another number
    int system = -1;    // economy and labor: the system's index in SavedGalaxy::systems
    int buy = 0;        // economy: 0 to build, 1 to buy what's being built
    int buildOrder = 0; // economy, building: as SavedSystem's
    int building = -1;  // and its building, or -1
    int ship = -1;      // and its ship, or -1
    int taskForce = -1; // military: the task force's id
    int mission = 0;    // and its mission, as SavedTaskForce's (0 to move)
    /** Military: the sector it's sent to, column and row. */
    ///@{
    int destinationX = -1;
    int destinationY = -1;
    ///@}
    /**
     * Labor: the system's workers, as SavedSystem::workers (the last 0);
     * research: the empire's shares, as SavedResearch's.
     */
    std::array<int, 6> values{};
};

/** Reads the orders of the turn the saved game at `path` was saved in (its ordInfo file); none without one. */
Error readSavedOrders(const std::filesystem::path &path, std::vector<SavedOrder> &orders);

/**
 * How each major empire, Cardassians to Romulans, shares its research out
 * among biotech, computers, construction, energy, propulsion and weapons:
 * a percentage each, as the research screen shows them.
 */
using SavedResearch = std::array<std::array<int, 6>, 5>;

/** Reads each major empire's research shares from the saved game at `path` (its techinfo file). */
Error readSavedResearch(const std::filesystem::path &path, SavedResearch &research);

/** What the galaxy screen shows of a saved game. */
/** One of the last turn's results (result.lst): an event an empire hears of. */
struct SavedResult {
    int race = 0; // race.rst's number of the empire it's for
    /** Its kind: 0x100 economic, 0x200 ?, 0x300 military, 0x400 intelligence, 0x500 diplomatic. */
    int kind = 0;
    int content = 0;    // what its content says (docs/engines/botf/formats/sav.md)
    int eventValue = 0; // a system's or ship's number, or -1; 0 for a new game's own fleets
};

/**
 * Reads the last turn's results from the saved game at `path`: result.lst,
 * in chunks, each LZSS-compressed on its own; none if it has no result.lst.
 */
Error readSavedResults(const std::filesystem::path &path, std::vector<SavedResult> &results);

/** A race's diplomatic state (alienInfo), by race.rst's number; the minor races' matter. */
struct SavedRace {
    bool alive = false;
    int homeSystem = -1;         // its home system's number in systInfo, or -1
    uint64_t knownRaces = 0;     // the races it has met, a bit each
    std::array<int, 5> treaty{}; // its treaty with each empire, Cardassians to Romulans: 0 none
    int status = 0;
};

/** Reads every race's diplomatic state (alienInfo, 64 bytes each); none if it has no alienInfo. */
Error readSavedRaces(const std::filesystem::path &path, std::vector<SavedRace> &races);

/** Reads the systems' buildings (strcInfo) into `systems`, read before by readSavedGalaxy(). */
Error readSavedBuildings(const std::filesystem::path &path, std::vector<SavedSystem> &systems);

/** A diplomatic agreement between two races (treaty). */
struct SavedTreaty {
    std::string name; // the race that took it's, in some ("Romulans"); empty in most
    int number = 0;   // the treaty file's next number counts them, from 0
    int type = 0; // 1 peace (non-aggression and the like), 2 alliance, 3 war pact, 5 to 7 with minor races, 8 a gift
    /** The race that offered it and the one that took it, by race.rst's number. */
    ///@{
    int from = 0;
    int to = 0;
    ///@}
    /** The turns it runs from and to; to is 0 for one with no end. */
    ///@{
    int startTurn = 0;
    int endTurn = 0;
    ///@}
    int duration = 255; // in turns, endTurn less startTurn; 255 for one with no end
    int unknown28 = 1;  // a word not known: 1 in every treaty between empires seen, 0 in some with minor races
};

/**
 * Reads the treaties from the saved game at `path`: a count, the next
 * number, then 116 bytes each; none, and a next number of 0, if it has no
 * treaty file.
 */
Error readSavedTreaties(const std::filesystem::path &path, std::vector<SavedTreaty> &treaties, int &nextNumber);

/** A major empire's research: its level in each field, and what it may build. */
struct SavedTechnology {
    /** By field: biotech, computers, construction, energy, propulsion, weapons, sociology. */
    std::array<int, 7> levels{};
    std::vector<bool> buildable; // by edifice.bst's number
};

/**
 * Reads each major empire's technology, Cardassians to Romulans, from the
 * saved game at `path` (techinfo's races' entries); none if it has no
 * techinfo.
 */
Error readSavedTechnology(const std::filesystem::path &path, std::array<SavedTechnology, 5> &technology);

/** Everything read from a saved game. */
struct SavedGame {
    SaveSummary summary;
    SavedGalaxy galaxy;
    std::array<SavedEmpire, 5> empires;
    std::vector<SavedShip> ships;
    std::vector<SavedTaskForce> taskForces;
    /** The numbers the next ship and task force will have (ShipCntr, TForceCntr). */
    ///@{
    int nextShipId = 0;
    int nextTaskForceId = 0;
    ///@}
    std::vector<SavedResult> results;
    std::vector<SavedTreaty> treaties;
    int nextTreatyNumber = 0; // the number the next treaty will have
    std::vector<SavedRace> races;
    std::array<SavedTechnology, 5> technology;
    std::vector<SavedOrder> orders; // ordInfo's, the turn's orders
};

/**
 * Reads the outposts and starbases from the saved game at `path`
 * (starBaseInfo, 92 bytes each); none if it has no starBaseInfo.
 */
Error readSavedOutposts(const std::filesystem::path &path, std::vector<SavedOutpost> &outposts);

/** Reads the next ship's and task force's numbers (ShipCntr and TForceCntr) into `game`. */
Error readSavedCounters(const std::filesystem::path &path, SavedGame &game);

/** Reads `game` from the saved game at `path`: each of its parts, as the functions above. */
Error readSavedGame(const std::filesystem::path &path, SavedGame &game);

} // namespace reluva::botf

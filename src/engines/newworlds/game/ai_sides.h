// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/ai_data.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/world.h"

#include <array>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <optional>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// A unit or building of a type put on the map for a side: its hit points,
// weapon and speed from the type (the local player's own vehicles and
// buildings are tougher: the game gives the Federation 1.2 times the hit
// points, the Romulans 1.3; docs/engines/newworlds/systems/combat.md#sides-and-combat). Returns its id.
int spawnObject(World &world, int slot, char race, const CombatType &type, float x, float y, const std::string &label,
                const std::string &model = {}, bool player = false);
// The type of that name for a side of that race: the race's own if it
// has one, else the first of that name (several races' types share a
// name: the containment device is 118 for the Federation, 207 for the
// Klingons); only buildings if asked. nullptr: none.
const CombatType *typeNamed(std::string_view name, char race, bool buildingsOnly = false);

// The setup's Cadet box (docs/engines/newworlds/systems/combat.md#vehicles-and-turrets): the player's objects
// get twice their hit points instead of the race's bonus. A setting for the
// game, as the game keeps it; read as each object is made.
void setCadetMode(bool on);
bool cadetMode();

// Where the n-th of the units a mission places on one spot stands: round
// the spot ring by ring (eight to a ring), clear of a building standing on
// it (the game parks a colony's vehicles round its hub).
bool isBee(const CombatType &type);
// A main hub's type (the colonies' and the natives' bases).
bool isMainHub(int type);
// A starting vehicle the game lines up in its side's rally group (one
// that fights, scouts or scans; not a bee or an unarmed APC).
bool joinsRallyGroup(const CombatType &type);
// The side's orders armed as the level starts that take their units from
// its own (a patrol, sweep or guard, whatever its delay): a
// vehicle made then is offered first to an order waiting for one, and only
// then to the parking groups (STNW.exe's offer handler, 0x5e5040, its
// requests first, 0x5f1d50). Taken in the orders' turn, each its type's
// vehicles in the records' order; placed straight on the order's first
// waypoint, spread as its group gathers (a recording of R8: its four
// prepositioners' nine vehicles stand at the abandoned base's posts from
// the start, the other five parked by the hub; J6's briefings: the
// Klingons' vehicles single round their base, their patrols' posts).
class StartClaims {
public:
    StartClaims(std::string_view mission, int slot, int player);
    // Where a vehicle of the type goes if an order takes it.
    std::optional<std::pair<float, float>> take(int type);

private:
    struct Claim {
        int type = 0;
        int left = 0;
        int taken = 0;
        float x = 0;
        float y = 0;
    };
    std::vector<Claim> _claims;
};

// The vehicles a player's own vehicle yard makes only for one of the
// mission's orders for the player's side, not on the yard's panel: J8's
// anomaly devices (224-226) and R9's alien device (227), with their costs
// and build values as the executable registers them
// (docs/engines/newworlds/systems/economy.md#costs-and-prerequisites); nullptr for any other type.
const VehicleType *orderOnlyVehicle(int type);

// The names the scripts know an object by, for the player playing slot
// playerSlot: its own side's by type ("colony-hub", "phaser-tank"), other
// colonies' with their race ("klingon-colony-hub", "klingon-hub"), the
// natives' as they are ("taubat-hangar"); and its label, if it has one.
std::vector<std::string> scriptNames(const Unit &u, int playerSlot);

// The sides a mission's AI plays (every slot but the player's): what they
// place, their stances, the orders the game gives them and those the script
// sends (docs/engines/newworlds/systems/combat.md#sides-and-combat, docs/engines/newworlds/systems/ai.md#ai-colonies).
//
// An order waits for its time (mission seconds from the start). Its units
// are beamed in where the game's attack group puts them, or are the side's
// own idle ones of the type, nearest first; those it lacks are asked of the
// side's vehicle yards, and the group sets off once it has them all. Guards
// hold their spot and fight what comes near; patrols go round their
// waypoints; assaults follow theirs, fighting what they meet, then go for
// the nearest enemy. Units an order beams in carry its name as their label
// (the scripts' group: destroyed orion-attack2j).
//
// The other colonies (slots 0-2) each run an economy as the player's does,
// except that what they build and make costs them nothing. A build order
// puts a site up on its spot once the spot is clear; a named one (task 9)
// builds again whenever its building is gone. Orders the game marks as
// also for a human side run for the player too, with the player's units
// (a device only such an order makes, of the player's yards).
class AiSides {
public:
    // A savestate's part (docs/engines/newworlds/systems/saves.md#savestates): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer &s);
    AiSides(std::string_view mission, int playerSlot, World &world);

    // Places every AI side's objects and starts the orders that run from
    // the start; the stances between all sides as the mission sets them.
    void start();
    // The mixed-ore counter the colonies' economies share (Economy::setOreCycle).
    void setOreCycle(int *shared);
    // The ground, for the AI colonies' mining stations (before start).
    void setGround(ColonyMap ground) { _ground = std::move(ground); }
    // Whether a side sees a block now (its build orders wait for it).
    void setSeen(std::function<bool(int slot, int bx, int by)> seen) { _seen = std::move(seen); }
    // The player's vehicle yards, for the player's side's orders (J8's
    // device controllers, R9's): a group short of a type only an order
    // makes (orderOnlyVehicle) asks them for it, as a computer's side asks
    // its own (true if one was ordered); the vehicle, made, is handed over
    // with delivered().
    void setPlayerYards(std::function<bool(int type)> order) { _playerYards = std::move(order); }
    // The buildings the player's side's own orders want (CD1's, MarkL1's:
    // STNW.exe hands every build order to its side's colony, 0x5e12f0 ->
    // 0x5f0a60, so the player's to its economy and bees): the colony's
    // object for one ordered at a point, or 0 if it can't be.
    void setPlayerBuild(std::function<int(const std::string &name, float x, float y)> order) {
        _playerBuild = std::move(order);
    }
    // The buildings' docks (docs/engines/newworlds/systems/bees.md#docking), by model, read with the
    // models (MissionSim::useModels): the natives' factories' and the
    // other colonies' (their economies' yards and bees use them). A unit
    // a factory or yard makes rolls out through the dock to its DEPARTURE
    // point (Economy::rollOutTicks, rollOutSpot).
    void setDocks(std::function<Economy::DockPoints(const std::string &model)> docks);
    // The models of the natives' factories (a Taubat hangar's
    // geo/bad/tw.geo), whose docks those are.
    static std::vector<std::string> factoryModels();
    // Those and the other colonies' buildings' models: all setDocks is
    // asked for.
    std::vector<std::string> dockModels() const;
    // A vehicle the player's yard made: to the oldest of the player's
    // groups waiting for one of its type (false if none is).
    bool delivered(int type, int id) { return deliver(_player, type, id); }
    // An AI colony's economy; nullptr for the player's slot and natives.
    const Economy *colony(int slot) const;
    // The AI colonies' economies, by slot (their bees to draw).
    std::vector<std::pair<int, const Economy *>> economies() const;
    // An AI colony's building: its economy and its structure there
    // ({nullptr, 0} for any other unit).
    std::pair<const Economy *, int> structureOf(int unitId) const;
    // An AI colony's building's door frame (0 shut to 7 open: its bees and
    // roll-outs through its dock, Economy::dockBee); 0 for any other unit.
    int doorOf(int unitId) const;
    // A capture team going into (in) or out of a building that isn't the
    // player's: its ten people through the building's dock, each stepping
    // its door over their slow leg (STNW.exe 0x5fe9eb, 0x602360 /
    // 0x602d20, a crew party's pace 19 a tick). Out: the ticks till the
    // last is out (0 not known).
    int captureDoors(int building, bool in);
    // Whether any of a building's dock slots is held (0x5bd010): an AI
    // colony's bees and roll-outs through it (its economy), a native
    // factory's unit rolling out, or a team or party through it.
    bool dockBusy(int building) const;
    // The room test the colonies' bees and roll-outs use at docks
    // (Economy::setRoom).
    void setRoom(Economy::RoomTest room);
    // A defensive turret's shot paid for from its colony's power (true if
    // it has no colony to pay).
    bool payShot(const Unit &turret, float power);
    // A script's ai action: "<order>..." or "abort <order>...", for the
    // side named ("klingon", "metar"). False if the mission lacks any of them.
    bool order(const std::string &side, const std::string &text);
    // A script's stance action (hostile, neutral, allied): the side named
    // takes that stance towards the player (as the game's stance switch).
    void stance(const std::string &side, const std::string &verb);
    // The slots a script's side name means: those of that race, or placing
    // its objects (R2's Orion tanks share the Taubat slot).
    std::vector<int> slotsNamed(const std::string &side) const;
    char raceOf(int slot) const;

    void advance(double seconds);

    // What combat did, as the scripts' events: destroyed <name> for each
    // name of each object destroyed, hub-destroyed <race> for another
    // colony's hub (and side-failed <race> when that colony is one of the
    // mission's playable sides: a joint mission's rival, whose own mission
    // fails with its hub), count <name> <n> when the number left of a kind
    // changes (other than the player's buildings, which the colony counts)
    // or of a side's group ([<race>-]small-buildings, large-buildings,
    // fighting-units), and colony-size [<race>] <percent> as a side's
    // colony grows or shrinks against its start.
    std::vector<ScriptEvent> observe(const std::vector<WorldEvent> &events);

    // Running orders, for tests and the title: by name ("" for unnamed).
    std::vector<std::string> running() const;
    // Each order not yet over, as a headless run reports it.
    struct OrderStatus {
        const NpcOrder *order;
        bool started;
        bool gathered;
        bool hunting;
        bool guarding; // holding where its waypoints ended
        bool holding;  // a named sweep waiting at its first leg for its message
        // its units now, those asked of the yards
        int units;
        int awaited;
        int leg;
        double legSeconds;    // since its leg began (since it started, while gathering)
        int site;             // a build's building, once put up (its unit id)
        int blocker;          // a build's: what stands on its spot instead (unit id; 0 none)
        std::string refusal;  // else why its spot fails the placement test (empty: it passes)
        std::vector<int> ids; // its units
    };
    std::vector<OrderStatus> status() const;

private:
    struct Running {
        const NpcOrder *order;
        std::vector<int> units;
        int leg = 0;
        // since it started, since its leg began
        double clock = 0;
        double legClock = 0;
        bool started = false;
        bool gathered = false;
        bool hunting = false;
        bool done = false;
        int awaited = 0;       // units asked of the yards and not yet out
        int site = 0;          // a build order's building, once put up
        int groups = 0;        // groups sent and lost (it tries three in all)
        bool guarding = false; // its units hold their spot now (a guard, a patrol ending as one)
        bool seen = false;     // a message came for it (a patrol or sweep then goes without its delay)
        // The members given this leg's move (STNW.exe's group commander:
        // each gets it once, and its move's end, wherever it stops, is
        // its report).
        std::vector<int> sent{};
        // A named sweep's go flag (the order's +0x29): set by its first
        // script message; till then its group holds at its first waypoint
        // (the record's hold leg, +0xdc, 0 for every named sweep). Kept
        // through a rearm in modes 3, 5 and 6, cleared in the others.
        bool released = false;
        int stagger = 0; // its commander's count of starts given (+0x18)
    };
    // A member's move given late, (the group's count mod 12) + 1 ticks
    // after (the wait task 0x5f7950): at tick, to (x, y).
    struct LateMove {
        int id = 0;
        int tick = 0;
        float x = 0;
        float y = 0;
        friend void syncState(save::Serializer &s, LateMove &m) { s(m.id)(m.tick)(m.x)(m.y); }
    };
    std::vector<LateMove> _lateMoves;
    // Units a sweep let go, on fire at will until their next report (2000
    // ticks): no group takes them before (0x5e66f0, 0x5e6880).
    std::map<int, double> _letGoUntil;
    void moveLate(Running &r, int id, float x, float y);
    struct Colony {
        std::unique_ptr<Economy> economy;
        std::map<int, int> structureOf; // unit id: its structure in the economy
    };
    void queue(const NpcOrder &o);
    void fire(Running &r);
    void gather(Running &r);
    void build(Running &r);
    void colonies(double seconds);
    void steer(Running &r);
    bool ready(const Running &r) const;
    void rearm(Running &r);
    std::pair<float, float> wayPoint(const NpcOrder &o, int leg) const;
    std::pair<float, float> openSpot(float x, float y) const;
    bool home(int slot, float &x, float &y) const;
    bool deliver(int slot, int type, int id);
    int outstanding(int slot, int type) const;
    void factories(double seconds);
    // A native side's factory (a Taubat hangar, a Metar portal) at work:
    // one unit at a time, free (docs/engines/newworlds/systems/ai.md#ai-colonies).
    // A door stepped over a leg (0x601b80): after delay ticks, a frame open
    // a tick while more than 8 of its leg's ticks are left, then shut.
    struct DoorPulse {
        int unit = 0;
        int delay = 0;
        int leg = 0;
        friend void syncState(save::Serializer &s, DoorPulse &p) { s(p.unit)(p.delay)(p.leg); }
    };
    std::vector<DoorPulse> _doorPulses;
    std::map<int, int> _nativeDoors; // a native building's door frame (0 shut to 7 open), by its unit
    void stepDoors();
    struct FactoryJob {
        int factory = 0; // the building's unit id
        int slot = 0;
        int type = 0;
        double left = 0; // seconds still to build
        // Rolling out, its room checks passed and the ticks till it looks
        // again (as a yard's, Economy::VehicleJob).
        int roomPassed = 0;
        int roomLook = 0;
        friend void syncState(save::Serializer &s, FactoryJob &j) {
            s(j.factory)(j.slot)(j.type)(j.left)(j.roomPassed)(j.roomLook);
        }
    };

    std::string _mission;
    int _player;
    World &_world;
    std::map<int, char> _races;
    std::vector<Running> _running;
    std::map<int, Colony> _colonies;
    std::map<int, double> _nativeSites; // a building going up without an economy: seconds put in
    std::function<int(const std::string &, float, float)> _playerBuild;
    std::map<int, std::deque<int>> _factoryQueue; // per native slot: unit types asked for, oldest first
    std::vector<FactoryJob> _factoryJobs;
    // per slot: colony size at the start, its shares last told
    std::map<int, int> _colonyBase;
    std::map<int, int> _colonyShare;
    std::map<int, int> _colonyTotal;
    ColonyMap _ground;
    std::function<bool(int slot, int bx, int by)> _seen;
    std::function<bool(int type)> _playerYards;
    std::function<Economy::DockPoints(const std::string &model)> _docks;
    Economy::RoomTest _room;
    Economy::DockPoints dockOf(const std::string &model) const;
    void colonyDocks();
    std::map<std::string, int> _counts;
    // What observe() counted from, as it was last time (not saved: made
    // again on the first observe() after a load): while no unit's counted
    // figures change, the counts can't either.
    struct Observed {
        int id;
        int slot;
        int type;
        char side;
        bool building;
        bool built;
        bool held;
        std::string name;
        std::string label;
    };
    std::vector<Observed> _observed;
    bool _observedValid = false;
    std::map<int, int> _observedSize;
    std::map<int, int> _observedTotal;
    // Units steer() last sent somewhere with no way there (an empty path),
    // from where and to where: from the same spot to the same place
    // findPath() gives the same again (not saved) while what it reads is
    // the same (World::pathGeneration, kept with each).
    struct NoWay {
        std::array<float, 4> from;
        uint32_t pathGeneration;
        friend void syncState(save::Serializer &s, NoWay &v) { s(v.from)(v.pathGeneration); }
    };
    std::map<int, NoWay> _noWay;
    double _clock = 0;
    int _ticks = 0;       // the game's ticks so far (20 a second)
    double _tickRest = 0; // and a part of one, carried
};

} // namespace reluva::newworlds

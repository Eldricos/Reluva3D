// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/savestate.h"
#include "engines/newworlds/mission_script.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::newworlds {

// A colony's economy while playing: its stock, buildings going up, power,
// mines and the resource processor. The rules and figures are the game's
// own, as studied in its executable (docs/formats/newworlds/exe.md): a
// simulation of 20 ticks a second; costs and prerequisites per side; power
// buffers charged from a shared supply; mines working the ground round them
// and a processor refining each ore into one material. Where the
// executable's figure wasn't found (construction speed, how fast the bees
// carry ore) the training missions' timings stand in (play-vm-tutorials.md).

// The colony's six materials, in the NEW WORLDS panel's order.
enum Material { Dilithium, Polycomp, Thermoconc, Transalumin, Nitrium, Duranium, kMaterials };
using Stock = std::array<int, kMaterials>;
const char* materialName(int m); // "DILITHIUM", ...
// A material by a script's name for it ("dilithium", "polycomposite",
// "polycomp", "transalumin", ...); -1 if none.
int materialNamed(std::string_view name);
// The stock counts dilithium to trans al in thousands of the game's units
// and nitrium and duranium in hundreds (so a tonne of ore raises nitrium
// ten times as much as polycomp).
int unitsPerMaterial(int m);

// The six raw ores, by deposit kind 1-6 (gmf.md#resource-deposits); the
// processor makes ore kind k into material k - 1.
constexpr int kOres = 6;
const char* oreName(int kind); // "dilithium", "talgonite", ... (kind 1-6)

constexpr double kTicksPerSecond = 20;

struct BuildingType {
    std::string id;    // the mission scripts' name: "construction-yard"
    std::string panel; // the selection panel's: "CONSTRUCTION YARD"
    std::array<Stock, 3> cost{}; // per side (Federation, Klingon, Romulan), in stock units
    // What must stand first, per side: buildings and upgrades by id.
    std::array<std::vector<std::string>, 3> needs;
    std::string upgradeOf;  // an upgrade: the building it's fitted to (no placing)
    bool onDeposit = false; // a mining station: stands on a deposit
    bool orderable = true;  // offered by the build menu
    std::array<bool, 3> sides{true, true, true}; // the sides that have it (a lab is one side's)
    // Power, in the game's units a tick: a generator's output at full
    // efficiency (per side), or a consumer's buffer (capacity, intake a
    // tick) and its standing use a tick.
    std::array<float, 3> output{};
    float bufferCap = 0, intake = 0, demand = 0;
    int capacity = 0;         // colony capacity it adds once built
    // Its efficiency's terms (exe.md#crew-and-efficiency): the officer
    // speciality it wants (0 none: the officer term is then whole) and
    // whether its crew counts (generators, hubs, pads, housing, farms and
    // defences work whole without).
    int speciality = 0;
    bool crewless = true;
    // People: the crew it needs to work at all, the crew it takes (its
    // slots), and the people it can house in its pool (hub 150,
    // accommodation 200).
    int required = 0, crewSlots = 0, poolSlots = 0;
    double buildSeconds = 40; // order to finished
    // The Klingons' and Romulans' where their models build faster or
    // slower (0: the same).
    double kliSeconds = 0, romSeconds = 0;
    double secondsFor(char side) const {
        return side == 'K' && kliSeconds > 0 ? kliSeconds : side == 'R' && romSeconds > 0 ? romSeconds : buildSeconds;
    }
    const Stock& costFor(char side) const;
    const std::vector<std::string>& needsFor(char side) const;
};
// Whether a building is a mine: the mining station, or the advanced one
// (STNW.exe builds both with the same mining parts: only its hit points,
// model, sensor range, cost and prerequisites differ).
inline bool isMineType(std::string_view type) { return type == "mining-station" || type == "advanced-mining-station"; }

const std::vector<BuildingType>& buildingTypes();
const BuildingType* buildingType(std::string_view id);

// A vehicle the vehicle yard makes (exe.md#vehicle-production): the side's,
// by the game's type id, its cost, what must stand first (buildings,
// upgrades, the science station's labs) and its build value: the yard
// works value x 300 units of power into it, at its efficiency.
struct VehicleType {
    int type;
    char side;
    const char* panel; // "PHASER TANK"
    Stock cost;
    std::vector<std::string> needs;
    int value;
    bool bee() const;  // goes into the hub, not out on the map
};
const std::vector<VehicleType>& vehicleTypes();
const VehicleType* vehicleType(int type);

// The ground the colony stands on, by block: its deposit kind (0 none) and
// the amount its map cell holds (50-300; each unit a mining take of a
// tonne).
struct ColonyMap {
    std::function<int(int bx, int by)> depositKind;
    std::function<int(int bx, int by)> depositAmount;
};

struct ColonyStructure {
    int id = 0;
    std::string type;
    float x = 0, y = 0;  // its middle, world units
    float progress = 1;  // 0 when ordered, 1 built
    int blockX = -1, blockY = -1; // a mine's block
    bool exhausted = false;
    float stored = 0;    // its power buffer
    float fill = 1;      // the buffer's fill, averaged (for efficiency)
    float supply = 1;    // the share of what it asked that it got, averaged (its panel's SUPPLY)
    float health = 1;    // its hit points' share, 0-1
    int crew = 0;        // at work in it
    int pool = 0;        // housed in it (hub, accommodation)
    int wanted = 0;      // crew asked for and not yet sent
    int target = -1;     // the crew the player wants in it (-1: all its slots)
    bool evacuating = false; // being razed: its people leaving
    int evacTicks = 0;       // ticks since
    bool beaming = false;    // (unused: kept in saves; crew no longer beam down to a building)
    int host = 0;            // an upgrade or add-on: the building it's fitted to (its id)
    // People let go and waiting in it for a transport that has no hub to
    // take them to (STNW.exe 0x5e83c0: off its crew, not working; they
    // die with it).
    int awaiting = 0;
    // Construction: the seconds of one bee's work done on each of its four
    // sections (Economy::buildTick).
    std::array<float, 4> sectionsDone{};
    // People on their way to it: how many, and seconds still to walk
    // (kRiding: in, or waiting for, one of the colony's transports).
    std::vector<std::pair<int, double>> coming;
    // A vertical dock's door (its model's animated sheet): the frame shown,
    // 0 shut to 7 open, stepped by a transport going in or out (0x601b80).
    int door = 0;
    friend void syncState(save::Serializer& s, ColonyStructure& v) {
        s(v.id)(v.type)(v.x)(v.y)(v.progress)(v.blockX)(v.blockY)(v.exhausted)(v.stored)(v.fill)(v.supply)
         (v.health)(v.crew)(v.pool)(v.wanted)(v.target)(v.evacuating)(v.evacTicks)(v.beaming)(v.coming)
         (v.host)(v.sectionsDone)(v.awaiting)(v.door);
    }
};

// Where a mine's mine-exhausted report sits (its ScriptEvent's a, b): the
// middle of its block, row first, in map cells.
inline std::pair<int, int> mineReportPlace(const ColonyStructure& mine) {
    return {mine.blockY * 8 + 4, mine.blockX * 8 + 4};
}

// The colony's capacity as a program session carries it from mission to
// mission (exe.md#the-economy: set to 50 once as the game starts, never
// reset): its value and what housing banked over 90.
struct CarriedCapacity {
    int capacity = 50, bank = 0;
    bool operator==(const CarriedCapacity&) const = default;
    friend void syncState(save::Serializer& s, CarriedCapacity& v) { s(v.capacity)(v.bank); }
};

class Economy {
public:
    // A savestate's part (docs/savestates.md): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer& s);
    // (capacity and bank: what the colony starts from, before its
    // starting housing; past 90 the rest goes to the bank.)
    Economy(char side, Stock start, int capacity, ColonyMap map, int bank = 0);

    // The stock as the panel shows it: what the colony's storage
    // facilities hold between them (exe.md#stores). Each keeps its own; the
    // mission's stock goes into the first, as do refunds and what the
    // script gives, and the processor sends its refined goods there every
    // 32 ticks. Costs are taken from them in turn; a vehicle's only from
    // the first storage facility the colony ever had (still, after it's
    // gone: then outside the stock). A storage facility lost takes what it
    // held with it, as a processor does its ore and goods. (Until the
    // colony has one, the mission's stock waits for it, counted.)
    Stock stock() const;
    Stock storeOf(int structure) const; // a storage facility's own
    // COLONY SIZE: the colony's buildings and vehicles (a vehicle a yard
    // has started on too, and what was deleted without dying: bees docked
    // in a building destroyed, a vehicle half built in a yard destroyed;
    // exe.md#bees), and the most it may have (50 at the start, raised by
    // housing as it's placed, never past 90).
    int colonySize() const;
    int capacity() const { return capacity_; }
    int capacityBank() const { return capBank_; } // housing's banked over 90
    CarriedCapacity carried() const { return {capacity_, capBank_}; }
    // What a session carries on to the next mission once this one is over
    // (exe.md#the-economy): the debriefing's scene makes the mission's
    // starting placements again, so their housing is added once more on
    // top of the colony's capacity as it ends (past 90 into the bank), and
    // never taken off. (The game's debriefing scene places the records of
    // the briefing-less phases 0 and 3; no mission has housing in phase 3,
    // so it is the starting colony's housing, not what the colony has at
    // the end.)
    CarriedCapacity debriefed() const;
    void setVehicles(int n) { vehicles_ = n; }
    // Power: what generators give a tick, what buildings ask a tick, the
    // share granted (DEMAND MET), and the reserve (0-1).
    float powerSupply() const;
    float powerDemand() const { return requested_; }
    float demandMet() const { return met_; }
    float consumption() const { return consumption_; } // the share of what's made that was drawn
    float reserve() const { return float(reserve_ / kReserveCap); }
    const std::vector<ColonyStructure>& structures() const { return structures_; }
    // Raw ore waiting at the processors (all of them, or the one given),
    // in tonnes, by ore kind - 1.
    std::array<float, kOres> oreStock(int processor = 0) const;

    // An AI side's colony (exe.md#ai-colonies): what it builds and the
    // vehicles its yards make cost it nothing, and its build orders don't
    // wait for what a building needs or for room in the colony.
    void setFree(bool free) { free_ = free; }
    // The mixed-ore cycle's counter to share: STNW.exe keeps one for every
    // mine of every side (0x85fab0). Without one, the economy's own.
    void setOreCycle(int* shared) { sharedOreCycle_ = shared; }
    // A building already standing (the starting colony).
    int addBuilt(const std::string& type, float x, float y);
    // Whether the menu offers a type now (what it needs stands; an upgrade
    // or add-on: one of its buildings without it yet), and whether the
    // stock can pay for it. Upgrades and add-ons are each building's own
    // (exe.md#upgrades-and-add-ons): each fitted once to a building, so a
    // second sickbay or processor takes a whole set of its own.
    bool available(const BuildingType& t) const;
    // An upgrade or add-on on one building: what it needs stands, that
    // building (finished, of its kind) hasn't it yet.
    bool availableOn(const BuildingType& t, int host) const;
    // The building an upgrade or add-on would go on: the one asked for if
    // it can take it, else the first of its kind that can (0: none).
    int hostFor(const BuildingType& t, int preferred = 0) const;
    // Whether a building has an upgrade or add-on of a type, finished.
    bool fittedOn(const std::string& type, int host) const;
    bool affordable(const BuildingType& t) const;
    // Orders a building at a spot (its middle; for an upgrade, where its
    // building stands: it goes on that building). The cost is taken at once; without enough
    // materials nothing is spent, 0 is returned and the colony is told
    // (short-resources). tx, ty: the tile under its middle.
    int order(const std::string& type, float x, float y, int tx, int ty);
    bool has(const std::string& type) const;
    // Whether a building of the type stands, built or going up (not being
    // razed): what the build menu's prerequisites count, as STNW.exe's
    // per-side type counts do from an object's making (0x5aec96).
    bool placed(const std::string& type) const; // built
    // Stock given (or taken, negative) by the mission, in panel units;
    // never below nothing.
    void give(int material, int amount);
    // A building destroyed: it no longer counts, works or draws power. Its
    // people die with it; those on their way to it go back to the hub.
    // Its bees (a hub's docked and coming home, a mine's, processor's,
    // storage facility's or yard's own worker and cargo bee): those docked
    // inside are gone (still counted in COLONY SIZE), those out within
    // 1.5 x its radius killed, those further off go to a request for one or
    // another hub, else are killed (exe.md#bees). A vehicle yard's job is
    // lost, unpaid back, and its order waits again in its place in the
    // list; a vehicle rolling out is lost with it. Its own requests go.
    void remove(int id);
    // Demolishing (exe.md#demolishing): whether a building may be razed
    // (built, not the hub or a storage facility, not already evacuating);
    // the order: half its type's cost back at once (upgrades not), its
    // crew and the people housed in it sent out (a yard's job waits with
    // it, paused, until it's gone). Once it's empty (evacuated()), it's
    // destroyed.
    // A defensive turret's shot: power taken from its buffer, if it holds
    // that much (exe.md#sides-and-combat); false, and nothing taken, if not.
    bool spend(int structure, float power);
    bool razable(int structure) const;
    bool raze(int structure);
    // A building or upgrade still going up cancelled from the colony's
    // details (exe.md#demolishing: a yes / no, then gone; Reluva gives its
    // cost back, as an aborted build order's). False if it isn't a site.
    bool cancel(int structure);
    // Sites and upgrades not finished: the game takes no more orders at 10.
    int pendingBuilds() const;
    bool evacuated(int structure) const;

    // Vehicles (exe.md#vehicle-production): the side's that the menu
    // offers now (their yard and what they need standing), and an order
    // for one: false if no vehicle yard stands or the colony is at its
    // size limit; else it joins the side's one list of orders (the
    // colony told if the store can't pay for it now). The orders bind to
    // no yard: a yard free (finished, crewed, not razed) takes the waiting
    // order of the highest priority, oldest first, that its store (the
    // first storage facility's) can pay for, and pays for it as it starts.
    // A building's worker bee (priority 2) comes before the player's
    // orders (1).
    std::vector<const VehicleType*> vehicleMenu() const;
    bool vehicleAvailable(const VehicleType& v) const;
    bool orderVehicle(const VehicleType& v);
    struct VehicleJob {
        int id = 0;
        int type = 0;
        int priority = 1;  // 2 a building's worker bee, 1 an order
        int asker = 0;     // the building whose worker bee it is (0: an order)
        int yard = 0;      // the vehicle yard working it (0: waiting)
        double work = 0;   // power units still to put in
        double total = 0;
        double rollout = -1; // seconds left rolling out, once done (-1 not yet)
        Stock cost{};        // paid as a yard starts on it
        // Rolling out, its room checks (0x601220, the dock-out 0x602d20):
        // those passed (by RELEASE before the door's leg, by DEPARTURE
        // after it), and the ticks till it looks again, waiting.
        int roomPassed = 0, roomLook = 0;
        friend void syncState(save::Serializer& s, VehicleJob& v) {
            s(v.id)(v.type)(v.priority)(v.asker)(v.yard)(v.work)(v.total)(v.rollout)(v.cost)(v.roomPassed)(v.roomLook);
        }
    };
    // The orders, oldest first: waiting, in work, rolling out.
    const std::vector<VehicleJob>& vehicleJobs() const { return jobs_; }
    // An order cancelled (the player's; not one rolling out): one started
    // gives its whole cost back, one waiting cost nothing yet.
    bool cancelVehicle(int order);
    // Vehicles finished since last asked: type id and the yard's id (not
    // the worker bees, with bees: the economy's own, bound for the
    // building that asked or the hub).
    std::vector<std::pair<int, int>> takeVehicles();
    // Whether a vehicle yard is working (between its start and stop
    // efficiencies, as it was); its panel shows SUSPENDED when not.
    bool yardRunning(int structure) const {
        auto it = yardRunning_.find(structure);
        return it == yardRunning_.end() || it->second;
    }
    // A building's best officer skill at its speciality (0 none): the
    // officer term of its efficiency.
    void setOfficer(int structure, float skill);
    // People (exe.md#crew-and-efficiency): the side's roster of 150, of
    // whom the officers are some; those not yet on the planet are in
    // orbit. Call before the colony's buildings are added.
    void setOfficers(int n);
    int inOrbit() const { return orbit_; }
    int people() const;  // on the planet: pools, crews and officers
    int pool() const;    // in the hub's and accommodation's pools
    int crew() const;    // at work in the buildings
    // The life-support pool's share full (0-1): the hub keeps it up with
    // power, 16 units a person a tick; farms add to it.
    float lifeSupport() const { return float(life_ / kLifeCap); }
    float lifeSupportPower() const { return lifeDraw_; } // power a tick it took
    // The life-support pool as a farm's panel shows it (its producer
    // block): what was drawn over what the farms made last tick, the share
    // of the hub's buying back granted.
    float lifeConsumption() const { return lifeProduced_ > 0 ? float(std::min(1.0, lifeUsed_ / lifeProduced_)) : 0; }
    float lifeDemandMet() const { return lifeMet_; }
    // People who died with what they were in (the sickbay's DEAD).
    int dead() const { return dead_; }
    // One of the colony's plain crew killed (by disease): out of a pool
    // first, else a building's crew.
    void loseOne();
    // People walking back to the hub's pool from a building razed.
    int walking() const;
    // The crew the player wants in a building (the panel's assign
    // control, 0 to its slots): more are asked for, those over it go back
    // to the hub's pool.
    void setCrewTarget(int structure, int n);
    // A building's hit points' share (its health term), from the map.
    void setHealth(int structure, float share);
    // A building's efficiency, as the game's: 0.4 x (health + power fill
    // + officer) x crew. Health is a step table (whole from 75 %), the
    // power fill its buffer's (whole for generators and the hub).
    float efficiency(const ColonyStructure& s) const;

    // Bees (exe.md#bees), once set (an AI's colony, and one never told,
    // builds at each type's pace as before): the colony's construction
    // bees live in the hub and fly out to a site's four spots, up to four
    // to a site, the first sites ordered first; each at work puts a
    // quarter of the type's pace in (so one builds it four times slower
    // than four, as the training missions' times are with four). A site
    // done, its bees go on to one still short of them, or home. The cargo
    // bees shuttle between the working mines and the processor, docking
    // at each; a mine with none serving it sends nothing. Construction and
    // cargo bees fly out of the hub's dock, up to their height lanes and on
    // in three dimensions (fly), 1000 and 600 units a tick, each leg at
    // least 10 ticks.
    void setBees(int construction, int cargo, int worker = 0);
    // (Worker bees are the economy's own after the first call: those it's
    // given then start in the hub, each mine, processor, storage facility
    // and yard standing gets one free, and later ones are asked of the
    // vehicle yards; the counts given later leave them be.)
    // Construction and cargo bees lost with a building since last asked
    // (construction, cargo, worker (always 0): to come off the counts
    // setBees is given; until they're taken, setBees leaves them out
    // itself).
    std::array<int, 3> takeLostBees();

    // The colony's transports (exe.md#transports), once switched on (the
    // player's colony; an AI's people all walk): the unarmed APCs that live
    // in the hub ferry people in tens. A building's crew from an
    // accommodation block, or beamed down to the transporter pad, rides
    // from there; those over a lowered crew target ride back to a hub or
    // block with room. The hub's own pool walks, as before. Each ride waits
    // for a transport; the caller drives them and says when one has taken
    // its people on, set them down, or was lost with them.
    static constexpr double kRiding = 1e18;
    struct Ride {
        int id = 0;
        int from = 0, to = 0; // structures
        int people = 0;
        bool toPool = false;  // into its pool, else its crew
        bool listed = false;  // counted in to's coming (else on its own, as walking)
        bool loaded = false;
        double wait = 0;      // seconds before they're there to take (beaming down)
        friend void syncState(save::Serializer& s, Ride& v) {
            s(v.id)(v.from)(v.to)(v.people)(v.toPool)(v.listed)(v.loaded)(v.wait);
        }
    };
    // A finished hub with room for ten more in its pool (STNW.exe 0x5e9f50).
    const ColonyStructure* hubWithRoom() const;
    void setTransports(bool on) { transports_ = on; }
    // A vehicle yard placed with the starting colony fills its (the first
    // storage facility's) store up to 160 T of each material but
    // thermoconc (1600 of nitrium and duranium) before the mission's stock
    // goes in, so that stock arrives on top (exe.md#stores).
    void startingYardStock();
    // The colony's hub its bees go home to (exe.md#bees): the first
    // finished that is crewed, not razed and not dying, if any.
    const ColonyStructure* hub() const;
    const std::vector<Ride>& rides() const { return rides_; }
    void rideLoaded(int ride);
    // Delivered: its people in at once, or (walk > 0, set down outside a
    // level dock: STNW.exe's crew party, 0x5eeb77) walking the rest.
    void rideDelivered(int ride, double walk = 0);
    void rideLost(int ride);
    // A leg of a bee's way (STNW.exe's mover, 0x5f9790): from p0 to p1
    // over its ticks, a curve in time matching place and speed (units a
    // tick) at both ends.
    struct BeeLeg {
        std::array<float, 3> p0{}, v0{}, p1{}, v1{};
        int ticks = 0;
        bool hidden = false; // in the hub, not drawn
        // Which way it faces meanwhile: kAlong its way (a climb straight up
        // turning to the next leg's way), kHeld as it was, or kTurnTo
        // turning to `faceTo` over the leg (a pose's: a cargo bee's at a
        // pod or a place, Economy::cargoBeeTick).
        enum Face { kAlong, kHeld, kTurnTo };
        int face = kAlong;
        float faceTo = 0;
        friend void syncState(save::Serializer& s, BeeLeg& v) {
            s(v.p0)(v.v0)(v.p1)(v.v1)(v.ticks)(v.hidden)(v.face)(v.faceTo);
        }
    };
    // A step of a cargo bee's trip (STNW.exe's plan, 0x5ec9c0: see
    // Economy::planTrip): kind, the pod and its bay, and where (a point,
    // or the place on the yard it's to be set down on).
    struct CargoStep {
        enum Kind { kTo, kRoom, kPickUp, kRise, kSetDown, kLetGo, kEnd };
        int kind = kTo;
        int pod = 0, bay = 0;
        std::array<float, 3> at{};
        friend void syncState(save::Serializer& s, CargoStep& v) { s(v.kind)(v.pod)(v.bay)(v.at); }
    };
    struct Bee {
        int id = 0;
        bool cargo = false;
        bool worker = false;  // a worker bee: its building's pods out to its pad
        bool home = true;     // in the hub (not drawn)
        float x = 0, y = 0;   // where it is
        float heading = 0;
        int site = 0;         // the site it builds, or the mine it serves (0 none)
        int spot = 0;         // its corner of the site (0-3)
        bool working = false; // at its spot, building
        bool loaded = false;  // a cargo bee on its way to the processor
        int dock = 0;         // ticks still docked (or waiting: it doesn't fly meanwhile)
        bool inside = false;  // a worker bee: docked in its building
        bool docking = false; // going into the hub (home when its dock is done)
        int fetching = 0;     // a worker bee: the pod on its yard it's on its way to take in
        int hub = 0;          // the hub it's docked in, or flying home to (0 none)
        int retries = 0;      // a cargo bee: checks spent waiting for a second pod
        float fromX = 0, fromY = 0, toX = 0, toY = 0;
        int flown = 0, flight = 0; // ticks: 0 flight when not flying
        bool onward = false;       // a long approach's first leg: on to (endX, endY) after
        float endX = 0, endY = 0;
        std::vector<int> pods;     // the pods aboard (a worker's one, a cargo bee's two)
        int lane = -1;             // a construction or cargo bee's height lane in flight (takeLane; -1 none)
        // A dock it's going through (dockBee): the building, and the dock
        // timer's counts between which its slow leg runs, the building's
        // door opening (shut from 8 before its end; 0x601b80).
        int doorOf = 0, slowHi = 0, slowLo = 0;
        // Its room checks in that dock (0x601220): the dock timer's counts
        // at which it looks (0 none, or passed) and the dock point it looks
        // round (0 CAPTURE, 1 RELEASE, 2 DEPARTURE), and the ticks till it
        // looks again, waiting where it is meanwhile.
        std::array<int, 2> roomAt{}, roomPoint{};
        int roomLook = 0;
        // Waiting at its point for its hub's dock (Economy::beeTick, a
        // recording of the game: the lowest lane in first, not the first
        // there), and the lane it flew home at (given back meanwhile).
        bool queued = false;
        int queueLane = -1;
        // A construction bee's pitch (nose up, radians; drawn): leaving a
        // site, its working pose's (workPitch), held over its way's first
        // poseHold ticks (a tick) and eased level over the next
        // poseEase. poseHold -1: let go at its last cell, not yet flying.
        float pitch = 0, workPitch = 0;
        int poseHold = 0, poseEase = 0;
        // A cargo bee's trip: its steps still to come, the first under way
        // once `stepping` (its legs laid).
        std::vector<CargoStep> trip;
        bool stepping = false;
        // A construction or cargo bee's way in three dimensions (worker
        // bees keep to their straight low hops, fromX to toY above): its
        // height (world z, not over the ground), its legs, and the ticks
        // gone along them. It moves along them a tick at a time while its
        // dock timer or its flight runs, the legs' ticks summing to the
        // two (Economy::fly). Hidden: in its hub (not drawn), waiting its
        // turn through the dock.
        float z = 0;
        std::vector<BeeLeg> way;
        int wayT = 0;
        bool hidden = false;
        friend void syncState(save::Serializer& s, Bee& v) {
            s(v.id)(v.cargo)(v.worker)(v.home)(v.x)(v.y)(v.heading)(v.site)(v.spot)(v.working)(v.loaded)(v.dock)
             (v.inside)(v.docking)(v.fetching)(v.retries)(v.fromX)(v.fromY)(v.toX)(v.toY)(v.flown)(v.flight)
             (v.pods)(v.hub)(v.onward)(v.endX)(v.endY)(v.lane)(v.doorOf)(v.slowHi)(v.slowLo)(v.z)(v.way)(v.wayT)
             (v.hidden)(v.queued)(v.queueLane)(v.pitch)(v.workPitch)(v.poseHold)(v.poseEase)(v.roomAt)(v.roomPoint)
             (v.roomLook)(v.trip)(v.stepping);
        }
    };
    const std::vector<Bee>& bees() const { return bees_; }
    int beesAt(int site) const; // construction bees at work on a site
    // A site's four construction sections' shares done (0-1).
    std::array<float, 4> sectionShares(const ColonyStructure& s) const;

    // Cargo pods (exe.md#bees), with bees: a mine packs what it digs into
    // pods (80 t the Federation's, 160 t the Klingons' and Romulans'; its
    // stock split evenly over stock / size + 1 of them) once it holds a
    // pod's worth, and stops while four wait inside it (not those out on
    // its yard) for its worker bee; every mine, processor and
    // storage facility has a worker bee of its own that flies its pods out
    // to a pad round it; each pod goes to the first processor (ore) or
    // storage facility (goods) that takes it, and a building with more
    // than one waiting on another yard asks for a cargo bee, which brings
    // its bays' worth a trip (the Federation's two, the others' one) to its
    // yard (Economy::planTrip), for its worker bee to take in and put their
    // contents in its store. The processor packs its refined
    // goods into pods every 32 ticks. Without bees (the computer's
    // colonies) the ore and goods go straight on.
    struct Pod {
        int id = 0;
        std::array<int64_t, kMaterials> load{}; // ore by kind - 1, or materials
        bool refined = false;
        int origin = 0, dest = 0; // structures (dest 0: no taker yet)
        enum State { Queued, Parked, Aboard } state = Queued;
        float x = 0, y = 0;       // parked: where
        int pad = 0;              // the building whose yard it stands on (or is being set down on)
        int slot = -1;            // its place there (-1 none)
        bool inbound = false;     // aboard a worker bee taking it in to its building
        // Taken into a cargo bee's trip (STNW.exe 0x5ec9c0): the bee (0
        // none), the bay it's carried in, and the place on its
        // destination's yard kept for it (-1 none).
        int bee = 0, bay = 0, book = -1;
        // Which way it stands (as a bee faces, radians anticlockwise from
        // east): as the bee that set it down faced (a cargo bee's set-down
        // pose, west; a worker bee's, east), and so the way a cargo bee
        // taking it up faces.
        float facing = 0;
        // The bees' tick from which it's in its taker's queue (STNW.exe
        // 0x601030 / 0x6010a0: the hand-over, the task after the worker
        // bee's set-down, 0x5ed6bc, which gives it to its taker, 0x5ee250,
        // once the bee has lifted off it and let it go); the queue in that
        // order. A pod a cargo bee drops is in from then.
        int queuedAt = 0;
        friend void syncState(save::Serializer& s, Pod& v) {
            s(v.id)(v.load)(v.refined)(v.origin)(v.dest);
            save::syncEnum(s, v.state, Aboard);
            s(v.x)(v.y)(v.pad)(v.slot)(v.inbound)(v.bee)(v.bay)(v.book)(v.facing)(v.queuedAt);
        }
    };
    const std::vector<Pod>& pods() const { return pods_; }
    // Where a pod hangs from a cargo bee of the race, in its bay (0 or 1),
    // the bee facing so: from the bee's origin to the pod's, world units
    // (x east, y north, up). The bay's LOCK point on the pod's pickup
    // point (STNW.exe 0x5bdce0 hangs it at the bay's place, the LOCK
    // point's own); see cargoRig.
    static std::array<float, 3> podHang(char side, int bay, float heading);

    // Docks (exe.md#docking): each building's from its model's dock
    // points (from its middle, world units): a vehicle flies in from
    // ARRIVAL to CAPTURE and LOCK, out to RELEASE and DEPARTURE, each leg
    // its distance over the vehicle's speed (at least 10 ticks; the lock
    // and release legs three times that). One vehicle at a time. Without
    // them, 20 ticks each way.
    struct DockPoints {
        bool known = false, vertical = false;
        std::array<float, 3> arrival{}, capture{}, lock{}, release{}, departure{};
        float radius = 0; // the model's bounds radius (0 unknown)
    };
    // Each building type's construction sections, as its deconstructed
    // model has them: the bee's cycles in each of the four
    // (constructionCycles; all 0 if unknown: four equal ones).
    void setSections(std::function<std::array<int, 4>(const std::string& type)> sections) {
        sections_ = std::move(sections);
        sectionCache_.clear();
    }
    // Where a construction bee ends each of a building type's four
    // sections (MapViewer's bees at work: its deconstructed model's
    // section's last cell, the grab tip on its middle and the body out
    // along the face's outward normal): the body from the building's
    // middle on the ground (world units, the building as it stands), the
    // way it faces and how far its nose is up (radians; nose down on a
    // roof). Known false without the model.
    struct SitePose {
        bool known = false;
        std::array<float, 3> body{};
        float heading = 0, pitch = 0;
    };
    void setSitePoses(std::function<std::array<SitePose, 4>(const std::string& type)> poses) {
        sitePoses_ = std::move(poses);
        poseCache_.clear();
    }
    void setDocks(std::function<DockPoints(const std::string& type)> docks) {
        docks_ = std::move(docks);
        dockCache_.clear();
    }
    // The ground's height (world z) at a place, for the bees' ways in
    // three dimensions (0 without it).
    void setGround(std::function<float(float x, float y)> ground) { ground_ = std::move(ground); }
    // Whether another vehicle or bee is in a dock point's room box for a
    // mover of the type (STNW.exe's room task, 0x601220: a box 2048
    // across and the mover's radius high round the point, 0x602b81), the
    // mover itself (a bee of this economy's, or nullptr) left out.
    using RoomTest = std::function<bool(const std::array<float, 3>& at, int type, const void* self)>;
    void setRoom(RoomTest room) { room_ = std::move(room); }
    // A bee's type (its side's construction, cargo or worker bee).
    int beeType(const Bee& b) const;
    int dockIn(const ColonyStructure& s, float speed) const;
    // A building's dock points (known false without them).
    const DockPoints& docksOf(const ColonyStructure& s) const { return dockOf(s); }
    // (An unarmed APC stops at RELEASE: toDeparture false.)
    int dockOut(const ColonyStructure& s, float speed, bool toDeparture = true) const;
    // A vehicle (or bee) a yard or a natives' factory made, rolling out
    // through the building's dock (exe.md#vehicle-production): a tick's
    // wait, a clear check, the release leg LOCK to RELEASE three times
    // over, another check, RELEASE to DEPARTURE; each leg its length over
    // the vehicle's dock speed, at least 10 ticks. At a level dock the
    // release leg counts across only, and the last leg climbs from just
    // above LOCK's height. In ticks; the legs' lengths given (a dock not
    // read) or from the dock.
    static int rollOutTicks(float lockToRelease, float releaseToDeparture, float speed);
    static int rollOutTicks(const DockPoints& d, float speed);
    // Where it comes out: the dock's DEPARTURE point, from the building's
    // middle (buildings stand unturned); without a dock, beside it on the
    // south.
    static std::pair<float, float> rollOutSpot(const DockPoints& d, float x, float y);
    std::pair<float, float> rollOutSpot(const ColonyStructure& s) const { return rollOutSpot(dockOf(s), s.x, s.y); }
    const ColonyStructure* structure(int id) const;
    // A mine's, processor's or storage facility's yard (exe.md#bees): its
    // 16 places, an L along the outer edges of the quarter block its dock
    // lets out into.
    std::pair<float, float> padPlace(const ColonyStructure& s, int slot) const;
    // A mine's own store: the ore it has dug and not yet packed, tonnes by
    // ore kind - 1.
    std::array<float, kOres> mineStock(int structure) const;

    // Moves time on: construction, power, mining and refining. Returns what
    // happened, as the mission scripts' events (built <type>, power-low,
    // short-resources, mine-exhausted at its position).
    std::vector<ScriptEvent> advance(double seconds);

private:
    static constexpr double kReserveCap = 640000;
    static constexpr double kLifeCap = 655360;
    void requestCrew(ColonyStructure& s);
    void staff(ColonyStructure& s, std::vector<ScriptEvent>& out);
    void retryCrew();
    // A tick: its steps in turn, as they're defined below it.
    void tick(std::vector<ScriptEvent>& out);
    void buildTick(std::vector<ScriptEvent>& out); // construction (the bees' tick first)
    void staffTick(std::vector<ScriptEvent>& out); // people arriving, rides waiting, walkers home
    void powerTick(std::vector<ScriptEvent>& out); // power shared out, life support first
    double lifeSupportTick(double supply);         // what's left of the supply after it
    void produce(std::vector<ScriptEvent>& out);
    void mineTick(std::vector<ScriptEvent>& out);
    void refineTick();
    float crewShare(const ColonyStructure& s) const;
    int sideIndex() const;
    bool mineTake(ColonyStructure& mine, std::array<int64_t, kOres>& into); // one mining take; false when dry
    // A mine's tick of takes, at the bees' pace, into a store (its own, or
    // the processor's).
    void dig(ColonyStructure& mine, std::array<int64_t, kOres>& into, std::vector<ScriptEvent>& out);
    void beeTick();
    // The pods' tick, by steps: worker bees found for the buildings, each
    // worker bee's turn, the pods offered, cargo bees asked for, each cargo
    // bee's turn.
    void podTick();
    void assignWorkerBees();
    void workerBeeTick(Bee& w);
    void offerPods();
    void assignCargoBees();
    void cargoBeeTick(Bee& b);
    // A cargo bee's trip (STNW.exe 0x5ec9c0): planned when it's free and its
    // building's queue and yard allow (false: it waits), each step's legs
    // laid as it starts (false: none to fly, a room check passed or held),
    // and its end (the pod taken up or set down, the trip done).
    bool planTrip(Bee& b, const ColonyStructure& s);
    bool startStep(Bee& b, const ColonyStructure& s);
    void endStep(Bee& b, const ColonyStructure& s);
    // The pods waiting for a building's cargo bee (STNW.exe's queue, +0x6c:
    // handed over to it, standing on another yard, not yet in a trip), in
    // the order they were handed over.
    std::vector<Pod*> cargoQueue(int structure);
    int queuedFor(int structure) const;
    // Out of its hub's dock, at rest at DEPARTURE (the dock-out, fly's).
    void leaveHub(Bee& b);
    // A pod's trip given up (its bee lost or let go): free again.
    void unbook(int bee);
    // approach: a flight in to a dock's ARRIVAL or to a pod (two legs when
    // long, as STNW.exe's: see fly).
    void flyWorker(Bee& b, float x, float y, bool approach = false);
    Pod* podById(int id);
    void pack(int structure, std::array<int64_t, kMaterials>& stock, bool refined);
    bool takes(const ColonyStructure& s, const Pod& p) const;
    void unload(const Pod& p);
    Bee* beeById(int id);
    // A worker or cargo bee let go by its building (razed or gone), and
    // what it carries: see the definition.
    void releaseBee(Bee& b, int structure);
    // A worker bee handed to a building (its own from then on), or let go:
    // to the oldest request waiting for one, else home (it stays where it
    // is without a hub).
    void bindWorker(Bee& b, int building);
    void freeWorker(Bee& b);
    // A cargo bee offered to a building (STNW.exe 0x5ebcfd): its ask done
    // with, it takes it while it has none and its queue isn't empty
    // (true); else the bee stays free, for the oldest ask or home.
    bool bindCargo(Bee& b, int building);
    // The building of the oldest request for a worker bee not yet started
    // at a yard that can take one now (0: none).
    int workerWanted() const;
    // Whether something waits for a bee of its kind (a site short of
    // construction bees, a building for a cargo bee, a worker bee asked
    // for and not yet started at a yard).
    bool wanted(const Bee& b) const;
    // A building's bees as it's destroyed (exe.md#bees).
    void loseBees(const ColonyStructure& s);
    // The side's worker bee type (12, 11, 92).
    int workerType() const;
    // Whether the yards' store can pay so much.
    bool yardPays(const Stock& cost) const;
    // The hub its bees would go home to, but one.
    const ColonyStructure* hubBut(int id) const;
    int64_t podSize() const { return side_ == 'F' ? 80000 : 160000; }
    // A cargo bee's bays: the Federation's two, the Klingons' and Romulans'
    // one (so every cargo bee carries 160 T a trip). The worker bee's two
    // places free and the two pods coming that ask for a cargo bee are the
    // game's own 2 for every race, not the bays.
    int cargoBays() const { return side_ == 'F' ? 2 : 1; }
    // approach: in to a dock's ARRIVAL or a pod; from more than 10000 away
    // it flies first to a point 2500 short, then on (STNW.exe 0x60260d,
    // 0x603c9b). home: the hub it flies home to (x, y its ARRIVAL). A
    // construction or cargo bee's way is laid out in three dimensions
    // (see the definition); a worker bee's is a straight low hop.
    void fly(Bee& b, float x, float y, bool approach = false, const ColonyStructure* home = nullptr);
    float speedOf(const Bee& b) const;
    // A construction or cargo bee a tick further along its way (its place,
    // height and heading).
    static void wayTick(Bee& b);
    // Its speed now along its way (units a tick; none once it's done).
    static std::array<float, 3> wayPace(const Bee& b);
    // At a hub's ARRIVAL: its way in through the dock, its turn waited for
    // hovering there (dockBee's timer, `ticks`).
    void dockInWay(Bee& b, const ColonyStructure& h, int ticks);
    // A bee waiting at its point for a hub's dock given its turn: the dock
    // reserved from now (dockBee, counting its way in from the point) and
    // its way in laid (dockInWay).
    void admitHome(Bee& b, const ColonyStructure& h);
    // A building's dock point in the world: from its middle, the height
    // over the ground at its middle.
    std::array<float, 3> dockPoint(const ColonyStructure& s, const std::array<float, 3>& p) const;
    float groundAt(float x, float y) const { return ground_ ? ground_(x, y) : 0; }
    std::function<float(float, float)> ground_;
    RoomTest room_;
    // Whether a dock's point (0 CAPTURE, 1 RELEASE, 2 DEPARTURE) has room
    // for a mover of the type (room_; room without one).
    bool roomFree(const ColonyStructure& s, int point, int type, const void* self) const;
    // A bee docking, at one of its room checks: whether it waits there this
    // tick (looking every 17th: 0x601220 sets its count to 16).
    bool waitsForRoom(Bee& b);
public:
    // The side's eight height lanes (STNW.exe 0x5f4090): those its bees
    // hold, and those its transports hold (MissionSim, each tick). A lane
    // taken is the one fewest hold, the lowest of those.
    std::array<int, 8> beeLanes() const {
        std::array<int, 8> n{};
        for (const Bee& b : bees_)
            if (b.lane >= 0)
                ++n[size_t(b.lane)];
        return n;
    }
    void setTransportLanes(const std::array<int, 8>& held) { transportLanes_ = held; }
    // Whether a building's dock is taken (a bee or a vehicle through it,
    // or its turn waited for: dockTurn).
    bool dockBusy(int structure) const { return dockFreeAt(structure) > beeClock_; }
    // A vertical dock's door a frame further open or shut (0-7).
    void stepDoor(int id, bool open) {
        for (ColonyStructure& c : structures_)
            if (c.id == id)
                c.door = std::clamp(c.door + (open ? 1 : -1), 0, 7);
    }
private:
    std::array<int, 8> transportLanes_{};
    int takeLane() const {
        std::array<int, 8> n = beeLanes();
        for (size_t i = 0; i < 8; ++i)
            n[i] += transportLanes_[i];
        return int(std::min_element(n.begin(), n.end()) - n.begin());
    }

    // The stores, in the game's units.
    using Units = std::array<int64_t, kMaterials>;
    struct Store {
        int structure; // its storage facility (0: the mission's stock, before one stands)
        bool gone = false; // its facility destroyed (kept only as the yards' store)
        Units units{};
        friend void syncState(save::Serializer& s, Store& v) { s(v.structure)(v.gone)(v.units); }
    };
    int64_t total(int m) const;
    bool pays(const Units& cost) const;
    void take(Units cost);     // in turn from the stores
    void deposit(const Units& u); // into the first standing store (none: lost)
    void addStore(int structure);
    Store* yardStore();       // the first storage facility's, where vehicles are paid from
    void raiseCapacity(int n);
    void lowerCapacity(int n);
    static Units unitsOf(const Stock& s);

    char side_;
    int powerClass(std::string_view type) const;
    std::vector<Store> stores_;
    int capacity_, capBank_ = 0, vehicles_ = 0;
    int phantoms_ = 0; // deleted without dying, still in COLONY SIZE
    int startHousing_ = 0; // what the starting colony's housing adds (once)
    ColonyMap map_;
    std::vector<ColonyStructure> structures_;
    std::map<std::pair<int, int>, int> dug_; // blocks' amounts taken so far
    std::vector<std::pair<int, double>> mineCarry_; // per mine id: tonnes owed by the bees
    int oreCycle_ = 0;
    int* sharedOreCycle_ = nullptr; // (not saved: its owner saves it)
    double tickClock_ = 0, clock_ = 0, lastPowerWarning_ = -1e9;
    double reserve_ = kReserveCap;
    float requested_ = 0, met_ = 1, consumption_ = 0;
    std::vector<ScriptEvent> pendingShort_;
    std::vector<VehicleJob> jobs_;
    int nextOrder_ = 1;
    std::vector<std::pair<int, int>> finished_;
    std::map<int, float> officers_;
    std::map<int, bool> yardRunning_;
    int orbit_ = 150, officersDown_ = 0;
    double life_ = kLifeCap;
    float lifeDraw_ = 0; // power the hub put into life support last tick
    double lifeProduced_ = 0, lifeUsed_ = 0;
    float lifeMet_ = 1;
    int dead_ = 0;
    std::vector<std::pair<int, double>> walking_; // people on their way to the hub's pool, seconds left
    bool transports_ = false;
    std::vector<Ride> rides_;
    int nextRide_ = 1;
    void addRides(int from, int to, int people, bool toPool, bool listed, double wait = 0);
    // A ride ended: gone, with its place in its destination's coming; the
    // destination asks for its crew again (after its people are set down,
    // if they were). Its people, for the caller to put somewhere.
    int endRide(int ride, bool delivered, double walk = 0);
    // A shortage line (short-resources and its officer's report), at most
    // once every 600 ms each (exe.md#stores).
    void shortage(int line);
    // Vehicle manufacture delayed for want of crew (short-crew and the
    // officer's 001), on its own 600 ms clock (STNW.exe 0x5f05b0).
    void crewShortage();
    void collectAwaiting();
    const ColonyStructure* pad() const;
    ColonyStructure* structureById(int id);
    ColonyStructure* mutableHub() { return const_cast<ColonyStructure*>(hub()); } // hub(), to change
    // When each shortage line was last reported: manufacture (001),
    // construction (002), an upgrade (003) delayed; and manufacture
    // delayed for want of crew.
    std::array<double, 4> lastShortage_{-1e9, -1e9, -1e9, -1e9};
    int nextId_ = 1;
    std::function<DockPoints(const std::string&)> docks_;
    std::function<std::array<int, 4>(const std::string&)> sections_;
    std::function<std::array<SitePose, 4>(const std::string&)> sitePoses_;
    mutable std::map<std::string, std::array<SitePose, 4>> poseCache_;
    // A construction bee done with a section of a site: let go, where and
    // as the map last drew it at work there (SitePose), to fly from.
    void leaveSite(Bee& b, const ColonyStructure& s, int section);
    mutable std::map<std::string, std::array<double, 4>> sectionCache_;
    // A type's four sections' work, seconds of one bee: the longest its
    // build time, the others by their tiles.
    const std::array<double, 4>& sectionWork(const std::string& type) const;
    mutable std::map<std::string, DockPoints> dockCache_;
    const DockPoints& dockOf(const ColonyStructure& s) const;
    // Where a vehicle docking at a building goes first: its dock's ARRIVAL
    // point (STNW.exe's dock-in, 0x5ef710), its middle without a dock.
    std::pair<float, float> arrivalOf(const ColonyStructure& s) const;
    std::map<int, int> dockFree_; // each building's dock: the bee tick it's next free
    int beeClock_ = 0;
    // A vehicle's turn at a building's dock, taking so many ticks: how long
    // until it's through (its wait for the dock included).
    int dockTurn(int structure, int ticks, int gap = 0);
    int dockFreeAt(int structure) const {
        const auto it = dockFree_.find(structure);
        return it == dockFree_.end() ? 0 : it->second;
    }
    // A bee's turn through a building's dock, in or out: its dock timer,
    // and its slow leg (CAPTURE to LOCK in, LOCK to RELEASE out) noted
    // for the building's door.
    int dockBee(Bee& b, const ColonyStructure& s, float speed, bool in, int extra = 0);
    // A bee's legs from where it waits (twice the hub's radius out, at its
    // lane) to the hub's ARRIVAL, in ticks (2500 short first from more
    // than 10000 off); none without dock points.
    int homeApproach(const Bee& b, const ColonyStructure& h) const;
    bool free_ = false;
    bool beesModelled_ = false;
    std::vector<Bee> bees_;
    std::array<int, 3> lostBees_{}; // lost with their building, not yet taken: construction, cargo, worker
    int nextBee_ = 1, nextPod_ = 1;
    std::vector<Pod> pods_;
    // Each mine, processor, storage facility and yard's worker bee (its
    // id; 0 none), cargo bee, store of dug ore (a mine's) and its request
    // for a worker bee (the order's id; 0 none); a processor's own store
    // too (exe.md#the-economy): its raw ore and refined goods (game
    // units) and its turn round its 16 store slots; its ask for a cargo
    // bee waiting (+0x268; the bees' tick it asked on, 0 none).
    struct Depot {
        int worker = 0, cargo = 0;
        std::array<int64_t, kMaterials> dug{};
        int request = 0;
        std::array<int64_t, kOres> ore{};
        Units goods{};
        int turn = 0;
        int cargoAsk = 0;
        friend void syncState(save::Serializer& s, Depot& v) {
            s(v.worker)(v.cargo)(v.dug)(v.request)(v.ore)(v.goods)(v.turn)(v.cargoAsk);
        }
    };
    // The processor the computer's colonies (no bees) send their ore
    // straight to: the first a pod would go to (nullptr none).
    const ColonyStructure* oreTaker() const;
    void refine(const ColonyStructure& processor, Depot& d); // one processor's tick
    std::map<int, Depot> depots_;
};

} // namespace reluva::newworlds

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/economy.h"

#include "common/maths.h"
#include "engines/newworlds/game/ai_data.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <set>
#include <cmath>

namespace reluva::newworlds {

namespace {

// What the executable doesn't fix (docs/engines/newworlds/systems/economy.md#still-open), from the training
// missions' timings:
// - the bees carry about 2 t of ore a second from each mine (one mine fed
//   the processor some 1.1 t of its own ore and 0.2 t of each other a
//   second in C7);
constexpr double kMineTonnesPerSecond = 2;
// - warnings repeat once a minute while they hold (the game's own 60 s).
constexpr double kWarnEvery = 60;

// The game's rules (docs/engines/newworlds/formats/exe-tables.md):
// - a mine digs the nearest ore within 3 blocks of its own, a tonne a
//   take, each take using one unit of the cell's amount;
constexpr int kMineReach = 3;
constexpr int64_t kTonne = 1000;
// - in each 8 takes (counted for the whole colony) 2 of the cell's own ore
//   and 1 of each kind (docs/engines/newworlds/systems/economy.md#the-economy);
constexpr int kOreCycle = 8;
constexpr int kOwnOre = 2;
// - the processor turns to one of its 16 store slots a tick and refines up
//   to a quarter tonne of that ore into its material;
constexpr int kRefineSlots = 16;
constexpr int64_t kRefinePerVisit = 250;
// The processor's plants, by the material each doubles.
constexpr const char *kPlants[] = {"dilithium-plant",   "polycomp-plant", "thermoconc-plant",
                                   "transalumin-plant", "nitrium-plant",  "duranium-plant"};
// - the power warning comes when less than three quarters of the asked
//   power is granted;
constexpr float kPowerLow = 0.75f;
// - generators and the hub run at 1.2 efficiency when whole, powered and
//   staffed (the panel's 120 %);
// - the colony's capacity never passes 90;
constexpr int kCapacityCap = 90;
// - at most 10 constructions ordered at once (docs/engines/newworlds/systems/construction.md#demolishing);
constexpr int kMostPending = 10;
// - a block is 16384 units across (docs/engines/newworlds/systems/construction.md#building-placement);
constexpr float kBlockSize = 16384;
// - a vehicle yard placed with the starting colony puts 160 T of each
//   material but thermoconc in the first store (docs/engines/newworlds/systems/economy.md#stores).
constexpr int64_t kStartingYardUnits = 160000;
// Bees (docs/engines/newworlds/systems/bees.md#bees): their flying speeds (units a tick, as the game's
// start-up rewrite sets them: construction bees 1000, cargo bees 600, every
// race's: the factories' 11th argument to the mover, 0x58eb1f, 0x58ed28,
// 0x58ef23, from 0x66b778, 0x66bbf8, 0x66b930, which start-up sets to 600 at
// 0x5c0eb8, 0x5c1856, 0x5c120a; the mover's +0xbc, read by 0x5fb760 and
// 0x5f7dd0), the shortest flight, how far a site's spots are from its
// middle, and the most at a site.
constexpr float kBeeSpeed = 1000;
constexpr float kCargoSpeed = 600;
constexpr int kShortestFlight = 10;
// A long approach (docs/engines/newworlds/systems/bees.md#docking): from more than 10000 away, a bee
// flies first to a point 2500 short of the dock's ARRIVAL (or the pod).
constexpr float kLongApproach = 10000;
constexpr float kApproachShort = 2500;
constexpr float kBeeSpot = 2000;
// Ticks a bee off its last cell takes to level its working pose, from its
// first tick up ("BeeHight": level within about 3 ticks of the rise).
constexpr int kLevelOff = 3;
// A construction or cargo bee's ways (STNW.exe 0x5f3170, 0x602360): the
// side's height lanes, world z 9000 and 500 more a lane (0x5f4090; not
// over the ground); on the way home it climbs to its lane only from 3000
// or more off the hub's ARRIVAL; it docks by CAPTURE if that's more than
// 1000 off ARRIVAL. How high over the ground it stops at a site's spot is
// Reluva's (the exe's slot offsets not yet read). A cargo bee's trips are
// its own (Economy::planTrip): it flies this way only home.
// A flying bee's most turn a tick (Reluva's: the exe's way of facing isn't traced).
constexpr float kBeeTurn = 0.16f;
// A bee waiting to go in sets off this many ticks after the one before it
// is held at LOCK (a recording of the game, 2026-11-21 "Bee Wait": 9 ticks
// after its door shut, every time, against Reluva's 5-tick hold; the doors
// 70 ticks apart while bees queue).
constexpr int kQueueGap = 4;
constexpr float kLaneBase = 9000;
constexpr float kLaneStep = 500;
constexpr float kClimbHome = 3000;
constexpr float kViaCapture = 1000;
constexpr float kSpotHeight = 500;
constexpr int kBeesASite = 4;
constexpr int kDockTicks = 20;
// A building's radius without its model (as the shots' size, docs/engines/newworlds/research/game.md).
constexpr float kDefaultRadius = 6000;
// How often the processor sends its goods to storage (ticks).
constexpr int kShipEvery = 32;
// Pods (docs/engines/newworlds/systems/bees.md#bees): how many a mine lets wait before it stops; a
// pad's places round its building (the game lays out 80), how far out;
// most coming to one building; how long a worker bee waits to load; a
// worker bee's speed.
constexpr int kPodsWaiting = 4;
constexpr int kPadPlaces = 16;
constexpr int kMostIncoming = 17;
constexpr float kWorkerSpeed = 400;
// The bees' stops (docs/engines/newworlds/systems/bees.md#bees), in ticks: a worker bee setting a pod down
// on its yard (a tick and a 30-tick lift).
constexpr int kWorkerSetDown = 1 + 30;
// A cargo bee's trip (STNW.exe 0x5ec9c0, Economy::planTrip): with too few
// pods waiting or too few places free on its yard it waits where it is a
// 16-tick wait and the plan's own tick (0x5f7950(16), 0x603a50), and goes
// with what there is after 64 such waits short of pods (+0x260); a pod
// taken with the first is the next waiting within 11585 of it (+0x25c,
// sqrt(0x4d000000): a block's quarter's diagonal); up from a pod and from
// the yard straight to its lane over 50 ticks (0x5f64f0(.., 0x32, ..));
// from a place set down, up to its bay's CAPTURE pose over 30 (0x6018d0);
// a set-down's first leg to 500 over the ground (0x60417c); room looked
// for round a pod or a place more than 1024 from the last (0x61cf1c,
// 0x601190 with 1024: the room task's box half across).
constexpr int kCargoWait = 16 + 1;
constexpr int kCargoWaits = 64;
constexpr int kCargoRise = 50;
constexpr int kLetGoRise = 30;
constexpr float kCargoNear = 11585.2f;
constexpr float kSetDownHigh = 500;
constexpr float kRoomFrom = 1024;
// The worker bee's two places free more than are coming and the more than
// one pod coming that asks for a cargo bee, the game's 2 for every race
// (docs/engines/newworlds/systems/bees.md#bees; 0x5ee30f: the queue's count more than 1).
constexpr int kWorkerRoom = 2;
constexpr int kCargoAsk = 2;
// The worker bees' type ids, the Federation's, Klingons' and Romulans'
// (docs/engines/newworlds/systems/economy.md#costs-and-prerequisites).
constexpr bool workerBeeType(int type) {
    return type == 12 || type == 11 || type == 92;
}
// A dock's legs (docs/engines/newworlds/systems/bees.md#docking): each at least 10 ticks, the lock and
// release legs three times as long, and 5 ticks once locked in.
constexpr int kShortestLeg = 10;
constexpr int kSlowLeg = 3;
constexpr int kLockTicks = 5;
// Shortage lines repeat at most every 600 ms (docs/engines/newworlds/systems/economy.md#stores).
constexpr double kShortageEvery = 0.6;
// Vehicle production (docs/engines/newworlds/systems/economy.md#vehicle-production): a job is its build value
// x 300 power units; each tick a running yard takes up to 300 from its
// buffer, times its efficiency; it starts above 0.35 and stops below 0.2.
// Then the vehicle rolls out through the yard's dock (docs/engines/newworlds/systems/bees.md#docking,
// Economy::rollOutTicks), by its dock legs at its dock speed: a tank about
// 9.5 s from the Federation's yard, 4-6 s from the Klingons', 7.3 s from
// the Romulans'; a scout quicker, a bee in 2-3 s. Without the yard's dock
// read, the tanks' figures (a scout's two thirds of them).
constexpr double kWorkPerValue = 300;
constexpr float kYardDraw = 300;
constexpr float kYardStart = 0.35f;
constexpr float kYardStop = 0.2f;
double rolloutSeconds(char side, int type, const Economy::DockPoints &dock) {
    if (dock.known)
        return Economy::rollOutTicks(dock, dockSpeed(type)) / kTicksPerSecond;
    const double tank = side == 'K' ? 4 : side == 'R' ? 7.3 : 9.5;
    // (97, 37, 98: the sides' ground scouts, docs/engines/newworlds/systems/economy.md#costs-and-prerequisites.)
    return type == 97 || type == 37 || type == 98 ? tank * 6.5 / 9.5 : tank;
}
// People (docs/engines/newworlds/systems/crew.md#crew-and-efficiency): a race's roster, an accommodation
// block's batches, life support's use a person a tick and its rate of
// exchange with power, a farm's output. Crew asked for from a hub are in
// their building at once (requestCrew); a crew party walks 19 units a
// tick, 380 a second (its own mover, 0x5f81aa), on a transport's legs and
// where Reluva has no transports. The roster in
// orbit comes down all at once into the first colony hub as it's made
// (STNW.exe's barracks task, 0x5e9900; no timer, no transporter pad), and
// crew move only between buildings after, crew a building lets go by
// the colony's transports (STNW.exe 0x5e83c0): with no hub to take them
// to they wait in it, off its crew, and die with it. (Without the
// transports Reluva has them walk to the hub.)
constexpr int kRoster = 150;
constexpr int kBatch = 10;
constexpr double kLifePerPerson = 16;
constexpr double kLifePerPower = 16.384;
constexpr double kFarmLife = 2048;
constexpr double kCrewSpeed = 380;
double walkSeconds(const ColonyStructure &from, const ColonyStructure &to) {
    return maths::hypot(double(to.x - from.x), double(to.y - from.y)) / kCrewSpeed;
}
// The least a razed building stands evacuating (Reluva's: the game's is
// a few ticks, its parts let go in turn).
constexpr int kEvacTicks = 5;

constexpr int sideOf(char side) {
    return side == 'K' ? 1 : side == 'R' ? 2 : 0;
}

} // namespace

const char *materialName(int m) {
    static const char *const kNames[] = {"DILITHIUM", "POLYCOMP", "THERMOCONC", "TRANSALUMIN", "NITRIUM", "DURANIUM"};
    return m >= 0 && m < kMaterials ? kNames[m] : "";
}

int unitsPerMaterial(int m) {
    return m >= kNitrium ? 100 : 1000;
}

int materialNamed(std::string_view name) {
    static const char *const kPrefixes[] = {"dilith", "polycomp", "thermoc", "trans", "nitri", "duran"};
    for (int m = 0; m < kMaterials; ++m)
        if (name.rfind(kPrefixes[m], 0) == 0)
            return m;
    return -1;
}

void Economy::give(int material, int amount) {
    if (material < 0 || material >= kMaterials)
        return;
    Units u{};
    u[size_t(material)] = int64_t(std::abs(amount)) * unitsPerMaterial(material);
    if (amount >= 0) {
        deposit(u);
    } else {
        u[size_t(material)] = std::min(u[size_t(material)], total(material));
        take(u);
    }
}

const char *oreName(int kind) {
    static const char *const kNames[] = {"dilithium", "talgonite", "silicon", "kelbonite", "magnesite", "dolamide"};
    return kind >= 1 && kind <= kOres ? kNames[kind - 1] : "";
}

const Stock &BuildingType::costFor(char side) const {
    return cost[size_t(sideOf(side))];
}
const std::vector<std::string> &BuildingType::needsFor(char side) const {
    return needs[size_t(sideOf(side))];
}

const std::vector<BuildingType> &buildingTypes() {
    // Costs and prerequisites per side as the executable registers them
    // (docs/engines/newworlds/systems/economy.md#costs-and-prerequisites; stock units: dilithium, polycomp,
    // thermoconc, trans al, nitrium, duranium). Power figures are the
    // Federation's (the other sides' differ a little; docs/engines/newworlds/systems/economy.md#buildings).
    // Build times as the training missions timed them, order to finished
    // (docs/engines/newworlds/research/recordings-without-notes.md#build-times). The game's bees build a model's
    // tiles, one each a cycle, in four sections at once (docs/engines/newworlds/systems/bees.md#bees), so
    // the rest follow from their models' tiles, against those timed: the
    // defences and shield generators, and the other races' generators and
    // yards (its largest section's tiles x 0.70 s, + 5.5 s + 1.4 s for each
    // section before it).
    static const std::vector<BuildingType> kTypes = [] {
        std::vector<BuildingType> t;
        auto add = [&](const char *id, const char *panel, std::array<Stock, 3> cost,
                       std::array<std::vector<std::string>, 3> needs, double seconds) -> BuildingType & {
            BuildingType b;
            b.id = id, b.panel = panel, b.cost = cost, b.needs = std::move(needs), b.buildSeconds = seconds;
            t.push_back(std::move(b));
            return t.back();
        };
        auto consumer = [](BuildingType &b, float cap, float intake, float demand) {
            b.bufferCap = cap, b.intake = intake, b.demand = demand;
        };
        const std::vector<std::string> yard{"construction-yard"};
        BuildingType &hub = add("colony-hub", "COLONY HUB", {}, {}, 0);
        hub.orderable = false, hub.output = {500, 500, 500};
        consumer(add("construction-yard", "CONSTRUCTION YARD",
                     {Stock{0, 12, 89, 5, 50, 0}, Stock{0, 12, 89, 50, 30, 0}, Stock{0, 12, 89, 3, 500, 0}},
                     {{{}, {}, {"colony-hub"}}}, 45),
                 34000, 550, 85);
        // The Klingons' and Romulans' times as their Let's Plays timed them
        // (docs/engines/newworlds/research/recordings-without-notes.md#lets-plays).
        t.back().kliSeconds = 32, t.back().romSeconds = 70;
        consumer(add("vehicle-yard", "VEHICLE YARD",
                     {Stock{0, 10, 90, 5, 0, 0}, Stock{0, 10, 90, 5, 0, 0}, Stock{0, 10, 90, 2, 0, 0}},
                     {yard, yard, yard}, 65),
                 34000, 550, 60);
        t.back().kliSeconds = 42, t.back().romSeconds = 62;
        add("power-generator", "POWER GENERATOR",
            {Stock{35, 1, 35, 0, 800, 0}, Stock{35, 1, 30, 0, 850, 0}, Stock{35, 1, 30, 0, 850, 0}}, {yard, yard, yard},
            30)
            .output = {500, 500, 1000};
        t.back().kliSeconds = 23, t.back().romSeconds = 36;
        add("advanced-generator", "ADVANCED GENERATOR",
            {Stock{50, 2, 40, 0, 850, 0}, Stock{50, 2, 37, 0, 870, 0}, Stock{50, 2, 37, 0, 870, 0}},
            {{{"construction-yard-advanced", "colony-hub-upgrade"},
              {"construction-yard-advanced"},
              {"construction-yard-upgrade", "colony-hub-advanced"}}},
            40)
            .output = {1500, 1500, 3000};
        consumer(add("resource-processor", "RESOURCE PROCESSOR",
                     {Stock{0, 4, 30, 2, 0, 0}, Stock{0, 4, 30, 3, 0, 0}, Stock{0, 4, 30, 2, 0, 0}}, {yard, yard, yard},
                     25),
                 24000, 300, 60);
        BuildingType &mine =
            add("mining-station", "MINING STATION",
                {Stock{0, 14, 80, 10, 0, 140}, Stock{0, 14, 80, 50, 0, 140}, Stock{0, 14, 80, 4, 0, 140}},
                {{{"resource-processor"}, {"resource-processor", "construction-yard"}, {"resource-processor"}}}, 60);
        mine.onDeposit = true;
        consumer(mine, 24000, 550, 110);
        // The advanced mining station, as the build lists and costs give it
        // (STNW.exe: types 163, 189 and 173; docs/engines/newworlds/formats/exe-tables.md#global-tables):
        // the Federation's needs the advanced yard and hub and the
        // processor, the Klingons' the advanced yard, the Romulans' the
        // improved yard, the advanced hub and the processor. It mines as the
        // mining station does: their creation functions (45 and 163, 52 and
        // 189, 65 and 173) are the same but for its hit points (900) and
        // sensor range (1666). Its build time is estimated (kEstimated).
        BuildingType &advancedMine =
            add("advanced-mining-station", "ADVANCED MINING STATION",
                {Stock{0, 18, 92, 15, 0, 1600}, Stock{0, 18, 92, 75, 0, 1600}, Stock{0, 18, 92, 7, 0, 1600}},
                {{{"construction-yard-advanced", "colony-hub-advanced", "resource-processor"},
                  {"construction-yard-advanced"},
                  {"construction-yard-upgrade", "colony-hub-advanced", "resource-processor"}}},
                60);
        advancedMine.onDeposit = true;
        consumer(advancedMine, 24000, 550, 110);
        consumer(add("science-station", "SCIENCE STATION",
                     {Stock{0, 4, 53, 17, 120, 0}, Stock{0, 4, 53, 32, 120, 0}, Stock{0, 4, 53, 22, 120, 0}},
                     {yard, yard, yard}, 75),
                 34000, 550, 440);
        // The storage facility: a store of the colony's materials
        // (docs/engines/newworlds/systems/economy.md#stores), with its power buffer, its one crew and its
        // officer (storage, 8). Free, and first in every race's build list
        // once its prerequisites stand (docs/engines/newworlds/systems/economy.md#the-build-menu): the
        // processor, and for the Klingons the yard too. Its build time is
        // estimated (see below).
        consumer(add("storage-facility", "STORAGE FACILITY", {},
                     {{{"resource-processor"}, {"construction-yard", "resource-processor"}, {"resource-processor"}}},
                     40),
                 44000, 425, 340);
        // (Its times are estimates: kEstimated, below.)
        const std::vector<std::string> improvedYard{"construction-yard-upgrade"};
        consumer(add("transporter-pad", "TRANSPORTER PAD",
                     {Stock{0, 6, 32, 2, 0, 0}, Stock{0, 6, 32, 2, 0, 0}, Stock{0, 6, 32, 2, 0, 0}},
                     {improvedYard, improvedYard, improvedYard}, 40),
                 44000, 300, 60);
        consumer(add("sickbay", "SICKBAY",
                     {Stock{0, 8, 48, 20, 0, 0}, Stock{0, 8, 48, 26, 0, 0}, Stock{0, 8, 48, 36, 0, 0}},
                     {yard, yard, yard}, 40),
                 44000, 550, 440);
        t.back().kliSeconds = 61, t.back().romSeconds = 90;
        const std::vector<std::string> housing{"construction-yard-upgrade", "transporter-pad"};
        BuildingType &accommodation =
            add("accommodation", "ACCOMMODATION",
                {Stock{0, 20, 50, 36, 0, 0}, Stock{0, 16, 60, 40, 0, 0}, Stock{0, 16, 60, 42, 0, 0}},
                {housing, housing, housing}, 40);
        accommodation.capacity = 5;
        consumer(accommodation, 34000, 300, 240);
        BuildingType &farm =
            add("farm", "FARM", {Stock{0, 18, 75, 40, 0, 0}, Stock{0, 18, 75, 38, 0, 0}, Stock{0, 18, 75, 36, 0, 0}},
                {{{"construction-yard", "accommodation"},
                  {"construction-yard-upgrade", "transporter-pad", "accommodation"},
                  {"construction-yard-upgrade", "transporter-pad", "accommodation"}}},
                40);
        farm.capacity = 10;
        consumer(farm, 34000, 425, 340);
        consumer(add("security-center", "SECURITY CENTER",
                     {Stock{0, 10, 100, 10, 1200, 0}, Stock{0, 10, 100, 100, 120, 0}, Stock{0, 10, 100, 27, 1200, 0}},
                     {{{"construction-yard-upgrade", "colony-hub-upgrade"},
                       {"construction-yard-upgrade"},
                       {"construction-yard-upgrade", "colony-hub-upgrade"}}},
                     83),
                 34000, 425, 340);
        t.back().kliSeconds = 70;
        // Defences: the shield generator (its field halves the colony's
        // damage; docs/engines/newworlds/systems/combat.md#shields) and the two turrets, by their models.
        consumer(add("shield-generator", "SHIELD GENERATOR",
                     {Stock{20, 2, 40, 0, 0, 800}, Stock{20, 2, 20, 0, 0, 800}, Stock{20, 2, 20, 0, 0, 800}},
                     {{{"construction-yard-upgrade", "shield-buffer-lab", "security-center"},
                       {"construction-yard-upgrade", "security-center", "shield-buffer-lab"},
                       {"construction-yard-upgrade", "science-station", "shield-buffer-lab"}}},
                     27),
                 64000, 550, 640);
        t.back().kliSeconds = 22, t.back().romSeconds = 48;
        consumer(add("defensive-weapon", "DEFENSIVE WEAPON",
                     {Stock{0, 0, 92, 12, 0, 500}, Stock{0, 0, 92, 12, 0, 500}, Stock{0, 0, 92, 12, 0, 500}},
                     {{{"construction-yard-upgrade", "colony-hub-upgrade", "shield-generator"},
                       {"construction-yard-upgrade", "shield-generator", "disruptor-matrix", "security-center"},
                       {"construction-yard-upgrade", "security-center", "shield-generator"}}},
                     22),
                 64000, 550, 160);
        t.back().kliSeconds = 24, t.back().romSeconds = 34;
        consumer(add("defensive-artillery", "DEFENSIVE ARTILLERY",
                     {Stock{0, 0, 93, 13, 250, 500}, Stock{0, 0, 93, 11, 250, 500}, Stock{0, 0, 93, 11, 250, 500}},
                     {{{"construction-yard-advanced", "colony-hub-advanced", "security-center"},
                       {"construction-yard-advanced", "shield-generator", "tracking-systems"},
                       {"construction-yard-upgrade", "colony-hub-advanced", "security-center", "energy-lab"}}},
                     31),
                 64000, 550, 160);
        t.back().romSeconds = 27;
        // Upgrades: fitted to their building, no placing. An advanced one
        // follows the improved one.
        auto upgrade = [&](const char *id, const char *panel, const char *of, Stock f, Stock k, Stock r,
                           const char *after) {
            BuildingType &u = add(id, panel, {f, k, r}, {}, 40);
            u.upgradeOf = of;
            for (auto &n : u.needs) {
                n.push_back(of);
                if (after)
                    n.push_back(after);
            }
        };
        upgrade("colony-hub-upgrade", "IMPROVED HUB", "colony-hub", Stock{0, 4, 40, 0, 0, 1000},
                Stock{0, 4, 40, 0, 0, 1000}, Stock{0, 4, 40, 0, 0, 1000}, nullptr);
        t.back().kliSeconds = 46;
        upgrade("colony-hub-advanced", "ADVANCED HUB", "colony-hub", Stock{0, 50, 30, 20, 0, 0},
                Stock{0, 50, 30, 20, 0, 0}, Stock{0, 50, 30, 20, 0, 0}, "colony-hub-upgrade");
        t.back().kliSeconds = 45;
        upgrade("construction-yard-upgrade", "IMPROVED YARD", "construction-yard", Stock{0, 2, 30, 4, 0, 0},
                Stock{0, 2, 30, 2, 0, 0}, Stock{0, 2, 30, 2, 0, 0}, nullptr);
        upgrade("construction-yard-advanced", "ADVANCED YARD", "construction-yard", Stock{0, 20, 10, 6, 0, 0},
                Stock{0, 20, 10, 2, 0, 0}, Stock{0, 2, 30, 2, 0, 0}, "construction-yard-upgrade");
        upgrade("vehicle-yard-upgrade", "EXTENDED YARD", "vehicle-yard", Stock{0, 1, 50, 3, 0, 0},
                Stock{0, 1, 50, 3, 0, 0}, Stock{0, 1, 50, 3, 0, 0}, nullptr);
        upgrade("vehicle-yard-advanced", "SPECIALIST YARD", "vehicle-yard", Stock{0, 1, 50, 3, 0, 0},
                Stock{0, 1, 50, 3, 0, 0}, Stock{0, 1, 50, 3, 0, 0}, "vehicle-yard-upgrade");
        // The science station's labs: add-ons bought like upgrades, six a
        // side, as STNW.exe's upgrade table names them (0x671ab4, ids at
        // 0x671ce8): the Federation's 164, 293-297, the Klingons' 184-186,
        // 302-304, the Romulans' 179, 307-311. The training missions timed
        // a lab at 21-35 s.
        auto lab = [&](const char *id, const char *panel, std::array<bool, 3> sides, Stock f, Stock k, Stock r) {
            upgrade(id, panel, "science-station", f, k, r, nullptr);
            t.back().sides = sides;
            t.back().buildSeconds = 28;
        };
        const Stock fedLab{0, 10, 15, 7, 0, 0};
        const Stock kliLab{0, 10, 15, 4, 0, 0};
        const Stock romLab{0, 10, 15, 5, 0, 0};
        lab("phaser-coil-lab", "PHASER COIL LAB", {true, false, false}, fedLab, kliLab, romLab);
        lab("away-team-lab", "AWAY TEAM LAB", {true, false, false}, fedLab, kliLab, romLab);
        lab("sensor-lab", "SENSOR LAB", {true, true, true}, fedLab, kliLab, romLab);
        lab("energy-lab", "ENERGY LAB", {true, false, true}, fedLab, kliLab, romLab);
        lab("shield-buffer-lab", "SHIELD BUFFER LAB", {true, true, true}, fedLab, kliLab, romLab);
        lab("tracking-systems", "TRACKING SYSTEMS", {true, true, true}, fedLab, kliLab, romLab);
        lab("disruptor-matrix", "DISRUPTOR MATRIX", {false, true, true}, fedLab, kliLab, romLab);
        lab("special-weapons", "SPECIAL WEAPONS", {false, true, false}, fedLab, kliLab, romLab);
        lab("trooper-center", "TROOPER CENTER", {false, true, false}, fedLab, kliLab, romLab);
        lab("infiltration-lab", "INFILTRATION LAB", {false, false, true}, fedLab, kliLab, romLab);
        // The resource processor's plants (docs/engines/newworlds/systems/construction.md#upgrades-and-add-ons):
        // one a material, each doubling what the processor makes of it;
        // the Federation's are its types 166 and 167 by turns, the others'
        // one type each. Built by bees on the processor (times by their
        // models' tiles).
        auto plant = [&](const char *id, const char *panel, const std::string &fedNeed, const std::string &kliNeed,
                         const std::string &romNeed) {
            BuildingType &p = add(
                id, panel, {Stock{0, 2, 12, 10, 0, 0}, Stock{0, 2, 12, 2, 0, 0}, Stock{0, 2, 12, 2, 0, 0}},
                {{{"resource-processor", fedNeed}, {"resource-processor", kliNeed}, {"resource-processor", romNeed}}},
                12);
            p.upgradeOf = "resource-processor";
            p.romSeconds = 19;
        };
        plant("dilithium-plant", "DILITHIUM PLANT", "construction-yard", "construction-yard", "construction-yard");
        plant("polycomp-plant", "POLYCOMP PLANT", "construction-yard", "construction-yard", "construction-yard");
        plant("thermoconc-plant", "THERMOCONC PLANT", "construction-yard-upgrade", "construction-yard-upgrade",
              "construction-yard-upgrade");
        plant("transalumin-plant", "TRANS AL PLANT", "construction-yard-upgrade", "construction-yard-upgrade",
              "construction-yard-upgrade");
        plant("nitrium-plant", "NITRIUM PLANT", "construction-yard-advanced", "construction-yard-advanced",
              "construction-yard-upgrade");
        plant("duranium-plant", "DURANIUM PLANT", "construction-yard-advanced", "construction-yard-advanced",
              "construction-yard-upgrade");
        // The sickbay's wards: each raises the colony's capacity by 5 as
        // it's ordered, and does nothing else (the sickbay heals no one).
        // Five a sickbay, the Klingons' four; each needs a hub or yard
        // upgrade (the Romulans' one yard upgrade serves for both).
        auto ward = [&](const char *id, const char *panel, std::array<bool, 3> sides,
                        std::array<std::vector<std::string>, 3> needs) {
            for (auto &n : needs)
                n.insert(n.begin(), "sickbay");
            BuildingType &w =
                add(id, panel, {Stock{0, 2, 25, 6, 0, 0}, Stock{0, 2, 25, 4, 0, 0}, Stock{0, 2, 25, 5, 0, 0}},
                    std::move(needs), 18);
            w.upgradeOf = "sickbay", w.sides = sides, w.capacity = 5;
            w.kliSeconds = 25, w.romSeconds = 24;
        };
        ward("surgical-ward", "SURGICAL WARD", {true, true, true},
             {{{"colony-hub-upgrade"}, {"colony-hub-upgrade"}, {"colony-hub-upgrade"}}});
        ward("intensive-care", "INTENSIVE CARE", {true, true, true},
             {{{"construction-yard-upgrade"}, {"construction-yard-upgrade"}, {"construction-yard-upgrade"}}});
        ward("null-g-ward", "NULL-G WARD", {true, true, true},
             {{{"colony-hub-advanced"}, {"colony-hub-advanced"}, {"colony-hub-advanced"}}});
        ward("medical-lab", "MEDICAL LAB", {true, true, true},
             {{{"construction-yard-advanced"}, {"construction-yard-advanced"}, {"construction-yard-upgrade"}}});
        ward("training-ward", "TRAINING WARD", {true, false, true},
             {{{"colony-hub-advanced", "construction-yard-advanced"},
               {},
               {"colony-hub-advanced", "construction-yard-upgrade"}}});
        // The upgrades' and labs' prerequisites (Federation, Klingon,
        // Romulan), as each building class's upgrade records hold them
        // (0x5fd080, four types each, shown by 0x5b8e60), besides the
        // building they go on. The Romulans' two construction yard stages
        // are one type (176), as are the Klingons' and Romulans' two
        // vehicle yard stages (183, 177): the improved stage serves.
        auto needs = [&](const char *id, std::vector<std::string> f, std::vector<std::string> k,
                         std::vector<std::string> r) {
            for (BuildingType &b : t)
                if (b.id == id) {
                    b.needs = {std::move(f), std::move(k), std::move(r)};
                    for (auto &n : b.needs)
                        n.insert(n.begin(), b.upgradeOf);
                }
        };
        const std::string hub1 = "colony-hub-upgrade";
        const std::string hub2 = "colony-hub-advanced";
        const std::string cy1 = "construction-yard-upgrade";
        const std::string cy2 = "construction-yard-advanced";
        const std::string vy1 = "vehicle-yard-upgrade";
        needs("colony-hub-upgrade", {"construction-yard"}, {"construction-yard"}, {"construction-yard"});
        needs("colony-hub-advanced", {hub1, cy1}, {hub1, cy1}, {hub1, cy1});
        needs("construction-yard-upgrade", {hub1}, {hub1}, {hub1});
        needs("construction-yard-advanced", {hub2, cy1}, {hub2, cy1}, {hub2, cy1});
        needs("vehicle-yard-upgrade", {cy1}, {cy1}, {cy1});
        needs("vehicle-yard-advanced", {hub2, cy2, vy1}, {hub2, cy2, vy1}, {hub2, cy1, vy1});
        needs("shield-buffer-lab", {cy1}, {cy1}, {hub1, cy1});
        needs("tracking-systems", {cy2}, {cy2}, {cy1, hub2});
        needs("phaser-coil-lab", {hub1, "shield-buffer-lab"}, {}, {});
        needs("disruptor-matrix", {}, {cy1, "shield-buffer-lab"}, {hub1, cy1, "shield-buffer-lab"});
        needs("energy-lab", {hub2, "tracking-systems"}, {}, {hub2, "tracking-systems"});
        needs("special-weapons", {}, {"tracking-systems", cy2}, {});
        needs("sensor-lab", {}, {}, {});
        needs("away-team-lab", {"sensor-lab"}, {}, {});
        needs("trooper-center", {}, {"sensor-lab"}, {});
        needs("infiltration-lab", {}, {}, {"sensor-lab"});
        // The officers each wants, and whether its crew counts.
        for (BuildingType &b : t) {
            const std::string &id = b.upgradeOf.empty() ? b.id : b.upgradeOf;
            b.speciality = id == "construction-yard" || id == "vehicle-yard" ? 1
                           : id == "security-center"                         ? 2
                           : id == "sickbay"                                 ? 3
                           : id == "science-station"                         ? 4
                           : isMineType(id) || id == "resource-processor"    ? 6
                           : id == "colony-hub"                              ? 7
                           : id == "storage-facility"                        ? 8
                           : id == "accommodation"                           ? 9
                                                                             : 0;
            b.crewless =
                !(id == "construction-yard" || id == "vehicle-yard" || id == "security-center" || id == "sickbay" ||
                  id == "science-station" || isMineType(id) || id == "resource-processor" || id == "storage-facility");
            // Upgrades bring no people of their own.
            if (!b.upgradeOf.empty())
                continue;
            if (!b.crewless || id == "farm")
                b.required = 1, b.crewSlots = 1;
            if (id == "vehicle-yard")
                b.crewSlots = 3;
            if (id == "accommodation")
                b.required = 8, b.crewSlots = 8, b.poolSlots = 200;
            if (id == "colony-hub")
                b.poolSlots = 150;
        }
        // Build times run from the bees' arrival (the site's first piece) to
        // the building finished; the bees' flight from the hub comes first.
        // - Timed from a recording of the game (Federation, all four bees,
        //   from its first piece, + a cycle): these.
        // - The other recorded times ran from the order's click (the
        //   training missions', the Let's Plays'): less the bees' trip, about
        //   5.5 s (the same recording: 4-8 s from the click to the first
        //   piece).
        // - The rest, estimated from their deconstructed models
        //   (docs/engines/newworlds/systems/construction.md#construction): the largest section's bee cycles
        //   (constructionCycles, its cells and its faces) C, as 4.3 s +
        //   0.525 s x (C - 2): the line through the recordings' eleven
        //   builds (within 1.5 s of them; a cell or a face about 10.5
        //   ticks), every race alike. (The Let's Plays' defences, timed from
        //   the click and never filmed, fit it less well.) Federation,
        //   Klingon, Romulan; 0 where timed, or where the race has none.
        // (Federation, Klingon, Romulan; 0 not timed. The Klingons' improved
        // hub and the Romulans' power generator from a second recording:
        // the Let's Play's Klingon hub was 12 s short, its Romulan
        // generator right. A third timed the Klingons' improved hub again,
        // 45 s against 52, so the two's mean, and their advanced one, 26.)
        static constexpr std::pair<const char *, std::array<double, 3>> kTimed[] = {
            {"construction-yard", {38, 0, 0}},
            {"vehicle-yard", {60, 0, 0}},
            {"sickbay", {33, 0, 0}},
            {"colony-hub-upgrade", {35, 49, 0}},
            {"transporter-pad", {58, 0, 0}},
            {"accommodation", {115, 0, 0}},
            {"colony-hub-advanced", {0, 26, 0}},
            {"farm", {56, 0, 0}},
            {"storage-facility", {45, 0, 0}},
            {"power-generator", {28, 0, 29}},
            // (A fifth recording, 2026-11-17: every Romulan building and
            // upgrade built one at a time by all four bees, from its first
            // piece; these replace the estimates and the second recording's
            // generator. Its labs and wards built back to back, the energy
            // lab, shield buffer and intensive care too uncertain to use.)
            {"construction-yard", {0, 0, 65}},
            {"vehicle-yard", {0, 0, 56.5}},
            {"power-generator", {0, 0, 25}},
            {"colony-hub-upgrade", {0, 0, 11}},
            {"construction-yard-upgrade", {0, 0, 19.5}},
            {"resource-processor", {0, 0, 69}},
            {"mining-station", {0, 0, 51.5}},
            {"storage-facility", {0, 0, 65.5}},
            {"transporter-pad", {0, 0, 50.5}},
            {"vehicle-yard-upgrade", {0, 0, 17}},
            {"science-station", {0, 0, 35}},
            {"colony-hub-advanced", {0, 0, 57}},
            {"sickbay", {0, 0, 62}},
            {"construction-yard-advanced", {0, 0, 21}},
            {"advanced-generator", {0, 0, 41}},
            {"advanced-mining-station", {0, 0, 104.5}},
            {"vehicle-yard-advanced", {0, 0, 16}},
            {"security-center", {0, 0, 97}},
            {"accommodation", {0, 0, 67}},
            {"surgical-ward", {0, 0, 20}},
            {"shield-generator", {0, 0, 46}},
            {"defensive-weapon", {0, 0, 22}},
            {"farm", {0, 0, 60}},
            {"tracking-systems", {0, 0, 20}},
            {"disruptor-matrix", {0, 0, 20}},
            // (A sixth, 2026-11-18: every Klingon building and upgrade the
            // same way. The improved hub's a third time, so the three's
            // mean; the add-ons queued together, the photon defence and a
            // sickbay ward, the camera away, not used.)
            {"construction-yard", {0, 29.5, 0}},
            {"resource-processor", {0, 40, 0}},
            {"mining-station", {0, 32.5, 0}},
            {"power-generator", {0, 18, 0}},
            {"vehicle-yard", {0, 29.5, 0}},
            {"science-station", {0, 31, 0}},
            {"colony-hub-upgrade", {0, 50, 0}},
            {"construction-yard-upgrade", {0, 31, 0}},
            {"colony-hub-advanced", {0, 27, 0}},
            {"construction-yard-advanced", {0, 21.5, 0}},
            {"vehicle-yard-upgrade", {0, 21, 0}},
            {"vehicle-yard-advanced", {0, 16.5, 0}},
            {"storage-facility", {0, 47, 0}},
            {"transporter-pad", {0, 44, 0}},
            {"sickbay", {0, 54.5, 0}},
            {"accommodation", {0, 78, 0}},
            {"security-center", {0, 65.5, 0}},
            {"advanced-generator", {0, 26, 0}},
            {"dilithium-plant", {0, 9, 0}},
            {"shield-buffer-lab", {0, 12, 0}},
            {"tracking-systems", {0, 20, 0}},
            {"farm", {0, 64, 0}},
            {"shield-generator", {0, 24, 0}},
            {"defensive-weapon", {0, 25, 0}},
            {"advanced-mining-station", {0, 69, 0}},
            // (A seventh, 2026-11-18: every Federation build the same way,
            // the colony short of power throughout, which the buildings
            // timed before (yards, generator, storage, farm, sickbay,
            // accommodation, shield generator) show doesn't slow building:
            // within 1-6 s of their earlier times. Its transporter pad's
            // 32 s against the earlier 58 is left; the earlier kept. Queued
            // plants, labs and wards not used. Its science station re-timed
            // from the first piece, 63.5 s: the 70 had run from placement.)
            {"resource-processor", {17, 0, 0}},
            {"science-station", {63.5, 0, 0}},
            {"mining-station", {51, 0, 0}},
            {"security-center", {78, 0, 0}},
            {"defensive-weapon", {21.5, 0, 0}},
            {"defensive-artillery", {34, 0, 0}},
            {"advanced-mining-station", {75, 0, 0}},
            {"colony-hub-upgrade", {34, 0, 0}},
            {"colony-hub-advanced", {34, 0, 0}},
            {"construction-yard-upgrade", {21, 0, 0}},
            {"construction-yard-advanced", {12.5, 0, 0}},
            {"vehicle-yard-upgrade", {42.5, 0, 0}},
            {"vehicle-yard-advanced", {39.5, 0, 0}},
            {"dilithium-plant", {11, 0, 0}},
            {"shield-buffer-lab", {12, 0, 0}},
            {"tracking-systems", {12, 0, 0}},
            {"surgical-ward", {18, 0, 0}},
            {"intensive-care", {18, 0, 0}},
            // (An add-on timed alone stands for the others of its building
            // that share its model (STNW.exe's type to model table): the
            // Federation's labs all fss_b, its wards all fsb_b, its plants
            // frps_b / frps_c; the Klingons' plants all krps_b, their
            // shield buffer and tracking labs kss_b (12 and 20 s: 16); the
            // Romulans' labs all rsb_b, their wards all ruh_b. The Klingons'
            // other labs, their wards and the Romulans' plants weren't
            // timed alone.)
            {"phaser-coil-lab", {12, 0, 0}},
            {"away-team-lab", {12, 0, 0}},
            {"energy-lab", {12, 0, 20}},
            {"sensor-lab", {12, 0, 20}},
            {"null-g-ward", {18, 0, 20}},
            {"medical-lab", {18, 0, 20}},
            {"training-ward", {18, 0, 20}},
            {"intensive-care", {0, 0, 20}},
            {"polycomp-plant", {12, 9, 0}},
            {"thermoconc-plant", {12, 9, 0}},
            {"transalumin-plant", {12, 9, 0}},
            {"nitrium-plant", {12, 9, 0}},
            {"duranium-plant", {12, 9, 0}},
            {"shield-buffer-lab", {0, 16, 20}},
            {"tracking-systems", {0, 16, 20}},
            {"infiltration-lab", {0, 0, 20}},
            // (An eighth, 2026-11-18: two Romulan labs, wards and plants
            // each built alone: labs 17.5 and 17, wards 20 and 18, plants
            // 15, 16.5 and 17.)
            {"shield-buffer-lab", {0, 0, 17}},
            {"tracking-systems", {0, 0, 17}},
            {"disruptor-matrix", {0, 0, 17}},
            {"energy-lab", {0, 0, 17}},
            {"sensor-lab", {0, 0, 17}},
            {"infiltration-lab", {0, 0, 17}},
            {"surgical-ward", {0, 0, 19}},
            {"intensive-care", {0, 0, 19}},
            {"null-g-ward", {0, 0, 19}},
            {"medical-lab", {0, 0, 19}},
            {"training-ward", {0, 0, 19}},
            {"dilithium-plant", {0, 0, 16}},
            {"polycomp-plant", {0, 0, 16}},
            {"thermoconc-plant", {0, 0, 16}},
            {"transalumin-plant", {0, 0, 16}},
            {"nitrium-plant", {0, 0, 16}},
            {"duranium-plant", {0, 0, 16}},
            // (A ninth, 2026-11-18 14:26: Klingon add-ons each built alone.
            // Labs by their models' pairs: kss_b shield buffer 9 and
            // tracking 10.3; kss_c disruptor matrix 9.1 (and the special
            // weapons it shares); kss_d sensor lab 5.4-7 (and the trooper
            // centre). Wards: surgical 17, intensive care 15.7, null-g 9.7
            // (its first pieces hidden: low); the medical lab and training
            // ward, not built, the first two's. Plants (krps_b): 6.1, 4.3,
            // 6.0, where the build-all recording's 9 had the bees' trip.)
            {"shield-buffer-lab", {0, 10, 0}},
            {"tracking-systems", {0, 10, 0}},
            {"disruptor-matrix", {0, 9, 0}},
            {"special-weapons", {0, 9, 0}},
            {"sensor-lab", {0, 6, 0}},
            {"trooper-center", {0, 6, 0}},
            {"surgical-ward", {0, 17, 0}},
            {"intensive-care", {0, 16, 0}},
            {"null-g-ward", {0, 10, 0}},
            {"medical-lab", {0, 16, 0}},
            {"training-ward", {0, 16, 0}},
            {"dilithium-plant", {0, 6, 0}},
            {"polycomp-plant", {0, 6, 0}},
            {"thermoconc-plant", {0, 6, 0}},
            {"transalumin-plant", {0, 6, 0}},
            {"nitrium-plant", {0, 6, 0}},
            {"duranium-plant", {0, 6, 0}},
            // (A fourth recording: the Federation's shield generator, a lab,
            // the advanced generator.)
            {"shield-generator", {27, 0, 0}},
            {"advanced-generator", {41, 0, 0}},
            {"phaser-coil-lab", {12, 0, 0}},
            {"away-team-lab", {12, 0, 0}},
            {"energy-lab", {12, 0, 0}},
            {"shield-buffer-lab", {12, 0, 0}},
            {"tracking-systems", {12, 0, 0}},
            {"sensor-lab", {12, 0, 0}},
            // (Two J6 recordings, from the click less the bees' 4.6 s trip:
            // the Federation's defensive weapon 25.6 s, the Klingons' 29.4 s
            // and their artillery 38.3 s; the cycle rule gave 23, 30 and 25.)
            {"defensive-weapon", {21, 25, 0}},
            {"defensive-artillery", {0, 34, 0}},
        };
        static constexpr std::pair<const char *, std::array<int, 3>> kCycles[] = {
            // The defences and security centres by the rule too, but for
            // those timed above: the Federation's shield generator fits it,
            // where its Let's Play time, from the click, fell 5 s short.
            {"defensive-weapon", {38, 50, 64}},
            {"defensive-artillery", {64, 0, 58}},
            {"shield-generator", {0, 50, 97}},
            {"security-center", {128, 104, 0}},
            {"storage-facility", {0, 84, 105}},
            {"transporter-pad", {0, 66, 95}},
            {"farm", {0, 88, 116}},
            {"accommodation", {0, 133, 124}},
            {"advanced-generator", {69, 59, 68}},
            {"advanced-mining-station", {127, 131, 173}},
            {"colony-hub-upgrade", {0, 0, 21}},
            {"colony-hub-advanced", {65, 0, 93}},
            {"construction-yard-upgrade", {26, 47, 29}},
            // The upgrades without a model of their own build their improved
            // stage's again (STNW.exe's upgrade table gives both stages one
            // type: the Romulans' yard, 176; the Klingons' and Romulans'
            // vehicle yards, 183 and 177).
            {"construction-yard-advanced", {14, 44, 29}},
            {"vehicle-yard-upgrade", {73, 18, 43}},
            {"vehicle-yard-advanced", {71, 18, 43}},
            // The labs, each race's from its science station's stage models
            // (STNW.exe's type to model table, 0x65b51c): the Federation's
            // fss_b, the Klingons' kss_b, kss_c and kss_d by pairs, the
            // Romulans' rsb_b. (The training missions' 21-35 s from the
            // click for a lab don't fit these; the exe builds labs as wards.)
            {"phaser-coil-lab", {19, 0, 0}},
            {"away-team-lab", {19, 0, 0}},
            {"energy-lab", {19, 0, 28}},
            {"shield-buffer-lab", {19, 16, 28}},
            {"tracking-systems", {19, 16, 28}},
            {"disruptor-matrix", {0, 10, 28}},
            {"special-weapons", {0, 10, 0}},
            {"sensor-lab", {19, 9, 28}},
            {"trooper-center", {0, 9, 0}},
            {"infiltration-lab", {0, 0, 28}},
            // The Klingons' plants (krps_b; the others' are timed).
            {"dilithium-plant", {0, 13, 0}},
            {"polycomp-plant", {0, 13, 0}},
            {"thermoconc-plant", {0, 13, 0}},
            {"transalumin-plant", {0, 13, 0}},
            {"nitrium-plant", {0, 13, 0}},
            {"duranium-plant", {0, 13, 0}},
        };
        constexpr double kTrip = 5.5;
        constexpr double kFirst = 4.3;
        constexpr double kCycle = 0.525;
        for (BuildingType &b : t) {
            double s[3] = {b.secondsFor('F'), b.secondsFor('K'), b.secondsFor('R')};
            bool fixed[3] = {false, false, false};
            for (const auto &[id, secs] : kTimed)
                if (b.id == id)
                    for (int r = 0; r < 3; ++r)
                        if (secs[size_t(r)] > 0)
                            s[r] = secs[size_t(r)], fixed[r] = true;
            for (const auto &[id, cycles] : kCycles)
                if (b.id == id)
                    for (int r = 0; r < 3; ++r)
                        if (cycles[size_t(r)] > 0 && !fixed[r]) {
                            s[r] = std::round(kFirst + kCycle * (cycles[size_t(r)] - 2));
                            fixed[r] = true;
                        }
            for (int r = 0; r < 3; ++r)
                if (!fixed[r] && s[r] > kTrip)
                    s[r] -= kTrip;
            b.buildSeconds = s[0], b.kliSeconds = s[1], b.romSeconds = s[2];
        }
        return t;
    }();
    return kTypes;
}

// Each side's vehicles as the executable registers them: costs (stock
// units), what they need, build values (docs/engines/newworlds/systems/economy.md#vehicle-production).
const std::vector<VehicleType> &vehicleTypes() {
    static const std::vector<VehicleType> kVehicles = [] {
        const std::string vy = "vehicle-yard";
        const std::string ext = "vehicle-yard-upgrade";
        const std::string spec = "vehicle-yard-advanced";
        const std::string sec = "security-center";
        const std::string sci = "science-station";
        const std::string hub3 = "colony-hub-advanced";
        const std::string dw = "defensive-weapon";
        const std::string da = "defensive-artillery";
        return std::vector<VehicleType>{
            {13, 'F', "CARGO BEE", Stock{1, 1, 0, 1, 0, 0}, {vy}, 128},
            {14, 'F', "CONSTRUCTION BEE", Stock{1, 1, 0, 1, 0, 0}, {vy}, 0},
            {12, 'F', "WORK BEE", Stock{0, 0, 0, 1, 0, 0}, {vy}, 0},
            {97, 'F', "GROUND SCOUT", Stock{3, 1, 0, 1, 0, 0}, {vy}, 0},
            {55, 'F', "TRANSPORT", Stock{5, 10, 0, 2, 0, 0}, {vy, "away-team-lab"}, 0},
            {56, 'F', "ARMED TRANSPORT", Stock{4, 3, 0, 1, 0, 30}, {vy}, 240},
            {62, 'F', "SCIENCE VEHICLE", Stock{8, 14, 0, 2, 0, 80}, {vy, "sensor-lab"}, 640},
            {8, 'F', "PHASER TANK", Stock{15, 18, 0, 2, 0, 100}, {ext, "phaser-coil-lab"}, 640},
            {47, 'F', "PHOTON ARTILLERY", Stock{10, 16, 0, 0, 100, 80}, {sec, ext}, 640},
            {9, 'F', "ADV. ARTILLERY", Stock{12, 18, 0, 0, 150, 90}, {vy, spec, sec, sci}, 640},
            {154, 'F', "MOBILE SHIELD", Stock{16, 20, 0, 2, 0, 160}, {spec, dw, da, "energy-lab"}, 640},
            {61, 'K', "CARGO BEE", Stock{1, 2, 0, 1, 0, 0}, {vy}, 0},
            {46, 'K', "CONSTRUCTION BEE", Stock{1, 2, 0, 1, 0, 0}, {vy}, 0},
            {11, 'K', "WORK BEE", Stock{0, 0, 0, 1, 0, 0}, {vy}, 0},
            {37, 'K', "GROUND SCOUT", Stock{3, 1, 0, 1, 0, 0}, {vy}, 128},
            {88, 'K', "TRANSPORT", Stock{5, 10, 0, 2, 0, 0}, {vy, "trooper-center"}, 240},
            {40, 'K', "ARMED TRANSPORT", Stock{4, 3, 0, 1, 0, 30}, {vy}, 240},
            {95, 'K', "SCIENCE VEHICLE", Stock{8, 14, 0, 2, 0, 80}, {vy, "sensor-lab"}, 640},
            {10, 'K', "DISRUPTOR TANK", Stock{15, 18, 0, 2, 0, 100}, {vy, "disruptor-matrix", ext}, 640},
            {36, 'K', "PHOTON ARTILLERY", Stock{10, 16, 0, 0, 100, 80}, {vy, sec, ext}, 640},
            {228, 'K', "DISRUPTOR BATTERY", Stock{18, 26, 0, 2, 0, 120}, {hub3, dw, da, "special-weapons"}, 640},
            {229, 'K', "CLOAKED DISRUPTOR TANK", Stock{20, 20, 0, 4, 0, 80}, {hub3, dw, da, "disruptor-matrix"}, 640},
            {90, 'R', "CARGO BEE", Stock{1, 2, 0, 1, 0, 0}, {vy}, 128},
            {91, 'R', "CONSTRUCTION BEE", Stock{1, 2, 0, 1, 0, 0}, {vy}, 0},
            {92, 'R', "WORK BEE", Stock{0, 0, 0, 1, 0, 0}, {vy}, 0},
            {98, 'R', "GROUND SCOUT", Stock{3, 1, 0, 1, 0, 0}, {vy}, 0},
            {89, 'R', "TRANSPORT", Stock{5, 10, 0, 2, 0, 0}, {vy, "infiltration-lab"}, 0},
            {64, 'R', "ARMED TRANSPORT", Stock{5, 5, 0, 1, 0, 30}, {vy}, 240},
            {63, 'R', "SCIENCE VEHICLE", Stock{8, 14, 0, 2, 0, 80}, {vy, sci, "sensor-lab"}, 640},
            {148, 'R', "TANK", Stock{15, 18, 0, 2, 0, 100}, {vy, sci, "disruptor-matrix"}, 640},
            {87, 'R', "PHOTON ARTILLERY", Stock{10, 16, 0, 0, 100, 80}, {ext, sec}, 640},
            {35, 'R', "CLOAKED TANK", Stock{18, 18, 0, 2, 0, 120}, {ext, "energy-lab"}, 640},
            {230, 'R', "CLOAKED APC", Stock{5, 7, 0, 1, 0, 40}, {hub3, dw, da, "sensor-lab"}, 240},
        };
    }();
    return kVehicles;
}

const VehicleType *vehicleType(int type) {
    for (const VehicleType &v : vehicleTypes())
        if (v.type == type)
            return &v;
    return nullptr;
}

bool VehicleType::bee() const {
    return std::string_view(panel).find("BEE") != std::string_view::npos;
}

// Who is served first when power runs short (after the hub's life
// support, class 0): 1 the vehicle yard, landing pad (the transporter
// pad), sickbay, shields and defences; 2 the storage facility (the
// Klingons' and Romulans' processor instead) and the security center; 3
// the rest.
int Economy::powerClass(std::string_view type) const {
    for (std::string_view t :
         {"vehicle-yard", "transporter-pad", "sickbay", "shield-generator", "defensive-weapon", "defensive-artillery"})
        if (type.rfind(t, 0) == 0)
            return 1;
    if (type.rfind("security-center", 0) == 0 ||
        type.rfind(_side == 'F' ? "storage-facility" : "resource-processor", 0) == 0)
        return 2;
    return 3;
}

const BuildingType *buildingType(std::string_view id) {
    for (const BuildingType &t : buildingTypes())
        if (t.id == id)
            return &t;
    return nullptr;
}

Economy::Economy(char side, Stock start, int capacity, ColonyMap map, int bank)
    : _side(side), _capacity(std::min(capacity, kCapacityCap)),
      _capBank(std::max(0, bank) + std::max(0, capacity - kCapacityCap)), _map(std::move(map)) {
    _stores.push_back({0, false, unitsOf(start)});
}

Economy::Units Economy::unitsOf(const Stock &s) {
    Units u{};
    for (int m = 0; m < kMaterials; ++m)
        u[size_t(m)] = int64_t(s[size_t(m)]) * unitsPerMaterial(m);
    return u;
}

int64_t Economy::total(int m) const {
    int64_t n = 0;
    for (const Store &st : _stores)
        if (!st.gone)
            n += st.units[size_t(m)];
    return n;
}

bool Economy::pays(const Units &cost) const {
    for (int m = 0; m < kMaterials; ++m)
        if (total(m) < cost[size_t(m)])
            return false;
    return true;
}

void Economy::take(Units cost) {
    for (Store &st : _stores)
        for (int m = 0; m < kMaterials && !st.gone; ++m) {
            const int64_t t = std::min(cost[size_t(m)], st.units[size_t(m)]);
            st.units[size_t(m)] -= t, cost[size_t(m)] -= t;
        }
}

void Economy::startingYardStock() {
    Units u{};
    for (int m = 0; m < kMaterials; ++m)
        if (m != kThermoconc)
            u[size_t(m)] = kStartingYardUnits;
    deposit(u);
}

void Economy::deposit(const Units &u) {
    for (Store &st : _stores)
        if (!st.gone) {
            for (int m = 0; m < kMaterials; ++m)
                st.units[size_t(m)] += u[size_t(m)];
            return;
        }
}

// A storage facility standing: the first takes over the mission's stock
// (and is the yards' store from then on); later ones start empty.
void Economy::addStore(int structure) {
    for (Store &st : _stores)
        if (st.structure == 0) {
            st.structure = structure;
            return;
        }
    _stores.push_back({structure, false, {}});
}

Economy::Store *Economy::yardStore() {
    return _stores.empty() ? nullptr : &_stores.front();
}

Stock Economy::storeOf(int structure) const {
    Stock s{};
    for (const Store &st : _stores)
        if (st.structure == structure && !st.gone)
            for (int m = 0; m < kMaterials; ++m)
                s[size_t(m)] = int(st.units[size_t(m)] / unitsPerMaterial(m));
    return s;
}

int Economy::sideIndex() const {
    return sideOf(_side);
}

Stock Economy::stock() const {
    Stock s{};
    for (int m = 0; m < kMaterials; ++m)
        s[size_t(m)] = int(total(m) / unitsPerMaterial(m));
    return s;
}

std::array<float, kOres> Economy::oreStock(int processor) const {
    std::array<int64_t, kOres> units{};
    for (const ColonyStructure &s : _structures)
        if (s.type == "resource-processor" && (processor == 0 || s.id == processor))
            if (auto it = _depots.find(s.id); it != _depots.end())
                for (int k = 0; k < kOres; ++k)
                    units[size_t(k)] += it->second.ore[size_t(k)];
    std::array<float, kOres> t{};
    for (int k = 0; k < kOres; ++k)
        t[size_t(k)] = float(units[size_t(k)]) / float(kTonne);
    return t;
}

int Economy::colonySize() const {
    // (A vehicle a yard has started on is made then, inside the yard.)
    int n = _vehicles + _phantoms +
            int(std::count_if(_jobs.begin(), _jobs.end(), [](const VehicleJob &j) { return j.yard != 0; }));
    for (const ColonyStructure &s : _structures)
        if (const BuildingType *t = buildingType(s.type); !t || t->upgradeOf.empty())
            ++n; // (each counts one, as the game's count: docs/engines/newworlds/systems/economy.md#colony-size)
    return n;
}

bool Economy::has(const std::string &type) const {
    return std::any_of(_structures.begin(), _structures.end(),
                       [&](const ColonyStructure &s) { return s.type == type && s.progress >= 1; });
}

bool Economy::placed(const std::string &type) const {
    return std::any_of(_structures.begin(), _structures.end(),
                       [&](const ColonyStructure &s) { return s.type == type && !s.evacuating; });
}

bool Economy::available(const BuildingType &t) const {
    if (!t.orderable || !t.sides[size_t(sideIndex())])
        return false;
    for (const std::string &n : t.needsFor(_side))
        if (!placed(n))
            return false;
    // An upgrade or add-on: on any of its buildings still without it.
    return t.upgradeOf.empty() || hostFor(t) != 0;
}

bool Economy::availableOn(const BuildingType &t, int host) const {
    const ColonyStructure *h = structure(host);
    if (t.upgradeOf.empty() || !h || h->type != t.upgradeOf || h->progress < 1 || !t.orderable ||
        !t.sides[size_t(sideIndex())])
        return false;
    for (const std::string &n : t.needsFor(_side))
        if (!placed(n))
            return false;
    // Once to a building (its item leaves the page as it's ordered).
    return std::none_of(_structures.begin(), _structures.end(),
                        [&](const ColonyStructure &s) { return s.type == t.id && s.host == host; });
}

int Economy::hostFor(const BuildingType &t, int preferred) const {
    if (preferred && availableOn(t, preferred))
        return preferred;
    for (const ColonyStructure &s : _structures)
        if (availableOn(t, s.id))
            return s.id;
    return 0;
}

bool Economy::fittedOn(const std::string &type, int host) const {
    return std::any_of(_structures.begin(), _structures.end(),
                       [&](const ColonyStructure &s) { return s.type == type && s.host == host && s.progress >= 1; });
}

bool Economy::affordable(const BuildingType &t) const {
    return pays(unitsOf(t.costFor(_side)));
}

float Economy::powerSupply() const {
    float p = 0;
    for (const ColonyStructure &s : _structures)
        if (const BuildingType *t = buildingType(s.type); t && s.progress >= 1)
            p += t->output[size_t(sideIndex())] * efficiency(s);
    return p;
}

int Economy::addBuilt(const std::string &type, float x, float y) {
    ColonyStructure s;
    s.id = _nextId++;
    s.type = type;
    s.x = x, s.y = y;
    if (type == "storage-facility")
        addStore(s.id);
    if (const BuildingType *t = buildingType(type)) {
        // An upgrade standing at the start: on its building there (else
        // the first of its kind).
        if (!t->upgradeOf.empty()) {
            for (const ColonyStructure &h : _structures)
                if (h.type == t->upgradeOf && (h.x == x && h.y == y))
                    s.host = h.id;
            for (const ColonyStructure &h : _structures)
                if (h.type == t->upgradeOf && !s.host)
                    s.host = h.id;
        }
        s.stored = t->bufferCap;
        // A mine digs round its own block, as one ordered in play does.
        if (t->onDeposit)
            s.blockX = int(std::floor(x / kBlockSize)), s.blockY = int(std::floor(y / kBlockSize));
        // Housing standing at the start counts twice: the briefing's scene
        // makes the colony's own a first time and never takes it off
        // (docs/engines/newworlds/systems/economy.md#the-economy).
        raiseCapacity(2 * t->capacity);
        _startHousing += t->capacity;
        // The hub takes in everyone still in orbit, at once (0x5dea30, no
        // cap). (Accommodation houses no one: STNW.exe never puts anyone
        // in its pool. It raises the colony's limit and staffs its 8 crew.)
        if (type == "colony-hub") {
            s.pool = _orbit;
            _orbit = 0;
        }
    }
    _structures.push_back(s);
    // A building standing at the start has its crew at once (no rides).
    const bool transports = _transports;
    _transports = false;
    requestCrew(_structures.back());
    _transports = transports;
    for (auto &c : _structures.back().coming)
        c.second = 0;
    _structures.back().crew += std::accumulate(_structures.back().coming.begin(), _structures.back().coming.end(), 0,
                                               [](int n, const auto &c) { return n + c.first; });
    _structures.back().coming.clear();
    return s.id;
}

int Economy::order(const std::string &type, float x, float y, int tx, int ty) {
    const BuildingType *t = buildingType(type);
    // (An AI's build order may name an advanced building outright: in the
    // game those are types of their own, the AI's 189 an advanced mine.)
    if (!t || (_free ? !t->sides[size_t(sideIndex())] : !available(*t)))
        return 0;
    // The colony's queue holds 10 at most.
    if (!_free && pendingBuilds() >= kMostPending)
        return 0;
    // The build buttons work only while COLONY SIZE is below the limit
    // (docs/engines/newworlds/systems/economy.md#the-economy; no report is named); upgrades and add-ons don't
    // count in it.
    if (!_free && t->upgradeOf.empty() && colonySize() >= _capacity)
        return 0;
    if (!_free && !affordable(*t)) {
        // Engineering's report: construction (002) or an upgrade (003) delayed.
        shortage(t->upgradeOf.empty() ? 2 : 3);
        return 0;
    }
    // An upgrade or add-on goes on the building standing at the spot, if
    // it can take it (an AI's on that building, whatever it has).
    int host = 0;
    if (!t->upgradeOf.empty()) {
        for (const ColonyStructure &h : _structures)
            if (h.type == t->upgradeOf && h.x == x && h.y == y && (_free || availableOn(*t, h.id))) {
                host = h.id;
                break;
            }
        if (!host && !_free)
            return 0;
    }
    ColonyStructure s;
    s.id = _nextId++;
    s.type = type;
    s.x = x, s.y = y;
    s.progress = 0;
    s.host = host;
    if (t->onDeposit) {
        s.blockX = tx / 2, s.blockY = ty / 2;
        // (An AI's build order skips this: its mines' spots aren't all on
        // a deposit as Reluva reads the map; they dig what's in reach.)
        if (!_free && (!_map.depositKind || _map.depositKind(s.blockX, s.blockY) == 0))
            return 0;
    }
    if (!_free)
        take(unitsOf(t->costFor(_side)));
    // Housing raises the capacity as soon as its site is placed.
    raiseCapacity(t->capacity);
    _structures.push_back(s);
    return s.id;
}

std::vector<const VehicleType *> Economy::vehicleMenu() const {
    std::vector<const VehicleType *> out;
    for (const VehicleType &v : vehicleTypes())
        if (v.side == _side && vehicleAvailable(v))
            out.push_back(&v);
    return out;
}

bool Economy::vehicleAvailable(const VehicleType &v) const {
    return v.side == _side && std::all_of(v.needs.begin(), v.needs.end(), [&](const std::string &n) { return has(n); });
}

bool Economy::orderVehicle(const VehicleType &v) {
    if (_free ? v.side != _side : !vehicleAvailable(v))
        return false;
    // The yard's button is off while the colony is at its size limit.
    if (!_free && colonySize() >= _capacity)
        return false;
    // A vehicle yard standing to take it, for the player's (its yard's
    // menu); once ordered, it waits for one whatever becomes of them. An AI
    // colony's order is queued whatever stands, waiting for a yard to be
    // built if it has none (the Production Ministry, 0x5f16f0: an order no
    // yard takes stays in its list, offered again as a yard comes free or
    // is built, 0x5f1880).
    if (!_free && std::none_of(_structures.begin(), _structures.end(), [](const ColonyStructure &s) {
            return s.type == "vehicle-yard" && s.progress >= 1 && !s.evacuating;
        }))
        return false;
    // Paid as a yard starts on it, from the first storage facility's store
    // alone: the colony is told now if that can't pay, and the order waits.
    if (!_free && !yardPays(v.cost))
        shortage(1); // vehicle manufacture delayed
    if (!_free && std::none_of(_structures.begin(), _structures.end(), [](const ColonyStructure &s) {
            return s.type == "vehicle-yard" && s.progress >= 1 && !s.evacuating && s.crew >= 1;
        }))
        crewShortage();
    const double work = double(v.value) * kWorkPerValue;
    VehicleJob j;
    j.id = _nextOrder++;
    j.type = v.type, j.priority = 1, j.work = work, j.total = work, j.cost = v.cost;
    _jobs.push_back(j);
    return true;
}

bool Economy::yardPays(const Stock &cost) const {
    const Store *store = _stores.empty() ? nullptr : &_stores.front();
    for (int m = 0; m < kMaterials; ++m)
        if (!store || store->units[size_t(m)] < int64_t(cost[size_t(m)]) * unitsPerMaterial(m))
            return false;
    return true;
}

bool Economy::cancelVehicle(int order) {
    const auto j = std::find_if(_jobs.begin(), _jobs.end(), [&](const VehicleJob &o) { return o.id == order; });
    if (j == _jobs.end() || j->asker || j->rollout >= 0)
        return false;
    // Started: the vehicle half made is gone and the whole cost back.
    if (j->yard && !_free && !_stores.empty())
        for (int m = 0; m < kMaterials; ++m)
            _stores.front().units[size_t(m)] += int64_t(j->cost[size_t(m)]) * unitsPerMaterial(m);
    _jobs.erase(j);
    return true;
}

void Economy::shortage(int line) {
    double &last = _lastShortage[size_t(line - 1)];
    if (_clock - last < kShortageEvery)
        return;
    last = _clock;
    _pendingShort.push_back({"short-resources", {}});
    _pendingShort.push_back({"officer", {"00" + std::to_string(line)}});
}

// A finished hub with room for ten more in its pool: the only kind that
// calls an APC for people sent home (STNW.exe 0x5e9f50).
const ColonyStructure *Economy::hubWithRoom() const {
    for (const ColonyStructure &h : _structures) {
        const BuildingType *t = buildingType(h.type);
        if (h.type == "colony-hub" && h.progress >= 1 && !h.evacuating && t && t->poolSlots - h.pool >= kBatch)
            return &h;
    }
    return nullptr;
}

// People let go and waiting in their building: their call for a transport
// stays open (STNW.exe's +0x61, cleared only when one answers), so once a
// hub has room one comes for them.
void Economy::collectAwaiting() {
    if (!_transports)
        return;
    for (ColonyStructure &s : _structures)
        if (s.awaiting > 0)
            if (const ColonyStructure *h = hubWithRoom(); h && h->id != s.id) {
                addRides(s.id, h->id, s.awaiting, true, false);
                s.awaiting = 0;
            }
}

void Economy::crewShortage() {
    double &last = _lastShortage[3];
    if (_clock - last < kShortageEvery)
        return;
    last = _clock;
    _pendingShort.push_back({"short-crew", {}});
    _pendingShort.push_back({"officer", {"001"}});
}

std::vector<std::pair<int, int>> Economy::takeVehicles() {
    std::vector<std::pair<int, int>> out;
    out.swap(_finished);
    return out;
}

void Economy::setOfficer(int structure, float skill) {
    _officers[structure] = skill;
}

float Economy::crewShare(const ColonyStructure &s) const {
    const BuildingType *t = buildingType(s.type);
    if (!t || t->crewless || t->crewSlots == 0)
        return 1;
    // Below the crew it needs it doesn't work at all.
    if (s.crew < t->required)
        return 0;
    return std::min(1.0f, float(s.crew) / float(t->crewSlots));
}

void Economy::setOfficers(int n) {
    _officersDown = n;
    _orbit = std::max(0, kRoster - n);
}

int Economy::pool() const {
    int n = 0;
    for (const ColonyStructure &s : _structures)
        n += s.pool;
    return n;
}

int Economy::crew() const {
    int n = 0;
    for (const ColonyStructure &s : _structures) {
        n += s.crew;
        for (const auto &c : s.coming)
            n += std::abs(c.first); // on their way, to work or to a pool
    }
    return n;
}

int Economy::people() const {
    int awaiting = 0;
    for (const ColonyStructure &s : _structures)
        awaiting += s.awaiting;
    return pool() + crew() + walking() + awaiting + _officersDown;
}

int Economy::walking() const {
    int n = 0;
    for (const auto &w : _walking)
        n += w.first;
    for (const Ride &r : _rides)
        n += r.listed ? 0 : r.people;
    return n;
}

ColonyStructure *Economy::structureById(int id) {
    for (ColonyStructure &s : _structures)
        if (s.id == id)
            return &s;
    return nullptr;
}

const ColonyStructure *Economy::pad() const {
    for (const ColonyStructure &s : _structures)
        if (s.type == "transporter-pad" && s.progress >= 1 && !s.evacuating)
            return &s;
    return nullptr;
}

// People to carry, ten to a transport.
void Economy::addRides(int from, int to, int people, bool toPool, bool listed, double wait) {
    for (int left = people; left > 0; left -= kBatch) {
        const int n = std::min(left, kBatch);
        _rides.push_back({_nextRide++, from, to, n, toPool, listed, false, wait});
        if (ColonyStructure *t = listed ? structureById(to) : nullptr)
            t->coming.push_back({toPool ? -n : n, kRiding});
    }
}

void Economy::rideLoaded(int ride) {
    for (Ride &r : _rides)
        if (r.id == ride)
            r.loaded = true;
}

int Economy::endRide(int ride, bool delivered, double walk) {
    const auto it = std::find_if(_rides.begin(), _rides.end(), [&](const Ride &r) { return r.id == ride; });
    if (it == _rides.end())
        return 0;
    const Ride r = *it;
    _rides.erase(it);
    ColonyStructure *to = structureById(r.to);
    if (to && r.listed) {
        const int signedPeople = r.toPool ? -r.people : r.people;
        for (auto c = to->coming.begin(); c != to->coming.end(); ++c)
            if (c->second >= kRiding / 2 && c->first == signedPeople) {
                to->coming.erase(c);
                break;
            }
    }
    if (delivered) {
        if (to && !to->evacuating && walk > 0) {
            if (r.toPool)
                _walking.push_back({r.people, walk});
            else
                to->coming.push_back({r.people, walk});
        } else if (to && !to->evacuating)
            (r.toPool ? to->pool : to->crew) += r.people;
        else if (ColonyStructure *h = mutableHub())
            h->pool += r.people;
        else
            _orbit += r.people;
    }
    if (to && to->progress >= 1 && !to->evacuating)
        requestCrew(*to);
    return r.people;
}

void Economy::rideDelivered(int ride, double walk) {
    endRide(ride, true, walk);
    retryCrew();
}

void Economy::rideLost(int ride) {
    _dead += endRide(ride, false);
}

void Economy::loseOne() {
    for (bool pools : {true, false})
        for (ColonyStructure &s : _structures)
            if (int &n = pools ? s.pool : s.crew; n > 0) {
                --n, ++_dead;
                if (!pools)
                    requestCrew(s);
                return;
            }
}

// A building's request for its crew (its slots less those it has or has
// coming), the whole shortfall at once (STNW.exe 0x5e83c0): served by the
// first with enough in its pool (0x5ea4d0), a hub with a transport job of
// its own outstanding passed by; else it waits (nothing comes down from
// orbit once the hub is made). From a hub with more than that in its
// pool, they're in its crew at once: the parties made for them (0x5ea270)
// are handed straight over (0x5ea453, 0x5e8100: the walking switch at
// 0x671338 is never off). With exactly that many left, the parties wait
// in the hub for a transport (0x5ea0ff). From anything else they ride.
void Economy::requestCrew(ColonyStructure &s) {
    const BuildingType *t = buildingType(s.type);
    if (!t || t->crewSlots == 0)
        return;
    int have = s.crew;
    for (const auto &c : s.coming)
        have += std::max(0, c.first);
    const int slots = s.target < 0 ? t->crewSlots : std::min(s.target, t->crewSlots);
    const int need = slots - have;
    if (need <= 0) {
        s.wanted = 0;
        return;
    }
    s.wanted = need;
    for (ColonyStructure &from : _structures) {
        if (from.progress < 1 || from.evacuating || from.pool < need || from.id == s.id)
            continue;
        const bool hub = from.type == "colony-hub";
        if (hub && _transports &&
            std::any_of(_rides.begin(), _rides.end(), [&](const Ride &r) { return r.from == from.id && !r.loaded; }))
            continue; // (busy with a transport job, +0x4c)
        from.pool -= need;
        if (hub && (from.pool > 0 || !_transports))
            s.crew += need;
        else if (_transports)
            addRides(from.id, s.id, need, false, true);
        else
            for (int k = 0; k < need; ++k)
                s.coming.push_back({1, walkSeconds(from, s) + k / kTicksPerSecond});
        s.wanted = 0;
        return;
    }
    // (No one is beamed down to it: the roster came down with the hub.)
}

void Economy::setCrewTarget(int structure, int n) {
    for (ColonyStructure &s : _structures) {
        if (s.id != structure)
            continue;
        const BuildingType *t = buildingType(s.type);
        if (!t || t->crewSlots == 0)
            return;
        s.target = std::clamp(n, 0, t->crewSlots);
        // Those over it go back to the hub's pool (with transports, riding
        // to a hub or block with room for ten).
        if (s.crew > s.target && _transports)
            if (const ColonyStructure *h = hubWithRoom()) {
                addRides(s.id, h->id, s.crew - s.target, true, false);
                s.crew = s.target;
            }
        if (ColonyStructure *h = mutableHub(); h && s.crew > s.target && !_transports) {
            h->pool += s.crew - s.target; // (Reluva's, without the transports)
            s.crew = s.target;
        } else if (s.crew > s.target) { // no hub with room: they wait in it for a ride
            s.awaiting += s.crew - s.target;
            s.crew = s.target;
        }
        if (s.progress >= 1)
            requestCrew(s);
        return;
    }
}

// The requests still waiting are tried again when a pool has taken
// people in (the game has no timer for them).
void Economy::retryCrew() {
    for (ColonyStructure &s : _structures)
        if (s.wanted > 0 && s.progress >= 1)
            requestCrew(s);
}

// People arriving for its crew. (No building's pool fills this way:
// STNW.exe only ever puts people in a hub's or a transporter pad's.)
void Economy::staff(ColonyStructure &s, std::vector<ScriptEvent> & /*out*/) {
    bool arrived = false;
    for (auto &c : s.coming)
        if ((c.second -= 1 / kTicksPerSecond) <= 0) {
            s.crew += c.first;
            arrived = true;
        }
    s.coming.erase(std::remove_if(s.coming.begin(), s.coming.end(), [](const auto &c) { return c.second <= 0; }),
                   s.coming.end());
    if (arrived)
        retryCrew();
}

void Economy::setHealth(int structure, float share) {
    for (ColonyStructure &s : _structures)
        if (s.id == structure)
            s.health = std::clamp(share, 0.0f, 1.0f);
}

float Economy::efficiency(const ColonyStructure &s) const {
    const BuildingType *t = buildingType(s.type);
    if (!t)
        return 0;
    // Health: 0-0.5 in tenths below 30 %, then 0.55-0.95 in twentieths, whole
    // from 75 %.
    const int step = std::clamp(int(s.health * 20), 0, 20);
    const float health = step >= 15 ? 1.0f : step <= 5 ? 0.1f * float(step) : 0.5f + 0.05f * float(step - 5);
    // The buffer's fill: (4 x its average + now) / (4 x capacity), whole
    // above 99 %.
    float fill = 1;
    if (t->bufferCap > 0) {
        fill = (4 * s.fill + s.stored / t->bufferCap) / 4;
        if (fill > 0.99f)
            fill = 1;
    }
    float officer = 1;
    if (t->speciality) {
        auto it = _officers.find(s.id);
        officer = it == _officers.end() ? 0 : it->second;
    }
    return 0.4f * (health + fill + officer) * crewShare(s);
}

// Vehicle production (docs/engines/newworlds/systems/economy.md#vehicle-production): each yard free takes an
// order, then each yard's job goes on.
void Economy::produce(std::vector<ScriptEvent> &out) {
    // A yard free (finished, not razed, its crew in, no job) takes the
    // waiting order of the highest priority, the oldest of it, that its
    // store can pay for, and pays for it as it starts (the game offers
    // the waiting ones as a yard frees; Reluva each tick). A worker bee
    // it can't pay for is reported, at most every 600 ms (each building
    // asks each time it thinks); an order the player gave waits silently.
    // A finished yard without its crew, with orders waiting, reports that
    // each time it thinks (STNW.exe 0x5f05b0: "Vehicle Manufacture
    // Delayed! Insufficient crew", at most every 600 ms).
    const bool waiting = std::any_of(_jobs.begin(), _jobs.end(), [](const VehicleJob &j) { return !j.yard; });
    for (const ColonyStructure &s : _structures) {
        const BuildingType *t = buildingType(s.type);
        if (s.type != "vehicle-yard" || s.progress < 1 || s.evacuating || !t ||
            std::any_of(_jobs.begin(), _jobs.end(), [&](const VehicleJob &j) { return j.yard == s.id; }))
            continue;
        if (s.crew < std::max(1, t->required)) {
            if (waiting && !_free)
                crewShortage();
            continue;
        }
        VehicleJob *take = nullptr;
        bool unpaid = false;
        for (int priority = 2; priority >= 0 && !take; --priority)
            for (VehicleJob &j : _jobs)
                if (!j.yard && j.priority == priority) {
                    if (!_free && !yardPays(j.cost)) {
                        unpaid |= j.asker != 0;
                        continue;
                    }
                    take = &j;
                    break;
                }
        if (!take) {
            if (unpaid)
                shortage(1); // vehicle manufacture delayed
            continue;
        }
        for (int m = 0; m < kMaterials && !_free; ++m)
            _stores.front().units[size_t(m)] -= int64_t(take->cost[size_t(m)]) * unitsPerMaterial(m);
        take->yard = s.id, take->work = take->total, take->rollout = -1;
    }
    std::vector<std::pair<int, int>> madeWorkers;
    std::vector<std::pair<int, int>> madeCargo; // bee, asker
    for (VehicleJob &j : _jobs) {
        ColonyStructure *s = j.yard ? structureById(j.yard) : nullptr;
        if (!s)
            continue;
        // No crew: a job not yet in work waits (the yard's "can I take a
        // job", 0x5f05b0, wants its crew); one in work goes on through the
        // efficiency test below, which its crew gone stops (0x6013a0: the
        // 006 report, nothing lost, 008 when it's crewed again); a vehicle
        // rolling out goes on without (a razed yard's last, its crew gone).
        if (s->crew < 1 && j.rollout < 0 && j.work <= 0)
            continue;
        if (j.work > 0) {
            // Running above 0.35, stopped below 0.2 (and between, as it was).
            const float eff = efficiency(*s);
            bool &running = _yardRunning.try_emplace(s->id, true).first->second;
            const bool was = running;
            running = eff > kYardStart || (running && eff >= kYardStop);
            // The yard's reports: suspended (006), back on line (008).
            if (was != running)
                out.push_back({"officer", {running ? "008" : "006"}});
            if (!running)
                continue;
            const float draw = std::min(kYardDraw, s->stored);
            s->stored -= draw;
            j.work -= double(draw * eff);
            continue;
        }
        if (j.rollout < 0) {
            j.rollout = rolloutSeconds(_side, j.type, dockOf(*s));
            // "Vehicle ready" as it's made, before it leaves the yard (as
            // the recordings of every race's vehicles have it).
            out.push_back({"officer", {"005"}});
        }
        // Its room checks (the dock-out's, 0x602d20 -> 0x601220): by
        // RELEASE before its door's leg, by DEPARTURE after it, each looked
        // at once and then every 17th tick, the vehicle waiting meanwhile.
        if (const DockPoints &d = dockOf(*s); d.known && j.roomPassed < 2) {
            const float speed = dockSpeed(j.type);
            const float across = maths::hypot(d.release[0] - d.lock[0], d.release[1] - d.lock[1]);
            const float slowLen = d.vertical ? maths::hypot(across, d.release[2] - d.lock[2]) : across;
            const int to = 2 + kSlowLeg * std::max(kShortestLeg, int(slowLen / speed));
            const int next = rollOutTicks(d, speed) - int(std::lround(j.rollout * kTicksPerSecond)) + 1;
            if (next == (j.roomPassed == 0 ? 2 : to)) {
                if (j.roomLook > 0) {
                    --j.roomLook;
                    continue;
                }
                if (!roomFree(*s, j.roomPassed == 0 ? 1 : 2, j.type, nullptr)) {
                    j.roomLook = 16;
                    continue;
                }
                ++j.roomPassed;
            }
        }
        j.rollout -= 1 / kTicksPerSecond;
        // The yard's door over the vehicle's slow LOCK to RELEASE leg out
        // (its dock-out, 0x5f0890 -> 0x5e8c50 -> 0x602d20; 0x601b80): a
        // frame open a tick, shut from 8 ticks before the leg's end.
        if (const DockPoints &d = dockOf(*s); d.known) {
            const float speed = dockSpeed(j.type);
            const int total = rollOutTicks(d, speed);
            const float across = maths::hypot(d.release[0] - d.lock[0], d.release[1] - d.lock[1]);
            const float slowLen = d.vertical ? maths::hypot(across, d.release[2] - d.lock[2]) : across;
            const int from = 2;
            const int to = from + kSlowLeg * std::max(kShortestLeg, int(slowLen / speed));
            const int at = total - int(std::lround(j.rollout * kTicksPerSecond));
            if (at >= from && at < to)
                stepDoor(s->id, to - at > 8);
        }
        if (j.rollout <= 0) {
            if (const VehicleType *v = vehicleType(j.type))
                out.push_back({"vehicle-built", {v->panel}});
            // A worker bee, with bees: the economy's own, straight to the
            // building that asked for it (docs/engines/newworlds/systems/bees.md#bees); an order's to the
            // oldest building waiting for one, else home.
            if (_beesModelled && workerBeeType(j.type)) {
                Bee b;
                b.id = _nextBee++;
                b.worker = true, b.home = false;
                std::tie(b.x, b.y) = rollOutSpot(*s); // out of the yard's dock
                _bees.push_back(b);
                madeWorkers.push_back({b.id, j.asker});
            } else if (_beesModelled && j.asker) {
                // A cargo bee made for a building's ask (a computer's
                // colony's, assignCargoBees): the economy's own, offered
                // to it out of the yard's dock.
                Bee b;
                b.id = _nextBee++;
                b.cargo = true, b.home = false;
                std::tie(b.x, b.y) = rollOutSpot(*s);
                const DockPoints &dp = dockOf(*s);
                b.z = dp.known ? dockPoint(*s, dp.departure)[2] : groundAt(b.x, b.y) + kSpotHeight;
                _bees.push_back(b);
                madeCargo.push_back({b.id, j.asker});
            } else {
                _finished.push_back({j.type, j.yard});
            }
            j.type = -1;
        }
    }
    _jobs.erase(std::remove_if(_jobs.begin(), _jobs.end(), [](const VehicleJob &j) { return j.type < 0; }),
                _jobs.end());
    for (const auto &[bee, asker] : madeWorkers)
        if (Bee *b = beeById(bee))
            bindWorker(*b, asker);
    for (const auto &[bee, asker] : madeCargo)
        if (Bee *b = beeById(bee))
            bindCargo(*b, asker);
}

bool Economy::mineTake(ColonyStructure &mine, std::array<int64_t, kOres> &into) {
    // The nearest ore within reach, ring by ring from its own block.
    for (int r = 0; r <= kMineReach; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != r)
                    continue;
                const int bx = mine.blockX + dx;
                const int by = mine.blockY + dy;
                const int kind = _map.depositKind ? _map.depositKind(bx, by) : 0;
                if (kind == 0)
                    continue;
                int &dug = _dug[{bx, by}];
                const int held = _map.depositAmount ? _map.depositAmount(bx, by) : 0;
                if (dug >= held)
                    continue;
                ++dug;
                // The cycle of takes (the game's one counter for every
                // mine, 0x60457b): the cell's own ore, then one of each
                // kind.
                const int step = (_sharedOreCycle ? (*_sharedOreCycle)++ : _oreCycle++) % kOreCycle;
                const int got = step < kOwnOre ? kind : step - (kOwnOre - 1);
                into[size_t(got - 1)] += kTonne;
                return true;
            }
    return false;
}

void Economy::tick(std::vector<ScriptEvent> &out) {
    _clock += 1 / kTicksPerSecond;
    buildTick(out);
    staffTick(out);
    powerTick(out);
    produce(out);
    mineTick(out);
    refineTick();
}

const std::array<double, 4> &Economy::sectionWork(const std::string &type) const {
    auto [it, added] = _sectionCache.try_emplace(type);
    if (added) {
        const BuildingType *t = buildingType(type);
        const double seconds = std::max(1.0, t ? t->secondsFor(_side) : 40.0);
        std::array<int, 4> tiles = _sections ? _sections(type) : std::array<int, 4>{};
        const int most = *std::max_element(tiles.begin(), tiles.end());
        for (size_t k = 0; k < 4; ++k)
            it->second[k] = most > 0 ? seconds * double(tiles[k]) / double(most) : seconds;
    }
    return it->second;
}

// Construction (docs/engines/newworlds/systems/construction.md#construction): a building's four sections
// are built a bee to each, at most four at once; a bee keeps its section
// until it's done, then takes the next with work left. So each bee at
// work advances one of the first unfinished sections. The longest
// section takes the type's build time; the others their share of it by
// their tiles. Four bees build it in that time; fewer leave sections
// waiting. (Without bees, the computer's colonies, all four go at once.)
void Economy::buildTick(std::vector<ScriptEvent> &out) {
    if (_beesModelled)
        beeTick();
    for (ColonyStructure &s : _structures) {
        if (s.progress >= 1)
            continue;
        const BuildingType *t = buildingType(s.type);
        const std::array<double, 4> &work = sectionWork(s.type);
        double total = 0;
        double done = 0;
        for (size_t k = 0; k < 4; ++k)
            total += work[k], done += s.sectionsDone[k];
        if (done <= 0 && s.progress > 0) // (begun before the sections were kept)
            for (size_t k = 0; k < 4; ++k)
                s.sectionsDone[k] = float(work[k] * s.progress);
        int bees = _beesModelled ? beesAt(s.id) : kBeesASite;
        std::array<bool, 4> open{};
        for (size_t k = 0; k < 4; ++k)
            open[k] = s.sectionsDone[k] < work[k] - 1e-4;
        for (size_t k = 0; k < 4 && bees > 0; ++k)
            if (s.sectionsDone[k] < work[k] - 1e-4) { // (kept as floats)
                s.sectionsDone[k] = float(std::min(work[k], double(s.sectionsDone[k]) + 1 / kTicksPerSecond));
                --bees;
            }
        done = 0;
        bool finished = true;
        for (size_t k = 0; k < 4; ++k) {
            done += s.sectionsDone[k];
            finished = finished && s.sectionsDone[k] >= work[k] - 1e-4;
        }
        s.progress = finished ? 1.0f : float(std::min(0.999, done / std::max(1e-9, total)));
        // The sections done this tick, in order: each one's bee leaves
        // from its last cell (leaveSite), as the map drew it there.
        std::vector<int> ended;
        for (size_t k = 0; k < 4; ++k)
            if (open[k] && s.sectionsDone[k] >= work[k] - 1e-4)
                ended.push_back(int(k));
        size_t nextEnded = 0;
        auto leave = [&](Bee &b) {
            if (nextEnded < ended.size())
                leaveSite(b, s, ended[nextEnded++]);
            else
                b.site = 0, b.working = false, b.poseHold = -1;
        };
        // A bee whose section is done, with none left for it, goes on to
        // the next site (or home) at once, as a recording of the game
        // shows them: one by one as their sections finish.
        if (_beesModelled && !finished) {
            int left = 0;
            for (size_t k = 0; k < 4; ++k)
                left += s.sectionsDone[k] < work[k] - 1e-4;
            int at = beesAt(s.id);
            for (auto b = _bees.rbegin(); b != _bees.rend() && at > left; ++b)
                if (!b->cargo && !b->worker && b->site == s.id && b->working)
                    leave(*b), --at;
            // A bee whose section is done with another left for it flies
            // over to it ("BeeHight", a recording of the game: from its last
            // cell up to its lane and down to the new section, about 20
            // ticks, building nothing meanwhile).
            for (auto b = _bees.rbegin(); b != _bees.rend() && nextEnded < ended.size(); ++b)
                if (!b->cargo && !b->worker && b->site == s.id && b->working) {
                    leaveSite(*b, s, ended[nextEnded++]);
                    b->site = s.id;
                    fly(*b, s.x + (b->spot & 1 ? kBeeSpot : -kBeeSpot), s.y + (b->spot & 2 ? kBeeSpot : -kBeeSpot));
                }
        }
        if (s.progress >= 1) {
            if (s.type == "storage-facility")
                addStore(s.id);
            // A hub made in play takes in everyone still in orbit, and
            // reports all personnel beamed down (0x5e9090).
            if (s.type == "colony-hub" && _orbit > 0) {
                s.pool += _orbit;
                _orbit = 0;
                out.push_back({"beamed-down", {std::to_string(s.id)}});
            }
            for (Bee &b : _bees)
                if (!b.cargo && !b.worker && b.site == s.id) {
                    if (b.working)
                        leave(b);
                    b.site = 0, b.working = false;
                }
            s.stored = t->bufferCap;
            // (Its clip, a hub's officer line 004 among them, MissionSim's:
            // finishedClip.)
            out.push_back({"built", {s.type}});
            requestCrew(s);
        }
    }
}

// People: those on their way arriving (and a razed building's time
// evacuating counted), the rides' waits run down, and those walking back
// from a razed building reaching the hub's pool (with no hub, the roster
// in orbit).
void Economy::staffTick(std::vector<ScriptEvent> &out) {
    for (ColonyStructure &s : _structures) {
        staff(s, out);
        s.evacTicks += s.evacuating;
    }
    collectAwaiting();
    for (Ride &r : _rides)
        r.wait = std::max(0.0, r.wait - 1 / kTicksPerSecond);
    for (auto &w : _walking)
        if ((w.second -= 1 / kTicksPerSecond) <= 0) {
            if (ColonyStructure *h = mutableHub())
                h->pool += w.first;
            else
                _orbit += w.first;
        }
    const bool arrived = std::any_of(_walking.begin(), _walking.end(), [](const auto &w) { return w.second <= 0; });
    _walking.erase(std::remove_if(_walking.begin(), _walking.end(), [](const auto &w) { return w.second <= 0; }),
                   _walking.end());
    if (arrived)
        retryCrew();
}

// Power: each built consumer asks to fill its buffer, at most its intake a
// tick; the supply (with the reserve behind it) is shared out class by
// class (docs/engines/newworlds/systems/economy.md#the-economy), each class in proportion, after the hub's
// life support; then each uses its standing demand from its buffer.
void Economy::powerTick(std::vector<ScriptEvent> &out) {
    std::array<float, 4> asked{};
    for (ColonyStructure &s : _structures)
        if (const BuildingType *t = buildingType(s.type); t && s.progress >= 1 && t->intake > 0)
            asked[size_t(powerClass(s.type))] += std::min(t->intake, t->bufferCap - s.stored + t->demand);
    const float askedAll = asked[1] + asked[2] + asked[3];
    const double produced = powerSupply();
    const double supply = lifeSupportTick(produced);
    double give = supply;
    if (askedAll > supply) {
        const double draw = std::min(_reserve, double(askedAll) - supply);
        _reserve -= draw;
        give += draw;
    } else {
        _reserve = std::min(kReserveCap, _reserve + (supply - askedAll));
    }
    // Class 1 first, then 2, then 3, each getting what's left.
    std::array<float, 4> classMet{1, 1, 1, 1};
    double left = give;
    for (size_t c = 1; c < 4; ++c)
        if (asked[c] > 0) {
            const double g = std::min(double(asked[c]), left);
            classMet[c] = float(g / asked[c]);
            left -= g;
        }
    _requested = askedAll;
    _met = askedAll > 0 ? float(std::min(1.0, give / askedAll)) : 1;
    // What the colony drew of what it made (the hub panel's consumption).
    _consumption = produced > 0 ? float(std::min(1.0, (_lifeDraw + std::min(double(askedAll), supply)) / produced)) : 0;
    for (ColonyStructure &s : _structures)
        if (const BuildingType *t = buildingType(s.type); t && s.progress >= 1 && t->intake > 0) {
            const float want = std::min(t->intake, t->bufferCap - s.stored + t->demand);
            const float got = classMet[size_t(powerClass(s.type))];
            s.stored = std::clamp(s.stored + want * got - t->demand, 0.0f, t->bufferCap);
            s.fill = (s.stored / t->bufferCap + s.fill) * 0.5f; // the game's average, kept at each refill
            s.supply = (got + s.supply) * 0.5f;                 // and of the share granted
        }
    if (_met < kPowerLow && _clock - _lastPowerWarning >= kWarnEvery) {
        out.push_back({"power-low", {}});
        _lastPowerWarning = _clock;
    }
}

// Life support, before any other building's power: everyone on the planet
// uses 16 a tick; farms add to it; the hub buys back what's used with
// power (its request divided by its efficiency), from the supply and then
// the reserve.
double Economy::lifeSupportTick(double supply) {
    _lifeUsed = kLifePerPerson * people();
    _life -= _lifeUsed;
    _lifeProduced = 0;
    float hubEff = 0;
    for (const ColonyStructure &s : _structures)
        if (s.progress >= 1) {
            if (s.type == "farm")
                _lifeProduced += kFarmLife * efficiency(s);
            else if (s.type == "colony-hub")
                hubEff = std::max(hubEff, efficiency(s));
        }
    _life = std::clamp(_life + _lifeProduced, 0.0, kLifeCap);
    _lifeMet = 1;
    _lifeDraw = 0;
    if (hubEff > 0) {
        // (What it's granted buys back as much less as its request was
        // more: the whole request fills the pool.)
        const double ask = (kLifeCap - _life) / kLifePerPower / hubEff;
        const double grant = std::min(ask, supply + _reserve);
        _lifeMet = ask > 0 ? float(grant / ask) : 1;
        _life = std::min(kLifeCap, _life + grant * kLifePerPower * hubEff);
        supply -= grant;
        if (supply < 0) {
            _reserve += supply;
            supply = 0;
        }
        _lifeDraw = float(grant);
    }
    return supply;
}

void Economy::dig(ColonyStructure &mine, std::array<int64_t, kOres> &into, std::vector<ScriptEvent> &out) {
    auto it = std::find_if(_mineCarry.begin(), _mineCarry.end(), [&](const auto &c) { return c.first == mine.id; });
    if (it == _mineCarry.end()) {
        _mineCarry.push_back({mine.id, 0});
        it = _mineCarry.end() - 1;
    }
    it->second += kMineTonnesPerSecond / kTicksPerSecond;
    while (it->second >= 1) {
        it->second -= 1;
        if (!mineTake(mine, into)) {
            mine.exhausted = true;
            const auto [a, b] = mineReportPlace(mine);
            out.push_back({"mine-exhausted", {}, a, b});
            break;
        }
    }
}

// Mining, for as long as there's a processor to take the ore: the bees
// bring it at their pace. A mine doesn't work without its crew
// (docs/engines/newworlds/systems/crew.md#crew-and-efficiency).
void Economy::mineTick(std::vector<ScriptEvent> &out) {
    const ColonyStructure *taker = _beesModelled ? nullptr : oreTaker();
    const int processor = taker ? taker->id : 0;
    for (ColonyStructure &s : _structures) {
        if (!isMineType(s.type) || s.progress < 1 || s.exhausted || crewShare(s) == 0)
            continue;
        if (_beesModelled) {
            // Into its own store, packed into pods; it stops while four
            // wait inside it for its worker bee (those set down on its
            // yard, or on their way, don't count).
            if (std::count_if(_pods.begin(), _pods.end(), [&](const Pod &p) {
                    return p.origin == s.id && p.state == Pod::kQueued;
                }) >= kPodsWaiting)
                continue;
            Depot &d = _depots[s.id];
            dig(s, d.dug, out);
            pack(s.id, d.dug, false);
        } else if (processor) {
            dig(s, _depots[processor].ore, out);
        }
    }
}

// Refining (docs/engines/newworlds/systems/economy.md#the-economy): each processor on its own, from its own
// store, with its own plants. A tick it turns to one of its 16 store slots
// (ores 1-6 in the first six) and refines up to a quarter tonne of that
// ore, one for one, into the ore's material, twice that with its finished
// plant for the material. (The game's refining step asks for no crew,
// power or efficiency: a processor refines what it holds once it stands.
// Ore only comes to one with its crew.)
void Economy::refineTick() {
    for (const ColonyStructure &s : _structures)
        if (s.type == "resource-processor" && s.progress >= 1)
            refine(s, _depots[s.id]);
}

void Economy::refine(const ColonyStructure &processor, Depot &d) {
    const int slot = d.turn++ % kRefineSlots;
    if (slot < kOres) {
        const int64_t use = std::min(kRefinePerVisit, d.ore[size_t(slot)]);
        d.ore[size_t(slot)] -= use;
        d.goods[size_t(slot)] += fittedOn(kPlants[size_t(slot)], processor.id) ? 2 * use : use;
    }
    // Every 32 of its ticks its goods go to storage: packed into pods for
    // the bees to carry, or straight there.
    if (d.turn % kShipEvery == 0) {
        if (_beesModelled) {
            pack(processor.id, d.goods, true);
        } else {
            deposit(d.goods);
            d.goods = {};
        }
    }
}

// The first processor a pod of ore would go to: standing, not being
// evacuated, with its crew (takes, less the bees).
const ColonyStructure *Economy::oreTaker() const {
    for (const ColonyStructure &s : _structures) {
        if (s.type != "resource-processor" || s.progress < 1 || s.evacuating)
            continue;
        const BuildingType *t = buildingType(s.type);
        if (t && t->crewSlots > 0 && s.crew < 1)
            continue;
        return &s;
    }
    return nullptr;
}

std::vector<ScriptEvent> Economy::advance(double seconds) {
    std::vector<ScriptEvent> out = std::move(_pendingShort);
    _pendingShort.clear();
    _tickClock += seconds * kTicksPerSecond;
    while (_tickClock >= 1) {
        _tickClock -= 1;
        tick(out);
    }
    return out;
}

// The capacity: what housing adds past 90 is banked, and refills it when
// housing is lost.
void Economy::raiseCapacity(int n) {
    _capacity += n;
    if (_capacity > kCapacityCap)
        _capBank += _capacity - kCapacityCap, _capacity = kCapacityCap;
}

CarriedCapacity Economy::debriefed() const {
    CarriedCapacity c = carried();
    c.capacity += _startHousing;
    if (c.capacity > kCapacityCap)
        c.bank += c.capacity - kCapacityCap, c.capacity = kCapacityCap;
    return c;
}

void Economy::lowerCapacity(int n) {
    _capacity -= n;
    const int refill = std::min(_capBank, std::max(0, kCapacityCap - _capacity));
    _capacity += refill, _capBank -= refill;
}

void Economy::remove(int id) {
    // Its upgrades and add-ons (the plants, wards, labs) go with it.
    // (docs/engines/newworlds/systems/construction.md#upgrades-and-add-ons: each is destroyed with its host; the
    // other buildings of its kind keep theirs.)
    {
        std::vector<int> fitted;
        for (const ColonyStructure &c : _structures)
            if (c.host == id)
                fitted.push_back(c.id);
        for (int f : fitted)
            remove(f);
    }
    // What it held goes with it: a storage facility's store (the first
    // stays the yards'), a processor's ore and goods.
    for (auto it = _stores.begin(); it != _stores.end();)
        if (it->structure == id && it != _stores.begin())
            it = _stores.erase(it);
        else
            (it->structure == id ? it->gone = true : false), ++it;
    if (const ColonyStructure *self = structure(id))
        loseBees(*self);
    _depots.erase(id);
    // Its pods waiting go with it; those bound for it look again.
    _pods.erase(std::remove_if(_pods.begin(), _pods.end(),
                               [&](const Pod &p) { return p.origin == id && p.state != Pod::kAboard; }),
                _pods.end());
    for (Pod &p : _pods)
        if (p.dest == id)
            p.dest = 0, p.book = -1;
    // A yard's job (docs/engines/newworlds/systems/economy.md#vehicle-production): what it had made goes with
    // it (deleted, so still in COLONY SIZE), nothing is paid back, and the
    // order waits again where it was in the list, the next to be taken, to
    // be paid for again; a vehicle rolling out (handed on already, in its
    // dock) is killed with it. With no yard left the orders wait. Its own
    // request for a worker bee goes (one a yard has started on goes on,
    // its bee to whoever wants one next).
    for (auto j = _jobs.begin(); j != _jobs.end();) {
        if (j->yard == id && j->rollout >= 0) {
            j = _jobs.erase(j);
            continue;
        }
        if (j->yard == id)
            j->yard = 0, j->work = j->total, ++_phantoms;
        if (j->asker == id && !j->yard) {
            j = _jobs.erase(j);
            continue;
        }
        if (j->asker == id)
            j->asker = 0;
        ++j;
    }
    _yardRunning.erase(id);
    // Its people waiting for a ride out die with it; rides to it set their
    // people down at the hub instead.
    std::vector<int> aboard;
    for (Ride &r : _rides)
        if (r.from == id && !r.loaded)
            aboard.push_back(r.id);
        else if (r.to == id)
            r.listed = false, r.toPool = true, r.to = hub() && hub()->id != id ? hub()->id : -1;
    for (int r : aboard)
        _dead += endRide(r, false);
    for (const ColonyStructure &c : _structures)
        if (c.id == id) {
            // Its people die with it (not those razing let go); those on
            // their way to it turn back to the hub's pool (those riding,
            // above).
            _dead += c.crew + c.pool + c.awaiting;
            // (Turning back, they walk as far as they've come.)
            const ColonyStructure *h = hubBut(c.id);
            for (const auto &w : c.coming)
                if (w.second < kRiding / 2)
                    _walking.push_back({std::abs(w.first), h ? std::max(0.0, walkSeconds(*h, c) - w.second) : 0.0});
            if (const BuildingType *t = buildingType(c.type))
                // (A ward takes its 5 only if it was finished.)
                if (t->upgradeOf.empty() || c.progress >= 1)
                    lowerCapacity(t->capacity);
        }
    _structures.erase(
        std::remove_if(_structures.begin(), _structures.end(), [&](const ColonyStructure &c) { return c.id == id; }),
        _structures.end());
}

std::array<float, 4> Economy::sectionShares(const ColonyStructure &s) const {
    const std::array<double, 4> &work = sectionWork(s.type);
    std::array<float, 4> out{};
    for (size_t k = 0; k < 4; ++k)
        out[k] = s.progress >= 1 ? 1.0f : work[k] > 0 ? float(std::min(1.0, s.sectionsDone[k] / work[k])) : 1.0f;
    return out;
}

void Economy::setBees(int construction, int cargo, int worker) {
    const bool first = !_beesModelled;
    _beesModelled = true;
    // 0 construction, 1 cargo, 2 worker bees (those the mission houses:
    // the economy's own from then on).
    auto kindOf = [](const Bee &b) { return b.worker ? 2 : b.cargo ? 1 : 0; };
    const ColonyStructure *h = hub();
    for (int kind = 0; kind < (first ? 3 : 2); ++kind) {
        // (Less those lost with a building that the caller hasn't taken
        // off its counts yet.)
        const int want = std::max(0, (kind == 0 ? construction : kind == 1 ? cargo : worker) - _lostBees[size_t(kind)]);
        int have = 0;
        for (const Bee &b : _bees)
            have += kindOf(b) == kind;
        for (; have < want; ++have) {
            Bee b;
            b.id = _nextBee++;
            b.cargo = kind == 1, b.worker = kind == 2;
            if (h)
                b.x = h->x, b.y = h->y, b.hub = h->id;
            _bees.push_back(b);
        }
        // Fewer (lost): those at home go first.
        for (bool atHome : {true, false})
            for (auto it = _bees.begin(); have > want && it != _bees.end();)
                if (kindOf(*it) == kind && it->home == atHome)
                    it = _bees.erase(it), --have;
                else
                    ++it;
    }
    // The buildings standing at the start get a worker bee each, free: the
    // mines, processors and storage facilities, and the yards too (the
    // game makes them the same kind of agent; docs/engines/newworlds/systems/economy.md#the-economy: the
    // recorded starting colony sizes need the mines' and processors' too).
    // It's
    // an ordinary worker bee, theirs only by their record of it, and it
    // starts docked inside its building (STNW.exe's depot task init,
    // 0x5ead00: made inside, 0x5eaf12-0x5eafb6, with a dock task).
    if (first)
        for (const ColonyStructure &s : _structures)
            if (s.progress >= 1 &&
                (isMineType(s.type) || s.type == "resource-processor" || s.type == "storage-facility" ||
                 s.type == "vehicle-yard" || s.type == "construction-yard")) {
                Bee b;
                b.id = _nextBee++;
                b.worker = true, b.home = false, b.inside = true;
                b.x = s.x, b.y = s.y, b.site = s.id;
                _bees.push_back(b);
                _depots[s.id].worker = b.id;
            }
}

std::array<int, 3> Economy::takeLostBees() {
    return std::exchange(_lostBees, {});
}

Economy::Bee *Economy::beeById(int id) {
    for (Bee &b : _bees)
        if (b.id == id && id)
            return &b;
    return nullptr;
}

std::array<float, kOres> Economy::mineStock(int structure) const {
    std::array<float, kOres> out{};
    if (auto it = _depots.find(structure); it != _depots.end())
        for (int k = 0; k < kOres; ++k)
            out[size_t(k)] = float(it->second.dug[size_t(k)]) / float(kTonne);
    return out;
}

// A store packed into pods once it holds a pod's worth: stock / size + 1
// of them, the stock shared evenly, each material too.
void Economy::pack(int structure, std::array<int64_t, kMaterials> &stock, bool refined) {
    int64_t total = 0;
    for (int64_t v : stock)
        total += v;
    if (total < podSize())
        return;
    const int64_t n = total / podSize() + 1;
    std::array<int64_t, kMaterials> left = stock;
    for (int64_t k = 0; k < n; ++k) {
        Pod p;
        p.id = _nextPod++;
        p.refined = refined, p.origin = structure;
        for (int m = 0; m < kMaterials; ++m) {
            p.load[size_t(m)] = k + 1 < n ? stock[size_t(m)] / n : left[size_t(m)];
            left[size_t(m)] -= p.load[size_t(m)];
        }
        _pods.push_back(p);
    }
    stock = {};
}

// Who takes a pod: ore a processor, goods a storage facility; built,
// crewed, with its worker bee, fewer than 17 coming.
bool Economy::takes(const ColonyStructure &s, const Pod &p) const {
    if (s.type != (p.refined ? "storage-facility" : "resource-processor") || s.progress < 1 || s.evacuating)
        return false;
    const BuildingType *t = buildingType(s.type);
    if (t && t->crewSlots > 0 && s.crew < 1)
        return false;
    auto d = _depots.find(s.id);
    if (d == _depots.end() || !d->second.worker)
        return false;
    return std::count_if(_pods.begin(), _pods.end(), [&](const Pod &o) { return o.dest == s.id; }) < kMostIncoming;
}

// A pod at its destination: its contents into the building's store.
void Economy::unload(const Pod &p) {
    if (!p.refined) {
        // (Into the processor's own store: depots_.erase took a lost one's.)
        if (const ColonyStructure *s = structure(p.dest); s && s->type == "resource-processor")
            for (int k = 0; k < kOres; ++k)
                _depots[p.dest].ore[size_t(k)] += p.load[size_t(k)];
        return;
    }
    for (Store &st : _stores)
        if (st.structure == p.dest && !st.gone) {
            for (int m = 0; m < kMaterials; ++m)
                st.units[size_t(m)] += p.load[size_t(m)];
            return;
        }
    deposit(p.load);
}

const Economy::DockPoints &Economy::dockOf(const ColonyStructure &s) const {
    auto [it, fresh] = _dockCache.try_emplace(s.type);
    if (fresh && _docks)
        it->second = _docks(s.type);
    return it->second;
}

namespace {
// A dock leg's ticks: its length over the speed, at least 10.
int leg(const std::array<float, 3> &a, const std::array<float, 3> &b, float speed, bool level) {
    const float d = level ? maths::hypot(b[0] - a[0], b[1] - a[1])
                          : maths::hypot(maths::hypot(b[0] - a[0], b[1] - a[1]), b[2] - a[2]);
    return std::max(kShortestLeg, int(d / speed));
}
} // namespace

// In: a tick's wait for its slot, ARRIVAL to CAPTURE, the lock leg (three
// times as long; at a level dock the heights don't count), then 5 ticks.
// Out: a tick, the release leg (three times), RELEASE to DEPARTURE.
std::pair<float, float> Economy::arrivalOf(const ColonyStructure &s) const {
    const DockPoints &d = dockOf(s);
    return d.known ? std::pair{s.x + d.arrival[0], s.y + d.arrival[1]} : std::pair{s.x, s.y};
}

int Economy::dockIn(const ColonyStructure &s, float speed) const {
    const DockPoints &d = dockOf(s);
    if (!d.known)
        return kDockTicks;
    return 1 + leg(d.arrival, d.capture, speed, false) + kSlowLeg * leg(d.capture, d.lock, speed, !d.vertical) +
           kLockTicks;
}

int Economy::rollOutTicks(float lockToRelease, float releaseToDeparture, float speed) {
    auto ticks = [speed](float d) { return std::max(kShortestLeg, int(d / speed)); };
    return 1 + 1 + kSlowLeg * ticks(lockToRelease) + 1 + ticks(releaseToDeparture);
}

int Economy::rollOutTicks(const DockPoints &d, float speed) {
    // (At a level dock the vehicle keeps to the ground, 50 above LOCK's
    // height, until the last leg.)
    const float across = maths::hypot(d.release[0] - d.lock[0], d.release[1] - d.lock[1]);
    const float dz = d.departure[2] - (d.vertical ? d.release[2] : d.lock[2] + 50);
    const float up = maths::hypot(maths::hypot(d.departure[0] - d.release[0], d.departure[1] - d.release[1]), dz);
    return rollOutTicks(d.vertical ? maths::hypot(across, d.release[2] - d.lock[2]) : across, up, speed);
}

std::pair<float, float> Economy::rollOutSpot(const DockPoints &d, float x, float y) {
    // (Without a dock: 0.6 of a block south, clear of the building.)
    return d.known ? std::pair{x + d.departure[0], y + d.departure[1]} : std::pair{x, y - 0.6f * kBlockSize};
}

int Economy::dockOut(const ColonyStructure &s, float speed, bool toDeparture) const {
    const DockPoints &d = dockOf(s);
    if (!d.known)
        return kDockTicks;
    return 1 + kSlowLeg * leg(d.lock, d.release, speed, !d.vertical) +
           (toDeparture ? leg(d.release, d.departure, speed, false) : 0);
}

const ColonyStructure *Economy::structure(int id) const {
    for (const ColonyStructure &s : _structures)
        if (s.id == id)
            return &s;
    return nullptr;
}

int Economy::dockBee(Bee &b, const ColonyStructure &s, float speed, bool in, int extra) {
    const int ticks = (in ? dockIn(s, speed) : dockOut(s, speed)) + extra;
    b.doorOf = 0;
    b.roomAt = {}, b.roomLook = 0;
    if (const DockPoints &d = dockOf(s); d.known) {
        const int from = in ? extra + 1 + leg(d.arrival, d.capture, speed, false) : 1;
        const int slow =
            kSlowLeg * (in ? leg(d.capture, d.lock, speed, !d.vertical) : leg(d.lock, d.release, speed, !d.vertical));
        b.doorOf = s.id, b.slowHi = ticks - from, b.slowLo = ticks - from - slow;
        // Its room checks (0x602360 / 0x602d20 -> 0x601220): in, at
        // ARRIVAL by CAPTURE; out, at LOCK by RELEASE, then at RELEASE by
        // DEPARTURE (the dock timer's counts there, from its end).
        if (in)
            b.roomAt = {ticks - extra - 1, 0}, b.roomPoint = {0, 0};
        else
            b.roomAt = {b.slowHi, b.slowLo}, b.roomPoint = {1, 2};
    }
    return dockTurn(s.id, ticks, in ? kQueueGap : 0);
}

int Economy::beeType(const Bee &b) const {
    const int k = b.worker ? 2 : b.cargo ? 1 : 0;
    static constexpr int kTypes[3][3] = {{14, 13, 12}, {46, 61, 11}, {91, 90, 92}}; // construction, cargo, worker
    return kTypes[_side == 'K' ? 1 : _side == 'R' ? 2 : 0][k];
}

bool Economy::roomFree(const ColonyStructure &s, int point, int type, const void *self) const {
    const DockPoints &d = dockOf(s);
    if (!_room || !d.known)
        return true;
    return !_room(dockPoint(s, point == 0 ? d.capture : point == 1 ? d.release : d.departure), type, self);
}

bool Economy::waitsForRoom(Bee &b) {
    const ColonyStructure *s = b.doorOf ? structure(b.doorOf) : nullptr;
    if (!s)
        return false;
    for (size_t k = 0; k < 2; ++k) {
        if (b.roomAt[k] <= 0 || b.dock != b.roomAt[k])
            continue;
        if (b.roomLook > 0) {
            --b.roomLook;
        } else if (!roomFree(*s, b.roomPoint[k], beeType(b), &b)) {
            b.roomLook = 16;
        } else {
            b.roomAt[k] = 0;
            return false;
        }
        // (Waiting: the dock held as long.)
        int &free = _dockFree[s->id];
        free = std::max(free, _beeClock + b.dock);
        return true;
    }
    return false;
}

int Economy::dockTurn(int structure, int ticks, int gap) {
    int &free = _dockFree[structure];
    // (One waiting its turn goes gap ticks after the dock frees.)
    const int start = free > _beeClock ? free + gap : _beeClock;
    free = start + ticks;
    return free - _beeClock;
}

std::pair<float, float> Economy::padPlace(const ColonyStructure &s, int slot) const {
    // The quarter block the dock's RELEASE point is in (the building's
    // middle without one), and the L round its outer corner: 256 in from
    // the edges, 992 apart; places 0-8 along one edge to the corner, 9-15
    // along the other.
    const DockPoints &d = dockOf(s);
    const float px = s.x + (d.known ? d.release[0] : 0);
    const float py = s.y + (d.known ? d.release[1] : 0);
    constexpr float kQuarter = kBlockSize / 2;
    const float bx = std::floor(px / kBlockSize) * kBlockSize;
    const float by = std::floor(py / kBlockSize) * kBlockSize;
    const bool east = px - bx >= kQuarter;
    const bool north = py - by >= kQuarter;
    const float ox = bx + (east ? kQuarter : 0);
    const float oy = by + (north ? kQuarter : 0);
    const int i = std::clamp(slot, 0, kPadPlaces - 1);
    const float along = i <= 8 ? 992.0f * float(i) : 1248.0f + 992.0f * float(i - 9);
    float x = 0;
    float y = 0;
    if (!east && !north) // the outer edges: west and south
        std::tie(x, y) = i <= 8 ? std::pair{256.0f, 8192 - along} : std::pair{1248.0f + 992.0f * float(i - 9), 256.0f};
    else if (east && !north) // south and east
        std::tie(x, y) = i <= 8 ? std::pair{along, 256.0f} : std::pair{7936.0f, 1248.0f + 992.0f * float(i - 9)};
    else if (east && north) // east and north
        std::tie(x, y) = i <= 8 ? std::pair{7936.0f, along} : std::pair{6944.0f - 992.0f * float(i - 9), 7936.0f};
    else // north and west
        std::tie(x, y) = i <= 8 ? std::pair{8192 - along, 7936.0f} : std::pair{256.0f, 6944.0f - 992.0f * float(i - 9)};
    return {ox + x, oy + y};
}

namespace {
// Whether a bee is at a spot.
bool beeAt(const Economy::Bee &b, float x, float y) {
    return maths::hypot(b.x - x, b.y - y) < 1;
}
// A building's yard: its places taken (by pods standing there or being set
// down there, or kept for one a cargo bee brings: 0x5ec9c0 takes them as
// it plans).
std::array<bool, kPadPlaces> yardUsed(const std::vector<Economy::Pod> &pods, int id) {
    std::array<bool, kPadPlaces> used{};
    for (const Economy::Pod &p : pods) {
        if (p.pad == id && p.slot >= 0)
            used[size_t(p.slot)] = true;
        if (p.dest == id && p.book >= 0)
            used[size_t(p.book)] = true;
    }
    return used;
}
// The highest free place (the game fills them from the far end), or -1.
int freePlace(const std::vector<Economy::Pod> &pods, int id) {
    const auto used = yardUsed(pods, id);
    for (int k = kPadPlaces - 1; k >= 0; --k)
        if (!used[size_t(k)])
            return k;
    return -1;
}
int freeCount(const std::vector<Economy::Pod> &pods, int id) {
    const auto used = yardUsed(pods, id);
    return int(std::count(used.begin(), used.end(), false));
}
} // namespace

Economy::Pod *Economy::podById(int id) {
    for (Pod &q : _pods)
        if (q.id == id)
            return &q;
    return nullptr;
}

void Economy::flyWorker(Bee &b, float x, float y, bool approach) {
    fly(b, x, y, approach);
}

// The pods' tick: each building's worker bee (given one, or asked of
// the yard), flying its pods out to its pad; the pods offered to whoever
// takes them; cargo bees for buildings with more than one coming,
// bringing two a trip.
void Economy::podTick() {
    assignWorkerBees();
    for (Bee &w : _bees)
        if (w.worker && w.site && !w.flight && !w.dock)
            workerBeeTick(w);
    offerPods();
    assignCargoBees();
    for (Bee &b : _bees)
        if (b.cargo && b.site && !b.flight && !b.dock)
            cargoBeeTick(b);
    // Pods aboard move with their bee (a cargo bee's hanging in their bays).
    for (const Bee &b : _bees)
        for (int id : b.pods)
            for (Pod &p : _pods)
                if (p.id == id) {
                    const auto hang = b.cargo ? podHang(_side, p.bay, b.heading) : std::array<float, 3>{};
                    p.x = b.x + hang[0], p.y = b.y + hang[1];
                }
}

// Worker bees (docs/engines/newworlds/systems/bees.md#bees): each mine, processor, storage facility and
// yard finished without one (not one being razed: the game's searches
// pass it over, docs/engines/newworlds/systems/construction.md#demolishing) asks for one, at priority 2, once; an
// idle one (on its way home first, then those docked in the hub) goes to
// the oldest request not yet started at a yard, which is then withdrawn;
// else a vehicle yard makes one for it (produce), with no thought for
// COLONY SIZE.
void Economy::assignWorkerBees() {
    for (const ColonyStructure &s : _structures) {
        if (s.progress < 1 || s.evacuating ||
            (!isMineType(s.type) && s.type != "resource-processor" && s.type != "storage-facility" &&
             s.type != "vehicle-yard" && s.type != "construction-yard"))
            continue;
        Depot &d = _depots[s.id];
        if (const Bee *w = beeById(d.worker); !w || w->site != s.id)
            d.worker = 0;
        if (std::none_of(_jobs.begin(), _jobs.end(), [&](const VehicleJob &j) { return j.id == d.request; }))
            d.request = 0;
        if (d.worker || d.request)
            continue;
        const VehicleType *v = vehicleType(workerType());
        if (!v)
            continue;
        VehicleJob j;
        j.id = d.request = _nextOrder++;
        j.type = v->type, j.priority = 2, j.asker = s.id, j.cost = v->cost;
        j.work = j.total = double(v->value) * kWorkPerValue;
        _jobs.push_back(j);
    }
    for (bool docked : {false, true})
        for (Bee &b : _bees) {
            if (!b.worker || b.site || b.home != docked || (!docked && b.dock > 0))
                continue;
            const int asker = workerWanted();
            if (!asker)
                return;
            bindWorker(b, asker);
        }
}

// The building of the oldest request for a worker bee not yet started at a
// yard that can take one now (0: none).
int Economy::workerWanted() const {
    for (const VehicleJob &j : _jobs) {
        if (!j.asker || j.yard || !workerBeeType(j.type))
            continue;
        const ColonyStructure *s = structure(j.asker);
        const auto d = _depots.find(j.asker);
        const bool has = d != _depots.end() && d->second.worker &&
                         std::any_of(_bees.begin(), _bees.end(),
                                     [&](const Bee &b) { return b.id == d->second.worker && b.site == j.asker; });
        if (s && s->progress >= 1 && !s->evacuating && d != _depots.end() && !has)
            return j.asker;
    }
    return 0;
}

int Economy::workerType() const {
    for (const VehicleType &v : vehicleTypes())
        if (v.side == _side && workerBeeType(v.type))
            return v.type;
    return 0;
}

// A worker bee handed to a building: its own (its request, if not yet
// started, withdrawn), flying to it; one that has one already, or can't
// take one, lets it go again.
void Economy::bindWorker(Bee &b, int building) {
    const ColonyStructure *s = building ? structure(building) : nullptr;
    const auto d = s ? _depots.find(building) : _depots.end();
    const Bee *has = d != _depots.end() ? beeById(d->second.worker) : nullptr;
    if (!s || s->progress < 1 || s->evacuating || d == _depots.end() || (has && has != &b && has->site == building)) {
        freeWorker(b);
        return;
    }
    if (const int request = std::exchange(d->second.request, 0))
        _jobs.erase(
            std::remove_if(_jobs.begin(), _jobs.end(), [&](const VehicleJob &j) { return j.id == request && !j.yard; }),
            _jobs.end());
    d->second.worker = b.id;
    b.site = building, b.inside = false;
    const auto [ax, ay] = arrivalOf(*s);
    flyWorker(b, ax, ay, true);
}

// A worker bee let go: to the oldest building still waiting for one (its
// request not started at a yard), else home (beeTick sends it; without a
// hub it stays where it is).
void Economy::freeWorker(Bee &b) {
    b.site = 0, b.inside = false;
    if (const int asker = workerWanted())
        bindWorker(b, asker);
}

// A worker bee's turn, not flying or docking (docs/engines/newworlds/systems/bees.md#bees): docked in its
// building, it takes in a pod set down on its yard (out of the dock, to the
// pod, a tick to take it, back and in: its contents go into the store), or
// takes one of its own out (with two places free more than are coming): out
// of the dock, to the highest free place, a tick and a 30-tick lift to set
// it down, back and in.
void Economy::workerBeeTick(Bee &w) {
    const ColonyStructure *s = structure(w.site);
    if (!s) {
        w.site = 0, w.inside = false;
        return;
    }
    const auto [ax, ay] = arrivalOf(*s); // (its dock's ARRIVAL)
    if (w.fetching) {                    // at the pod it went for
        Pod *p = podById(w.fetching);
        w.fetching = 0;
        if (p && p->state == Pod::kParked && beeAt(w, p->x, p->y)) {
            p->state = Pod::kAboard, p->inbound = true, p->pad = 0, p->slot = -1;
            w.pods = {p->id};
            w.dock = 1;
        }
        flyWorker(w, ax, ay, true);
        return;
    }
    if (!w.pods.empty()) {
        Pod *p = podById(w.pods[0]);
        if (!p) {
            w.pods.clear();
        } else if (p->inbound) {
            if (beeAt(w, ax, ay)) { // in through the dock with it
                w.dock = dockBee(w, *s, kWorkerSpeed, true);
                w.inside = true;
                w.pods.clear();
                for (auto it = _pods.begin(); it != _pods.end(); ++it)
                    if (it->id == p->id) {
                        unload(*it);
                        _pods.erase(it);
                        break;
                    }
            } else {
                flyWorker(w, ax, ay, true);
            }
        } else if (beeAt(w, p->x, p->y)) { // set down on its place
            p->state = Pod::kParked;
            p->facing = 0; // (as a cargo bee finds it: Economy::startStep)
            // Handed over to its taker as the bee moves on, its lift done
            // (STNW.exe 0x5ed570: the set-down task 0x603ec0, then the
            // hand-over 0x601030, whose step 0x6010a0 tells the origin
            // (vt+0x34) and gives the pod to its taker (vt+0x20 -> 0x5ebc00
            // -> 0x5ee250, its queue) and starts the next task at once).
            p->queuedAt = _beeClock + kWorkerSetDown;
            w.pods.clear();
            w.dock = kWorkerSetDown;
            flyWorker(w, ax, ay, true);
        }
        return;
    }
    if (!beeAt(w, ax, ay)) {
        flyWorker(w, ax, ay, true);
        return;
    }
    if (!w.inside) {
        w.dock = dockBee(w, *s, kWorkerSpeed, true);
        w.inside = true;
        return;
    }
    // A pod for it on its yard first.
    for (Pod &p : _pods)
        if (p.state == Pod::kParked && p.pad == s->id && p.dest == s->id) {
            w.inside = false;
            w.fetching = p.id;
            flyWorker(w, p.x, p.y, true);
            w.dock = dockBee(w, *s, kWorkerSpeed, false);
            return;
        }
    const int coming =
        int(std::count_if(_pods.begin(), _pods.end(), [&](const Pod &p) { return p.dest == s->id && p.pad != s->id; }));
    if (freeCount(_pods, s->id) - coming < kWorkerRoom)
        return;
    for (Pod &p : _pods)
        if (p.origin == s->id && p.state == Pod::kQueued) {
            p.state = Pod::kAboard;
            p.pad = s->id, p.slot = freePlace(_pods, s->id);
            std::tie(p.x, p.y) = padPlace(*s, p.slot);
            w.pods = {p.id};
            w.inside = false;
            flyWorker(w, p.x, p.y);
            w.dock = dockBee(w, *s, kWorkerSpeed, false);
            break;
        }
}

// The pods offered: the first building in the list that takes each.
void Economy::offerPods() {
    for (Pod &p : _pods) {
        if (p.dest && !structure(p.dest))
            p.dest = 0;
        if (!p.dest && p.state != Pod::kAboard)
            for (const ColonyStructure &s : _structures)
                if (takes(s, p)) {
                    p.dest = s.id;
                    break;
                }
    }
}

// Cargo bees asked for (STNW.exe 0x5ee250): a pod handed over joins its
// taker's queue, and with no cargo bee and no ask waiting, more than one
// there asks the colony's pool (0x5ee30f: priority 2, +0x268 set; asked
// again with any there when its cargo bee is lost, 0x5edcf7). The pool
// (0x5f0d10) offers an ask to what it holds at once; one unanswered waits
// in its list, and a cargo bee let go (0x5f1540 -> 0x5f1d50) goes to the
// oldest ask waiting. Only a computer's colony passes an unanswered ask on
// to its yards (0x5f0e1d: a human player's slot, 0x85cc58, passes on only
// a worker bee's), which make it a cargo bee (an order at the ask's
// priority, 2), withdrawn if a bee answers it first (0x5f158e -> 0x5e4f10:
// one no yard has started); the player's colony waits for one of its own
// to come free. A free cargo bee: in its hub, or on its way home or
// waiting at its point for the hub's dock (it stops there). (Reluva looks
// each tick, oldest ask first.)
void Economy::assignCargoBees() {
    std::vector<std::pair<int, int>> asks; // (asked on, building)
    for (const ColonyStructure &s : _structures) {
        auto dit = _depots.find(s.id);
        if (dit == _depots.end())
            continue;
        Depot &d = dit->second;
        if (d.cargo) {
            const Bee *c = beeById(d.cargo);
            if (!c || c->site != s.id) {
                d.cargo = 0;
                if (!c && !d.cargoAsk && queuedFor(s.id) > 0)
                    d.cargoAsk = _beeClock; // (lost: 0x5edcf7)
            }
        }
        if (!d.cargo && !d.cargoAsk && queuedFor(s.id) >= kCargoAsk)
            d.cargoAsk = _beeClock;
        if (d.cargoAsk)
            asks.push_back({d.cargoAsk, s.id});
    }
    std::stable_sort(asks.begin(), asks.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[at, id] : asks) {
        Bee *offered = nullptr;
        for (Bee &b : _bees)
            if (b.cargo && !b.site && !(b.home ? b.dock > 0 : b.docking && !b.queued)) {
                offered = &b;
                break;
            }
        if (offered) {
            bindCargo(*offered, id);
            continue;
        }
        // Unanswered as it asks: a computer's colony's yards make one.
        Bee kind;
        kind.cargo = true;
        const int type = beeType(kind);
        const VehicleType *v = vehicleType(type);
        if (at != _beeClock || !_free || !v || std::any_of(_jobs.begin(), _jobs.end(), [&](const VehicleJob &j) {
                return j.asker == id && j.type == type;
            }))
            continue;
        VehicleJob j;
        j.id = _nextOrder++;
        j.type = type, j.priority = 2, j.asker = id, j.cost = v->cost;
        j.work = j.total = double(v->value) * kWorkPerValue;
        _jobs.push_back(j);
    }
}

bool Economy::bindCargo(Bee &b, int building) {
    const ColonyStructure *s = structure(building);
    auto dit = _depots.find(building);
    if (!s || dit == _depots.end())
        return false;
    Depot &d = dit->second;
    d.cargoAsk = 0; // (0x5ebd00, taken or not)
    const int type = beeType(b);
    _jobs.erase(std::remove_if(_jobs.begin(), _jobs.end(),
                               [&](const VehicleJob &j) { return j.asker == building && j.type == type && !j.yard; }),
                _jobs.end());
    if (d.cargo || s->progress < 1 || s->evacuating || !queuedFor(building))
        return false;
    b.site = building, d.cargo = b.id, b.retries = 0;
    if (!b.home) {
        b.queued = b.docking = false, b.hub = 0;
        b.flight = b.flown = 0, b.way.clear(), b.wayT = 0, b.lane = -1;
    }
    return true;
}

std::vector<Economy::Pod *> Economy::cargoQueue(int structure) {
    std::vector<Pod *> out;
    for (Pod &p : _pods)
        if (p.dest == structure && p.state == Pod::kParked && p.pad != structure && !p.bee && p.queuedAt <= _beeClock)
            out.push_back(&p);
    // (In the order handed over: the queue's list, appended to by 0x5ee250.)
    std::stable_sort(out.begin(), out.end(), [](const Pod *a, const Pod *b) { return a->queuedAt < b->queuedAt; });
    return out;
}

int Economy::queuedFor(int structure) const {
    return int(std::count_if(_pods.begin(), _pods.end(), [&](const Pod &p) {
        return p.dest == structure && p.state == Pod::kParked && p.pad != structure && !p.bee &&
               p.queuedAt <= _beeClock;
    }));
}

void Economy::unbook(int bee) {
    for (Pod &p : _pods)
        if (p.bee == bee && p.state != Pod::kAboard)
            p.bee = 0, p.book = -1;
}

int Economy::beesAt(int site) const {
    return int(std::count_if(_bees.begin(), _bees.end(),
                             [&](const Bee &b) { return !b.cargo && !b.worker && b.site == site && b.working; }));
}

const ColonyStructure *Economy::hub() const {
    return hubBut(0);
}

// The first hub made that takes bees (docs/engines/newworlds/systems/bees.md#bees: the vehicle pool's
// garages in the order they were made, each taking a bee while its hub is
// finished, crewed and not dying or razed; no nearness, no room limit).
const ColonyStructure *Economy::hubBut(int id) const {
    for (const ColonyStructure &s : _structures)
        if (s.type == "colony-hub" && s.progress >= 1 && s.id != id && !s.evacuating && s.health > 0) {
            const BuildingType *t = buildingType(s.type);
            if (!t || s.crew >= t->required)
                return &s;
        }
    return nullptr;
}

float Economy::speedOf(const Bee &b) const {
    return b.worker ? kWorkerSpeed : b.cargo ? kCargoSpeed : kBeeSpeed;
}

namespace {
// A stop on a bee's way: where, over how many ticks from the last, and
// whether it goes on through it at the next leg's pace (else it's at rest
// there). Hidden: in the hub.
struct Stop {
    std::array<float, 3> at{};
    int ticks = 0;
    bool goOn = false;
    bool hidden = false;
};
float dist3(const std::array<float, 3> &a, const std::array<float, 3> &b) {
    return maths::hypot(maths::hypot(b[0] - a[0], b[1] - a[1]), b[2] - a[2]);
}
// A leg's average pace (0x5f7e10): its length over its ticks.
std::array<float, 3> paceOf(const std::array<float, 3> &a, const std::array<float, 3> &b, int ticks) {
    const float t = float(std::max(1, ticks));
    return {(b[0] - a[0]) / t, (b[1] - a[1]) / t, (b[2] - a[2]) / t};
}
// The legs through the stops, from `from` going at `pace`: each a curve
// from where the last left it at its speed there, to its stop at rest or
// at the next leg's average pace. Their ticks.
int chain(std::vector<Economy::BeeLeg> &way, std::array<float, 3> from, std::array<float, 3> pace,
          const std::vector<Stop> &stops) {
    int ticks = 0;
    for (size_t k = 0; k < stops.size(); ++k) {
        Economy::BeeLeg l;
        l.p0 = from, l.v0 = pace, l.p1 = stops[k].at, l.ticks = stops[k].ticks, l.hidden = stops[k].hidden;
        if (stops[k].goOn && k + 1 < stops.size())
            l.v1 = paceOf(stops[k].at, stops[k + 1].at, stops[k + 1].ticks);
        way.push_back(l);
        from = l.p1, pace = l.v1, ticks += l.ticks;
    }
    return ticks;
}
// A flight leg's ticks (0x5f7dd0): its length in three dimensions over the
// speed, ten at least.
int flightTicks(const std::array<float, 3> &a, const std::array<float, 3> &b, float speed) {
    return std::max(kShortestFlight, int(dist3(a, b) / speed));
}
// A leg's place and speed (units a tick) at s (0-1) of its ticks: the
// curve in time that matches place and speed at both ends (the mover,
// 0x5f9790).
void legAt(const Economy::BeeLeg &l, float s, std::array<float, 3> &at, std::array<float, 3> &pace) {
    // (The mover's quintic, 0x5f9790: place and speed matched at both
    // ends, no pull at either, as the transports' legs.)
    const float T = float(std::max(1, l.ticks));
    const float s2 = s * s;
    const float s3 = s2 * s;
    const float s4 = s3 * s;
    const float s5 = s4 * s;
    const float a = 1 - 10 * s3 + 15 * s4 - 6 * s5;
    const float b = s - 6 * s3 + 8 * s4 - 3 * s5;
    const float c = 10 * s3 - 15 * s4 + 6 * s5;
    const float d = -4 * s3 + 7 * s4 - 3 * s5;
    const float da = -30 * s2 + 60 * s3 - 30 * s4;
    const float db = 1 - 18 * s2 + 32 * s3 - 15 * s4;
    const float dc = 30 * s2 - 60 * s3 + 30 * s4;
    const float dd = -12 * s2 + 28 * s3 - 15 * s4;
    for (size_t k = 0; k < 3; ++k) {
        at[k] = a * l.p0[k] + b * T * l.v0[k] + c * l.p1[k] + d * T * l.v1[k];
        pace[k] = (da * l.p0[k] + dc * l.p1[k]) / T + db * l.v0[k] + dd * l.v1[k];
    }
    if (s >= 1)
        at = l.p1; // (exactly there at its end)
}
} // namespace

std::array<float, 3> Economy::dockPoint(const ColonyStructure &s, const std::array<float, 3> &p) const {
    return {s.x + p[0], s.y + p[1], groundAt(s.x, s.y) + p[2]};
}

void Economy::wayTick(Bee &b) {
    int total = 0;
    for (const BeeLeg &l : b.way)
        total += l.ticks;
    if (b.wayT >= total)
        return;
    ++b.wayT;
    int start = 0;
    for (size_t li = 0; li < b.way.size(); ++li) {
        const BeeLeg &l = b.way[li];
        if (b.wayT > start + l.ticks) {
            start += l.ticks;
            continue;
        }
        std::array<float, 3> at{};
        std::array<float, 3> pace{};
        const float t = float(std::max(1, l.ticks));
        const float s = float(b.wayT - start) / t;
        legAt(l, s, at, pace);
        b.x = at[0], b.y = at[1], b.z = at[2];
        b.hidden = l.hidden;
        // Facing its way across the ground while it moves, turning at most
        // kBeeTurn a tick (no snap round where its way doubles back, as
        // through ARRIVAL into the dock); on a climb straight up or down,
        // turning meanwhile to the way the next leg goes (eased as the
        // transports' take-off turn, 10 s^3 - 15 s^4 + 6 s^5; the exe's
        // climb looks towards its target, 0x5f7e60 -> 0x516d80).
        const bool posed = b.poseEase > 0 && b.wayT <= b.poseHold;
        auto ease = [](float u) { return u * u * u * (10 - 15 * u + 6 * u * u); };
        // (Turned to a way over the leg, eased: what's left of the turn
        // shared out over what's left of the leg.)
        auto turnTo = [&](float to) {
            const float before = ease(s - 1 / t);
            const float now = ease(s);
            if (before < 1)
                b.heading += std::remainder(to - b.heading, 2 * 3.14159265f) * (now - before) / (1 - before);
        };
        if (posed || l.face == BeeLeg::kHeld) {
            // (Its working pose held up its climb: facing as it worked; or
            // held, a cargo bee rising from a pod or a yard, 0x5f64f0.)
        } else if (l.face == BeeLeg::kTurnTo) {
            turnTo(l.faceTo); // (a cargo bee's pose at a pod or a place)
        } else if (maths::hypot(l.p1[0] - l.p0[0], l.p1[1] - l.p0[1]) < 1) {
            const BeeLeg *next = li + 1 < b.way.size() ? &b.way[li + 1] : nullptr;
            const float nx = next ? next->p1[0] - next->p0[0] : l.v1[0];
            const float ny = next ? next->p1[1] - next->p0[1] : l.v1[1];
            if (maths::hypot(nx, ny) > 1)
                turnTo(maths::atan2(ny, nx));
        } else if (maths::hypot(pace[0], pace[1]) > 1) {
            const float turn = std::remainder(maths::atan2(pace[1], pace[0]) - b.heading, 2 * 3.14159265f);
            b.heading += std::clamp(turn, -kBeeTurn, kBeeTurn);
        }
        b.heading = std::remainder(b.heading, 2 * 3.14159265f);
        if (b.poseEase > 0) {
            const float f = std::clamp(float(b.wayT - b.poseHold) / float(b.poseEase), 0.0f, 1.0f);
            b.pitch = b.workPitch * (1 - f * f * (3 - 2 * f));
            if (f >= 1)
                b.pitch = b.workPitch = 0, b.poseHold = b.poseEase = 0;
        }
        return;
    }
}

std::array<float, 3> Economy::wayPace(const Bee &b) {
    int start = 0;
    for (const BeeLeg &l : b.way) {
        if (b.wayT >= start + l.ticks) {
            start += l.ticks;
            continue;
        }
        std::array<float, 3> at{};
        std::array<float, 3> pace{};
        legAt(l, float(b.wayT - start) / float(std::max(1, l.ticks)), at, pace);
        return pace;
    }
    return {};
}

// In through a hub's level dock (the dock-in plan, 0x5ef710 -> 0x602360),
// from where it waits (twice the hub's radius out, at its lane): hovering
// there until its turn (and a tick); from more than 10000 off, to 2500
// short of ARRIVAL along the line to it (0x602642), going on; through
// ARRIVAL, going on (a recording of the game, 2026-11-21: never stopping
// there); to CAPTURE (if more than 1000 off); slowly (three times a leg's
// ticks) to LOCK, the door stepping meanwhile (dockBee's timer), then held
// there until it's home. Without dock points, out of sight its ticks.
int Economy::homeApproach(const Bee &b, const ColonyStructure &h) const {
    const DockPoints &d = dockOf(h);
    if (!d.known)
        return 0;
    const float speed = speedOf(b);
    const std::array<float, 3> here{b.x, b.y, b.z};
    const std::array<float, 3> arrival = dockPoint(h, d.arrival);
    if (dist3(here, arrival) <= kLongApproach)
        return flightTicks(here, arrival, speed);
    const float dd = dist3(here, arrival);
    std::array<float, 3> near{};
    for (size_t k = 0; k < 3; ++k)
        near[k] = arrival[k] - (arrival[k] - here[k]) / dd * kApproachShort;
    return flightTicks(here, near, speed) + flightTicks(near, arrival, speed);
}

void Economy::leaveSite(Bee &b, const ColonyStructure &s, int section) {
    b.site = 0, b.working = false;
    auto [it, fresh] = _poseCache.try_emplace(s.type);
    if (fresh && _sitePoses)
        it->second = _sitePoses(s.type);
    const SitePose &p = it->second[size_t(std::clamp(section, 0, 3))];
    b.poseHold = -1; // (setting off from a site, wherever it was drawn)
    if (!p.known)
        return;
    b.x = s.x + p.body[0], b.y = s.y + p.body[1], b.z = groundAt(s.x, s.y) + p.body[2];
    b.heading = p.heading;
    b.pitch = b.workPitch = p.pitch, b.poseHold = -1, b.poseEase = 0;
}

void Economy::admitHome(Bee &b, const ColonyStructure &h) {
    b.queued = false;
    b.dock = dockBee(b, h, speedOf(b), true, homeApproach(b, h));
    dockInWay(b, h, b.dock);
}

void Economy::dockInWay(Bee &b, const ColonyStructure &h, int ticks) {
    const float speed = speedOf(b);
    const DockPoints &d = dockOf(h);
    b.way.clear(), b.wayT = 0;
    const std::array<float, 3> here{b.x, b.y, b.z};
    if (!d.known) {
        chain(b.way, here, {}, {{here, ticks, false, true}});
        return;
    }
    const std::array<float, 3> arrival = dockPoint(h, d.arrival);
    const std::array<float, 3> capture = dockPoint(h, d.capture);
    const std::array<float, 3> lock = dockPoint(h, d.lock);
    const int captureTicks = leg(d.arrival, d.capture, speed, false);
    const int lockTicks = kSlowLeg * leg(d.capture, d.lock, speed, !d.vertical);
    const int wait = ticks - dockIn(h, speed) - homeApproach(b, h);
    std::vector<Stop> stops{{here, wait + 1, false}};
    if (const float dd = dist3(here, arrival); dd > kLongApproach) {
        std::array<float, 3> near{};
        for (size_t k = 0; k < 3; ++k)
            near[k] = arrival[k] - (arrival[k] - here[k]) / dd * kApproachShort;
        stops.push_back({near, flightTicks(here, near, speed), true});
        stops.push_back({arrival, flightTicks(near, arrival, speed), true});
    } else {
        stops.push_back({arrival, flightTicks(here, arrival, speed), true});
    }
    if (dist3(arrival, capture) > kViaCapture)
        stops.push_back({capture, captureTicks, true});
    else
        stops.push_back({arrival, captureTicks, false}); // (its time over ARRIVAL)
    stops.push_back({lock, lockTicks, false});
    stops.push_back({lock, kLockTicks, false});
    chain(b.way, here, {}, stops);
}

// A flight. A worker bee hops straight and low, out of its hub's dock
// first if it's in one. A construction or cargo bee flies in three
// dimensions, each leg a curve matching place and speed at its ends
// (0x5f9790), its ticks its length over the speed, ten at least:
//  - out of the hub (the dock-out, 0x5ef910 -> 0x602d20) in its turn: at
//    rest at LOCK a tick, slowly to RELEASE (three times a leg's ticks, at
//    rest at both ends, the door stepping: dockBee), and on up to
//    DEPARTURE;
//  - to a site (0x5f3170): straight up (or down) to its lane's height from
//    where it is (0x5f6b50), then one leg there (0x5f65e0), ending at rest
//    at the spot (a cargo bee's trips are planTrip's);
//  - home (0x5ef710 -> 0x602360): straight up to its lane if it's below it
//    and 3000 or more off ARRIVAL; level at its lane to twice the hub's
//    radius from its middle, on its side, at rest (a recording of the game,
//    2026-11-21: 7800 out from the Federation hub, where it waits while the
//    dock is busy); then in through the dock (dockInWay).
// Out of a hub's dock the climb ends at rest, the next leg setting off from
// it (the hub recording: the bee held still over its climb, then away);
// from a site it goes on into the next leg (fly, "BeeHight"). (Both are
// the same code in the game, the site trip's climb from rest, 0x5f3170 ->
// 0x5f6b50 mode 0: a quintic ending at the next leg's average pace, which
// would swing the bee back by up to 0.196 x its ticks x that pace; neither
// recording shows that, so the split is the recordings'.)
// Each leg goes on at the next one's average pace where it doesn't stop.
// Its dock timer and flight count the legs' ticks, so it's at its spot as
// the flight ends.
void Economy::fly(Bee &b, float x, float y, bool approach, const ColonyStructure *home) {
    const ColonyStructure *h = b.home ? structure(b.hub) : nullptr;
    if (b.home && !h)
        h = hub();
    if (b.worker) {
        if (h)
            b.x = h->x, b.y = h->y; // out of the hub
        b.home = false, b.working = false, b.docking = false, b.hub = 0;
        b.fromX = b.x, b.fromY = b.y, b.toX = x, b.toY = y;
        b.flown = 0;
        b.onward = false;
        const float d = maths::hypot(x - b.x, y - b.y);
        if (approach && d > kLongApproach) {
            b.onward = true, b.endX = x, b.endY = y;
            b.toX = x - (x - b.x) / d * kApproachShort, b.toY = y - (y - b.y) / d * kApproachShort;
        }
        b.flight = std::max(kShortestFlight, int(maths::hypot(b.toX - b.x, b.toY - b.y) / speedOf(b)));
        if (x != b.x || y != b.y)
            b.heading = maths::atan2(y - b.y, x - b.x);
        // Out through the hub's dock first, in its turn.
        if (h)
            b.dock = dockBee(b, *h, kWorkerSpeed, false);
        return;
    }
    const float speed = speedOf(b);
    // Where it sets off from, at what pace: on from where it is (its pace
    // kept, turned aside in flight); out of the hub through its dock; or,
    // turned aside while still coming out of the dock, on from its end.
    std::array<float, 3> from{b.x, b.y, b.z};
    std::array<float, 3> pace{};
    std::vector<Stop> stops;
    if (h) {
        b.way.clear(), b.wayT = 0;
        b.dock = dockBee(b, *h, speed, false);
        const DockPoints &d = dockOf(*h);
        if (d.known) {
            const std::array<float, 3> lock = dockPoint(*h, d.lock);
            const std::array<float, 3> release = dockPoint(*h, d.release);
            const int wait = b.dock - dockOut(*h, speed);
            chain(b.way, lock, {},
                  {{lock, wait, false, true},
                   {lock, 1, false},
                   {release, kSlowLeg * leg(d.lock, d.release, speed, !d.vertical), false}});
            from = release;
            stops.push_back({dockPoint(*h, d.departure), leg(d.release, d.departure, speed, false), true});
        } else {
            from = {h->x, h->y, groundAt(h->x, h->y)};
            chain(b.way, from, {}, {{from, b.dock, false, true}});
        }
        b.x = b.way.front().p0[0], b.y = b.way.front().p0[1], b.z = b.way.front().p0[2];
        b.hidden = true;
    } else if (b.dock > 0) {
        // (Its legs through the dock kept, those after dropped.)
        int end = 0;
        size_t keep = 0;
        while (keep < b.way.size() && end < b.wayT + b.dock)
            end += b.way[keep++].ticks;
        if (end == b.wayT + b.dock && keep > 0) {
            b.way.resize(keep);
            from = b.way.back().p1, pace = b.way.back().v1;
        } else {
            b.way.clear(), b.wayT = 0;
            chain(b.way, from, {}, {{from, b.dock, false, b.hidden}});
        }
    } else {
        pace = b.flight > 0 ? wayPace(b) : std::array<float, 3>{};
        b.way.clear(), b.wayT = 0;
    }
    b.home = false, b.working = false, b.docking = false, b.hub = 0;
    b.onward = false;
    b.flown = 0;
    b.toX = x, b.toY = y;
    // Its height lane, the side's with the transports' (0x5f3274 ->
    // 0x5f4090): kept if held.
    if (b.lane < 0)
        b.lane = takeLane();
    const float lane = kLaneBase + kLaneStep * float(b.lane);
    const size_t dockLegs = stops.size(); // (the way up to DEPARTURE counts in its dock timer)
    std::array<float, 3> at = stops.empty() ? from : stops.back().at;
    const std::array<float, 3> to =
        home ? dockPoint(*home, dockOf(*home).known ? dockOf(*home).arrival : std::array<float, 3>{})
             : std::array<float, 3>{x, y, groundAt(x, y) + kSpotHeight};
    // (Setting off from a site: let go at its last cell, not out of a dock.)
    const bool fromSite = !h && b.poseHold < 0;
    size_t climb = SIZE_MAX;
    if (home ? at[2] < lane && dist3(at, to) >= kClimbHome : std::abs(at[2] - lane) > 0.5f) {
        const std::array<float, 3> up{at[0], at[1], lane};
        climb = stops.size();
        stops.push_back({up, flightTicks(at, up, speed), false});
        at = up;
    }
    // Home: where it waits for the dock, twice the hub's radius out from
    // its middle on its side, at its lane.
    std::array<float, 3> wait = to;
    if (home) {
        const float r = 2 * (dockOf(*home).radius > 0 ? dockOf(*home).radius : 4000.0f);
        const float dx = at[0] - home->x;
        const float dy = at[1] - home->y;
        const float dl = maths::hypot(dx, dy);
        wait = dl > 1 ? std::array<float, 3>{home->x + dx / dl * r, home->y + dy / dl * r, lane}
                      : std::array<float, 3>{home->x + r, home->y, lane};
    }
    b.endX = home ? wait[0] : -1e9f, b.endY = home ? wait[1] : -1e9f;
    if (home) {
        stops.push_back({wait, flightTicks(at, wait, speed), false});
    } else if (approach && dist3(at, to) > kLongApproach) {
        const float d = dist3(at, to);
        std::array<float, 3> near{};
        for (size_t k = 0; k < 3; ++k)
            near[k] = to[k] - (to[k] - at[k]) / d * kApproachShort;
        stops.push_back({near, flightTicks(at, near, speed), true});
        at = near;
    }
    if (!home)
        stops.push_back({to, flightTicks(at, to, speed), false});
    // From a site, the climb goes on into the next leg at its pace, its top
    // carried ahead of straight up by half that pace's level part over the
    // climb's ticks, so it never sways back ("BeeHight": still a tick or
    // two, up in about 10 ticks drifting ~1200, a third of the way, towards
    // the next spot, moving on level over the top). Out of a hub's dock it
    // ends at rest (the hub recording: held still over its climb, then
    // away).
    const bool carried = fromSite && climb != SIZE_MAX && climb + 1 < stops.size();
    if (carried) {
        Stop &c = stops[climb];
        const Stop &n = stops[climb + 1];
        // (Half the carried pace over the climb's ticks, that pace the rest
        // of the way's over the next leg's: so a third of the way across
        // for two 10-tick legs, as the recording's 24 of 75 pixels.)
        const float T = float(c.ticks);
        const float N = float(std::max(1, n.ticks));
        const float share = 0.5f * T / (N + 0.5f * T);
        c.at[0] += share * (n.at[0] - c.at[0]);
        c.at[1] += share * (n.at[1] - c.at[1]);
        c.goOn = true;
    }
    const size_t firstLeg = b.way.size();
    chain(b.way, from, pace, stops);
    // (Over the top level: only the next leg's level pace carried on, none
    // up or down; "BeeHight" shows it still rising slower to a stop at its
    // height while it moves on.)
    if (carried && firstLeg + climb + 1 < b.way.size())
        b.way[firstLeg + climb].v1[2] = 0, b.way[firstLeg + climb + 1].v0[2] = 0;
    b.flight = 0;
    for (size_t k = dockLegs; k < stops.size(); ++k)
        b.flight += stops[k].ticks;
    // Its pose: let go at its last cell, its working pose held a tick and
    // eased level over the next kLevelOff ticks of its rise ("BeeHight": a
    // bee off to another section flies level within about 3 ticks; the
    // slow nose-down rise in "Bee Items 2-3" was a move within the
    // building, not this climb); turned aside while still pitched, eased
    // level from where it is over 10 ticks.
    if (b.poseHold < 0 || b.pitch != 0) {
        b.workPitch = b.pitch;
        b.poseHold = fromSite ? 1 : 0;
        b.poseEase = fromSite ? kLevelOff : kShortestLeg;
    }
    if (dockLegs == 0)
        b.hidden = b.hidden && b.dock > 0;
}

namespace {
// A cargo bee's rig (Reluva's, from the models the game draws): each bay's
// LOCK and CAPTURE points on the bee (the bays are 0x5bd910's slots, on
// the points BAY_n_LOCK and BAY_n_CAPTURE, 0x5be4e0; fcarb's model description
// cargobee has two, rwbc's romcargobee one), its race's pod's pickup point
// (crate's and rc's "pickup", the pod's 0x5beb50), and how far each model
// reaches below its origin (the model component's +0x18, 0x5d64e0, which
// the mover's mode 0 adds to a point over the ground, 0x5f6579). The
// Klingons' cargo bee and pod have no model description (types 61 and 60 none in
// the type table 0x65b51c), so no named point: taken at their origins.
struct CargoRig {
    std::array<std::array<float, 3>, 2> lock{};
    std::array<std::array<float, 3>, 2> capture{};
    std::array<float, 3> pickup{};
    float beeDepth = 0;
    float podDepth = 0;
};
const CargoRig &cargoRig(char side) {
    static const CargoRig kFed{{{{-1.66177f, -56.1645f, 84.0798f}, {-1.66177f, 203.594f, 84.0798f}}},
                               {{{-1.66177f, -56.1645f, -220.666f}, {-1.66177f, 203.594f, -220.666f}}},
                               {-0.122375f, -129.821f, 170.207f},
                               65.4572f,
                               80.7911f};
    static const CargoRig kRom{{{{-0.328039f, 207.331f, 27.9409f}, {}}},
                               {{{-0.328039f, 207.341f, -102.89f}, {}}},
                               {0.00091f, -153.815f, 90.1192f},
                               88.5696f,
                               89.2085f};
    static const CargoRig kKln{{}, {}, {}, 88.8256f, 87.8107f}; // (kwb, kwbc: the models drawn)
    return side == 'K' ? kKln : side == 'R' ? kRom : kFed;
}
// A model's point a - b, the model facing so, in the world (models face
// along -y, their x to the left: WorldView's units).
std::array<float, 3> turned(const std::array<float, 3> &a, const std::array<float, 3> &b, float heading) {
    const float x = a[0] - b[0];
    const float y = a[1] - b[1];
    const float c = maths::cos(heading);
    const float s = maths::sin(heading);
    return {-x * s - y * c, x * c - y * s, a[2] - b[2]};
}
// The way a cargo bee faces where it sets a pod down: square to the world
// (the set-down's pose, 0x60404d: forward (1, 0, 0), up (0, 0, 1)), its
// model drawn a half turn from that as every actor's (0x5d7060: Rz(heading
// + pi)): its body (the model's -y) to the west. A recording of the game
// (2026-12-03 "WorkBee2", 42-45 s, the camera's compass at 340: the bee
// rising off its two pods by the processor: its body a quarter turn
// anticlockwise from the way the processor's ramp points, so west, the
// ramp north as Reluva stands its buildings).
// Taking one up it turns to the pod's pose instead (its bay on the pod's
// pickup point): the pod's facing (Pod::facing), which for a pod a worker
// bee set down on its yard is the other way, east (the same recording,
// 26-27 s at the mine's yard, the same compass: the bee's body the other
// way round).
constexpr float kSetDownHeading = 3.14159265f;
} // namespace

std::array<float, 3> Economy::podHang(char side, int bay, float heading) {
    const CargoRig &r = cargoRig(side);
    return turned(r.lock[size_t(std::clamp(bay, 0, 1))], r.pickup, heading);
}

// A cargo bee's turn, not flying or waiting (STNW.exe's building's cargo
// trips, 0x5ec9c0 and the task it gives its bee): out of its hub first; a
// step of its trip done, the next; with none, a trip planned (or a wait).
void Economy::cargoBeeTick(Bee &b) {
    const ColonyStructure *s = structure(b.site);
    if (!s) {
        releaseBee(b, 0);
        return;
    }
    if (b.home) {
        leaveHub(b);
        return;
    }
    if (b.stepping)
        endStep(b, *s);
    while (b.site == s->id) {
        if (b.trip.empty() && !planTrip(b, *s))
            return;
        if (startStep(b, *s))
            return;
    }
}

// A trip (STNW.exe 0x5ec9c0), planned where the bee is when its yard has
// a place free for each bay (+0x90's 80; Reluva's 16) and as many pods wait
// for it, else it waits there (0x5f7950: 16 ticks, then the plan again),
// going with what there is after 64 waits short of pods (+0x260); none
// waiting, it's let go (0x5ebfa0, at a trip's end: it goes home). The
// first waiting pod, and for each other bay the next waiting within 11585
// of it, each given the highest place free on the yard (kept from now);
// then:
//  - straight to its lane over the pods' middle (0x5f65e0), at rest;
//  - for each pod: room looked for round it if it's more than 1024 from
//    the last (0x601190), taken up (0x601a40 -> 0x603b30) and straight up
//    to the lane over the middle again in 50 ticks (0x5f64f0);
//  - straight to its lane over the places' middle, at rest;
//  - for each place: room looked for so, the pod set down (0x603ec0 ->
//    0x603f00) and let go (0x6018d0);
//  - up to its lane over the places' middle in 50 ticks;
//  - its lane given back (0x603aa0) and the next trip planned, or it's let
//    go with none waiting (0x5ebfa0).
bool Economy::planTrip(Bee &b, const ColonyStructure &s) {
    std::vector<Pod *> queue = cargoQueue(s.id);
    if (queue.empty()) {
        b.site = 0, b.retries = 0;
        _depots[s.id].cargo = 0;
        return false;
    }
    const int bays = cargoBays();
    if (freeCount(_pods, s.id) < bays || (int(queue.size()) < bays && b.retries++ < kCargoWaits)) {
        b.dock = kCargoWait;
        return false;
    }
    b.retries = 0;
    const CargoRig &rig = cargoRig(_side);
    auto standing = [&](const Pod &p) { return std::array<float, 3>{p.x, p.y, groundAt(p.x, p.y) + rig.podDepth}; };
    std::vector<Pod *> taken{queue[0]};
    for (Pod *q : queue)
        if (int(taken.size()) < bays && q != taken[0] && dist3(standing(*q), standing(*taken[0])) <= kCargoNear)
            taken.push_back(q);
    if (b.lane < 0)
        b.lane = takeLane();
    const float lane = kLaneBase + kLaneStep * float(b.lane);
    std::array<float, 3> over{0, 0, lane};
    std::array<float, 3> overPlaces{0, 0, lane};
    std::vector<std::array<float, 3>> places;
    for (size_t k = 0; k < taken.size(); ++k) {
        Pod &p = *taken[k];
        const int place = freePlace(_pods, s.id);
        p.bee = b.id, p.bay = int(k), p.book = place;
        const auto [px, py] = padPlace(s, place);
        places.push_back({px, py, groundAt(px, py) + rig.podDepth});
        over[0] += p.x / float(taken.size()), over[1] += p.y / float(taken.size());
        overPlaces[0] += px / float(taken.size()), overPlaces[1] += py / float(taken.size());
    }
    b.trip.clear();
    b.trip.push_back({CargoStep::kTo, 0, 0, over});
    std::array<float, 3> last = over;
    for (size_t k = 0; k < taken.size(); ++k) {
        const std::array<float, 3> at = standing(*taken[k]);
        if (dist3(last, at) > kRoomFrom)
            b.trip.push_back({CargoStep::kRoom, taken[k]->id, int(k), at});
        b.trip.push_back({CargoStep::kPickUp, taken[k]->id, int(k), at});
        b.trip.push_back({CargoStep::kRise, 0, 0, over});
        last = at;
    }
    b.trip.push_back({CargoStep::kTo, 0, 0, overPlaces});
    last = overPlaces;
    for (size_t k = 0; k < taken.size(); ++k) {
        if (dist3(last, places[k]) > kRoomFrom)
            b.trip.push_back({CargoStep::kRoom, taken[k]->id, int(k), places[k]});
        b.trip.push_back({CargoStep::kSetDown, taken[k]->id, int(k), places[k]});
        b.trip.push_back({CargoStep::kLetGo, taken[k]->id, int(k), places[k]});
        last = places[k];
    }
    b.trip.push_back({CargoStep::kRise, 0, 0, overPlaces});
    b.trip.push_back({CargoStep::kEnd, 0, 0, {}});
    return true;
}

// A step under way: its legs laid (true), or, with none to fly, done at
// once (false), or a room check held (true: it waits where it is, looking
// again in 17 ticks, 0x601220's count of 16).
//  - taken up (0x603b30): from more than 10000 off, straight to 2500 short
//    of its pose (0x603c9b), going on; to its bay's CAPTURE pose over the
//    pod (0x5bdf70; 0x5f6b50 mode 1), going on at the pace of the next leg;
//    the pod caught (0x601870) and down to its LOCK pose (0x5bde20), at
//    rest; a tick's clunk (0x6046c0); the pod aboard from then (0x5bdba0);
//  - set down (0x603f00): to 500 over the ground (its bottom; mode 0,
//    0x5f6579) where the pod hangs over its place, its ticks those to the
//    spot itself as the plan measures it (the yard's place at 0, the
//    ground not yet added: 0x604194), going on; down to where the pod's
//    bottom meets the ground (or the bee's, if lower: 0x6040a5), at rest
//    (10 ticks at least); a tick's clunk; the pod standing from then
//    (0x5bdbc0);
//  - let go (0x6018d0): up to its bay's CAPTURE pose over the pod in 30
//    ticks, and a tick (0x5bdd50).
// It turns to its pose at a pod (the pod's facing) or a place
// (kSetDownHeading) over those legs;
// along its way on the straight legs; held on the climbs.
bool Economy::startStep(Bee &b, const ColonyStructure &s) {
    const CargoStep step = b.trip.front();
    const CargoRig &rig = cargoRig(_side);
    const float speed = speedOf(b);
    const std::array<float, 3> here{b.x, b.y, b.z};
    b.way.clear(), b.wayT = 0, b.flown = 0;
    float pose = kSetDownHeading;
    auto addLeg = [&](const std::array<float, 3> &to, int ticks, std::array<float, 3> endPace, int face) {
        BeeLeg l;
        l.p0 = b.way.empty() ? here : b.way.back().p1;
        l.v0 = b.way.empty() ? std::array<float, 3>{} : b.way.back().v1;
        l.p1 = to, l.v1 = endPace, l.ticks = ticks, l.face = face, l.faceTo = pose;
        b.way.push_back(l);
    };
    auto add = [](const std::array<float, 3> &a, const std::array<float, 3> &d) {
        return std::array<float, 3>{a[0] + d[0], a[1] + d[1], a[2] + d[2]};
    };
    Pod *p = step.pod ? podById(step.pod) : nullptr;
    switch (step.kind) {
    case CargoStep::kEnd: {
        b.trip.erase(b.trip.begin());
        b.lane = -1;
        if (!queuedFor(s.id))
            b.site = 0, b.retries = 0, _depots[s.id].cargo = 0;
        return false;
    }
    case CargoStep::kRoom:
        if (_room && _room(step.at, beeType(b), &b)) {
            b.dock = kCargoWait;
            return true;
        }
        b.trip.erase(b.trip.begin());
        return false;
    case CargoStep::kTo:
        addLeg(step.at, flightTicks(here, step.at, speed), {}, BeeLeg::kAlong);
        break;
    case CargoStep::kRise:
        addLeg(step.at, kCargoRise, {}, BeeLeg::kHeld);
        break;
    case CargoStep::kPickUp: {
        if (!p || p->bee != b.id || p->state != Pod::kParked) {
            b.trip.erase(b.trip.begin());
            return false;
        }
        pose = p->facing;
        const std::array<float, 3> pod{p->x, p->y, groundAt(p->x, p->y) + rig.podDepth};
        const std::array<float, 3> capture = add(pod, turned(rig.pickup, rig.capture[size_t(step.bay)], pose));
        const std::array<float, 3> lock = add(pod, turned(rig.pickup, rig.lock[size_t(step.bay)], pose));
        const int down = flightTicks(capture, lock, speed);
        if (const float d = dist3(here, capture); d > kLongApproach) {
            std::array<float, 3> near{};
            for (size_t k = 0; k < 3; ++k)
                near[k] = capture[k] + (here[k] - capture[k]) / d * kApproachShort;
            addLeg(near, flightTicks(here, near, speed), paceOf(near, capture, flightTicks(near, capture, speed)),
                   BeeLeg::kAlong);
            addLeg(capture, flightTicks(near, capture, speed), paceOf(capture, lock, down), BeeLeg::kTurnTo);
        } else {
            addLeg(capture, flightTicks(here, capture, speed), paceOf(capture, lock, down), BeeLeg::kTurnTo);
        }
        addLeg(lock, down + 1, {}, BeeLeg::kTurnTo); // (and the catch's tick)
        addLeg(lock, 1, {}, BeeLeg::kHeld);          // (the clunk)
        break;
    }
    case CargoStep::kSetDown: {
        if (!p || p->bee != b.id || p->state != Pod::kAboard) {
            b.trip.erase(b.trip.begin());
            return false;
        }
        const std::array<float, 3> &lockAt = rig.lock[size_t(step.bay)];
        const std::array<float, 3> off = turned(rig.pickup, lockAt, pose);
        const float x = step.at[0] + off[0];
        const float y = step.at[1] + off[1];
        // (The bee's bottom over the pod's, else on the ground.)
        const float raise = std::max(0.0f, -rig.beeDepth - (lockAt[2] - rig.pickup[2] - rig.podDepth));
        const float ground = groundAt(x, y) + rig.beeDepth;
        const std::array<float, 3> high{x, y, ground + kSetDownHigh};
        const std::array<float, 3> spot{x, y, ground + raise};
        const int out = flightTicks(here, {x, y, raise}, speed);
        const int down = flightTicks({x, y, kSetDownHigh}, {x, y, raise}, speed);
        addLeg(high, out, paceOf(high, spot, down), BeeLeg::kTurnTo);
        addLeg(spot, down, {}, BeeLeg::kTurnTo);
        addLeg(spot, 1, {}, BeeLeg::kHeld); // (the clunk)
        break;
    }
    case CargoStep::kLetGo: {
        const std::array<float, 3> capture = add(step.at, turned(rig.pickup, rig.capture[size_t(step.bay)], pose));
        addLeg(capture, kLetGoRise, {}, BeeLeg::kTurnTo);
        addLeg(capture, 1, {}, BeeLeg::kHeld);
        break;
    }
    default:
        b.trip.erase(b.trip.begin());
        return false;
    }
    b.flight = 0;
    for (const BeeLeg &l : b.way)
        b.flight += l.ticks;
    b.stepping = true;
    return true;
}

// A step's legs flown: a pod taken up is aboard (hanging in its bay); one
// set down stands on its place on the yard, for the building's worker bee.
void Economy::endStep(Bee &b, const ColonyStructure &s) {
    b.stepping = false;
    if (b.trip.empty())
        return;
    const CargoStep step = b.trip.front();
    b.trip.erase(b.trip.begin());
    Pod *p = step.pod ? podById(step.pod) : nullptr;
    if (!p || p->bee != b.id)
        return;
    if (step.kind == CargoStep::kPickUp && p->state == Pod::kParked) {
        p->state = Pod::kAboard, p->pad = 0, p->slot = -1, p->bay = step.bay;
        b.pods.push_back(p->id);
    } else if (step.kind == CargoStep::kSetDown && p->state == Pod::kAboard) {
        p->state = Pod::kParked, p->x = step.at[0], p->y = step.at[1], p->facing = kSetDownHeading;
        p->pad = s.id, p->slot = p->book, p->book = -1, p->bee = 0;
        b.pods.erase(std::remove(b.pods.begin(), b.pods.end(), p->id), b.pods.end());
    }
}

// Out of its hub through the dock in its turn (the dock-out, 0x5ef910 ->
// 0x602d20, as fly's): out of sight while it waits, at rest at LOCK a tick,
// slowly to RELEASE, on to DEPARTURE, at rest there.
void Economy::leaveHub(Bee &b) {
    const ColonyStructure *h = structure(b.hub);
    if (!h)
        h = hub();
    b.home = b.docking = b.queued = b.working = false, b.hub = 0;
    b.way.clear(), b.wayT = 0;
    if (!h) {
        b.hidden = false;
        return;
    }
    const float speed = speedOf(b);
    b.dock = dockBee(b, *h, speed, false);
    if (const DockPoints &d = dockOf(*h); d.known) {
        const std::array<float, 3> lock = dockPoint(*h, d.lock);
        const std::array<float, 3> release = dockPoint(*h, d.release);
        chain(b.way, lock, {},
              {{lock, b.dock - dockOut(*h, speed), false, true},
               {lock, 1, false},
               {release, kSlowLeg * leg(d.lock, d.release, speed, !d.vertical), false},
               {dockPoint(*h, d.departure), leg(d.release, d.departure, speed, false), false}});
    } else {
        const std::array<float, 3> at{h->x, h->y, groundAt(h->x, h->y)};
        chain(b.way, at, {}, {{at, b.dock, false, true}});
    }
    b.x = b.way.front().p0[0], b.y = b.way.front().p0[1], b.z = b.way.front().p0[2];
    b.hidden = true;
}

// A tick of the bees: flights on, then each idle one given work: a site
// short of bees, a mine without a cargo bee, or home.
void Economy::beeTick() {
    const ColonyStructure *h = hub();
    ++_beeClock;
    for (Bee &b : _bees) {
        if (b.home) {
            if (b.dock > 0)
                --b.dock; // (a cargo bee waiting in the hub for its pods)
            continue;
        }
        if (b.dock > 0) {
            // (At a room check with someone in its box: it waits where it
            // is, 0x601220.)
            if (b.doorOf && waitsForRoom(b))
                continue;
            if (!b.worker)
                wayTick(b); // (through a dock, or waiting its turn)
            // (Over its slow leg, the building's door: opening, then shut
            // from 8 ticks before the leg's end.)
            if (b.doorOf && b.dock <= b.slowHi && b.dock > b.slowLo)
                stepDoor(b.doorOf, b.dock - b.slowLo > 8);
            if (b.dock == 1)
                b.doorOf = 0, b.roomAt = {};
            if (--b.dock == 0 && b.docking)
                b.home = true, b.docking = false; // in through the hub's dock
            continue;
        }
        if (b.docking)
            continue;
        if (b.flight == 0)
            continue;
        if (b.worker) {
            // Speeding up and slowing down along the way (the game's curve).
            const float f = float(++b.flown) / float(b.flight);
            const float e = f * f * (3 - 2 * f);
            b.x = b.fromX + (b.toX - b.fromX) * e, b.y = b.fromY + (b.toY - b.fromY) * e;
        } else {
            wayTick(b);
            ++b.flown;
        }
        if (b.flown < b.flight)
            continue;
        b.flight = 0;
        if (b.cargo && !b.trip.empty())
            continue;   // (a step of its trip flown: cargoBeeTick goes on)
        if (b.onward) { // a worker bee's long approach's last 2500
            b.onward = false;
            b.fromX = b.x, b.fromY = b.y, b.toX = b.endX, b.toY = b.endY, b.flown = 0;
            b.flight = std::max(kShortestFlight, int(maths::hypot(b.toX - b.x, b.toY - b.y) / speedOf(b)));
            continue;
        }
        const int lane = b.lane;
        b.lane = -1; // (its flight done: its lane given back, 0x603aa0)
        // Home: in through the hub's dock, in its turn. A worker bee takes
        // the dock's next turn at once; a construction or cargo bee waits
        // at its point in the hub's queue (admitHome), going straight in
        // if the dock is free and no other waits.
        auto dockHome = [&] {
            b.docking = true, b.hub = h->id;
            if (b.worker) {
                b.dock = dockBee(b, *h, kWorkerSpeed, true);
                return;
            }
            b.queued = true, b.queueLane = lane;
            b.way.clear(), b.wayT = 0;
            bool others = false;
            for (const Bee &o : _bees)
                others = others || (&o != &b && o.queued && o.hub == h->id);
            if (!others && dockFreeAt(h->id) <= _beeClock)
                admitHome(b, *h);
        };
        // (Home where it waits for the dock, a worker bee at ARRIVAL.)
        const auto [hx, hy] = !h ? std::pair{0.0f, 0.0f} : b.worker ? arrivalOf(*h) : std::pair{b.endX, b.endY};
        if (b.cargo || b.worker) {
            if (!b.site && h && maths::hypot(b.x - hx, b.y - hy) < 1)
                dockHome();
        } else if (b.site) {
            b.working = true;
        } else if (h && maths::hypot(b.x - hx, b.y - hy) < 1) {
            dockHome();
        }
    }
    // The bees waiting at their points for a hub's dock: the lowest lane
    // first (then the lowest id), kQueueGap ticks after the dock frees.
    for (const ColonyStructure &s : _structures) {
        if (dockFreeAt(s.id) + kQueueGap > _beeClock)
            continue;
        Bee *next = nullptr;
        for (Bee &b : _bees)
            if (b.queued && b.hub == s.id &&
                (!next || std::pair{b.queueLane, b.id} < std::pair{next->queueLane, next->id}))
                next = &b;
        if (next)
            admitHome(*next, s);
    }
    // A site gone (or done) lets its bees go.
    for (Bee &b : _bees)
        if (!b.cargo && !b.worker && b.site)
            if (const ColonyStructure *s = structure(b.site); !s || s->progress >= 1)
                b.site = 0, b.working = false;
    // The construction bees: each site, first ordered first, takes up to
    // four, at its free corners.
    for (const ColonyStructure &s : _structures) {
        if (s.progress >= 1)
            continue;
        int at = 0;
        std::array<bool, kBeesASite> taken{};
        for (const Bee &b : _bees)
            if (!b.cargo && !b.worker && b.site == s.id)
                ++at, taken[size_t(b.spot)] = true;
        // (No more than it has sections left to build.)
        int left = 0;
        const std::array<double, 4> &work = sectionWork(s.type);
        for (size_t k = 0; k < 4; ++k)
            left += s.sectionsDone[k] < work[k] - 1e-4;
        for (Bee &b : _bees) {
            if (at >= std::min(kBeesASite, left))
                break;
            // (Not one already going in through the hub's dock: it's home
            // first.)
            if (b.cargo || b.worker || b.site || b.docking)
                continue;
            b.site = s.id;
            b.spot = int(std::find(taken.begin(), taken.end(), false) - taken.begin());
            taken[size_t(b.spot)] = true;
            ++at;
            fly(b, s.x + (b.spot & 1 ? kBeeSpot : -kBeeSpot), s.y + (b.spot & 2 ? kBeeSpot : -kBeeSpot));
        }
    }
    podTick();
    // Idle ones home: to the first hub that takes them.
    for (Bee &b : _bees)
        if (!b.site && !b.home && !b.docking && b.flight == 0 && b.dock == 0 && h) {
            const auto [hx, hy] = arrivalOf(*h); // (in through its dock)
            fly(b, hx, hy, true, h);
            b.hub = h->id;
        }
}

bool Economy::spend(int structure, float power) {
    for (ColonyStructure &s : _structures)
        if (s.id == structure) {
            if (s.progress < 1 || s.stored < power)
                return false;
            s.stored -= power;
            return true;
        }
    return true; // (not the economy's)
}

bool Economy::razable(int structure) const {
    for (const ColonyStructure &s : _structures)
        if (s.id == structure)
            return s.progress >= 1 && !s.evacuating && s.type != "colony-hub" && s.type != "storage-facility" &&
                   buildingType(s.type) && buildingType(s.type)->upgradeOf.empty();
    return false;
}

int Economy::pendingBuilds() const {
    return int(
        std::count_if(_structures.begin(), _structures.end(), [](const ColonyStructure &s) { return s.progress < 1; }));
}

bool Economy::cancel(int structure) {
    const ColonyStructure *s = this->structure(structure);
    if (!s || s->progress >= 1)
        return false;
    if (!_free)
        if (const BuildingType *t = buildingType(s->type))
            deposit(unitsOf(t->costFor(_side)));
    for (Bee &b : _bees)
        if (b.site == structure)
            b.site = 0, b.working = false;
    remove(structure);
    return true;
}

// The game's raze: half the type's cost back at once (in whole units,
// rounded down; what was spent on upgrades isn't), then the crew leave.
bool Economy::raze(int structure) {
    if (!razable(structure))
        return false;
    for (ColonyStructure &s : _structures)
        if (s.id == structure) {
            Units back = unitsOf(buildingType(s.type)->costFor(_side));
            for (int64_t &u : back)
                u /= 2;
            deposit(back);
            s.evacuating = true, s.evacTicks = 0;
            // Its people walk out to the hub's pool; those still on their
            // way turn back.
            int leaving = s.crew;
            for (const auto &c : s.coming)
                leaving += c.second >= kRiding / 2 ? 0 : std::abs(c.first);
            s.coming.clear();
            // Those riding to it go to the hub instead; those it was to
            // send off walk out with the rest (their building asking again).
            std::vector<int> unsent;
            for (Ride &r : _rides) {
                if (r.from == s.id && !r.loaded)
                    unsent.push_back(r.id);
                else if (r.to == s.id)
                    r.listed = false, r.toPool = true, r.to = hub() ? hub()->id : -1;
            }
            const int id = s.id;
            const int housed = s.pool;
            const float x = s.x;
            const float y = s.y;
            s.crew = 0, s.target = 0, s.pool = 0;
            // A yard's job in work stays with it, waiting for crew that
            // won't come, until it's gone (then its order waits again;
            // docs/engines/newworlds/systems/economy.md#vehicle-production, the game's own not traced).
            for (int r : unsent)
                leaving += endRide(r, false);
            // With transports, an unarmed APC comes for them and takes them
            // to the hub's pool; the building waits for it to go
            // (docs/engines/newworlds/systems/construction.md#demolishing). Else they walk.
            // With no hub to go to they wait in it for good, and die with
            // it (STNW.exe 0x5e83c0; their end not traced). Without the
            // transports Reluva has them walk to the hub.
            // Those housed in its pool (a hub's) leave with them, for
            // another hub (only hubs' pools hold anyone).
            leaving += housed;
            if (const ColonyStructure *h = leaving > 0 ? hub() : nullptr; h && _transports) {
                if (const ColonyStructure *room = hubWithRoom())
                    addRides(id, room->id, leaving, true, false);
                else
                    s.awaiting += leaving; // (until a hub has room: collectAwaiting)
            } else if (h) {
                _walking.push_back({leaving, maths::hypot(double(h->x - x), double(h->y - y)) / kCrewSpeed});
            } else {
                s.awaiting += leaving;
            }
            // Its bees fly off.
            if (auto d = _depots.find(s.id); d != _depots.end()) {
                for (int beeId : {d->second.worker, d->second.cargo})
                    if (Bee *b = beeById(beeId); b && b->site == s.id)
                        releaseBee(*b, s.id);
                d->second.worker = d->second.cargo = 0;
            }
        }
    return true;
}

// A building's bees as it's destroyed (docs/engines/newworlds/systems/bees.md#bees): a hub's docked in it
// and coming home to it, a mine's, processor's, storage facility's or
// yard's own worker and cargo bee. Those docked inside are deleted with it
// (not killed, so still counted in COLONY SIZE: the game's count drops
// only as one dies); those on the map within 1.5 x its radius are killed;
// those further off are let go, to a request for one or another hub, and
// killed if neither will have them. What they carry goes with them.
void Economy::loseBees(const ColonyStructure &s) {
    const bool isHub = s.type == "colony-hub";
    const float reach = 1.5f * (dockOf(s).radius > 0 ? dockOf(s).radius : kDefaultRadius);
    std::vector<int> freed;
    for (auto it = _bees.begin(); it != _bees.end();) {
        bool docked = false;
        bool out = false;
        if (isHub) {
            docked = it->home && it->hub == s.id;
            out = !it->home && !it->site && it->hub == s.id; // on its way home to it
        } else if ((it->worker || it->cargo) && it->site == s.id) {
            docked = it->worker && it->inside && it->flight == 0 && it->dock == 0;
            out = !docked;
        }
        if (!docked && !out) {
            ++it;
            continue;
        }
        if (!docked && maths::hypot(it->x - s.x, it->y - s.y) > reach && (wanted(*it) || hubBut(s.id))) {
            freed.push_back(it->id);
            ++it;
            continue;
        }
        _phantoms += docked;
        if (!it->worker)
            ++_lostBees[size_t(it->cargo ? 1 : 0)];
        for (int pod : it->pods)
            _pods.erase(std::remove_if(_pods.begin(), _pods.end(), [&](const Pod &p) { return p.id == pod; }),
                        _pods.end());
        unbook(it->id);
        it = _bees.erase(it);
    }
    for (int id : freed)
        if (Bee *b = beeById(id)) {
            releaseBee(*b, s.id);
            b->home = b->docking = b->hidden = b->queued = false, b->flight = b->dock = b->hub = 0;
            if (b->worker)
                freeWorker(*b);
        }
}

bool Economy::wanted(const Bee &b) const {
    if (b.worker)
        return workerWanted() != 0;
    if (b.cargo)
        return std::any_of(_structures.begin(), _structures.end(), [&](const ColonyStructure &s) {
            const auto d = _depots.find(s.id);
            return d != _depots.end() && !d->second.cargo && d->second.cargoAsk;
        });
    return std::any_of(_structures.begin(), _structures.end(), [&](const ColonyStructure &s) {
        return s.progress < 1 && std::count_if(_bees.begin(), _bees.end(), [&](const Bee &o) {
                                     return !o.cargo && !o.worker && o.site == s.id;
                                 }) < kBeesASite;
    });
}

// A bee let go by its building (the game's pods in transit there weren't
// traced; Reluva's): a worker bee's pod, out from its store or in to it,
// goes with the building, as the pods waiting on its yard do; a cargo
// bee's, bound for it from another yard, are set down where the bee is,
// off any yard, for whoever takes them next. Then it's free (home, or
// another building's).
void Economy::releaseBee(Bee &b, int structure) {
    for (int id : b.pods)
        for (auto it = _pods.begin(); it != _pods.end(); ++it)
            if (it->id == id) {
                if (!b.cargo) {
                    _pods.erase(it);
                    break;
                }
                it->state = Pod::kParked, it->inbound = false, it->pad = 0, it->slot = -1, it->facing = b.heading;
                it->bee = 0, it->book = -1, it->queuedAt = _beeClock;
                it->x = b.x, it->y = b.y;
                if (it->dest == structure)
                    it->dest = 0;
                break;
            }
    b.pods.clear();
    b.site = 0, b.fetching = 0, b.inside = false, b.retries = 0;
    // (Its trip given up: the pods it was to fetch wait for another.)
    unbook(b.id);
    b.trip.clear(), b.stepping = false;
}

// Evacuated: its people out, no bee of its still docked there, and a few
// ticks gone (the game asks each of its parts each tick whether it can
// let go).
bool Economy::evacuated(int structure) const {
    for (const ColonyStructure &s : _structures)
        if (s.id == structure) {
            if (!s.evacuating || s.crew > 0 || s.pool > 0 || s.awaiting > 0 || !s.coming.empty() ||
                s.evacTicks < kEvacTicks) // (those waiting for a transport inside it hold it up)
                return false;
            // A yard's vehicle still rolling out (docs/engines/newworlds/systems/construction.md#demolishing: its
            // jobs finish first; one not yet rolling out doesn't hold it up).
            if (std::any_of(_jobs.begin(), _jobs.end(),
                            [&](const VehicleJob &j) { return j.yard == s.id && j.rollout >= 0; }))
                return false;
            // Its people still to be taken out.
            if (std::any_of(_rides.begin(), _rides.end(), [&](const Ride &r) { return r.from == s.id && !r.loaded; }))
                return false;
            return std::none_of(_bees.begin(), _bees.end(), [&](const Bee &b) {
                return (b.worker || b.cargo) && b.flight == 0 && maths::hypot(b.x - s.x, b.y - s.y) < 1;
            });
        }
    return false;
}

void Economy::syncState(save::Serializer &s) {
    s(_stores)(_capacity)(_capBank)(_phantoms)(_vehicles)(_structures)(_dug)(_mineCarry)(_oreCycle);
    s(_tickClock)(_clock)(
        _lastPowerWarning)(_reserve)(_requested)(_met)(_consumption)(_pendingShort)(_jobs)(_nextOrder);
    s(_finished)(_officers)(_yardRunning)(_orbit)(_officersDown)(_life)(_lifeDraw)(_lifeProduced)(_lifeUsed);
    s(_lifeMet)(_dead)(_walking)(_transports)(_rides)(_nextRide)(_lastShortage)(_nextId)(_dockFree);
    s(_beeClock)(_free)(_beesModelled)(_bees)(_nextBee)(_nextPod)(_pods)(_depots)(_lostBees);
}

} // namespace reluva::newworlds

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: the colony's economy: buildings, production, power, research and crew.
//
//   reluva-tests newworlds.unit.economy

#include "engines/newworlds/game/ai_sides.h"
#include "common/maths.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game/world.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

// A construction section's cycles: each face carried a cell at a time,
// 800 across by 1200 up its own plane, one more for the face itself, and
// two more a section.
void testConstructionCycles() {
    GeoModel g;
    GeoModel::Part part;
    // A wall 1600 wide and 1200 high (two cells), and a level face 800 by
    // 1200 (two: a level face's across is its first edge, here the 1200
    // side).
    part.vertices = {{0, 0, 0}, {1600, 0, 0}, {1600, 0, 1200}, {0, 0, 1200},
                     {0, 0, 0}, {800, 0, 0},  {800, 1200, 0},  {0, 1200, 0}};
    g.parts.push_back(part);
    GeoModel::Face wall;
    GeoModel::Face floor;
    for (uint32_t v : {0u, 1u, 2u, 3u})
        wall.corners.push_back({v, 0, 0, {}});
    for (uint32_t v : {4u, 5u, 6u, 7u})
        floor.corners.push_back({v, 0, 0, {}});
    g.faces = {wall, floor};
    CHECK(constructionCycles(g) == (std::array<int, 4>{}));
    g.sections = {{0}, {1}, {}, {0, 1}};
    CHECK(constructionCycles(g) == (std::array<int, 4>{5, 5, 2, 8}));
    // Its faces in build order with their cycles (a site's drawing: each
    // face dark once begun, built once its cycles are done).
    const auto faces = constructionFaces(g);
    CHECK(faces[0].size() == 1 && faces[0][0] == std::make_pair(0u, 3) && faces[2].empty());
    CHECK(faces[3].size() == 2 && faces[3][0].first == 0 && faces[3][1] == std::make_pair(1u, 3));
}

void testColony() {
    CHECK(colonySite("F1", 'F').a == 407 && colonySite("F1", 'F').b == 209);
    CHECK(colonySite("J2", 'K').a == 92 && colonySite("J2", 'F').a == 220 && colonySite("J1", 'R').b == 442);
    CHECK(colonySite("F8", 'F').a < 0);
    bool matched = false;
    CHECK(buildingModel("vehicle-yard", 'F', &matched) == "geo/fed/fvpy_a.geo" && matched);
    CHECK(buildingModel("power-generator", 'F', &matched) == "geo/fed/fpgs.geo" && !matched);
    CHECK(buildingModel("colony-hub", 'K') == "geo/kln/kch.geo");
    CHECK(buildingModel("accommodation", 'K', &matched) == "geo/kln/kab.geo" && matched); // the Arsenal
    CHECK(buildingModel("sickbay", 'R') == "geo/rom/ruh_a.geo");
    CHECK(buildingModel("transporter-pad", 'R', &matched) == "geo/rom/rbcs.geo" && matched);
    // The game's landing pad is the transporter pad (exe.md).
    CHECK(buildingModel("transporter-pad", 'F') == "geo/fed/landpad.geo" &&
          buildingModel("disruptor-tank", 'K').empty());

    // A flat 8 x 8 block map, a deposit in block (6, 4), a cliff along
    // block row 2's west half, nothing beyond column 7; buildings one tile
    // square, the accommodation block two.
    ColonyGround ground{8, 8, [](int bx, int by) { return bx == 6 && by == 4 ? 1 : 0; },
                        [](int a, int b) {
                            if (b >= 64)
                                return std::nanf("");
                            return a >= 16 && a < 24 && b < 32 ? 5000.0f : 0.0f;
                        },
                        [](const std::string &model) {
                            return model.find("accom") != std::string::npos ? std::pair{12000.0f, 12000.0f}
                                                                            : std::pair{6000.0f, 6000.0f};
                        }};
    ColonyLayout colony('F', ground);
    CHECK(colony.start(36, 36));
    CHECK(colony.buildings().size() == 1 && colony.buildings()[0].model == "geo/fed/fch.geo");
    for (const char *b : {"construction-yard", "vehicle-yard", "power-generator", "accommodation", "mining-station",
                          "colony-hub-upgrade", "resource-processor", "sickbay"})
        CHECK(colony.add(b));
    CHECK(!colony.add("colony-hub-upgrade")); // once
    CHECK(!colony.add("disruptor-tank"));     // a unit
    CHECK(!colony.add("science-station-upgrade"));
    const auto &all = colony.buildings();
    CHECK(all.size() == 9);
    const ColonyBuilding &hub = all[0];
    CHECK(std::abs(hub.a - 36) <= 24 && std::abs(hub.b - 36) <= 24);
    for (const ColonyBuilding &c : all) {
        CHECK(c.b < 64 && !(c.a >= 14 && c.a < 26 && c.b < 34)); // on the map, off the cliff
        if (c.name == "colony-hub-upgrade")
            CHECK(c.a == hub.a && c.b == hub.b);
        else if (c.name == "mining-station")
            CHECK(c.b / 8 == 6 && c.a / 8 == 4); // on the deposit
        else
            CHECK(!(c.b / 8 == 6 && c.a / 8 == 4));
        CHECK(std::abs(c.a - hub.a) <= 32 && std::abs(c.b - hub.b) <= 32); // close by
    }
    // None overlap (one tile each, two for accommodation).
    auto half = [](const ColonyBuilding &c) { return c.name == "accommodation" ? 4 : 2; };
    for (size_t i = 0; i < all.size(); ++i)
        for (size_t j = i + 1; j < all.size(); ++j)
            if (all[j].name != "colony-hub-upgrade")
                CHECK(std::abs(all[i].a - all[j].a) >= half(all[i]) + half(all[j]) ||
                      std::abs(all[i].b - all[j].b) >= half(all[i]) + half(all[j]));
    // No ground at all: no colony.
    ColonyGround none = ground;
    none.heightAt = [](int, int) { return std::nanf(""); };
    ColonyLayout nowhere('K', none);
    CHECK(!nowhere.start(36, 36) && !nowhere.add("vehicle-yard"));
}

void testEconomy() {
    auto count = [](const std::vector<ScriptEvent> &ev, const char *kind) {
        return std::count_if(ev.begin(), ev.end(), [&](const ScriptEvent &e) { return e.kind == kind; });
    };
    auto run = [](Economy &e, double seconds) {
        std::vector<ScriptEvent> all;
        for (double t = 0; t < seconds; t += 0.25)
            for (ScriptEvent &x : e.advance(0.25))
                all.push_back(std::move(x));
        return all;
    };
    // Magnesite (kind 5) in block 2,3 holding 30, nothing else.
    ColonyMap map;
    map.depositKind = [](int bx, int by) { return bx == 2 && by == 3 ? 5 : 0; };
    map.depositAmount = [](int bx, int by) { return bx == 2 && by == 3 ? 30 : 0; };
    Economy e('F', {500, 1000, 2300, 500, 4000, 5000}, 50, map);
    e.addBuilt("colony-hub", 0, 0);
    const BuildingType *yard = buildingType("construction-yard");
    const BuildingType *mine = buildingType("mining-station");
    CHECK(yard && mine && e.available(*yard) && !e.available(*mine) && !e.available(*buildingType("colony-hub")));
    CHECK(yard->costFor('F')[kNitrium] == 50 && yard->costFor('R')[kNitrium] == 500); // per side
    CHECK(buildingType("power-generator")->costFor('F')[kDilithium] == 35);
    // Build times from the bees' arrival: timed from recordings of the game
    // where there are some, per race, else 4.3 s + 0.525 s a cycle (cell or face) of the
    // largest section.
    CHECK(buildingType("colony-hub-upgrade")->secondsFor('K') == 50 &&
          buildingType("power-generator")->secondsFor('R') == 25);
    CHECK(buildingType("power-generator")->secondsFor('F') == 28 &&
          buildingType("colony-hub-advanced")->secondsFor('K') == 27);
    CHECK(buildingType("colony-hub-advanced")->secondsFor('R') == 57); // (a recording of every Romulan build)
    CHECK(e.order("mining-station", 0, 0, 4, 6) == 0);                 // no processor yet
    // The cost is taken at the order.
    CHECK(e.order("construction-yard", 1000, 1000, 0, 0) != 0);
    CHECK(e.stock()[kThermoconc] == 2211 && e.stock()[kNitrium] == 3950 && e.colonySize() == 2);
    auto ev = run(e, 37); // (38 s, as a recording of the game times it from the bees' arrival)
    CHECK(count(ev, "built") == 0);
    ev = run(e, 2);
    CHECK(count(ev, "built") == 1 && ev[0].args[0] == "construction-yard" && e.capacity() == 50);
    // Upgrades: once each, after their building, the advanced after the improved.
    CHECK(!e.available(*buildingType("colony-hub-advanced")) && e.available(*buildingType("colony-hub-upgrade")));
    CHECK(!e.available(*buildingType("security-center")));
    CHECK(e.order("colony-hub-upgrade", 0, 0, 0, 0) != 0 && !e.available(*buildingType("colony-hub-upgrade")));
    // Short of materials: nothing spent, and the colony is told.
    Economy poor('F', {}, 50, map);
    poor.addBuilt("colony-hub", 0, 0);
    CHECK(poor.order("construction-yard", 0, 0, 0, 0) == 0);
    {
        const auto said = poor.advance(0.1);
        CHECK(count(said, "short-resources") == 1 && poor.structures().size() == 1);
        // ... and its officer reports construction delayed (exe.md#sounds).
        CHECK(std::any_of(said.begin(), said.end(),
                          [](const ScriptEvent &event) { return event.kind == "officer" && event.args[0] == "002"; }));
    }
    // Power: three yards' buffers draining faster than the hub's 600 a tick
    // refills them.
    Economy busy('F', {}, 50, map);
    busy.addBuilt("colony-hub", 0, 0);
    for (int i = 0; i < 4; ++i)
        busy.addBuilt("science-station", 0, 0);
    ev = run(busy, 120);
    CHECK(busy.demandMet() < 0.75f && count(ev, "power-low") == 2); // once a minute
    // A mine on the deposit: magnesite refined into nitrium, ten stock
    // units a tonne; the block's 30 takes, then dry.
    e.addBuilt("resource-processor", 0, 0);
    CHECK(e.order("mining-station", 0, 0, 0, 0) == 0); // no deposit there
    const int nitrium = e.stock()[kNitrium];
    CHECK(e.order("mining-station", 5 * kTile, 7 * kTile, 5, 7) != 0);
    bool dry = false;
    int at = -1;
    int bt = -1;
    for (int i = 0; i < 2000 && !dry; ++i)
        for (const ScriptEvent &x : e.advance(0.25))
            if (x.kind == "mine-exhausted")
                dry = true, at = x.a, bt = x.b;
    CHECK(dry && at == 3 * 8 + 4 && bt == 2 * 8 + 4);
    run(e, 120);
    const Stock s = e.stock();
    // Of 30 takes, 2 in 8 are the cell's own ore and 1 in 8 each kind: about
    // 11 t of magnesite (110 nitrium), 4 t of each other ore.
    CHECK(s[kNitrium] - nitrium >= 100 && s[kNitrium] - nitrium <= 120);
    CHECK(e.oreStock()[4] < 0.01f);
    // Housing raises the capacity, up to 90.
    Economy home('F', {}, 85, map);
    home.addBuilt("accommodation", 0, 0);
    home.addBuilt("farm", 0, 0);
    CHECK(home.capacity() == 90);
    // The transports (exe.md#transports): a yard's crew sent off rides
    // back to the hub's pool, and the crew asked for again walk out of it
    // (an accommodation block houses no one: the game never fills its
    // pool); nobody is lost on the way.
    Economy ferry('F', {}, 50, map);
    ferry.addBuilt("colony-hub", 0, 0);
    ferry.addBuilt("accommodation", 0, 0);
    ferry.addBuilt("accommodation", 0, 0); // (their crews leave the hub room for a ride)
    const int cyard = ferry.addBuilt("construction-yard", 0, 0);
    ferry.setTransports(true);
    const int everyone = ferry.people();
    int crew0 = 0;
    for (const ColonyStructure &c : ferry.structures())
        if (c.id == cyard)
            crew0 = c.crew;
    CHECK(crew0 > 0);
    ferry.setCrewTarget(cyard, 0);
    int riding = 0;
    for (const Economy::Ride &r : ferry.rides())
        if (r.from == cyard && r.toPool)
            riding += r.people;
    CHECK(!ferry.rides().empty() && riding == crew0 && ferry.people() == everyone);
    std::vector<int> ids;
    for (const Economy::Ride &r : ferry.rides())
        ids.push_back(r.id);
    for (int id : ids)
        ferry.rideLoaded(id), ferry.rideDelivered(id);
    ferry.setCrewTarget(cyard, crew0);
    CHECK(ferry.rides().empty() && ferry.people() == everyone);
    for (const ColonyStructure &c : ferry.structures())
        if (c.id == cyard)
            CHECK(c.crew == crew0 && c.coming.empty()); // from the hub's pool at once (STNW.exe 0x5e8100)
    run(ferry, 120);
    for (const ColonyStructure &c : ferry.structures())
        if (c.id == cyard)
            CHECK(c.crew == crew0 && c.coming.empty());
    CHECK(ferry.people() == everyone);
}

// The colony economy's fixes: razing a block with people housed, rides
// from a building razed, a yard's jobs when it's lost, the shortage
// throttle and the worker bee asked again, a second processor, the size
// limit on building orders, crewless mines and processors, the storage
// facility's type, people on their way to a building lost, and life
// support without a hub.
// The advanced mining station (STNW.exe's build lists): orderable once its
// prerequisites stand, at its cost, and a mine like the mining station.
void testAdvancedMine() {
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    const BuildingType *advanced = buildingType("advanced-mining-station");
    CHECK(advanced && advanced->onDeposit && isMineType("advanced-mining-station") && isMineType("mining-station"));
    if (!advanced)
        return;
    CHECK(advanced->costFor('F')[kDuranium] == 1600 && advanced->costFor('K')[kTransalumin] == 75 &&
          advanced->costFor('R')[kTransalumin] == 7);
    Economy fed('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
    fed.addBuilt("colony-hub", 0, 0);
    fed.addBuilt("construction-yard", 1, 0);
    CHECK(!fed.available(*advanced));
    fed.addBuilt("construction-yard-advanced", 1, 0);
    fed.addBuilt("colony-hub-advanced", 0, 0);
    CHECK(!fed.available(*advanced)); // still the processor
    fed.addBuilt("resource-processor", 2, 0);
    CHECK(fed.available(*advanced));
    Economy kli('K', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
    kli.addBuilt("colony-hub", 0, 0);
    kli.addBuilt("construction-yard-advanced", 1, 0);
    CHECK(kli.available(*advanced)); // the Klingons' needs only the advanced yard
}

void testResearch() {
    auto names = [](const std::vector<ScriptEvent> &ev) {
        std::vector<std::string> out;
        for (const ScriptEvent &e : ev)
            out.push_back(e.kind + " " + e.args[0]);
        return out;
    };
    // F1: the plague topic opens with the script's one message; alone it
    // takes 150000 points at 1000 a tick: 150 ticks, 7.5 s.
    Research f1("F1", 0);
    CHECK(f1.topics().size() == 1 && f1.topics()[0].name == "taubat-colony" && f1.topics()[0].field == 1);
    CHECK(f1.offered().empty() && !f1.start(0));
    f1.unlock("taubat-colony-research");
    CHECK(f1.offered() == std::vector<size_t>{0});
    CHECK(f1.advance(10).empty()); // not started: nothing
    CHECK(f1.start(0) && !f1.start(0));
    CHECK(f1.advance(7.4).empty() && f1.topics()[0].running);
    const auto done = names(f1.advance(0.2));
    CHECK(done == (std::vector<std::string>{"researched taubat-colony", "researched taubat-colony-research"}));
    CHECK(f1.topics()[0].finished && f1.offered().empty());
    // J6: the biodata wants its name twice.
    Research j6("J6", 1);
    j6.unlock("metar-biodata");
    CHECK(j6.offered().empty());
    j6.unlock("metar-biodata");
    CHECK(j6.offered().size() == 1);
    // F2: two topics share the points: the 50000 one at 500 a tick (5 s),
    // then the 150000 one alone (100000 left: 5 s more).
    Research f2("F2", 0);
    f2.unlock("crash-site-research");
    f2.unlock("disease-research");
    for (size_t i : f2.offered())
        CHECK(f2.start(i));
    CHECK(f2.advance(4.9).empty());
    CHECK(names(f2.advance(0.2)) == (std::vector<std::string>{"researched disease", "researched disease-research"}));
    CHECK(f2.advance(4.8).empty());
    CHECK(names(f2.advance(0.2)).size() == 2);
    // A topic the mission doesn't have: open with its message, 100000 points.
    Research own("C4", 0);
    own.unlock("ruins");
    CHECK(own.offered().size() == 1 && own.topics()[0].points == 100000);
    // The script's action reaches the game.
    std::vector<MissionScript> parsed;
    CHECK(!parseMissionScripts("mission T F\non start\n  research taubat-colony-research\n", parsed));
    MissionRun run(parsed[0], nullptr);
    const auto out = run.fire({"start", {}});
    CHECK(std::any_of(out.begin(), out.end(), [](const MissionRun::Output &o) {
        return o.kind == MissionRun::Output::kResearch && o.text == "taubat-colony-research";
    }));
}

void testVehicleProduction() {
    auto run = [](Economy &e, double seconds) {
        std::vector<std::pair<int, int>> out;
        for (double t = 0; t < seconds - 1e-9; t += 0.25) {
            e.advance(0.25);
            for (const auto &v : e.takeVehicles())
                out.push_back(v);
        }
        return out;
    };
    ColonyMap map;
    Economy e('F', {500, 1000, 2300, 500, 4000, 5000}, 50, map);
    e.addBuilt("colony-hub", 0, 0);
    e.addBuilt("construction-yard", 20000, 0);
    const VehicleType *apc = vehicleType(56);
    const VehicleType *tank = vehicleType(8);
    CHECK(apc && tank && apc->value == 240 && tank->value == 640);
    CHECK(!e.orderVehicle(*apc)); // no vehicle yard
    const int yard = e.addBuilt("vehicle-yard", 0, 20000);
    CHECK(e.vehicleAvailable(*apc) && !e.vehicleAvailable(*tank) && !e.vehicleAvailable(*vehicleType(10)));
    // The armed transport: 240 x 300 units at 300 a tick and efficiency
    // 0.8 (no officer): 300 ticks, 15 s, then 9.5 s rolling out.
    // Paid as the yard starts on it (the next tick), not as it's ordered.
    CHECK(e.orderVehicle(*apc) && e.stock()[kDuranium] == 5000);
    CHECK(run(e, 0.25).empty() && e.stock()[kDuranium] == 4970);
    CHECK(run(e, 23.75).empty());
    auto out = run(e, 1);
    CHECK(out.size() == 1 && out[0].first == 56 && out[0].second == yard);
    // The panels' figures: the colony's consumption, each consumer's supply.
    CHECK(e.consumption() > 0 && e.consumption() <= 1);
    CHECK(std::all_of(e.structures().begin(), e.structures().end(),
                      [](const ColonyStructure &c) { return c.supply > 0 && c.supply <= 1; }));
    // An officer of the yards' speciality at 0.5: efficiency 1.0, 12 s.
    e.setOfficer(yard, 0.5f);
    CHECK(e.orderVehicle(*apc));
    CHECK(run(e, 21).empty() && run(e, 1).size() == 1);
    // The phaser tank wants the extended yard and the phaser coil lab (a
    // Federation lab, on the science station).
    e.addBuilt("vehicle-yard-upgrade", 0, 20000);
    e.addBuilt("science-station", 20000, 20000);
    // (The lab wants the improved hub and the shield buffer lab too, as
    // the science station's upgrade records hold it.)
    CHECK(!e.vehicleAvailable(*tank) && !e.available(*buildingType("phaser-coil-lab")));
    e.addBuilt("colony-hub-upgrade", 0, 0);
    e.addBuilt("shield-buffer-lab", 20000, 20000);
    CHECK(e.available(*buildingType("phaser-coil-lab")));
    e.addBuilt("phaser-coil-lab", 20000, 20000);
    CHECK(e.vehicleAvailable(*tank) && !e.available(*buildingType("phaser-coil-lab")));
    Economy k('K', {500, 1000, 2300, 500, 4000, 5000}, 50, map);
    k.addBuilt("construction-yard", 0, 0);
    k.addBuilt("science-station", 0, 0);
    k.addBuilt("construction-yard-upgrade", 0, 0);
    k.addBuilt("shield-buffer-lab", 0, 0);
    CHECK(!k.available(*buildingType("phaser-coil-lab")) && k.available(*buildingType("disruptor-matrix")));
    // At the colony's size limit the yard takes no orders.
    Economy full('F', {500, 1000, 2300, 500, 4000, 5000}, 3, map);
    full.addBuilt("colony-hub", 0, 0);
    full.addBuilt("construction-yard", 0, 0);
    full.addBuilt("vehicle-yard", 0, 0);
    CHECK(!full.orderVehicle(*apc));
}

void testCrew() {
    auto run = [](Economy &e, double seconds) {
        std::vector<ScriptEvent> all;
        for (double t = 0; t < seconds - 1e-9; t += 0.25)
            for (ScriptEvent &x : e.advance(0.25))
                all.push_back(std::move(x));
        return all;
    };
    ColonyMap map;
    // The roster of 150, five of them officers: the hub takes in the other
    // 145; buildings standing at the start have their crew from it.
    Economy e('F', {500, 1000, 2300, 500, 4000, 5000}, 50, map);
    e.setOfficers(5);
    e.addBuilt("colony-hub", 0, 0);
    CHECK(e.pool() == 145 && e.inOrbit() == 0 && e.people() == 150);
    e.addBuilt("construction-yard", 20000, 0);
    const int yard = e.addBuilt("vehicle-yard", 0, 20000);
    CHECK(e.crew() == 4 && e.pool() == 141);
    for (const ColonyStructure &s : e.structures())
        if (s.id == yard)
            CHECK(s.crew == 3 && e.efficiency(s) > 0.79f && e.efficiency(s) < 0.81f);
    // A sickbay ordered: its crew, from the hub's pool, in it as soon as
    // it's built (STNW.exe's parties handed straight over, 0x5e8100).
    CHECK(e.order("sickbay", 30000, 0, 0, 0) != 0);
    run(e, 34); // (its 33 s)
    CHECK(e.has("sickbay") && e.pool() == 140);
    int sickbayCrew = -1;
    for (const ColonyStructure &s : e.structures())
        if (s.type == "sickbay")
            sickbayCrew = s.crew;
    CHECK(sickbayCrew == 1);
    // The crew assigned: the yard cut to one sends two back to the hub's
    // pool; raised again, it asks for them (in it at once).
    const int poolBefore = e.pool();
    e.setCrewTarget(yard, 1);
    auto yardCrew = [&] {
        for (const ColonyStructure &s : e.structures())
            if (s.id == yard)
                return s.crew;
        return -1;
    };
    CHECK(yardCrew() == 1 && e.pool() == poolBefore + 2);
    e.setCrewTarget(yard, 9); // (held to its 3 slots)
    CHECK(e.pool() == poolBefore && yardCrew() == 3);
    // Life support: 150 people at 16 a tick, bought back by the hub at
    // 16.384 a unit of power, divided by its efficiency (0.8): 183 a tick.
    CHECK(e.lifeSupportPower() > 170 && e.lifeSupportPower() < 190);
    // Too few people: the yard waits for its crew, works at nothing, and
    // an order for a vehicle tells the colony it's short of crew.
    Economy few('F', {500, 1000, 2300, 500, 4000, 5000}, 50, map);
    few.setOfficers(148);
    few.addBuilt("colony-hub", 0, 0);
    const int empty = few.addBuilt("vehicle-yard", 0, 0);
    for (const ColonyStructure &s : few.structures())
        if (s.id == empty)
            CHECK(s.crew == 0 && s.wanted == 3 && few.efficiency(s) == 0);
    CHECK(few.orderVehicle(*vehicleType(97)));
    const auto told = run(few, 1);
    CHECK(std::any_of(told.begin(), told.end(), [](const ScriptEvent &ev) { return ev.kind == "short-crew"; }));
    CHECK(std::any_of(told.begin(), told.end(),
                      [](const ScriptEvent &ev) { return ev.kind == "officer" && ev.args[0] == "001"; }));
    // And the yard tells it again while the order waits, at most every
    // 600 ms (STNW.exe 0x5f05b0).
    const auto again = run(few, 3);
    const auto said =
        std::count_if(again.begin(), again.end(), [](const ScriptEvent &ev) { return ev.kind == "short-crew"; });
    CHECK(said >= 4 && said <= 6);
    run(few, 30);
    CHECK(few.takeVehicles().empty());
}

// Officer training (exe.md#research): C1's Bellah (operations, 0.25) and
// Dante (engineering, 0.75) may train, Gage may not; a course takes
// 150000 points at the side's 1000 a tick, shared between those running,
// and raises its officer a band.
void testTraining() {
    Terrain t;
    t.width = t.height = 8;
    t.moveClass.assign(64, 1);
    World w(t);
    FieldWork fw("C1", 0, w, {});
    const auto &offs = fw.officers();
    CHECK(offs.size() == 4 && fw.courses().size() == 2);
    CHECK(std::string(offs[fw.courses()[0].officer].officer->name) == "Bellah");
    CHECK(std::string(rankTitle('F', offs[0].officer->rank)) == "Ens." &&
          std::string(rankTitle('F', offs[1].officer->rank)) == "Lt.");
    CHECK(std::string(rankTitle('F', offs[2].officer->rank)) == "Dr.");
    CHECK(std::string(skillWord(0.25f)) == "BASIC" && std::string(skillWord(0.75f)) == "HIGHLY SKILLED" &&
          std::string(skillWord(1)) == "EXPERT");
    auto handled = [](const ScriptEvent &) { return false; };
    CHECK(fw.train(0) && !fw.train(0) && fw.train(1));
    // Two at once: 500 a tick each, 300 ticks (15 s).
    fw.advance(14.9, handled);
    CHECK(!fw.courses()[0].finished && fw.courses()[0].running);
    fw.advance(0.2, handled);
    CHECK(fw.courses()[0].finished && fw.courses()[1].finished);
    CHECK(offs[0].skill == 0.5f && offs[1].skill == 1.0f && offs[3].skill == 0.5f);
    CHECK(!fw.train(0));
}

// Stores and razing (exe.md#stores, #demolishing): the mission's stock
// sits in the first storage facility, costs come from the facilities in
// turn, a vehicle's from the first alone; a facility lost takes its
// store; a razed building gives half its cost back and empties first.
void testStoresAndRazing() {
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    Economy e('F', {500, 1000, 2300, 500, 4000, 5000}, 50, map);
    e.addBuilt("colony-hub", 0, 0);
    const int first = e.addBuilt("storage-facility", 20000, 0);
    const int second = e.addBuilt("storage-facility", 40000, 0);
    CHECK(e.storeOf(first)[kPolycomp] == 1000 && e.storeOf(second)[kPolycomp] == 0 && e.stock()[kPolycomp] == 1000);
    e.give(kPolycomp, 50);
    CHECK(e.storeOf(first)[kPolycomp] == 1050);
    // The hub and storage facilities can't be razed.
    CHECK(!e.razable(first) && !e.razable(1));
    const int gen = e.addBuilt("power-generator", 0, 20000);
    CHECK(e.razable(gen));
    const Stock before = e.stock();
    const Stock cost = buildingType("power-generator")->costFor('F');
    CHECK(e.raze(gen) && !e.razable(gen) && !e.evacuated(gen));
    e.advance(0.3); // a few ticks, nobody inside
    CHECK(e.evacuated(gen));
    for (int m = 0; m < kMaterials; ++m)
        CHECK(e.stock()[size_t(m)] == before[size_t(m)] + cost[size_t(m)] / 2);
    // The first facility lost: its store goes out of the stock.
    e.remove(first);
    CHECK(e.stock()[kPolycomp] == 0 && e.storeOf(first)[kPolycomp] == 0);
    // Gifts now go to the second.
    e.give(kDilithium, 10);
    CHECK(e.storeOf(second)[kDilithium] == 10);
    // A site cancelled: gone, its cost back; and no more than 10 going up.
    {
        e.addBuilt("construction-yard", -60000, 0);
        e.give(kDilithium, 5000), e.give(kThermoconc, 5000), e.give(kNitrium, 50000), e.give(kPolycomp, 500);
        const Stock had = e.stock();
        const int site = e.order("power-generator", 60000, 60000, 0, 0);
        CHECK(site && e.stock()[kDilithium] < had[kDilithium] && e.cancel(site) && !e.structure(site));
        CHECK(e.stock()[kDilithium] == had[kDilithium] && !e.cancel(1)); // (a finished building isn't a site)
        std::vector<int> sites;
        for (int i = 0; i < 11; ++i)
            sites.push_back(e.order("power-generator", 60000 + 20000.0f * float(i), 80000, 0, 0));
        CHECK(e.pendingBuilds() == 10 && sites[9] && !sites[10]);
        for (int id : sites)
            if (id)
                e.cancel(id);
    }
    // Without transports, a razed building's crew walk back to the hub's
    // pool, at 380 a second (40000 away: 105 s).
    const int bay0 = e.addBuilt("sickbay", 0, -40000);
    const int pool0 = e.pool();
    CHECK(e.raze(bay0) && e.walking() > 0 && e.pool() == pool0);
    e.advance(100);
    CHECK(e.walking() > 0);
    e.advance(6);
    CHECK(e.walking() == 0 && e.pool() > pool0);
    // With no hub, crew let go wait in their building, off its crew, for a
    // transport with nowhere to take them (STNW.exe 0x5e83c0); they die
    // with it.
    {
        Economy lone('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
        lone.setOfficers(0);
        const int hubId = lone.addBuilt("colony-hub", 0, 0);
        const int bay = lone.addBuilt("sickbay", 0, -20000);
        for (int i = 0; i < 200 && lone.structure(bay)->crew == 0; ++i)
            lone.advance(1);
        const int crew = lone.structure(bay)->crew;
        const int everyone = lone.people();
        CHECK(crew > 0);
        lone.remove(hubId);
        lone.setCrewTarget(bay, 0);
        CHECK(lone.structure(bay)->crew == 0 && lone.structure(bay)->awaiting == crew &&
              lone.people() == everyone - lone.dead());
        lone.advance(30);
        CHECK(lone.structure(bay)->awaiting == crew);
        const int dead = lone.dead();
        lone.remove(bay);
        CHECK(lone.dead() == dead + crew);
    }
    // With transports, an unarmed APC takes them out instead: the building
    // stands until they're aboard. With no hub with room for ten, they wait
    // inside (the call for a transport stays open, STNW.exe 0x5e85da), and
    // one comes once a hub has room.
    e.setTransports(true);
    const int bay1 = e.addBuilt("sickbay", 0, -60000);
    CHECK(e.raze(bay1)); // (those waiting for a ride count as on their way)
    e.advance(2);
    CHECK(!e.evacuated(bay1));
    CHECK(buildingType("colony-hub")->poolSlots - e.hub()->pool < 10); // (its pool all but full)
    CHECK(std::none_of(e.rides().begin(), e.rides().end(), [&](const Economy::Ride &r) { return r.from == bay1; }));
    {
        CHECK(e.structure(bay1)->awaiting > 0);
        e.addBuilt("accommodation", 20000, -80000), e.addBuilt("accommodation", 40000, -80000); // (16 out of the pool)
        e.advance(0.1);
        CHECK(e.structure(bay1)->awaiting == 0);
    }
    int ride = 0;
    for (const Economy::Ride &r : e.rides())
        if (r.from == bay1)
            ride = r.id;
    CHECK(ride != 0);
    e.rideLoaded(ride);
    e.advance(0.3);
    CHECK(e.evacuated(bay1));
    e.setTransports(false);
    // A building's crew die with it (the sickbay's DEAD); not a razed one's.
    const int bay = e.addBuilt("sickbay", 0, -20000);
    int crew = 0;
    for (const ColonyStructure &c : e.structures())
        if (c.id == bay)
            crew = c.crew;
    CHECK(crew > 0 && e.dead() == 1); // (the first storage facility's crew, lost with it)
    e.remove(bay);
    CHECK(e.dead() == 1 + crew);
}

// The sickbay's wards and the processor's plants (exe.md#upgrades-and-add-ons):
// a ward needs its hub or yard upgrade and raises the capacity by 5 as
// it's ordered; a plant needs its yard; both go with their building, the
// finished ward taking its 5 with it.
void testWardsAndPlants() {
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    Economy e('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
    e.addBuilt("colony-hub", 0, 0);
    e.addBuilt("construction-yard", 20000, 0);
    const int sickbay = e.addBuilt("sickbay", 0, 20000);
    const int processor = e.addBuilt("resource-processor", 20000, 20000);
    auto type = [](const char *id) { return *buildingType(id); };
    CHECK(!e.available(type("surgical-ward"))); // no improved hub yet
    CHECK(e.available(type("dilithium-plant")) && !e.available(type("thermoconc-plant")));
    e.addBuilt("colony-hub-upgrade", 0, 0);
    CHECK(e.available(type("surgical-ward")) && !e.available(type("null-g-ward")));
    const int cap = e.capacity();
    CHECK(e.order("surgical-ward", 0, 20000, 0, 0) != 0);
    CHECK(e.capacity() == cap + 5 && !e.available(type("surgical-ward")));
    CHECK(e.order("dilithium-plant", 20000, 20000, 0, 0) != 0);
    for (int i = 0; i < 2000 && !(e.has("surgical-ward") && e.has("dilithium-plant")); ++i)
        e.advance(0.05);
    CHECK(e.has("surgical-ward") && e.has("dilithium-plant"));
    e.remove(sickbay);
    CHECK(!e.has("surgical-ward") && e.capacity() == cap && e.available(type("surgical-ward")) == false);
    e.remove(processor);
    CHECK(!e.has("dilithium-plant"));
    // The Klingons have no training ward.
    CHECK(!type("training-ward").sides[1] && type("training-ward").sides[0]);
}

// Add-ons are each building's own (exe.md#upgrades-and-add-ons): a second
// sickbay takes wards of its own, a second processor plants of its own; a
// building lost takes only its own add-ons with it; a plant doubles what its
// own processor refines, each processor refining its own ore.
void testAddOnsPerBuilding() {
    auto type = [](const char *id) -> const BuildingType & { return *buildingType(id); };
    // Magnesite (kind 5) in block 2,3 holding 30, nothing else.
    ColonyMap map;
    map.depositKind = [](int bx, int by) { return bx == 2 && by == 3 ? 5 : 0; };
    map.depositAmount = [](int bx, int by) { return bx == 2 && by == 3 ? 30 : 0; };
    auto colony = [&](Economy &e, int &sb1, int &sb2, int &p1, int &p2) {
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("colony-hub-upgrade", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        e.addBuilt("construction-yard-upgrade", 20000, 0);
        e.addBuilt("construction-yard-advanced", 20000, 0);
        sb1 = e.addBuilt("sickbay", 0, 20000);
        sb2 = e.addBuilt("sickbay", 40000, 20000);
        p1 = e.addBuilt("resource-processor", 20000, 20000);
        p2 = e.addBuilt("resource-processor", 60000, 20000);
    };
    auto run = [](Economy &e, double seconds) {
        for (double t = 0; t < seconds; t += 0.25)
            e.advance(0.25);
    };
    const Stock rich{5000, 5000, 5000, 5000, 5000, 5000};
    {
        Economy e('F', rich, 50, map);
        int sb1 = 0;
        int sb2 = 0;
        int p1 = 0;
        int p2 = 0;
        colony(e, sb1, sb2, p1, p2);
        const BuildingType &ward = type("surgical-ward");
        CHECK(e.availableOn(ward, sb1) && e.availableOn(ward, sb2) && !e.availableOn(ward, p1));
        CHECK(e.hostFor(ward) == sb1 && e.hostFor(ward, sb2) == sb2 && e.hostFor(ward, p1) == sb1);
        const int cap = e.capacity();
        CHECK(e.order("surgical-ward", 0, 20000, 0, 0) != 0);
        CHECK(!e.availableOn(ward, sb1) && e.availableOn(ward, sb2) && e.available(ward));
        CHECK(e.hostFor(ward, sb1) == sb2);
        CHECK(e.order("surgical-ward", 0, 20000, 0, 0) == 0); // once to a building
        CHECK(e.order("surgical-ward", 40000, 20000, 0, 0) != 0);
        CHECK(e.capacity() == cap + 10 && !e.available(ward));
        // The second processor's plant; the first can still take its own.
        CHECK(e.order("dilithium-plant", 60000, 20000, 0, 0) != 0);
        CHECK(e.availableOn(type("dilithium-plant"), p1) && !e.availableOn(type("dilithium-plant"), p2));
        for (int i = 0; i < 4000 && !(e.fittedOn("surgical-ward", sb1) && e.fittedOn("surgical-ward", sb2) &&
                                      e.fittedOn("dilithium-plant", p2));
             ++i)
            e.advance(0.05);
        CHECK(e.fittedOn("surgical-ward", sb1) && e.fittedOn("surgical-ward", sb2));
        CHECK(e.fittedOn("dilithium-plant", p2) && !e.fittedOn("dilithium-plant", p1));
        // The first sickbay lost: its ward with it (its 5 back), the
        // second's stays; it can't be ordered again on a sickbay that has it.
        e.remove(sb1);
        CHECK(e.capacity() == cap + 5 && e.fittedOn("surgical-ward", sb2) && !e.available(ward));
        CHECK(std::count_if(e.structures().begin(), e.structures().end(),
                            [](const ColonyStructure &s) { return s.type == "surgical-ward"; }) == 1);
        // A processor lost takes its own plant only.
        e.remove(p1);
        CHECK(e.fittedOn("dilithium-plant", p2));
        e.remove(p2);
        CHECK(!e.has("dilithium-plant"));
    }
    // Refining: the block's magnesite into nitrium, about 110 stock units
    // (testEconomy), doubled only by a nitrium plant on the processor
    // that refines it.
    auto refined = [&](bool onFirst) {
        Economy e('F', rich, 50, map);
        int sb1 = 0;
        int sb2 = 0;
        int p1 = 0;
        int p2 = 0;
        colony(e, sb1, sb2, p1, p2);
        const ColonyStructure *host = e.structure(onFirst ? p1 : p2);
        CHECK(host && e.order("nitrium-plant", host->x, host->y, 0, 0) != 0);
        for (int i = 0; i < 4000 && !e.fittedOn("nitrium-plant", onFirst ? p1 : p2); ++i)
            e.advance(0.05);
        const int before = e.stock()[kNitrium];
        CHECK(e.order("mining-station", 5 * kTile, 7 * kTile, 5, 7) != 0);
        run(e, 400);
        return e.stock()[kNitrium] - before;
    };
    const int single = refined(false);
    const int doubled = refined(true);
    CHECK(single >= 100 && single <= 120);
    CHECK(doubled >= 200 && doubled <= 240);
    if (single < 100 || single > 120 || doubled < 200 || doubled > 240)
        std::printf("  refined %d (plant on the second processor), %d (on the first)\n", single, doubled);
    // Each processor refines its own ore with its own plants
    // (exe.md#the-economy). Ore goes to the first processor with its crew;
    // without crew a processor takes none but still refines what it holds.
    // plants: on the first, the second; firstCrewless: from the start;
    // firstLeaves: once it holds the ore. Returns the nitrium made and the
    // most ore the second held.
    auto perProcessor = [&](bool onFirst, bool onSecond, bool firstCrewless, bool firstLeaves) {
        Economy e('F', rich, 50, map);
        int sb1 = 0;
        int sb2 = 0;
        int p1 = 0;
        int p2 = 0;
        colony(e, sb1, sb2, p1, p2);
        for (const auto &[on, p] : {std::pair{onFirst, p1}, std::pair{onSecond, p2}}) {
            const ColonyStructure *host = e.structure(p);
            CHECK(!on || (host && e.order("nitrium-plant", host->x, host->y, 0, 0) != 0));
        }
        for (int i = 0; i < 4000 && !((!onFirst || e.fittedOn("nitrium-plant", p1)) &&
                                      (!onSecond || e.fittedOn("nitrium-plant", p2)));
             ++i)
            e.advance(0.05);
        if (firstCrewless)
            e.setCrewTarget(p1, 0);
        const int before = e.stock()[kNitrium];
        CHECK(e.order("mining-station", 5 * kTile, 7 * kTile, 5, 7) != 0);
        float second = 0;
        bool dry = false;
        for (int i = 0; i < 1600; ++i) {
            for (const ScriptEvent &x : e.advance(0.25))
                if (x.kind == "mine-exhausted" && firstLeaves && !dry) {
                    dry = true;
                    CHECK(e.oreStock(p1)[4] > 1 && e.oreStock(p2)[4] == 0);
                    e.setCrewTarget(p1, 0);
                }
            second = std::max(second, e.oreStock(p2)[4]);
        }
        CHECK(e.oreStock()[4] < 0.01f);
        return std::pair{e.stock()[kNitrium] - before, second};
    };
    // The first crewless: the second takes the ore, its plant doubling it.
    const auto [bySecond, secondHeld] = perProcessor(false, true, true, false);
    CHECK(bySecond >= 200 && bySecond <= 240 && secondHeld > 0);
    // Its plant on the first only: the second refines it once.
    const auto [onlyFirst, held2] = perProcessor(true, false, true, false);
    CHECK(onlyFirst >= 100 && onlyFirst <= 120 && held2 > 0);
    // The first, its crew gone once it holds the ore, refines it all with
    // its own plant (the second, plantless, gets none of it).
    const auto [kept, none] = perProcessor(true, false, false, true);
    CHECK(kept >= 200 && kept <= 240 && none == 0);
    if (bySecond < 200 || bySecond > 240 || onlyFirst < 100 || onlyFirst > 120 || kept < 200 || kept > 240)
        std::printf("  per processor: %d, %d, %d\n", bySecond, onlyFirst, kept);
}

void testEconomyFixes() {
    auto run = [](Economy &e, double seconds) {
        std::vector<ScriptEvent> all;
        for (double t = 0; t < seconds - 1e-9; t += 0.05)
            for (ScriptEvent &x : e.advance(0.05))
                all.push_back(std::move(x));
        return all;
    };
    const Stock rich{5000, 10000, 23000, 5000, 40000, 50000};
    ColonyMap bare;
    bare.depositKind = [](int, int) { return 0; };
    bare.depositAmount = [](int, int) { return 0; };
    // A transporter pad holds no one (its constructors give it no people
    // capacity, STNW.exe: the barracks code it shares does nothing): the
    // hub keeps everyone, and crew asked for walk from the hub.
    {
        Economy e('F', rich, 50, bare);
        e.setOfficers(0);
        const int hub = e.addBuilt("colony-hub", 0, 0);
        const int before = e.structure(hub)->pool;
        const int everyone = e.people();
        const int pad = e.addBuilt("transporter-pad", 19000, 0);
        CHECK(e.structure(pad)->pool == 0 && e.structure(hub)->pool == before && e.people() == everyone);
        run(e, 60);
        CHECK(e.structure(pad)->pool == 0 && e.people() == everyone);
    }
    // An accommodation block houses no one (STNW.exe never puts anyone in
    // its pool): the hub keeps its people, and the block razed sends only
    // its own crew home; nobody dies with it.
    {
        Economy e('F', rich, 50, bare);
        e.setOfficers(0);
        const int hub = e.addBuilt("colony-hub", 0, 0);
        const int acc = e.addBuilt("accommodation", 20000, 0);
        const int housed = e.structure(hub)->pool;
        CHECK(e.structure(acc)->pool == 0 && housed > 0);
        run(e, 120);
        CHECK(e.structure(acc)->pool == 0);
        CHECK(e.raze(acc) && e.people() == 150);
        run(e, 30);
        e.remove(acc);
        CHECK(e.dead() == 0 && e.people() == 150);
    }
    // A yard razed keeps its job (waiting for crew that won't come) and
    // isn't held up by it; one rolling out holds it up until it's out.
    {
        Economy e('F', rich, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        const int y3 = e.addBuilt("vehicle-yard", 40000, 20000);
        CHECK(e.orderVehicle(*vehicleType(56)));
        run(e, 0.1);
        CHECK(e.vehicleJobs().size() == 1 && e.vehicleJobs()[0].yard == y3);
        CHECK(e.raze(y3) && e.vehicleJobs().size() == 1);
        run(e, 0.5);
        CHECK(e.evacuated(y3));
        e.remove(y3);
        CHECK(e.vehicleJobs().size() == 1 && e.vehicleJobs()[0].yard == 0); // waiting again
        const int y4 = e.addBuilt("vehicle-yard", 60000, 20000);
        CHECK(e.cancelVehicle(e.vehicleJobs()[0].id));
        CHECK(e.orderVehicle(*vehicleType(97))); // (a scout: no work, rolling out at once)
        run(e, 0.1);
        CHECK(e.raze(y4) && e.vehicleJobs().size() == 1);
        run(e, 1);
        CHECK(!e.evacuated(y4));
        run(e, 6);
        CHECK(e.takeVehicles().size() == 1 && e.evacuated(y4));
    }
    // A building without a worker bee asks for one (priority 2, once),
    // reported at most every 600 ms while the yard can't pay; the bee the
    // yard makes is the economy's own and goes straight to it.
    {
        Economy e('F', {}, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        e.addBuilt("vehicle-yard", 40000, 0);
        e.setBees(4, 2, 0);
        e.addBuilt("resource-processor", 0, 20000);
        const auto told = run(e, 20);
        const auto shorts =
            std::count_if(told.begin(), told.end(), [](const ScriptEvent &x) { return x.kind == "short-resources"; });
        CHECK(shorts >= 32 && shorts <= 34);
        CHECK(e.vehicleJobs().size() == 1 && e.vehicleJobs()[0].yard == 0);
        Economy b('F', rich, 50, bare);
        b.setBees(0, 0, 0); // (before the colony: no free worker bees)
        b.addBuilt("colony-hub", 0, 0);
        b.addBuilt("construction-yard", 20000, 0);
        b.addBuilt("vehicle-yard", 40000, 0);
        const int proc = b.addBuilt("resource-processor", 0, 20000);
        // (The yards ask too, being the same kind of agent.)
        run(b, 0.1);
        CHECK(b.vehicleJobs().size() == 3 && b.vehicleJobs()[2].type == 12 && b.vehicleJobs()[2].priority == 2 &&
              b.vehicleJobs()[2].asker == proc);
        run(b, 31);
        CHECK(b.takeVehicles().empty() && b.vehicleJobs().empty());
        CHECK(std::any_of(b.bees().begin(), b.bees().end(),
                          [&](const Economy::Bee &x) { return x.worker && x.site == proc; }));
        b.setBees(0, 0, 0); // (the counts given later leave worker bees be)
        CHECK(std::count_if(b.bees().begin(), b.bees().end(), [](const Economy::Bee &x) { return x.worker; }) == 3);
    }
    // A processor's ore and goods are its own, lost with it.
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return bx == 1 && by == 1 ? 2 : 0; };
    ore.depositAmount = [](int, int) { return 300; };
    auto oreTotal = [](const Economy &e) {
        const auto s = e.oreStock();
        return std::accumulate(s.begin(), s.end(), 0.0f);
    };
    {
        Economy e('F', rich, 50, ore);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 0, 0);
        const int p1 = e.addBuilt("resource-processor", 0, 0);
        const int p2 = e.addBuilt("resource-processor", 0, 0);
        e.addBuilt("mining-station", 1.5f * 16384, 1.5f * 16384);
        run(e, 5);
        // (All at the first, the first that takes it.)
        const float held = oreTotal(e);
        const auto atFirst = e.oreStock(p1);
        CHECK(held > 0 && held == std::accumulate(atFirst.begin(), atFirst.end(), 0.0f));
        // The second's store goes with it; the first keeps its own.
        e.remove(p2);
        CHECK(oreTotal(e) == held);
        e.remove(p1);
        CHECK(oreTotal(e) == 0);
    }
    // A mine doesn't work without its crew. A processor without crew
    // takes no ore, but refines what it holds (the game's refining asks
    // for no crew).
    {
        Economy e('F', rich, 50, ore);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 0, 0);
        e.addBuilt("resource-processor", 0, 0);
        const int mine = e.addBuilt("mining-station", 1.5f * 16384, 1.5f * 16384);
        e.setCrewTarget(mine, 0);
        const Stock had = e.stock();
        run(e, 5);
        CHECK(oreTotal(e) == 0 && e.stock() == had);
        Economy f('F', rich, 50, ore);
        f.addBuilt("colony-hub", 0, 0);
        f.addBuilt("construction-yard", 0, 0);
        const int fproc = f.addBuilt("resource-processor", 0, 0);
        f.addBuilt("mining-station", 1.5f * 16384, 1.5f * 16384);
        run(f, 3);
        CHECK(oreTotal(f) > 2);
        f.setCrewTarget(fproc, 0);
        const Stock some = f.stock();
        run(f, 60);
        CHECK(oreTotal(f) == 0 && f.stock()[kPolycomp] > some[kPolycomp]);
    }
    // Building orders wait for room in the colony (not upgrades).
    {
        Economy e('F', rich, 3, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        e.addBuilt("power-generator", 40000, 0);
        CHECK(e.colonySize() == 3 && !e.order("power-generator", 60000, 0, 0, 0));
        e.addBuilt("colony-hub-upgrade", 0, 0); // (the improved yard's prerequisite)
        CHECK(e.order("construction-yard-upgrade", 20000, 0, 0, 0));
    }
    // The storage facility: a type of its own, with its buffer, crew and
    // officer; free, and in the build menu once the processor stands (the
    // Klingons' once their yard does too).
    {
        const BuildingType *t = buildingType("storage-facility");
        CHECK(t && t->orderable && t->crewSlots == 1 && t->speciality == 8 && t->bufferCap > 0);
        CHECK(t && t->costFor('F') == Stock{} && t->costFor('K') == Stock{});
        Economy e('F', rich, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        CHECK(t && !e.available(*t));
        e.addBuilt("resource-processor", 40000, 0);
        const int sf = e.addBuilt("storage-facility", 20000, 0);
        CHECK(t && e.available(*t) && e.efficiency(*e.structure(sf)) > 0 && e.structure(sf)->crew == 1);
        CHECK(e.colonySize() == 3 && e.stock() == rich);
        Economy k('K', rich, 50, bare);
        k.addBuilt("colony-hub", 0, 0);
        k.addBuilt("resource-processor", 40000, 0);
        CHECK(t && !k.available(*t));
        k.addBuilt("construction-yard", 60000, 0);
        CHECK(t && k.available(*t));
    }
    // Crew asked for again from the hub: in the building at once, with
    // nothing on its way; with the hub's last one, they wait for a
    // transport (STNW.exe 0x5ea44e, 0x5ea0ff).
    {
        Economy e('F', rich, 50, bare);
        e.setOfficers(0);
        const int hub = e.addBuilt("colony-hub", 0, 0);
        const int bay = e.addBuilt("sickbay", 0, 20000);
        e.setCrewTarget(bay, 0);
        e.setCrewTarget(bay, 1);
        CHECK(e.structure(bay)->coming.empty() && e.structure(bay)->crew == 1 && e.structure(hub)->pool == 149);
    }
    // Life support: nothing drawn once the hub is gone.
    {
        Economy e('F', rich, 50, bare);
        const int hub = e.addBuilt("colony-hub", 0, 0);
        run(e, 1);
        CHECK(e.lifeSupportPower() > 0);
        e.remove(hub);
        run(e, 1);
        CHECK(e.lifeSupportPower() == 0);
    }
}

// A script's spawn (and the colony's buildings) take the side's own type
// of the name, else the first: K12's containment device is the
// Klingons' 207, not the Federation's 118.
void testSpawnOwnType() {
    CHECK(typeNamed("containment-device", 'K')->id == 207 && typeNamed("containment-device", 'R')->id == 208);
    CHECK(typeNamed("containment-device", 'F')->id == 118 && typeNamed("containment-device", 'X')->id == 118);
    CHECK(typeNamed("containment-device", 'K', true)->id == 207 && !typeNamed("no-such-thing", 'K'));
    std::vector<MissionScript> parsed;
    CHECK(
        !parseMissionScripts("mission F1 F\non start\n  spawn klingon containment-device 1 410 220 device\n", parsed));
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    World w(t);
    AiSides ai("F1", 0, w);
    ai.start();
    ScriptEffects fx(0, w, &ai, nullptr, &parsed[0]);
    fx.apply("spawn", "klingon containment-device 1 410 220 device");
    int found = 0;
    for (const Unit &u : w.units())
        if (u.label == "device")
            ++found;
    for (const Unit &u : w.units())
        if (u.label == "device")
            CHECK(u.type == 207 && u.slot == 1);
    CHECK(found == 1);
}

// The yards' orders (exe.md#vehicle-production, #bees): one list for the
// side, each yard taking one job, the highest priority first (a
// building's worker bee, 2, before the player's orders, 1), oldest first;
// paid as a yard starts on it. A yard lost loses its job, unpaid back, the
// order waiting again in its place, paid again by the next yard; with no
// yard left the orders wait. A cancel gives back what was paid. Bees go
// home to the first hub made that takes them.
void testYardOrders() {
    ColonyMap bare;
    bare.depositKind = [](int, int) { return 0; };
    bare.depositAmount = [](int, int) { return 0; };
    const Stock rich{5000, 10000, 23000, 5000, 40000, 50000};
    auto run = [](Economy &e, double seconds) {
        std::vector<std::pair<int, int>> out;
        for (double t = 0; t < seconds - 1e-9; t += 0.05) {
            e.advance(0.05);
            for (const auto &v : e.takeVehicles())
                out.push_back(v);
        }
        return out;
    };
    const VehicleType &apc = *vehicleType(56); // 240 x 300 units: 15 s, then 9.5 s out
    auto jobs = [](const Economy &e) { return e.vehicleJobs(); };
    // A building's worker bee comes before the player's waiting order, made
    // for it and sent straight to it, whatever the colony's size.
    {
        Economy e('F', rich, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        const int yard = e.addBuilt("vehicle-yard", 0, 20000);
        e.addBuilt("storage-facility", -20000, 0);
        e.setBees(4, 0, 0); // (the yards and storage their free worker bees)
        CHECK(e.orderVehicle(apc) && e.orderVehicle(apc));
        CHECK(e.stock()[kTransalumin] == 5000); // nothing paid yet
        run(e, 0.1);
        CHECK(jobs(e).size() == 2 && jobs(e)[0].yard == yard && jobs(e)[1].yard == 0);
        CHECK(e.stock()[kTransalumin] == 4999 && e.stock()[kDuranium] == 49970); // the first paid as it starts
        const int proc = e.addBuilt("resource-processor", 20000, 20000);         // no worker bee in the hub
        run(e, 0.1);
        CHECK(jobs(e).size() == 3 && jobs(e)[2].asker == proc && jobs(e)[2].priority == 2 && jobs(e)[2].yard == 0);
        run(e, 25); // (the list keeps its order: the second order, then the bee)
        CHECK(jobs(e).size() == 2 && jobs(e)[0].type == 56 && jobs(e)[0].yard == 0 && jobs(e)[1].type == 12 &&
              jobs(e)[1].yard == yard);
        const size_t workers = e.bees().size();
        for (int i = 0; i < 300 && e.bees().size() == workers; ++i)
            run(e, 0.05);
        run(e, 0.05); // (the yard free again the tick after)
        bool bound = true;
        for (const Economy::Bee &b : e.bees())
            bound &= !b.worker || b.site != 0; // (never the hub's: straight to the processor)
        CHECK(e.bees().size() == workers + 1 && bound && e.bees().back().site == proc);
        CHECK(jobs(e).size() == 1 && jobs(e)[0].type == 56 && jobs(e)[0].yard == yard);
        // At the size limit the player can't order, but a building's
        // worker bee is still made.
        Economy f('F', rich, 4, bare);
        f.addBuilt("colony-hub", 0, 0);
        f.addBuilt("construction-yard", 20000, 0);
        f.addBuilt("vehicle-yard", 0, 20000);
        f.addBuilt("storage-facility", -20000, 0);
        f.setBees(4, 0, 0);
        const int fp = f.addBuilt("resource-processor", 20000, 20000);
        CHECK(!f.orderVehicle(apc));
        run(f, 12);
        CHECK(std::any_of(f.bees().begin(), f.bees().end(),
                          [&](const Economy::Bee &b) { return b.worker && b.site == fp; }));
    }
    // A yard lost mid-job: its order back where it was, before one given
    // since, nothing paid back; the next yard free starts it again and
    // pays again. The vehicle half made still counts in COLONY SIZE.
    {
        Economy e('F', rich, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        const int y1 = e.addBuilt("vehicle-yard", 0, 20000);
        const int y2 = e.addBuilt("vehicle-yard", 20000, 20000);
        e.addBuilt("storage-facility", -20000, 0);
        e.setBees(4, 0, 0);
        CHECK(e.orderVehicle(apc) && e.orderVehicle(apc));
        run(e, 5);
        CHECK(jobs(e).size() == 2 && jobs(e)[0].yard == y1 && jobs(e)[1].yard == y2);
        const int first = jobs(e)[0].id;
        const Stock paid = e.stock();
        CHECK(paid[kTransalumin] == 4998);
        const int size = e.colonySize();
        e.remove(y1);
        CHECK(jobs(e)[0].id == first && jobs(e)[0].yard == 0 && jobs(e)[0].work == jobs(e)[0].total);
        // (The yard gone, its job no longer at a yard; the vehicle half made
        // and the yard's own worker bee docked in it deleted, not killed.)
        CHECK(e.stock() == paid && e.colonySize() == size - 1 - 1 + 2);
        CHECK(e.orderVehicle(apc));
        run(e, 15);
        CHECK(jobs(e).size() == 3 && jobs(e)[0].yard == 0); // y2 still busy
        run(e, 10);
        CHECK(jobs(e).size() == 2 && jobs(e)[0].id == first && jobs(e)[0].yard == y2 && jobs(e)[1].yard == 0);
        CHECK(e.stock()[kTransalumin] == 4997);
    }
    // No yard left: the orders wait, not dropped nor paid back, for the
    // next yard.
    {
        Economy e('F', rich, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        const int y = e.addBuilt("vehicle-yard", 0, 20000);
        e.addBuilt("storage-facility", -20000, 0);
        e.setBees(4, 0, 0);
        CHECK(e.orderVehicle(apc));
        run(e, 1);
        e.remove(y);
        CHECK(!e.orderVehicle(apc)); // (no yard to order of)
        run(e, 30);
        CHECK(jobs(e).size() == 1 && jobs(e)[0].yard == 0 && e.stock()[kTransalumin] == 4999);
        // (The new yard's own worker bee first: it asks too.)
        const int y2 = e.addBuilt("vehicle-yard", 20000, 20000);
        run(e, 0.1);
        CHECK(jobs(e).size() == 2 && jobs(e)[0].yard == 0 && jobs(e)[1].asker == y2 && jobs(e)[1].yard == y2);
        run(e, 10);
        CHECK(jobs(e).size() == 1 && jobs(e)[0].yard == y2 && e.stock()[kTransalumin] == 4997);
    }
    // A cancel: a waiting order costs nothing, one started gives its whole
    // cost back; not one rolling out, nor a building's worker bee.
    {
        Economy e('F', rich, 50, bare);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        e.addBuilt("vehicle-yard", 0, 20000);
        e.addBuilt("storage-facility", -20000, 0);
        e.setBees(4, 0, 0);
        const Stock before = e.stock();
        CHECK(e.orderVehicle(apc) && e.orderVehicle(apc));
        run(e, 1);
        const Stock paid = e.stock();
        CHECK(paid != before);
        CHECK(e.cancelVehicle(jobs(e)[1].id) && e.stock() == paid);
        CHECK(e.cancelVehicle(jobs(e)[0].id) && e.stock() == before && jobs(e).empty());
        CHECK(e.orderVehicle(*vehicleType(97))); // (a scout: no work, rolling out at once)
        run(e, 0.1);
        CHECK(jobs(e).size() == 1 && jobs(e)[0].rollout >= 0 && !e.cancelVehicle(jobs(e)[0].id));
        e.addBuilt("resource-processor", 20000, 20000);
        run(e, 0.1);
        CHECK(jobs(e).size() == 2 && jobs(e)[1].asker && !e.cancelVehicle(jobs(e)[1].id));
    }
    // Two hubs: the bees home in the first leave from it, and go home to
    // the second while the first is dying (no hit points left).
    {
        Economy e('F', rich, 50, bare);
        const int h1 = e.addBuilt("colony-hub", 0, 0);
        const int h2 = e.addBuilt("colony-hub", 40000, 0);
        e.addBuilt("construction-yard", 20000, 0);
        e.setBees(4, 0, 0);
        CHECK(e.hub() && e.hub()->id == h1);
        CHECK(std::all_of(e.bees().begin(), e.bees().end(),
                          [&](const Economy::Bee &b) { return b.hub == h1 || !b.home; }));
        e.setHealth(h1, 0);
        CHECK(e.hub() && e.hub()->id == h2);
        CHECK(e.order("power-generator", 20000, 20000, 0, 0));
        run(e, 1);
        CHECK(std::count_if(e.bees().begin(), e.bees().end(),
                            [](const Economy::Bee &b) { return !b.cargo && !b.worker && !b.home; }) == 4);
        run(e, 120);
        CHECK(e.has("power-generator"));
        CHECK(std::all_of(e.bees().begin(), e.bees().end(),
                          [&](const Economy::Bee &b) { return b.worker || (b.home && b.hub == h2); }));
    }
}

// R1's rival base (exe.md, the natives' types): type 153 is the rival
// Romulans' power generator (model rps1), and the script's watch on it
// hears it destroyed by that name.
void testRivalPowerGenerator() {
    const CombatType *t = combatType(153);
    CHECK(t && std::string_view(t->name) == "power-generator" && t->race == 'V' && t->building);
    Unit u;
    u.side = 'V', u.slot = 4, u.name = t ? t->name : "", u.type = 153;
    const auto names = scriptNames(u, 2);
    CHECK(std::find(names.begin(), names.end(), "rival-power-generator") != names.end());
    MissionRun r1(*findMissionScript("R1", 'R'), nullptr);
    const auto out = r1.fire({"destroyed", {"rival-power-generator"}});
    CHECK(std::any_of(out.begin(), out.end(), [](const MissionRun::Output &o) {
        return o.text == "The rival Romulans' power generator is destroyed.";
    }));
}

// The lookups and caches the simulation's hot paths use give what the
// plain scans did: type by id and by name, repairs forgetting units that
// are gone, the AI's counts noticing each kind of change.
void testLookupsAndCaches() {
    // Types by id: each one's own, none for ids not in the table.
    int types = 0;
    for (int id = -5; id < 400; ++id)
        if (const CombatType *t = combatType(id)) {
            CHECK(t->id == id);
            ++types;
        }
    CHECK(types > 100 && !combatType(-1) && !combatType(0) && !combatType(100000) && !combatType(-100000));
    CHECK(std::string_view(combatType(8)->name) == "phaser-tank");
    // By name: the race's own, else the first by id.
    auto scan = [](std::string_view name, char race, bool buildingsOnly) -> const CombatType * {
        const CombatType *first = nullptr;
        for (int id = 1; id < 330; ++id)
            if (const CombatType *t = combatType(id); t && name == t->name && (t->building || !buildingsOnly)) {
                if (t->race == race)
                    return t;
                if (!first)
                    first = t;
            }
        return first;
    };
    for (int id = 1; id < 330; ++id)
        if (const CombatType *t = combatType(id))
            for (char race : std::string_view("FKRTMHOEV?"))
                for (bool only : {false, true})
                    CHECK(typeNamed(t->name, race, only) == scan(t->name, race, only));
    CHECK(!typeNamed("no-such-type", 'F') && !typeNamed("", 'F'));

    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    // Repairs: a unit gone leaves nothing behind in the save.
    auto repairsSave = [&](bool firstDamaged) {
        World w(t);
        const int a = spawnObject(w, 0, 'F', *combatType(8), 100000, 100000, {});
        const int b = spawnObject(w, 0, 'F', *combatType(8), 140000, 100000, {});
        const int hub = spawnObject(w, 0, 'F', *combatType(23), 100000, 140000, {});
        spawnObject(w, 0, 'F', *combatType(77), 140000, 140000, {});
        if (firstDamaged)
            w.unit(a)->hp = 10;
        w.unit(b)->hp = 10;
        w.unit(hub)->hp = 300;
        Repairs r(w);
        for (int i = 0; i < 20; ++i)
            r.tick();
        w.remove(a);
        for (int i = 0; i < 20; ++i)
            r.tick();
        CHECK(w.unit(b)->hp == 11 && w.unit(hub)->hp > 300);
        save::Serializer out = save::Serializer::saver();
        r.syncState(out);
        return out.take();
    };
    CHECK(repairsSave(true) == repairsSave(false));

    // The AI's counts: a label, a building held and a unit gone each told.
    World w(t);
    AiSides ai("F1", 0, w);
    ai.start();
    ai.observe({});
    CHECK(ai.observe({}).empty());
    auto count = [](const std::vector<ScriptEvent> &ev, const std::string &what, const std::string &n) {
        return std::any_of(ev.begin(), ev.end(), [&](const ScriptEvent &e) {
            return e.kind == "count" && e.args.size() == 2 && e.args[0] == what && e.args[1] == n;
        });
    };
    Unit *tank = nullptr;
    Unit *building = nullptr;
    for (const Unit &u : w.units()) {
        Unit *m = w.unit(u.id);
        if (u.slot == 1 && !u.building && !tank)
            tank = m;
        if (u.slot == 1 && u.building && u.built >= 1 && u.name != "colony-hub" && !building)
            building = m;
    }
    CHECK(tank && building);
    if (!tank || !building)
        return;
    tank->label = "perf-test-label";
    CHECK(count(ai.observe({}), "perf-test-label", "1"));
    CHECK(ai.observe({}).empty());
    // A save loaded: nothing new to tell.
    {
        save::Serializer out = save::Serializer::saver();
        ai.syncState(out);
        const std::vector<uint8_t> bytes = out.take();
        save::Serializer in = save::Serializer::loader(bytes);
        ai.syncState(in);
        CHECK(in.ok() && ai.observe({}).empty());
    }
    building->heldBy = 0;
    const auto held = ai.observe({});
    CHECK(std::any_of(held.begin(), held.end(), [](const ScriptEvent &e) {
        return e.kind == "count" && e.args.size() == 2 &&
               (e.args[0] == "klingon-small-buildings" || e.args[0] == "klingon-large-buildings");
    }));
    building->heldBy = -1;
    CHECK(!ai.observe({}).empty());
    const Unit gone = *tank;
    w.remove(gone.id);
    WorldEvent killed;
    killed.kind = WorldEvent::kDestroyed;
    killed.what = gone;
    const auto after = ai.observe({killed});
    CHECK(count(after, "perf-test-label", "0"));
    CHECK(ai.observe({}).empty());
}

// Power short (exe.md#the-economy): class 1 (vehicle yard, transporter pad,
// sickbay, shield generator, both turrets) is served whole first, class 2
// (security center; the Federation's storage facility, the others'
// processor) shares what's left in proportion, class 3 gets what's left
// after that. And life support, before them all: the pool credited grant x
// 16.384 x the hub's efficiency, so the whole request fills it exactly; the
// power it took read afresh each tick (none once the hub is gone).
void testPowerClassesAndLifeSupport() {
    auto run = [](Economy &e, double seconds) {
        for (double t = 0; t < seconds - 1e-9; t += 0.05)
            e.advance(0.05);
    };
    const Stock rich{5000, 10000, 23000, 5000, 40000, 50000};
    ColonyMap bare;
    bare.depositKind = [](int, int) { return 0; };
    bare.depositAmount = [](int, int) { return 0; };
    const char *first[] = {"vehicle-yard",     "transporter-pad",  "sickbay",
                           "shield-generator", "defensive-weapon", "defensive-artillery"};
    for (char side : {'F', 'K'}) {
        Economy e(side, rich, 90, bare);
        e.addBuilt("colony-hub", 0, 0);
        // 2200 a tick: after life support's 183, enough for class 1's 1520
        // and part of class 2's, once the reserve has run dry.
        for (int i = 0; i < 3; ++i)
            e.addBuilt("power-generator", 20000.0f * float(i + 1), 0);
        std::map<std::string, int> ids;
        float y = 20000;
        for (const char *t : first)
            ids[t] = e.addBuilt(t, 0, y += 20000);
        for (const char *t : {"security-center", "storage-facility", "resource-processor", "science-station"})
            ids[t] = e.addBuilt(t, 40000, y += 20000);
        e.addBuilt("science-station", 60000, y);
        if (side == 'K') // (its processor asks less than a storage facility)
            e.addBuilt("security-center", 80000, y);
        run(e, 120);
        CHECK(e.reserve() < 0.01f && e.demandMet() < 0.9f);
        auto got = [&](const char *t) { return e.structure(ids[t])->supply; };
        for (const char *t : first)
            CHECK(got(t) == 1);
        const char *second = side == 'F' ? "storage-facility" : "resource-processor";
        const char *third = side == 'F' ? "resource-processor" : "storage-facility";
        CHECK(got("security-center") > 0.05f && got("security-center") < 0.95f);
        CHECK(std::abs(got(second) - got("security-center")) < 0.01f);
        CHECK(got(third) < 0.05f && got("science-station") < 0.05f);
    }
    // Life support: 150 people use 2400 a tick; the hub (0.8, no officer)
    // asks 2400 / 16.384 / 0.8 = 183.1 and that fills the pool to the top.
    {
        Economy e('F', rich, 50, bare);
        const int hub = e.addBuilt("colony-hub", 0, 0);
        const int gen = e.addBuilt("power-generator", 20000, 0);
        run(e, 1);
        CHECK(std::abs(e.efficiency(*e.structure(hub)) - 0.8f) < 1e-6f);
        CHECK(std::abs(e.lifeSupportPower() - 2400 / 16.384f / 0.8f) < 0.01f);
        CHECK(e.lifeSupport() == 1 && e.lifeDemandMet() == 1);
        // With an officer (1.2) it asks less, and still fills it.
        e.setOfficer(hub, 1);
        run(e, 1);
        CHECK(std::abs(e.lifeSupportPower() - 2400 / 16.384f / 1.2f) < 0.01f && e.lifeSupport() == 1);
        // The hub gone: nothing drawn, and nothing of it in the
        // generator's consumption.
        e.remove(hub);
        run(e, 0.05);
        CHECK(e.lifeSupportPower() == 0 && e.consumption() == 0 && e.structure(gen));
    }
}

// A native factory's unit rolls out where its dock leaves it: F1's Taubat,
// their vehicles gone, ask their hangars (tw.geo: DEPARTURE 5617 out
// along -y) for their patrols' units.
void testFactoryRollOut() {
    CHECK(AiSides::factoryModels() == (std::vector<std::string>{"geo/bad/tw.geo", "geo/bad/mport.geo"}));
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    World w(t);
    AiSides ai("F1", 0, w);
    std::vector<std::string> asked;
    ai.setDocks([&](const std::string &model) {
        asked.push_back(model);
        Economy::DockPoints d;
        d.known = model == "geo/bad/tw.geo";
        d.departure = {70, -5617, 2002};
        return d;
    });
    ai.start();
    std::vector<int> gone;
    std::vector<std::pair<float, float>> hangars;
    for (const Unit &u : w.units())
        if (u.slot == 3 && !u.building)
            gone.push_back(u.id);
        else if (u.slot == 3 && u.type == 115)
            hangars.push_back({u.x, u.y});
    for (int id : gone)
        w.remove(id);
    CHECK(!hangars.empty());
    int made = 0;
    int atDock = 0;
    for (int i = 0; i < 600 && !made; ++i) {
        ai.advance(0.05);
        for (const Unit &u : w.units())
            if (u.slot == 3 && !u.building) {
                ++made;
                for (const auto &[hx, hy] : hangars)
                    atDock += maths::hypot(u.x - (hx + 70), u.y - (hy - 5617)) < 1;
            }
    }
    // (The hangar's dock asked for; the colonies' bees ask theirs too.)
    CHECK(made > 0 && atDock == made && std::find(asked.begin(), asked.end(), "geo/bad/tw.geo") != asked.end());

    // The roll-out the yards share with the factories (exe.md#vehicle-
    // production): a tick, a check, the release leg (across only at a
    // level dock) three times, a check, the climb from 50 above LOCK to
    // DEPARTURE; each leg at least 10 ticks at the vehicle's dock speed.
    Economy::DockPoints dock;
    dock.known = true;
    dock.lock = {0, 0, -500};
    dock.release = {0, -3000, -400};
    dock.departure = {0, -5000, 1050}; // 2000 on, 1500 up from LOCK + 50: 2500
    CHECK(Economy::rollOutTicks(dock, 100) == 3 + 3 * 30 + 25 && Economy::rollOutTicks(dock, 400) == 3 + 3 * 10 + 10);
    CHECK(Economy::rollOutTicks(2530, 3200, 100) == 110); // a Taubat hangar's, unread
    CHECK(Economy::rollOutSpot(dock, 1000, 2000) == std::make_pair(1000.0f, -3000.0f));
    CHECK(dockSpeed(8) == 100 && dockSpeed(97) == 150 && dockSpeed(10) == 150 && dockSpeed(12) == 400 &&
          dockSpeed(14) == 1000 && dockSpeed(99) == 200);
    auto yardDock = [dock](const std::string &type) { return type == "vehicle-yard" ? dock : Economy::DockPoints{}; };

    // The player's yard: a scout out at its DEPARTURE point once rolled
    // out (no work: 3 + 3 x 20 + 16 ticks at 150, about 4 s).
    {
        Terrain pt;
        pt.width = pt.height = 128;
        pt.moveClass.assign(128 * 128, 1);
        pt.heightAt = [](float, float) { return 0.0f; };
        ColonyMap map;
        map.depositKind = [](int, int) { return 0; };
        map.depositAmount = [](int, int) { return 0; };
        std::vector<ColonyBuilding> colony = MissionSim::placedColony("F1", 'F');
        colony.push_back({"vehicle-yard", "", 430, 206});
        MissionSim sim("F1", 'F', pt, map, 64, 64, colony);
        sim.economy().setDocks(yardDock);
        const ColonyStructure *yard = nullptr;
        for (const ColonyStructure &c : sim.economy().structures())
            if (c.type == "vehicle-yard")
                yard = &c;
        CHECK(yard != nullptr);
        if (yard) {
            const float yx = yard->x;
            const float yy = yard->y;
            std::set<int> had;
            for (const Unit &u : sim.world().units())
                had.insert(u.id);
            CHECK(sim.economy().orderVehicle(*vehicleType(97)));
            const Unit *scout = nullptr;
            double at = 0;
            for (int i = 0; i < 200 && !scout; ++i) {
                sim.advance(0.05);
                at += 0.05;
                for (const Unit &u : sim.world().units())
                    if (!had.count(u.id) && u.slot == sim.playerSlot() && u.type == 97)
                        scout = &u;
            }
            CHECK(scout && maths::hypot(scout->x - yx, scout->y - (yy - 5000)) < 1 && at > 3.8 && at < 4.3);
        }
    }

    // A yard's worker bee leaves from there too.
    {
        Economy b('F', {500, 1000, 2300, 500, 4000, 5000}, 50, ColonyMap{});
        b.setDocks(yardDock);
        b.setBees(0, 0, 0);
        b.addBuilt("colony-hub", 0, 0);
        b.addBuilt("construction-yard", 20000, 0);
        b.addBuilt("vehicle-yard", 40000, 0);
        const int proc = b.addBuilt("resource-processor", 0, 20000);
        const Economy::Bee *bee = nullptr;
        for (int i = 0; i < 2000 && !bee; ++i) {
            b.advance(0.05);
            for (const Economy::Bee &x : b.bees())
                if (x.worker && x.site == proc)
                    bee = &x;
        }
        CHECK(bee && bee->fromX == 40000 && bee->fromY == -5000);
    }

    // An AI colony's yard (F1's Klingons, theirs built at 180 s): its
    // tanks out at its model's DEPARTURE point.
    {
        World kw(t);
        AiSides kai("F1", 0, kw);
        std::set<std::string> models;
        kai.setDocks([&](const std::string &model) {
            models.insert(model);
            Economy::DockPoints d = dock;
            d.known = model == "geo/kln/kvy.geo";
            d.departure = {-77, -6042, 3014};
            return d;
        });
        kai.start();
        const auto wanted = kai.dockModels();
        CHECK(std::find(wanted.begin(), wanted.end(), "geo/kln/kvy.geo") != wanted.end());
        std::vector<int> tanks;
        for (const Unit &u : kw.units())
            if (u.slot == 1 && u.type == 10)
                tanks.push_back(u.id);
        for (int id : tanks)
            kw.remove(id);
        spawnObject(kw, 0, 'F', *combatType(23), 60 * kTile, 100 * kTile, {}); // (something to attack)
        CHECK(kai.order("klingon", "assault-random1"));
        const Unit *tank = nullptr;
        // (Ticks at a time: delivered, it sets off for its group's first
        // waypoint a few ticks on.)
        for (int i = 0; i < 30000 && !tank; ++i) {
            kai.advance(0.05);
            for (const Unit &u : kw.units())
                if (u.slot == 1 && u.type == 10)
                    tank = &u;
        }
        const Unit *yard = nullptr;
        for (const Unit &u : kw.units())
            if (u.slot == 1 && u.name == "vehicle-yard")
                yard = &u;
        CHECK(tank && yard && models.count("geo/kln/kvy.geo"));
        // (Made at DEPARTURE, then put on its assault's first waypoint as
        // it joins the group, as an idle one would be.)
        const auto [economy, structure] =
            yard ? kai.structureOf(yard->id) : std::pair<const Economy *, int>{nullptr, 0};
        const ColonyStructure *ys = economy ? economy->structure(structure) : nullptr;
        CHECK(ys != nullptr);
        if (ys && yard) {
            const auto [ox, oy] = economy->rollOutSpot(*ys);
            CHECK(maths::hypot(ox - (yard->x - 77), oy - (yard->y - 6042)) < 1);
        }
        if (tank && yard)
            CHECK(maths::hypot(tank->x - (yard->x - 77), tank->y - (yard->y - 6042)) > 1000);
    }
}

} // namespace

static const reluva::test::Suite kSuite(
    "newworlds.unit.economy",
    {
        {"construction cycles", [](const std::filesystem::path &) { testConstructionCycles(); }},
        {"colony", [](const std::filesystem::path &) { testColony(); }},
        {"economy", [](const std::filesystem::path &) { testEconomy(); }},
        {"advanced mine", [](const std::filesystem::path &) { testAdvancedMine(); }},
        {"research", [](const std::filesystem::path &) { testResearch(); }},
        {"vehicle production", [](const std::filesystem::path &) { testVehicleProduction(); }},
        {"crew", [](const std::filesystem::path &) { testCrew(); }},
        {"training", [](const std::filesystem::path &) { testTraining(); }},
        {"stores and razing", [](const std::filesystem::path &) { testStoresAndRazing(); }},
        {"wards and plants", [](const std::filesystem::path &) { testWardsAndPlants(); }},
        {"add ons per building", [](const std::filesystem::path &) { testAddOnsPerBuilding(); }},
        {"economy fixes", [](const std::filesystem::path &) { testEconomyFixes(); }},
        {"spawn own type", [](const std::filesystem::path &) { testSpawnOwnType(); }},
        {"yard orders", [](const std::filesystem::path &) { testYardOrders(); }},
        {"rival power generator", [](const std::filesystem::path &) { testRivalPowerGenerator(); }},
        {"lookups and caches", [](const std::filesystem::path &) { testLookupsAndCaches(); }},
        {"power classes and life support", [](const std::filesystem::path &) { testPowerClassesAndLifeSupport(); }},
        {"factory roll out", [](const std::filesystem::path &) { testFactoryRollOut(); }},
    });

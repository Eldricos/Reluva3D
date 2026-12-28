// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: what a mission starts with: pods, stock, colony size, officers.
//
//   reluva-tests newworlds.unit.starts

#include "engines/newworlds/game/ai_sides.h"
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

void testStartPods() {
    const std::vector<StartPod> pods = startPods("J4");
    CHECK(pods.size() == 16);
    int fed = 0;
    int kli = 0;
    int rom = 0;
    for (const StartPod &p : pods)
        (p.side == 'F' ? fed : p.side == 'K' ? kli : rom) += 1;
    CHECK(fed == 6 && kli == 5 && rom == 5);
    CHECK(startPods("J3").empty() && startPods("F1").empty());
    // The rule, a = 4y + sy/2 and b = 512 - 4x - sx/2, on the hubs.
    auto at = [](std::string_view mission, char side, int type, int a, int b) {
        for (const StartPlacement &p : startPlacements(mission, side))
            if (p.type == type)
                return p.a == a && p.b == b;
        return false;
    };
    CHECK(at("J4", 'F', 23, 4 * 44 + 2, 512 - 4 * 46 - 2));
    CHECK(at("J4", 'K', 28, 4 * 82 + 2, 512 - 4 * 82 - 2));
    CHECK(at("J4", 'R', 43, 4 * 74 + 2, 512 - 4 * 44 - 2));
}

// Savestates (docs/engines/newworlds/systems/saves.md#savestates): a mission saved after two minutes and
// loaded into a fresh one carries on exactly as the first, for each race's
// first mission on a flat map (its AI, economies, script and all).
// A vehicle yard placed with the starting colony fills the store to 160
// of each material but thermoconc first (exe.md#stores): J8F starts 160 /
// 160 / 0 / 160 / 1600 / 1600 above its data stock, as played; F1, with
// no yard, at the data's.
void testStartingYardStock() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    MissionSim j8("J8", 'F', t, map, 64, 64, MissionSim::placedColony("J8", 'F'));
    CHECK(j8.economy().stock() == (Stock{660, 1160, 2300, 660, 5600, 6600}));
    MissionSim f1("F1", 'F', t, map, 64, 64, MissionSim::placedColony("F1", 'F'));
    CHECK(f1.economy().stock() == (Stock{500, 1000, 2300, 500, 4000, 5000}));
    // J3's yard is placed only for a computer's side, so J3F starts at the
    // data's stock (as played); K7's is the player's too, J4K has none.
    MissionSim j3("J3", 'F', t, map, 64, 64, MissionSim::placedColony("J3", 'F'));
    CHECK(j3.economy().stock() == (Stock{500, 1000, 2300, 500, 4000, 5000}));
    MissionSim k7("K7", 'K', t, map, 64, 64, MissionSim::placedColony("K7", 'K'));
    CHECK(k7.economy().stock() == (Stock{660, 1160, 2300, 660, 5600, 6600}));
    MissionSim j4("J4", 'K', t, map, 64, 64, MissionSim::placedColony("J4", 'K'));
    CHECK(j4.economy().stock() == (Stock{500, 1000, 2300, 500, 4000, 5000}));
}

void testStartingColonySize() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    struct Start {
        const char *mission;
        char side;
        int size;
        int capacity;
    };
    for (const Start &w :
         {Start{"F1", 'F', 20, 50}, Start{"J1", 'F', 26, 50}, Start{"J3", 'F', 26, 50}, Start{"J2", 'F', 35, 50},
          Start{"J7", 'F', 39, 50}, Start{"J8", 'F', 41, 60}, Start{"F12", 'F', 47, 50}, Start{"K1", 'K', 22, 50},
          Start{"J2", 'K', 25, 50}, Start{"J3", 'K', 24, 50}, Start{"J4", 'K', 47, 50}, Start{"K8", 'K', 28, 50},
          Start{"J6", 'K', 47, 90}, Start{"J8", 'K', 41, 50}, Start{"K14", 'K', 55, 70}, Start{"J9", 'K', 35, 50},
          Start{"C10", 'K', 47, 50}, Start{"R1", 'R', 17, 50}, Start{"R2", 'R', 22, 50}, Start{"R8", 'R', 53, 50},
          Start{"R9", 'R', 19, 50},
          // (first misread with a 3 taken for a 2: play-kli-lp.md#starting-colonies)
          Start{"J1", 'K', 35, 50}, Start{"K7", 'K', 30, 50}, Start{"J7", 'K', 35, 50}, Start{"K2", 'K', 23, 50},
          Start{"J9", 'R', 38, 50}}) {
        MissionSim sim(w.mission, w.side, t, map, 64, 64, MissionSim::placedColony(w.mission, w.side));
        sim.advance(0.1);
        CHECK(sim.economy().colonySize() == w.size);
        CHECK(sim.economy().capacity() == w.capacity);
        if (sim.economy().colonySize() != w.size || sim.economy().capacity() != w.capacity)
            std::printf("  %s%c: %d/%d\n", w.mission, w.side, sim.economy().colonySize(), sim.economy().capacity());
    }
    // The capacity carried in from the session's missions before
    // (exe.md#the-economy): J8F's accommodation (twice, 10) on top of it,
    // past 90 into the bank, the bank carried too.
    {
        MissionSim sim("J8", 'F', t, map, 64, 64, MissionSim::placedColony("J8", 'F'), CarriedCapacity{75, 0});
        CHECK(sim.economy().capacity() == 85 && sim.economy().capacityBank() == 0);
    }
    {
        MissionSim sim("J8", 'F', t, map, 64, 64, MissionSim::placedColony("J8", 'F'), CarriedCapacity{90, 4});
        CHECK((sim.economy().carried() == CarriedCapacity{90, 14}));
    }
    {
        Economy e('F', {}, 95, map, 2); // (a value past 90 banks the rest)
        CHECK((e.carried() == CarriedCapacity{90, 7}));
    }
    // What the debriefing adds to what's carried on: the mission's starting
    // housing once more (its scene makes it again), on top of the colony's
    // capacity as it ends, past 90 into the bank; housing built in play
    // counts once, as it was placed.
    {
        MissionSim sim("J8", 'F', t, map, 64, 64, MissionSim::placedColony("J8", 'F'));
        CHECK(sim.economy().capacity() == 60 && (sim.economy().debriefed() == CarriedCapacity{65, 0}));
        MissionSim k("J6", 'K', t, map, 64, 64, MissionSim::placedColony("J6", 'K'));
        CHECK((k.economy().carried() == CarriedCapacity{90, 10}));
        CHECK((k.economy().debriefed() == CarriedCapacity{90, 35}));
        MissionSim f("F1", 'F', t, map, 64, 64, MissionSim::placedColony("F1", 'F'));
        CHECK((f.economy().debriefed() == CarriedCapacity{50, 0})); // none standing at the start
    }
    {
        Economy e('F', Stock{5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        e.addBuilt("accommodation", 40000, 0);
        CHECK(e.capacity() == 60);
        CHECK(e.order("farm", 60000, 0, 0, 0) != 0);
        CHECK(e.capacity() == 70 && (e.debriefed() == CarriedCapacity{75, 0}));
    }
}

// COLONY SIZE at the start, as the games recorded show it (exe.md#the-economy):
// every building, vehicle and bee but the transports, a worker bee free for
// each yard, storage facility, processor and mine, starting housing counted
// twice. (F12's 90, and J2K's 55 in one play, carry over from earlier
// missions in the same run, which Reluva doesn't.)
// A mine standing at the start digs round its own block, and the worker
// bees the starting buildings get free stay when the colony's bees are
// set again (a bee from the yard).
void testStartingMineAndBees() {
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return bx == 3 && by == 3 ? 1 : 0; };
    ore.depositAmount = [](int bx, int by) { return bx == 3 && by == 3 ? 300 : 0; };
    Economy e('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
    e.addBuilt("colony-hub", 0, 0);
    e.addBuilt("storage-facility", -20000, 0);
    e.addBuilt("resource-processor", 20000, 20000);
    e.addBuilt("vehicle-yard", 0, 20000);
    e.addBuilt("mining-station", 3.5f * 16384, 3.5f * 16384);
    auto workers = [&] {
        return int(std::count_if(e.bees().begin(), e.bees().end(), [](const Economy::Bee &b) { return b.worker; }));
    };
    e.setBees(4, 2, 2);
    CHECK(workers() == 6); // 2 placed, 4 free (storage, processor, yard, mine)
    e.setBees(5, 2, 2);
    CHECK(workers() == 6);
    for (int i = 0; i < 200; ++i)
        e.advance(0.05);
    for (const ColonyStructure &s : e.structures())
        if (s.type == "mining-station")
            CHECK(s.blockX == 3 && s.blockY == 3 && !s.exhausted);
}

// Where officers start (exe.md, "Where officers start"): each, in the
// list's order, in the first of the colony's objects of their start type;
// one whose type isn't there goes where the officer before went (the
// game's set-up keeps that), so after a vehicle yard's engineer the doctor
// and scientist sit in the yard, and J4's Gage follows Kellerman into the
// hub.
void testWhereOfficersStart() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    struct Case {
        const char *mission;
        char race;
        std::vector<std::pair<const char *, const char *>> seats; // officer, building
    };
    const Case cases[] = {
        {"F1",
         'F',
         {{"Bellah", "colony-hub"},
          {"Gage", "colony-hub"},
          {"Dante", "colony-hub"},
          {"Kowalski", "sickbay"},
          {"Tayback", "colony-hub"}}},
        {"J4",
         'F',
         {{"Kellerman", "colony-hub"},
          {"Gage", "colony-hub"},
          {"Ruskin", "vehicle-yard"},
          {"Morton", "vehicle-yard"},
          {"Caruso", "vehicle-yard"}}},
        // J3's yard is for an AI side only: a player's engineer starts in the hub, and so the rest.
        {"J3",
         'F',
         {{"Bellah", "colony-hub"},
          {"Gage", "colony-hub"},
          {"Ruskin", "colony-hub"},
          {"Morton", "colony-hub"},
          {"Caruso", "colony-hub"}}},
        {"K7",
         'K',
         {{"Murg", "colony-hub"},
          {"Tokag", "colony-hub"},
          {"Geruge", "vehicle-yard"},
          {"Garkan", "vehicle-yard"},
          {"Kr'ann", "vehicle-yard"}}},
        {"R14",
         'R',
         {{"Borak", "colony-hub"},
          {"M'Kel", "colony-hub"},
          {"Evun", "vehicle-yard"},
          {"Jetel", "vehicle-yard"},
          {"Telok", "vehicle-yard"}}},
    };
    for (const Case &c : cases) {
        MissionSim sim(c.mission, c.race, t, map, 64, 64, MissionSim::placedColony(c.mission, c.race));
        const auto &offs = sim.fieldWork().officers();
        CHECK(offs.size() == c.seats.size());
        for (size_t i = 0; i < offs.size() && i < c.seats.size(); ++i) {
            const Unit *in = sim.world().unit(offs[i].in);
            CHECK(std::string(offs[i].officer->name) == c.seats[i].first);
            CHECK(in && in->name == c.seats[i].second);
            if (!in || in->name != c.seats[i].second)
                std::fprintf(stderr, "  %s%c %s in %s\n", c.mission, c.race, offs[i].officer->name,
                             in ? in->name.c_str() : "nothing");
        }
    }
}

// The colony's officers (exe.md#crew-and-efficiency, #people): an upgrade
// counts its host's officers at its speciality; an officer dies with the
// building or vehicle they're in, and can't be moved after.
void testOfficersAndUpgrades() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    std::vector<ColonyBuilding> colony = MissionSim::placedColony("F1", 'F');
    CHECK(!colony.empty() && colony[0].name == "colony-hub");
    colony.push_back({"colony-hub-upgrade", "", colony[0].a, colony[0].b});
    MissionSim sim("F1", 'F', t, map, 64, 64, colony);
    const int hub = sim.colonyObjects()[0];
    const int upgrade = sim.structureIds().back();
    // The best command officer (7) in the hub counts for the upgrade too.
    float best = 0;
    for (const FieldWork::OfficerAt &o : sim.fieldWork().officers())
        if (o.officer->speciality == 7 && o.in == hub)
            best = std::max(best, o.skill);
    size_t command = 0;
    for (size_t i = 0; best == 0 && i < sim.fieldWork().officers().size(); ++i)
        if (sim.fieldWork().officers()[i].officer->speciality == 7) {
            CHECK(sim.fieldWork().moveOfficer(command = i, hub));
            best = sim.fieldWork().officers()[i].skill;
        }
    CHECK(best > 0);
    sim.advance(0.1);
    const ColonyStructure *up = sim.economy().structure(upgrade);
    CHECK(up && std::abs(sim.economy().efficiency(*up) - 0.4f * (2 + best)) < 1e-4f);
    // Officers in the sickbay die with it.
    int bay = 0;
    for (size_t i = 0; i < sim.colony().size(); ++i)
        if (sim.colony()[i].name == "sickbay")
            bay = sim.colonyObjects()[i];
    CHECK(bay > 0);
    size_t inBay = 0;
    for (size_t i = 0; i < sim.fieldWork().officers().size(); ++i)
        if (sim.fieldWork().officers()[i].in == hub && i != command)
            inBay = i;
    CHECK(sim.fieldWork().moveOfficer(inBay, bay) && sim.fieldWork().officers()[inBay].in == bay);
    sim.world().unit(bay)->hp = 0;
    sim.advance(0.1);
    CHECK(!sim.world().unit(bay) && sim.fieldWork().officers()[inBay].in == -1);
    CHECK(!sim.fieldWork().moveOfficer(inBay, hub) && sim.fieldWork().officers()[inBay].in == -1);
    CHECK(sim.fieldWork().aboard(bay).empty() && sim.fieldWork().skill(bay, 3) == 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.starts",
           {
               {"start pods", [](const std::filesystem::path &) { testStartPods(); }},
               {"starting yard stock", [](const std::filesystem::path &) { testStartingYardStock(); }},
               {"starting colony size", [](const std::filesystem::path &) { testStartingColonySize(); }},
               {"starting mine and bees", [](const std::filesystem::path &) { testStartingMineAndBees(); }},
               {"where officers start", [](const std::filesystem::path &) { testWhereOfficersStart(); }},
               {"officers and upgrades", [](const std::filesystem::path &) { testOfficersAndUpgrades(); }},
           });

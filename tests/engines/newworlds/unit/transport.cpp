// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: bees, cargo pods and transports.
//
//   reluva-tests newworlds.unit.transport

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

// Bees (exe.md#bees): construction bees fly from the hub at 150 units a
// tick and build a site four to a site, each a quarter of the type's pace;
// the next site waits for them; done, they fly home. A mine sends ore
// only while a cargo bee serves it.
void testBees() {
    auto built = [](Economy &e, double seconds) {
        int n = 0;
        for (double t = 0; t < seconds; t += 0.05)
            for (const ScriptEvent &x : e.advance(0.05))
                n += x.kind == "built";
        return n;
    };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    Economy e('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
    e.addBuilt("colony-hub", 0, 0);
    e.setBees(4, 0);
    CHECK(e.bees().size() == 4 && e.bees()[0].home);
    // A yard (45 s with four) 15000 off: the bees leave the hub one at a
    // time through its dock (1 s each without its model's points), climb
    // to their lanes (10 ticks) and fly there (about 16 ticks, 1000 a
    // tick, in three dimensions).
    const int yard = e.order("construction-yard", 15000, 0, 0, 0);
    const int second = e.order("construction-yard", -15000, 0, 0, 0);
    CHECK(yard && second);
    {
        double t = 0;
        double four = -1;
        double done = -1;
        for (; t < 120 && done < 0; t += 0.05) {
            for (const ScriptEvent &x : e.advance(0.05))
                if (x.kind == "built")
                    done = t;
            if (four < 0 && e.beesAt(yard) == 4)
                four = t;
        }
        CHECK(four > 4 && four < 6 && done > 40 && done < 44);
    }
    // On to the second (30000 away: 30 ticks), all four, its 45 s.
    {
        double t = 0;
        double four = -1;
        double done = -1;
        for (; t < 120 && done < 0; t += 0.05) {
            for (const ScriptEvent &x : e.advance(0.05))
                if (x.kind == "built")
                    done = t;
            if (four < 0 && e.beesAt(second) == 4)
                four = t;
        }
        CHECK(four > 1 && four < 2 && done > 39 && done < 40);
    }
    // Home from 15000 away: up to its lane from the site, going on over the
    // top at the next leg's level pace (none up or down) and carried
    // forward meanwhile, never back ("BeeHight", a recording of the game);
    // then level to twice the hub's radius out from its middle on its
    // side, at rest, where it waits for the dock (STNW.exe 0x5ef710; a
    // recording of the game, 2026-11-21).
    built(e, 0.1);
    CHECK(std::any_of(e.bees().begin(), e.bees().end(), [&](const Economy::Bee &b) {
        if (b.flight == 0 || b.way.size() != 2 || !e.hub())
            return false;
        const Economy::BeeLeg &up = b.way[0];
        const Economy::BeeLeg &level = b.way[1];
        const float out = maths::hypot(level.p1[0] - e.hub()->x, level.p1[1] - e.hub()->y);
        const float ahead =
            (up.p1[0] - up.p0[0]) * (level.p1[0] - up.p0[0]) + (up.p1[1] - up.p0[1]) * (level.p1[1] - up.p0[1]);
        return up.p1[2] >= 9000 && up.v1[2] == 0 && maths::hypot(up.v1[0], up.v1[1]) > 1 && level.v0 == up.v1 &&
               ahead > 0 && level.p1[2] == up.p1[2] && level.v1 == std::array<float, 3>{} && out > 2000;
    }));
    built(e, 14); // home, in through the hub's dock one at a time
    CHECK(std::all_of(e.bees().begin(), e.bees().end(), [](const Economy::Bee &b) { return b.home; }));
    // With the hub's dock points (the Federation's, turned as it stands)
    // and the ground 400 up: each bee waits its turn out of sight, comes
    // out of the level dock (LOCK to RELEASE at 194 over the ground, up to
    // DEPARTURE 5312 up), climbs to its lane's height (world z, 9000 and
    // up), flies to its spot (500 over the ground there) and is there as
    // its flight ends; never seen on the ground (at the hub's middle or
    // anywhere).
    // Home, it hovers over ARRIVAL for its turn in.
    {
        Economy d('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
        d.setGround([](float, float) { return 400.0f; });
        d.setDocks([](const std::string &type) {
            Economy::DockPoints p;
            if (type == "colony-hub") {
                p.known = true;
                p.arrival = p.departure = {-52, 6514, 5312};
                p.capture = {-52, 3456, 194}, p.lock = {-52, 9, 194}, p.release = {-52, 4250, 194};
            }
            return p;
        });
        d.addBuilt("colony-hub", 0, 0);
        d.setBees(2, 0);
        const int site = d.order("construction-yard", 30000, 0, 0, 0);
        bool low = false;
        bool lane = false;
        bool hovered = false;
        int working = 0;
        for (double t = 0;
             t < 120 && d.pendingBuilds() + int(std::count_if(d.bees().begin(), d.bees().end(),
                                                              [](const Economy::Bee &b) { return !b.home; })) >
                            0;
             t += 0.05) {
            d.advance(0.05);
            for (const Economy::Bee &b : d.bees()) {
                if (b.home || b.hidden)
                    continue;
                low = low || b.z < 400 + 194 - 1 || (maths::hypot(b.x, b.y) < 100 && b.z < 400 + 100);
                lane = lane || b.z >= 9000;
                hovered = hovered || (b.docking && b.dock > 20 && maths::hypot(b.x + 52, b.y - 6514) < 1 &&
                                      std::abs(b.z - 5712) < 1);
                if (b.working && b.site == site) {
                    int ticks = 0;
                    for (const Economy::BeeLeg &l : b.way)
                        ticks += l.ticks;
                    working += ticks == b.wayT && std::abs(b.z - 900) < 1;
                }
            }
        }
        CHECK(!low);
        CHECK(lane);
        CHECK(hovered);
        CHECK(working > 0);
        CHECK(std::all_of(d.bees().begin(), d.bees().end(), [](const Economy::Bee &b) { return b.home; }));
    }
    // One bee: four times as long, and a second for each of its three
    // flights over to its next section ("BeeHight": 20 ticks, building
    // nothing meanwhile).
    Economy one('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
    one.addBuilt("colony-hub", 0, 0);
    one.setBees(1, 0);
    CHECK(one.order("construction-yard", 3000, 0, 0, 0)); // 38 s with four
    CHECK(built(one, 155) == 0 && built(one, 3) == 1);
    // With its model's sections (the Federation yard's: 6, 9, 13 and 7
    // tiles), the longest takes the 38 s and the rest their share: one bee
    // builds them in turn (38 x 35 / 13, about 102 s, and 3 s flying over
    // to the next); two take the next free section as each finishes (about
    // 56 s).
    for (int bees : {1, 2}) {
        Economy s('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
        s.setSections([](const std::string &type) {
            return type == "construction-yard" ? std::array<int, 4>{6, 9, 13, 7} : std::array<int, 4>{};
        });
        s.addBuilt("colony-hub", 0, 0);
        s.setBees(bees, 0);
        CHECK(s.order("construction-yard", 3000, 0, 0, 0));
        double t = 0;
        double done = -1;
        for (; t < 200 && done < 0; t += 0.05)
            for (const ScriptEvent &x : s.advance(0.05))
                if (x.kind == "built")
                    done = t;
        CHECK(bees == 1 ? done > 105 && done < 110 : done > 55 && done < 60);
    }
    // Two power generators ordered together (sections of 23, 13, 28 and 19
    // cycles), four bees: each bee leaves the first as its section is done
    // with none left for it, so the second gets its first bee while the
    // first still has others at work (a recording of the game: bees move
    // on one by one).
    {
        Economy s('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
        s.setSections([](const std::string &type) {
            return type == "power-generator" ? std::array<int, 4>{23, 13, 28, 19} : std::array<int, 4>{};
        });
        s.addBuilt("colony-hub", 0, 0);
        s.addBuilt("construction-yard", -20000, 0);
        s.setBees(4, 0);
        const int g1 = s.order("power-generator", 3000, 0, 0, 0);
        const int g2 = s.order("power-generator", 3000, 20000, 0, 0);
        CHECK(g1 && g2);
        if (!g1 || !g2)
            return;
        bool overlap = false;
        for (double t = 0; t < 120 && s.structure(g2)->progress < 1; t += 0.05) {
            s.advance(0.05);
            overlap = overlap || (s.beesAt(g2) >= 1 && s.beesAt(g1) >= 2);
            CHECK(s.beesAt(g1) <= 4);
        }
        CHECK(overlap && s.structure(g1)->progress >= 1 && s.structure(g2)->progress >= 1);
    }
    // Pods (exe.md#bees): the mine fills its store at 2 t a second, packs
    // 80 t into two pods of 40, its worker bee flies them out to its pad;
    // with a cargo bee they reach the processor, without one they wait
    // there.
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return bx == 2 && by == 3 ? 5 : 0; };
    ore.depositAmount = [](int bx, int by) { return bx == 2 && by == 3 ? 300 : 0; };
    for (int cargo : {0, 1}) {
        Economy m('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
        m.addBuilt("colony-hub", 0, 0);
        m.addBuilt("construction-yard", 20000, 0);
        m.addBuilt("resource-processor", 20000, 20000);
        m.addBuilt("storage-facility", -20000, 0);
        m.setBees(4, cargo, 1); // the yard, processor and storage get a worker bee free; one spare
        CHECK(std::count_if(m.bees().begin(), m.bees().end(), [](const Economy::Bee &b) { return b.worker; }) == 4);
        CHECK(m.order("mining-station", 2.5f * 16384, 3.5f * 16384, 5, 7));
        CHECK(built(m, 100) == 1); // 22 s out, 60 s building
        built(m, 45);              // (its crew from the hub's pool at once)
        const bool parked = std::any_of(m.pods().begin(), m.pods().end(), [](const Economy::Pod &p) {
            return p.state == Economy::Pod::kParked && !p.refined;
        });
        const auto stock = m.oreStock();
        const float arrived = std::accumulate(stock.begin(), stock.end(), 0.0f);
        if (cargo) {
            built(m, 60);
            const auto later = m.oreStock();
            CHECK(std::accumulate(later.begin(), later.end(), 0.0f) > 0);
            // The processor's goods, packed once there's a pod's worth,
            // reach the storage facility's own store by the same bees.
            int storage = 0;
            for (const ColonyStructure &c : m.structures())
                if (c.type == "storage-facility")
                    storage = c.id;
            const Stock before = m.storeOf(storage);
            built(m, 400);
            CHECK(m.storeOf(storage)[kNitrium] > before[kNitrium]);
        } else {
            CHECK(parked && arrived == 0);
            built(m, 60);
            const auto later = m.oreStock();
            CHECK(std::accumulate(later.begin(), later.end(), 0.0f) == 0);
            // The mine stops with four waiting inside it (those on its yard
            // aside).
            CHECK(std::count_if(m.pods().begin(), m.pods().end(),
                                [](const Economy::Pod &p) { return p.state == Economy::Pod::kQueued; }) <= 5);
        }
        for (const Economy::Pod &p : m.pods())
            CHECK(p.load[size_t(4)] > 0 || p.refined); // magnesite (kind 5) in every ore pod
    }
    // A yard: an L round the outer corner of the quarter block its dock
    // lets out into (here the building's middle, without a model: the
    // block's north-east quarter), 256 in from the edges, 992 apart.
    {
        Economy y('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
        const int st = y.addBuilt("storage-facility", 2.5f * 16384, 3.5f * 16384);
        const ColonyStructure *c = y.structure(st);
        CHECK(c != nullptr);
        if (c) {
            const float ox = 2.5f * 16384;
            const float oy = 3.5f * 16384;
            CHECK(y.padPlace(*c, 0) == std::make_pair(ox + 7936, oy + 0.0f));
            CHECK(y.padPlace(*c, 8) == std::make_pair(ox + 7936, oy + 7936));
            CHECK(y.padPlace(*c, 15) == std::make_pair(ox + 992, oy + 7936));
            CHECK(y.dockIn(*c, 150) == 20 && y.dockOut(*c, 150) == 20); // no model: 20 ticks
        }
    }
    // Without bees nothing goes up.
    Economy none('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, map);
    none.addBuilt("colony-hub", 0, 0);
    none.setBees(0, 0);
    none.order("power-generator", 3000, 0, 0, 0);
    CHECK(built(none, 60) == 0);
}

// The colony's transports in play (exe.md#transports): F1's two unarmed
// APCs start in the hub; a building's crew sent off rides back to the
// hub's pool, an APC driving out for them, and its crew asked for again
// walk over from the hub. Done, the APC stays on the map (STNW.exe's
// vehicle pool, 0x5f1540): parked at the hub's stop, or where it stopped.
void testTransports() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    std::vector<ColonyBuilding> colony = MissionSim::placedColony("F1", 'F');
    colony.push_back({"accommodation", "", 446, 210}); // its 8 crew leave the hub room for a ride
    MissionSim sim("F1", 'F', t, map, 64, 64, colony);
    CHECK(sim.transports() == 2 && sim.transportsHoused() == 2);
    for (const Unit &u : sim.world().units())
        CHECK(!(u.slot == sim.playerSlot() && u.name == "unarmed-apc"));
    const ColonyStructure *hub = sim.economy().hub();
    CHECK(hub != nullptr);
    if (!hub)
        return;
    int store = 0;
    int crew = 0;
    for (const ColonyStructure &c : sim.economy().structures())
        if (c.type == "sickbay")
            store = c.id, crew = c.crew;
    CHECK(store > 0 && crew > 0);
    const int everyone = sim.economy().people();
    sim.economy().setCrewTarget(store, 0);
    CHECK(sim.economy().rides().size() == 1);
    sim.advance(1);
    CHECK(sim.transportsHoused() == 1 && sim.transports() == 2);
    int out = 0;
    for (const Unit &u : sim.world().units())
        out += u.slot == sim.playerSlot() && u.name == "unarmed-apc";
    CHECK(out == 1);
    for (int i = 0; i < 300 && !sim.economy().rides().empty(); ++i)
        sim.advance(1);
    sim.economy().setCrewTarget(store, crew);
    for (int i = 0; i < 5; ++i) // (from the hub's pool at once; the AI's raids later aren't this test's)
        sim.advance(1);
    CHECK(sim.economy().rides().empty() && sim.transportsHoused() == 1 && sim.transports() == 2 &&
          sim.economy().people() == everyone);
    out = 0;
    for (const Unit &u : sim.world().units())
        out += u.slot == sim.playerSlot() && u.name == "unarmed-apc";
    CHECK(out == 1);
    for (const ColonyStructure &c : sim.economy().structures())
        if (c.id == store)
            CHECK(c.crew == crew);
}

// The transports with the hub lost (exe.md#transports): one out on a
// ride, once it's done, stops where it is and stands there, still one of
// the side's transports; none is housed.
void testTransportsWithoutHub() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int, int) { return 0; };
    map.depositAmount = [](int, int) { return 0; };
    std::vector<ColonyBuilding> colony = MissionSim::placedColony("F1", 'F');
    colony.push_back({"accommodation", "", 446, 210}); // room in the hub for a ride
    MissionSim sim("F1", 'F', t, map, 64, 64, colony);
    int store = 0;
    for (const ColonyStructure &c : sim.economy().structures())
        if (c.type == "sickbay")
            store = c.id;
    sim.economy().setCrewTarget(store, 0);
    // One out on its ride.
    sim.advance(1);
    CHECK(sim.transportsHoused() < 2);
    auto apcs = [&] {
        std::vector<const Unit *> out;
        for (const Unit &u : sim.world().units())
            if (u.slot == sim.playerSlot() && u.name == "unarmed-apc")
                out.push_back(&u);
        return out;
    };
    bool driving = false; // (its people walk out to it first, at a level stop)
    for (int i = 0; i < 1200 && !driving; ++i) {
        for (const Unit *u : apcs())
            driving = driving || u->moving();
        if (!driving)
            sim.advance(0.1);
    }
    CHECK(driving);
    sim.world().unit(sim.colonyObjects()[0])->hp = 0;
    sim.advance(0.1);
    CHECK(!sim.economy().hub());
    // (Its ride done, it has nowhere to go.)
    for (int i = 0; i < 600; ++i) {
        bool moving = false;
        for (const Unit *u : apcs())
            moving = moving || u->moving();
        if (!moving)
            break;
        sim.advance(0.1);
    }
    const auto out = apcs();
    CHECK(!out.empty() && int(out.size()) == sim.transports() && sim.transportsHoused() == 0);
    std::vector<std::pair<float, float>> at;
    for (const Unit *u : out) {
        CHECK(!u->moving());
        at.push_back({u->x, u->y});
    }
    sim.advance(60);
    const auto later = apcs();
    CHECK(later.size() == out.size() && sim.transports() == int(later.size()) && sim.transportsHoused() == 0);
    for (size_t i = 0; i < later.size() && i < at.size(); ++i)
        CHECK(!later[i]->moving() && later[i]->x == at[i].first && later[i]->y == at[i].second);
}

// Pods aboard a bee whose building goes (exe.md#bees): a worker bee's go
// with its building; a cargo bee's are set down where it is, off any
// yard, for the next taker; neither bee keeps any.
void testPodsOfLostBuildings() {
    auto run = [](Economy &e, double seconds, const std::function<bool()> &until) {
        for (double s = 0; s < seconds && !until(); s += 0.05)
            e.advance(0.05);
        return until();
    };
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return bx == 2 && by == 3 ? 5 : 0; };
    ore.depositAmount = [](int bx, int by) { return bx == 2 && by == 3 ? 300 : 0; };
    auto colony = [&](Economy &m) {
        m.addBuilt("colony-hub", 0, 0);
        m.addBuilt("construction-yard", 20000, 0);
        const int proc = m.addBuilt("resource-processor", 20000, 20000);
        m.addBuilt("storage-facility", -20000, 0);
        m.setBees(4, 1, 1);
        CHECK(m.order("mining-station", 2.5f * 16384, 3.5f * 16384, 5, 7));
        return proc;
    };
    auto carrying = [](const Economy &m, bool cargo) -> const Economy::Bee * {
        for (const Economy::Bee &b : m.bees())
            if (b.cargo == cargo && b.worker == !cargo && b.site && !b.pods.empty())
                return &b;
        return nullptr;
    };
    // The mine's worker bee with a pod out: razed, the pod goes.
    {
        Economy m('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
        colony(m);
        int mine = 0;
        CHECK(run(m, 600, [&] {
            const Economy::Bee *b = carrying(m, false);
            const Economy::Pod *p = nullptr;
            for (const Economy::Pod &q : m.pods())
                if (b && q.id == b->pods[0] && !q.inbound)
                    p = &q;
            return p && (mine = p->origin) > 0;
        }));
        const int bee = carrying(m, false)->id;
        const int pod = carrying(m, false)->pods[0];
        CHECK(m.raze(mine));
        for (const Economy::Bee &b : m.bees())
            if (b.id == bee)
                CHECK(b.pods.empty() && !b.site);
        CHECK(std::none_of(m.pods().begin(), m.pods().end(), [&](const Economy::Pod &p) { return p.id == pod; }));
        m.advance(5);
        CHECK(std::none_of(m.pods().begin(), m.pods().end(),
                           [&](const Economy::Pod &p) { return p.state == Economy::Pod::kAboard && p.pad == mine; }));
    }
    // The processor's cargo bee on its way with pods: the processor lost,
    // they're set down under it.
    {
        Economy m('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
        const int proc = colony(m);
        CHECK(run(m, 900, [&] { return carrying(m, true) != nullptr; }));
        const Economy::Bee *c = carrying(m, true);
        const int bee = c->id;
        const std::vector<int> pods = c->pods;
        const float x = c->x;
        const float y = c->y;
        m.remove(proc);
        for (const Economy::Bee &b : m.bees())
            if (b.id == bee)
                CHECK(b.pods.empty() && !b.site);
        for (const Economy::Pod &p : m.pods())
            if (std::find(pods.begin(), pods.end(), p.id) != pods.end())
                CHECK(p.state == Economy::Pod::kParked && p.pad == 0 && p.dest == 0 && p.x == x && p.y == y);
        CHECK(int(std::count_if(m.pods().begin(), m.pods().end(), [&](const Economy::Pod &p) {
                  return std::find(pods.begin(), pods.end(), p.id) != pods.end();
              })) == int(pods.size()));
    }
}

// The pods' rules for every race (exe.md#bees): with nobody to take
// a Klingon processor's goods (its storage facility without crew), its
// worker bee fills its yard with them but for the game's two places (not
// its race's one cargo bay), so the ore still comes in; its cargo bee
// carries one pod a trip.
void testKlingonPods() {
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return std::abs(bx - 2) <= 1 && std::abs(by - 3) <= 1 ? 5 : 0; };
    ore.depositAmount = [](int bx, int by) { return std::abs(bx - 2) <= 1 && std::abs(by - 3) <= 1 ? 4000 : 0; };
    Economy m('K', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
    m.addBuilt("colony-hub", 0, 0);
    m.addBuilt("construction-yard", 20000, 0);
    const int store = m.addBuilt("storage-facility", -20000, 0);
    const int proc = m.addBuilt("resource-processor", 20000, 20000);
    m.setBees(4, 1, 1);
    CHECK(m.order("mining-station", 2.5f * 16384, 3.5f * 16384, 5, 7));
    m.setCrewTarget(store, 0);
    size_t carried = 0;
    int most = 0;
    for (double s = 0; s < 2400; s += 0.05) {
        m.advance(0.05);
        for (const Economy::Bee &b : m.bees())
            if (b.cargo)
                carried = std::max(carried, b.pods.size());
        most = std::max(most, int(std::count_if(m.pods().begin(), m.pods().end(), [&](const Economy::Pod &p) {
                            return p.pad == proc && p.refined && p.state == Economy::Pod::kParked;
                        })));
    }
    CHECK(carried == 1 && most >= 13 && most <= 15); // of its 16
}

// A Federation cargo bee's trip (STNW.exe 0x5ec9c0): two pods a trip,
// each taken up with its bay's LOCK point on the pod's pickup point (the
// bee 166.9 over the ground, facing east, or west setting one down: square
// to the world), up to its lane between them; set
// down on the processor's yard where its worker bee takes them in; out of
// its hub once, its lane given back between trips.
void testCargoTrip() {
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return std::abs(bx - 2) <= 1 && std::abs(by - 3) <= 1 ? 5 : 0; };
    ore.depositAmount = [](int bx, int by) { return std::abs(bx - 2) <= 1 && std::abs(by - 3) <= 1 ? 4000 : 0; };
    Economy m('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
    m.addBuilt("colony-hub", 0, 0);
    m.addBuilt("construction-yard", 20000, 0);
    const int proc = m.addBuilt("resource-processor", 20000, 20000);
    m.addBuilt("storage-facility", -20000, 0);
    m.setBees(4, 1, 1);
    m.setGround([](float, float) { return 1000.0f; });
    CHECK(m.order("mining-station", 2.5f * 16384, 3.5f * 16384, 5, 7));
    size_t most = 0;
    bool low = false;
    bool east = true;
    bool high = false;
    int setDown = 0;
    for (double t = 0; t < 400; t += 0.05) {
        m.advance(0.05);
        for (const Economy::Bee &b : m.bees()) {
            if (!b.cargo || b.home || b.hidden)
                continue;
            most = std::max(most, b.pods.size());
            if (std::abs(b.z - 1166.9f) < 1)
                low = true, east = east && std::abs(maths::sin(b.heading)) < 0.01f;
            high = high || b.z >= 9000 - 1;
        }
        setDown = int(std::count_if(m.pods().begin(), m.pods().end(), [&](const Economy::Pod &p) {
            return p.pad == proc && p.state == Economy::Pod::kParked;
        }));
        if (setDown)
            break;
    }
    CHECK(most == 2 && low && east && high && setDown >= 1);
}

// Cargo bees asked for (STNW.exe 0x5ee250, 0x5f0d10): a pod a worker bee
// sets down is in its taker's queue only once the bee has lifted off it
// (the hand-over, 0x601030, after the set-down's tick and 30-tick lift);
// the player's colony asking with no cargo bee free waits (no yard makes
// one), and is answered by the first one that comes free; a computer's
// colony's yards make one for it (priority 2), which serves it.
void testCargoAsk() {
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return std::abs(bx - 2) <= 1 && std::abs(by - 3) <= 1 ? 5 : 0; };
    ore.depositAmount = [](int bx, int by) { return std::abs(bx - 2) <= 1 && std::abs(by - 3) <= 1 ? 4000 : 0; };
    for (bool computer : {false, true}) {
        Economy m('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
        m.setFree(computer);
        m.addBuilt("colony-hub", 0, 0);
        m.addBuilt("construction-yard", 20000, 0);
        m.addBuilt("vehicle-yard", -20000, 20000);
        const int proc = m.addBuilt("resource-processor", 20000, 20000);
        m.addBuilt("storage-facility", -20000, 0);
        const int mine = m.addBuilt("mining-station", 2.5f * 16384, 3.5f * 16384);
        m.setBees(4, 0, 1);
        std::map<int, int> parkedAt; // pod: the tick it was set down
        std::set<int> lags;
        bool cargoJob = false;
        int served = 0;
        for (int tick = 1; tick <= 20 * 600; ++tick) {
            m.advance(0.05);
            for (const Economy::Pod &p : m.pods())
                if (p.pad == mine && p.state == Economy::Pod::kParked && parkedAt.try_emplace(p.id, tick).second)
                    lags.insert(p.queuedAt - tick);
            for (const Economy::VehicleJob &j : m.vehicleJobs())
                cargoJob = cargoJob || (j.type == 13 && j.asker == proc && j.priority == 2);
            for (const Economy::Bee &b : m.bees())
                served += b.cargo && b.site == proc;
        }
        // (Each pod's hand-over the same 31 ticks after its set-down.)
        CHECK(parkedAt.size() >= 2 && lags == std::set<int>{31});
        CHECK(cargoJob == computer && (served > 0) == computer);
        if (!computer) {
            m.setBees(4, 1, 1); // one of its own comes free: it takes it
            m.advance(0.1);
            CHECK(std::any_of(m.bees().begin(), m.bees().end(),
                              [&](const Economy::Bee &b) { return b.cargo && b.site == proc; }));
        }
    }
}

// A mine stops while four of its pods wait inside it for its worker bee
// (exe.md#bees): those its bee has set down on its yard don't count, so
// with nobody taking them (no cargo bee) it goes on until its yard is
// full (the bee takes one out while two places are free: 15 of its 16),
// then four more inside.
void testMineStopsOnQueuedPods() {
    ColonyMap ore;
    ore.depositKind = [](int bx, int by) { return bx == 2 && by == 3 ? 5 : 0; };
    ore.depositAmount = [](int bx, int by) { return bx == 2 && by == 3 ? 4000 : 0; };
    Economy m('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
    m.addBuilt("colony-hub", 0, 0);
    m.addBuilt("resource-processor", 20000, 20000);
    m.addBuilt("storage-facility", -20000, 0);
    const int mine = m.addBuilt("mining-station", 2.5f * 16384, 3.5f * 16384);
    m.setBees(0, 0, 0);
    int queued = 0;
    int parked = 0;
    for (double s = 0; s < 1500; s += 0.05) {
        m.advance(0.05);
        int q = 0;
        int p = 0;
        for (const Economy::Pod &x : m.pods())
            if (x.origin == mine)
                q += x.state == Economy::Pod::kQueued, p += x.state == Economy::Pod::kParked;
        queued = std::max(queued, q), parked = std::max(parked, p);
    }
    // Two pods a packing (80 t into two of 40), so four or five inside.
    CHECK(queued >= 4 && queued <= 5 && parked == 15);
    const auto stock = m.mineStock(mine);
    const size_t before = m.pods().size();
    m.advance(60);
    CHECK(m.pods().size() == before && m.mineStock(mine) == stock); // full: stopped
}

// Bees docked inside a building lost go with it (exe.md#bees): a hub's
// at home, a mine's or storage facility's worker bee in its dock, still
// counted in COLONY SIZE; those out within 1.5 x its radius are killed,
// those further off let go (to a request or another hub). The caller takes
// the construction and cargo bees off its counts; worker bees are the
// economy's own.
void testBeesLostWithBuildings() {
    ColonyMap none;
    none.depositKind = [](int, int) { return 0; };
    none.depositAmount = [](int, int) { return 0; };
    auto kinds = [](const Economy &e) {
        std::array<int, 3> n{};
        for (const Economy::Bee &b : e.bees())
            ++n[b.worker ? 2 : b.cargo ? 1 : 0];
        return n;
    };
    // The hub: its bees at home go (still in COLONY SIZE), the four
    // construction bees out to a site survive, and setBees (given the old
    // counts until the losses are taken) doesn't make them again.
    {
        Economy e('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, none);
        const int hub = e.addBuilt("colony-hub", 0, 0);
        e.setBees(6, 2, 3);
        CHECK(e.order("construction-yard", 30000, 0, 0, 0));
        e.advance(2);
        CHECK(std::count_if(e.bees().begin(), e.bees().end(), [](const Economy::Bee &b) { return !b.home; }) == 4);
        const int size = e.colonySize();
        e.remove(hub);
        CHECK((kinds(e) == std::array<int, 3>{4, 0, 0}));
        CHECK(e.colonySize() == size - 1 + 7); // (the hub gone; its 7 bees deleted, not killed)
        CHECK(
            std::none_of(e.bees().begin(), e.bees().end(), [](const Economy::Bee &b) { return b.home || b.docking; }));
        e.setBees(6, 2, 3);
        CHECK((kinds(e) == std::array<int, 3>{4, 0, 0}));
        CHECK((e.takeLostBees() == std::array<int, 3>{2, 2, 0}));
        CHECK((e.takeLostBees() == std::array<int, 3>{}));
        e.setBees(4, 0, 0); // the caller's counts, less the losses
        CHECK((kinds(e) == std::array<int, 3>{4, 0, 0}));
    }
    // A storage facility's worker bee docked in it, the free one it was
    // given or one from the hub alike, goes with it.
    {
        Economy e('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, none);
        e.addBuilt("colony-hub", 0, 0);
        const int first = e.addBuilt("storage-facility", -20000, 0);
        e.setBees(0, 0, 1);
        CHECK(kinds(e)[2] == 2);
        const int second = e.addBuilt("storage-facility", 20000, 0);
        auto docked = [&](int at) {
            const ColonyStructure *s = e.structure(at);
            return std::any_of(e.bees().begin(), e.bees().end(), [&](const Economy::Bee &b) {
                return s && b.worker && b.site == at && b.inside && b.flight == 0 && b.dock == 0 && b.x == s->x &&
                       b.y == s->y;
            });
        };
        for (double s = 0; s < 60 && !(docked(first) && docked(second)); s += 0.05)
            e.advance(0.05);
        CHECK(docked(first) && docked(second));
        CHECK(e.vehicleJobs().empty()); // (the second's from the hub: no yard asked)
        e.remove(first);
        CHECK(kinds(e)[2] == 1);
        CHECK((e.takeLostBees() == std::array<int, 3>{}));
        e.setBees(0, 0, 1);
        CHECK(kinds(e)[2] == 1);
        e.remove(second);
        CHECK(kinds(e)[2] == 0);
        e.setBees(0, 0, 1);
        CHECK(kinds(e)[2] == 0);
    }
    // One out on the map with a pod (the mine's worker bee setting it down
    // on its yard): killed within 1.5 x the mine's radius (6000 without a
    // model), let go further off (here a radius of 100).
    for (const float radius : {0.0f, 100.0f}) {
        ColonyMap ore;
        ore.depositKind = [](int bx, int by) { return bx == 2 && by == 3 ? 5 : 0; };
        ore.depositAmount = [](int bx, int by) { return bx == 2 && by == 3 ? 300 : 0; };
        Economy e('F', {5000, 5000, 5000, 5000, 5000, 5000}, 50, ore);
        e.setDocks([radius](const std::string &) {
            Economy::DockPoints d;
            d.radius = radius;
            return d;
        });
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("resource-processor", 20000, 20000);
        const int mine = e.addBuilt("mining-station", 2.5f * 16384, 3.5f * 16384);
        e.setBees(0, 0, 0);
        int bee = 0;
        for (double s = 0; s < 900 && !bee; s += 0.05) {
            e.advance(0.05);
            for (const Economy::Bee &b : e.bees())
                if (b.worker && b.site == mine && !b.pods.empty() && b.flight > 0 && b.flown > 2)
                    bee = b.id;
        }
        CHECK(bee != 0);
        const int size = e.colonySize();
        e.remove(mine);
        const bool kept = std::any_of(e.bees().begin(), e.bees().end(),
                                      [&](const Economy::Bee &b) { return b.id == bee && !b.site; });
        CHECK(kept == (radius > 0) && kinds(e)[2] == (radius > 0 ? 2 : 1));
        CHECK(e.colonySize() == size - 1 && (e.takeLostBees() == std::array<int, 3>{}));
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.transport",
           {
               {"bees", [](const std::filesystem::path &) { testBees(); }},
               {"transports", [](const std::filesystem::path &) { testTransports(); }},
               {"transports without hub", [](const std::filesystem::path &) { testTransportsWithoutHub(); }},
               {"pods of lost buildings", [](const std::filesystem::path &) { testPodsOfLostBuildings(); }},
               {"klingon pods", [](const std::filesystem::path &) { testKlingonPods(); }},
               {"cargo trip", [](const std::filesystem::path &) { testCargoTrip(); }},
               {"cargo ask", [](const std::filesystem::path &) { testCargoAsk(); }},
               {"mine stops on queued pods", [](const std::filesystem::path &) { testMineStopsOnQueuedPods(); }},
               {"bees lost with buildings", [](const std::filesystem::path &) { testBeesLostWithBuildings(); }},
           });

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: the world: movement, paths, combat, placement, fog, repairs, orders, ticks and savestates.
//
//   reluva-tests newworlds.unit.world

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

void testWorld() {
    // A 10 x 10 tile plain with a wall of closed tiles down column 5 (open
    // only at row 9), and a cliff (a 3000-unit step) between columns 1 and 2
    // in rows 0-2.
    Terrain t;
    t.width = t.height = 10;
    t.moveClass.assign(100, 1);
    for (int y = 0; y < 9; ++y)
        t.moveClass[size_t(y) * 10 + 5] = 0;
    t.heightAt = [](float x, float y) { return x >= 2 * kTile && y < 3 * kTile ? 3000.0f : 0.0f; };
    World w(t);
    // (Nodes, 8 a tile each way: node n of tile t is t * 8 + n.)
    CHECK(!w.passable(5 * 8, 0) && w.passable(5 * 8 + 3, 9 * 8) && !w.passable(-1, 0) && !w.passable(80, 0));
    CHECK(!w.passableAt(5.5f * kTile, 0.5f * kTile) && w.passableAt(5.5f * kTile, 9.5f * kTile));
    CHECK(!w.canStep(1 * 8 + 7, 0, 1, 0) && w.canStep(1 * 8 + 7, 5 * 8, 1, 0) && !w.canStep(4 * 8 + 7, 0, 1, 0));
    CHECK(w.canStep(1 * 8 + 3, 0, 1, 0));       // across the open tile itself
    CHECK(!w.canStep(4 * 8 + 7, 9 * 8, 1, -1)); // a diagonal past the wall's end
    // Round the wall, through its gap at the top.
    const auto path = w.findPath(3.5f * kTile, 4.5f * kTile, 7.5f * kTile, 4.5f * kTile);
    CHECK(!path.empty() && std::fabs(path.back().first - 7.5f * kTile) < 1 &&
          std::fabs(path.back().second - 4.5f * kTile) < 1);
    bool viaGap = false;
    for (const auto &[x, y] : path)
        viaGap = viaGap || int(y / kTile) == 9;
    CHECK(viaGap);
    // A closed goal moves to an open tile beside it.
    const auto toWall = w.findPath(3.5f * kTile, 4.5f * kTile, 5.5f * kTile, 4.5f * kTile);
    CHECK(!toWall.empty() && int(toWall.back().first / kTile) != 5);

    // Units: selection, orders, groups, arrival.
    const int a = w.addUnit('F', groundScout('F'), 1.5f * kTile, 5.5f * kTile);
    const int b = w.addUnit('F', groundScout('F'), 1.5f * kTile, 6.5f * kTile);
    const int c = w.addUnit('K', groundScout('K'), 8.5f * kTile, 8.5f * kTile);
    CHECK(groundScout('R').model == "geo/rom/rfgs.geo");
    w.select({a, b});
    CHECK(w.selection() == (std::vector<int>{a, b}));
    w.setGroup(1);
    w.clearSelection();
    CHECK(w.selection().empty() && w.selectGroup(1) && w.selection().size() == 2 && !w.selectGroup(2));
    w.moveSelected(3.5f * kTile, 5.5f * kTile);
    CHECK(w.unit(a)->moving() && w.unit(b)->moving() && !w.unit(c)->moving());
    for (int i = 0; i < 200 && w.advance(0.1); ++i) {}
    const Unit &ua = *w.unit(a);
    const Unit &ub = *w.unit(b);
    CHECK(!ua.moving() && !ub.moving());
    CHECK(maths::hypot(ua.x - 3.5f * kTile, ua.y - 5.5f * kTile) < 2000 &&
          maths::hypot(ua.x - ub.x, ua.y - ub.y) > 500);
    float gx = 0;
    float gy = 0;
    CHECK(w.groupCentre(1, gx, gy) && std::fabs(gx - 3.5f * kTile) < 1500 && !w.groupCentre(3, gx, gy));
}

// World's own lookups, made as needed and never saved (each tile's steps
// out, the regions searches found closed, the id index): the same answers
// warm as from a world that has done nothing yet.
// Buildings in units' paths (STNW.exe's planners): another side's intact
// building closes its tiles whole; one's own (or one breached, at most 80%
// of its health) closes its block but the one-node ring along its edge.
void testBuildingPaths() {
    Terrain t;
    t.width = t.height = 16;
    t.moveClass.assign(256, 1);
    t.heightAt = [](float, float) { return 0.0f; };
    World w(t);
    const float block = 2 * kTile;
    // A hub (type 23, a block) in block (3, 3), slot 1's.
    const int hub = w.addUnit('K', UnitKind{"colony-hub", "", 0}, 3.5f * block, 3.5f * block);
    w.unit(hub)->building = true, w.unit(hub)->slot = 1, w.unit(hub)->type = 23;
    w.unit(hub)->hp = w.unit(hub)->maxHp = 100;
    const int car = w.addUnit('F', UnitKind{"tank", "", 1000}, 2.2f * block, 3.5f * block);
    w.unit(car)->slot = 0;
    auto through = [&](const std::vector<std::pair<float, float>> &path, bool ringOnly) {
        float x = w.unit(car)->x;
        float y = w.unit(car)->y;
        for (const auto &[px, py] : path) {
            for (int k = 1; k <= 64; ++k) {
                const float qx = x + (px - x) * float(k) / 64;
                const float qy = y + (py - y) * float(k) / 64;
                const int ix = int(qx / kCell) - 3 * 16;
                const int iy = int(qy / kCell) - 3 * 16;
                if (ix >= 0 && iy >= 0 && ix < 16 && iy < 16 && (!ringOnly || (ix > 0 && iy > 0 && ix < 15 && iy < 15)))
                    return true;
            }
            x = px, y = py;
        }
        return false;
    };
    const auto round = w.findPath(*w.unit(car), 4.8f * block, 3.5f * block);
    CHECK(!round.empty() && !through(round, false));
    // Its own: round its middle, the ring along the block's edge open.
    w.unit(car)->slot = 1;
    const auto own = w.findPath(*w.unit(car), 4.8f * block, 3.5f * block);
    CHECK(!own.empty() && !through(own, true));
    // Breached: as one's own to everyone.
    w.unit(car)->slot = 0;
    w.unit(hub)->hp = 80;
    const auto breached = w.findPath(*w.unit(car), 4.8f * block, 3.5f * block);
    CHECK(!breached.empty() && !through(breached, true));
    // A path to the building itself goes into it (the route's goal).
    w.unit(hub)->hp = 100;
    const auto to = w.findPath(*w.unit(car), 3.5f * block, 3.5f * block);
    CHECK(!to.empty() && maths::hypot(to.back().first - 3.5f * block, to.back().second - 3.5f * block) < 1);
    // A path from no unit, or a flier's, ignores them.
    CHECK(through(w.findPath(2.2f * block, 3.5f * block, 4.8f * block, 3.5f * block), false));
}

// Units holding nodes (STNW.exe's reservations): one driving past another
// never holds a node within one of the one it holds, going round it; a group
// sent to one point ends two nodes apart at least.
void testReservations() {
    Terrain t;
    t.width = t.height = 16;
    t.moveClass.assign(256, 1);
    t.heightAt = [](float, float) { return 0.0f; };
    World w(t);
    auto node = [](float v) { return int(std::floor(v / kCell)); };
    const int still = w.addUnit('F', UnitKind{"tank", "", 1200}, 20.5f * kCell, 20.5f * kCell);
    w.moveTo(still, 20.5f * kCell, 20.6f * kCell); // (its first move: it holds its node from then)
    for (int i = 0; i < 40; ++i)
        w.advance(0.05);
    CHECK(!w.unit(still)->holds.empty());
    const int car = w.addUnit('F', UnitKind{"tank", "", 1200}, 10.5f * kCell, 20.5f * kCell);
    w.moveTo(car, 30.5f * kCell, 20.5f * kCell);
    int nearest = 99;
    for (int i = 0; i < 2000 && w.unit(car)->moving(); ++i) {
        w.advance(0.05);
        // (The nodes it holds: its curve rounds a corner across the node
        // between two it holds.)
        for (const int c : w.unit(car)->holds)
            nearest = std::min(nearest, std::max(std::abs(c % 128 - 20), std::abs(c / 128 - 20)));
    }
    CHECK(!w.unit(car)->moving() && node(w.unit(car)->x) == 30 && nearest >= 2);
    // Four sent to one point.
    std::vector<int> group;
    for (int i = 0; i < 4; ++i)
        group.push_back(w.addUnit('F', UnitKind{"tank", "", 1200}, (40.5f + 3 * float(i)) * kCell, 60.5f * kCell));
    w.select(group);
    w.moveSelected(60.5f * kCell, 80.5f * kCell);
    for (int i = 0; i < 4000; ++i)
        w.advance(0.05);
    bool apart = true;
    bool stopped = true;
    for (size_t a = 0; a < group.size(); ++a) {
        stopped = stopped && !w.unit(group[a])->moving();
        for (size_t b = a + 1; b < group.size(); ++b) {
            const Unit &p = *w.unit(group[a]);
            const Unit &q = *w.unit(group[b]);
            apart = apart && std::max(std::abs(node(p.x) - node(q.x)), std::abs(node(p.y) - node(q.y))) >= 2;
        }
    }
    CHECK(apart && stopped);
}

// A ground unit whose move is dropped mid-way stops as the game's stopped
// plan does: the span it's on driven to its end (the span task runs on,
// 0x5f7200), then its curve run out two spans (0x5f99f0 at a span's end),
// ending on the window's last point, the one node it took there held; its
// other nodes let go by the releases as its window moves on. Sent on while
// it finishes its span, it keeps its curve.
void testBraking() {
    Terrain t;
    t.width = t.height = 16;
    t.moveClass.assign(256, 1);
    t.heightAt = [](float, float) { return 0.0f; };
    World w(t);
    const UnitKind tank{"tank", "", kPaceSpeed / 6};
    const double pace = double(tank.speed / kPaceSpeed);
    auto atSpanEnd = [&](const Unit &u) { return double(u.spanTicks + 1) * pace >= double(u.spans) + 1; };
    const int car = w.addUnit('F', tank, 10.5f * kCell, 20.5f * kCell);
    w.moveTo(car, 100.5f * kCell, 20.5f * kCell);
    // (Its first tick it stands: the first span's s = 0 that tick.)
    w.advance(0.05);
    CHECK(w.unit(car)->spline && w.unit(car)->x == 10.5f * kCell);
    for (int i = 0; i < 60 || atSpanEnd(*w.unit(car)); ++i)
        w.advance(0.05);
    const size_t held = w.unit(car)->holds.size();
    w.setPath(car, {});
    w.advance(0.05);
    const Unit *u = w.unit(car);
    CHECK(u->brake == 3 && u->spline && u->holds.size() == held && u->x > u->lastX);
    // (Its span's last step, then the run-out from the next tick.)
    int ticks = 1;
    for (; ticks < 20 && w.unit(car)->brake != 2; ++ticks)
        w.advance(0.05);
    u = w.unit(car);
    CHECK(ticks <= int(1 / pace) + 2 && u->brake == 2 && !u->spline);
    const float runEnd = u->ctrl[6];
    for (ticks = 0; ticks < 100 && w.unit(car)->brake; ++ticks)
        w.advance(0.05);
    u = w.unit(car);
    CHECK(u->x == runEnd && u->holds.size() == 1 && !u->moving() && ticks <= int(2 / pace) + 2);
    // Sent on: it sets off from where it stopped, still its first tick.
    const float stopX = u->x;
    w.moveTo(car, 100.5f * kCell, 20.5f * kCell);
    w.advance(0.05);
    CHECK(w.unit(car)->spline && w.unit(car)->x == stopX);
    // Sent on while it finishes its span: its curve kept, the point it
    // headed for its new path's first.
    for (int i = 0; i < 40 || atSpanEnd(*w.unit(car)); ++i)
        w.advance(0.05);
    const auto ahead = w.unit(car)->path.front();
    w.setPath(car, {});
    w.advance(0.05);
    CHECK(w.unit(car)->brake == 3);
    w.moveTo(car, 100.5f * kCell, 20.5f * kCell);
    CHECK(!w.unit(car)->path.empty() && w.unit(car)->path.front() == ahead);
    w.advance(0.05);
    CHECK(w.unit(car)->brake == 0 && w.unit(car)->spline && w.unit(car)->x > w.unit(car)->lastX);
    // At a span's end: run out.
    const int van = w.addUnit('F', tank, 10.5f * kCell, 22.5f * kCell);
    w.moveTo(van, 100.5f * kCell, 22.5f * kCell);
    for (int i = 0; i < 60 || !atSpanEnd(*w.unit(van)); ++i)
        w.advance(0.05);
    w.setPath(van, {});
    w.advance(0.05);
    const Unit *v = w.unit(van);
    CHECK(v->brake == 2);
    const float endX = v->ctrl[6];
    const float endY = v->ctrl[7];
    int spans = 1;
    for (; spans < 100 && w.unit(van)->brake; ++spans)
        w.advance(0.05);
    v = w.unit(van);
    CHECK(v->x == endX && v->y == endY && v->holds.size() == 1 && spans <= int(2 / pace) + 2);
}

// A parking group's member sent to its place that stopped short of it is
// sent there again (0x5e7240); one sent elsewhere since isn't.
void testBackToPlaces() {
    Terrain t;
    t.width = t.height = 16;
    t.moveClass.assign(256, 1);
    t.heightAt = [](float, float) { return 0.0f; };
    World w(t);
    const int id = w.addUnit('F', UnitKind{"tank", "", 1200}, 80.5f * kCell, 80.5f * kCell);
    w.laagers().push_back({0, 2, 2, {}});
    w.laagers().back().place[0] = id;
    const auto [px, py] = w.laagers().back().spot(0);
    w.rally(id, px, py);
    w.setPath(id, {}); // (held up and given up, far from its place)
    for (int i = 0; i < 40; ++i)
        w.advance(0.05);
    CHECK(w.unit(id)->moving());
    for (int i = 0; i < 4000 && w.unit(id)->moving(); ++i)
        w.advance(0.05);
    CHECK(maths::hypot(w.unit(id)->x - px, w.unit(id)->y - py) <= 4096);
    // Sent elsewhere: it stays there.
    w.moveTo(id, 80.5f * kCell, 80.5f * kCell);
    for (int i = 0; i < 4000 && w.unit(id)->moving(); ++i)
        w.advance(0.05);
    for (int i = 0; i < 100; ++i)
        w.advance(0.05);
    CHECK(!w.unit(id)->moving() && maths::hypot(w.unit(id)->x - 80.5f * kCell, w.unit(id)->y - 80.5f * kCell) < kCell);
}

void testCombat() {
    Terrain t;
    t.width = t.height = 20;
    t.moveClass.assign(400, 1);
    World w(t);
    const CombatType *disruptor = combatType(10);
    const CombatType *phaser = combatType(8);
    const CombatType *house = combatType(114);
    CHECK(disruptor && phaser && house);
    // The figures the game plays with (rewritten at its start-up).
    CHECK(disruptor->weapon.kind == WeaponKind::kSingle && disruptor->weapon.damage == 30 && disruptor->hp == 70);
    CHECK(phaser->weapon.kind == WeaponKind::kBurst && phaser->weapon.damage == 10 && phaser->weapon.magazine == 4 &&
          phaser->weapon.reload == 40 && phaser->weapon.range == 20000 && phaser->hp == 70);
    CHECK(house->building && house->hp == 600 && std::string(house->name) == "taubat-house");
    // A Klingon tank hostile to the Federation finds the tank in range and
    // hits it, 30 a shot; the Federation (neutral) can't answer.
    w.setStance(1, 0, 3);
    const int fed = spawnObject(w, 0, 'F', *phaser, 5 * kTile, 5 * kTile, {});
    const int kli = spawnObject(w, 1, 'K', *disruptor, 6.5f * kTile, 5 * kTile, {});
    CHECK(w.stance(1, 0) == 3 && w.stance(0, 1) == 2 && w.stance(1, 1) == 1);
    // (The tank shot at answers its attacker, whatever its stance; held
    // here, so the three shots are counted.)
    w.unit(fed)->holdFire = true;
    // (Once it has looked round and turned its turret a quarter turn.)
    for (int i = 0; i < 25; ++i)
        w.advance(0.1);
    CHECK(w.unit(fed) && w.unit(fed)->hp == 40 && w.unit(kli) && w.unit(kli)->hp == 70);
    bool shot = false;
    for (const WorldEvent &e : w.takeEvents())
        shot = shot || (e.kind == WorldEvent::kShot && e.from == kli && e.weapon == WeaponKind::kSingle);
    CHECK(shot);
    for (int i = 0; i < 60 && w.unit(fed); ++i)
        w.advance(0.1);
    CHECK(!w.unit(fed)); // three shots
    // The player's tank (1.2 times the hit points) ordered onto a house:
    // 40 a burst every 2.2 s, so 15 bursts for its 600.
    if (w.unit(kli))
        w.remove(kli); // (it and the phaser tank, which answered its fire, trade evenly)
    const int mine = spawnObject(w, 0, 'F', *phaser, 12 * kTile, 12 * kTile, {}, {}, true);
    const int home = spawnObject(w, 3, 'T', *house, 14 * kTile, 12 * kTile, "taubat-colony");
    CHECK(w.unit(mine)->maxHp == 84.0f && !w.unit(mine)->ai);
    // Cadet mode: twice the hit points instead of the race's bonus.
    setCadetMode(true);
    const int cadet = spawnObject(w, 0, 'F', *phaser, 12 * kTile, 20 * kTile, {}, {}, true);
    setCadetMode(false);
    CHECK(w.unit(cadet)->maxHp == 140.0f);
    w.remove(cadet);
    w.attack({mine}, home);
    for (int i = 0; i < 100; ++i)
        w.advance(0.1);
    CHECK(w.unit(home) && w.unit(home)->hp < 600);
    for (int i = 0; i < 300; ++i)
        w.advance(0.1);
    CHECK(!w.unit(home));
    // A Klingon tank hostile to it beside it: they exchange fire.
    const int kli2 = spawnObject(w, 1, 'K', *disruptor, w.unit(mine)->x, w.unit(mine)->y + 12000, {});
    CHECK(scriptNames(*w.unit(kli2), 0) == std::vector<std::string>{"klingon-disruptor-tank"});
    w.takeEvents();
    bool fired = false;
    bool answered = false;
    for (int i = 0; i < 100 && !(fired && answered); ++i) {
        w.advance(0.1);
        for (const WorldEvent &e : w.takeEvents()) {
            fired = fired || (e.kind == WorldEvent::kShot && e.from == kli2 && e.to == mine);
            answered = answered || (e.kind == WorldEvent::kShot && e.from == mine && e.to == kli2);
        }
    }
    CHECK(fired && answered);
}

void testFog() {
    Terrain t;
    t.width = t.height = 64;
    t.moveClass.assign(64 * 64, 1);
    World w(t);
    Fog fog(32, 32);
    auto count = [&](Fog::Channel c, int slot) {
        int n = 0;
        for (int by = 0; by < 32; ++by)
            for (int bx = 0; bx < 32; ++bx)
                n += fog.has(bx, by, c, slot);
        return n;
    };
    const float block = 16384;
    // A scout (class 5): a disc of 37 blocks seen and surveyed, nothing scanned.
    const int scout = spawnObject(w, 0, 'F', *combatType(97), 10.5f * block, 10.5f * block, {}, {}, true);
    fog.refresh(w);
    CHECK(count(Fog::kSeen, 0) == 37 && count(Fog::kSurveyed, 0) == 37 && count(Fog::kScanned, 0) == 0);
    CHECK(fog.has(10, 13, Fog::kSeen, 0) && !fog.has(10, 14, Fog::kSeen, 0) && fog.has(13, 10, Fog::kSeen, 0) &&
          !fog.has(13, 13, Fog::kSeen, 0) && !fog.has(10, 10, Fog::kSeen, 1));
    // A Klingon tank (class 3): 21 blocks, for its own side.
    spawnObject(w, 1, 'K', *combatType(10), 20.5f * block, 20.5f * block, {});
    // A science vehicle (class 4): the 3 x 3 round it scanned too.
    spawnObject(w, 0, 'F', *combatType(62), 25.5f * block, 5.5f * block, {}, {}, true);
    fog.refresh(w);
    CHECK(count(Fog::kSeen, 1) == 21 && count(Fog::kScanned, 0) == 9 && fog.has(25, 5, Fog::kDeep, 0));
    // The marks are of now: moved away, the old blocks clear within the
    // 64 ticks it takes to go round, a residue a tick.
    w.unit(scout)->x = 2.5f * block, w.unit(scout)->y = 25.5f * block;
    fog.tick(w);
    CHECK(fog.has(10, 10, Fog::kSeen, 0) || fog.has(10, 11, Fog::kSeen, 0));
    for (int i = 0; i < 64; ++i)
        fog.tick(w);
    CHECK(!fog.has(10, 10, Fog::kSeen, 0) && fog.has(2, 25, Fog::kSeen, 0) &&
          fog.seenAt(2.5f * block, 25.5f * block, 0));
    CHECK(count(Fog::kSeen, 0) == 37 + 34); // three of the scout's blocks off the map's edge
}

void testRepairsShieldsCloaking() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    // A vehicle mends a point, then waits 6400 / its full hit points ticks.
    {
        World w(t);
        const int tank = spawnObject(w, 0, 'F', *combatType(8), 100000, 100000, {});
        w.unit(tank)->hp = 10;
        Repairs r(w);
        r.tick();
        CHECK(w.unit(tank)->hp == 11);
        for (int i = 0; i < 91; ++i) // 6400 / 70
            r.tick();
        CHECK(w.unit(tank)->hp == 11);
        r.tick();
        CHECK(w.unit(tank)->hp == 12);
        // A site isn't mended.
        w.unit(tank)->built = 0.5f;
        for (int i = 0; i < 500; ++i)
            r.tick();
        CHECK(w.unit(tank)->hp == 12);
    }
    // A building with a construction yard filling the pool: a step every
    // 8 ticks, of 3 points with a skill-1 engineer in it; without a yard
    // the slow rate (1500 hp: a point every 4 / 3 + 1 ticks, cut down: 2).
    auto hubAfter = [&](bool yard) {
        World w(t);
        const int hub = spawnObject(w, 0, 'F', *combatType(23), 100000, 100000, {});
        if (yard)
            spawnObject(w, 0, 'F', *combatType(77), 140000, 100000, {});
        w.unit(hub)->hp = 300;
        Repairs r(w);
        r.setEngineering([&](int id) { return id == hub ? 1.0f : 0.0f; });
        for (int i = 0; i < 80; ++i)
            r.tick();
        return w.unit(hub)->hp;
    };
    CHECK(hubAfter(true) == 330 && hubAfter(false) == 340);

    // Shields: half the damage inside its own side's field, for the kinds
    // it covers; a security officer's skill divides what's left.
    {
        World w(t);
        const float bx = 10.5f * 16384;
        const float by = 10.5f * 16384;
        spawnObject(w, 1, 'K', *combatType(29), bx, by, {});
        const int tank = spawnObject(w, 1, 'K', *combatType(10), bx, by + 16384, {});
        const int bee = spawnObject(w, 1, 'K', *combatType(46), bx, by + 16384, {});
        const int fed = spawnObject(w, 0, 'F', *combatType(8), bx + 16384, by, {});
        const int far = spawnObject(w, 1, 'K', *combatType(10), bx + 5 * 16384, by, {});
        Fog fog(64, 64);
        fog.refresh(w);
        CHECK(shieldedDamage(*w.unit(tank), 40, &fog, 0) == 20);
        CHECK(shieldedDamage(*w.unit(tank), 40, &fog, 1) == 4);
        CHECK(shieldedDamage(*w.unit(bee), 40, &fog, 0) == 40);
        CHECK(shieldedDamage(*w.unit(fed), 40, &fog, 0) == 40);
        CHECK(shieldedDamage(*w.unit(far), 40, &fog, 0) == 40);
        // A weak generator's field shrinks to a plus: the corner blocks are out.
        for (const Unit &u : w.units())
            if (u.name == "shield-generator")
                w.unit(u.id)->efficiency = 0.5f;
        fog.refresh(w);
        CHECK(fog.has(10, 11, Fog::kShielded, 1) && !fog.has(11, 11, Fog::kShielded, 1));
    }
    // The economy offers the defences once what they need stands.
    {
        Economy e('F', {500, 1000, 2300, 500, 4000, 5000}, 50, ColonyMap{});
        e.addBuilt("colony-hub", 0, 0);
        e.addBuilt("construction-yard", 20000, 0);
        const BuildingType &shield = *buildingType("shield-generator");
        const BuildingType &turret = *buildingType("defensive-weapon");
        CHECK(!e.available(shield) && !e.available(turret));
        for (const char *b : {"construction-yard-upgrade", "security-center", "science-station", "shield-buffer-lab",
                              "colony-hub-upgrade"})
            e.addBuilt(b, 0, 0);
        CHECK(e.available(shield) && !e.available(turret));
        e.addBuilt("shield-generator", 40000, 0);
        CHECK(e.available(turret));
    }

    // Cloaking: 300 ticks seen, a 63-tick fade, then out of everyone's
    // sights; to fire it decloaks once aimed (63 ticks without a shot),
    // seen from the decloak's first tick, so its target can fire first.
    {
        World w(t);
        w.setStance(0, 2, 3);
        w.setStance(2, 0, 3);
        const int rom = spawnObject(w, 2, 'R', *combatType(35), 100000, 100000, {});
        auto ticks = [&](int n) {
            for (int i = 0; i < n; ++i)
                w.advance(0.05);
        };
        ticks(301);
        CHECK(w.unit(rom)->fading > 0 && !w.unit(rom)->cloaked);
        ticks(63);
        CHECK(w.unit(rom)->cloaked);
        w.takeEvents();
        const int fed = spawnObject(w, 0, 'F', *combatType(8), 110000, 100000, {});
        ticks(12);
        CHECK(w.unit(rom)->cloaked && w.unit(rom)->target == fed); // (still aiming)
        // (Aimed: the decloak starts.)
        for (int i = 0; i < 100 && w.unit(rom)->cloaked; ++i)
            ticks(1);
        CHECK(!w.unit(rom)->cloaked && w.unit(rom)->fading > 0);
        bool romFired = false;
        bool fedFired = false;
        for (const WorldEvent &e : w.takeEvents()) {
            romFired = romFired || (e.kind == WorldEvent::kShot && e.from == rom);
            fedFired = fedFired || (e.kind == WorldEvent::kShot && e.from == fed);
        }
        CHECK(!romFired && !fedFired);
        ticks(45);
        for (const WorldEvent &e : w.takeEvents()) {
            romFired = romFired || (e.kind == WorldEvent::kShot && e.from == rom);
            fedFired = fedFired || (e.kind == WorldEvent::kShot && e.from == fed);
        }
        CHECK(!romFired && fedFired); // (the Federation tank first)
        ticks(40);
        for (const WorldEvent &e : w.takeEvents())
            romFired = romFired || (e.kind == WorldEvent::kShot && e.from == rom);
        CHECK(romFired);
    }
}

void testOrders() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(128 * 128, 1);
    auto shotsFrom = [](World &w, int id, bool &whileMoving) {
        int n = 0;
        for (const WorldEvent &e : w.takeEvents())
            if (e.kind == WorldEvent::kShot && e.from == id) {
                ++n;
                whileMoving = whileMoving || w.unit(id)->moving();
            }
        return n;
    };
    // A move fires on the way and keeps going; a cloaking unit's move
    // doesn't fire, its attack en route does.
    {
        World w(t);
        w.setStance(0, 1, 3); // (the shooter's side hostile: 0x5d18c0)
        const int tank = spawnObject(w, 0, 'F', *combatType(8), 100000, 100000, {}, {}, true);
        spawnObject(w, 1, 'K', *combatType(37), 100000, 112000, {}); // a scout: unarmed, fired on
        w.select({tank});
        w.moveSelected(100000, 400000);
        bool moving = false;
        int shots = 0;
        for (int i = 0; i < 40; ++i) {
            w.advance(0.05);
            shots += shotsFrom(w, tank, moving);
        }
        CHECK(shots > 0 && moving && w.unit(tank)->y > 100500);
    }
    auto cloakedShots = [&](UnitOrder order) {
        World w(t);
        w.setStance(2, 0, 3);
        const int rom = spawnObject(w, 2, 'R', *combatType(35), 100000, 100000, {}, {}, true);
        spawnObject(w, 0, 'F', *combatType(97), 100000, 112000, {});
        w.select({rom});
        w.moveSelected(100000, 400000, order);
        bool moving = false;
        int shots = 0;
        for (int i = 0; i < 200; ++i) {
            w.advance(0.05);
            shots += shotsFrom(w, rom, moving);
        }
        return shots;
    };
    CHECK(cloakedShots(UnitOrder::kMove) == 0 && cloakedShots(UnitOrder::kEnRoute) > 0);
    // An assault fires from where the unit stands: out of range, it waits.
    {
        World w(t);
        w.setStance(0, 1, 3);
        const int tank = spawnObject(w, 0, 'F', *combatType(8), 100000, 100000, {}, {}, true);
        const int far = spawnObject(w, 1, 'K', *combatType(46), 100000, 160000, {});
        w.assault({tank}, far);
        w.advance(2);
        CHECK(w.unit(tank)->y == 100000 && w.unit(tank)->target == far);
    }
    // Protecting a spot: after whoever attacks the side, then back.
    {
        World w(t);
        w.setStance(1, 0, 3);
        w.setStance(0, 1, 3);
        const int guard = spawnObject(w, 0, 'F', *combatType(8), 100000, 100000, {}, {}, true);
        const int hub = spawnObject(w, 0, 'F', *combatType(23), 300000, 100000, {}, {}, true);
        w.protect({guard});
        const int raider = spawnObject(w, 1, 'K', *combatType(37), 300000, 115000, {}); // a scout
        w.unit(raider)->weapon = combatType(8)->weapon;                                 // armed (weakly), to provoke
        w.unit(raider)->weapon.damage = 1;
        w.unit(raider)->hp = w.unit(raider)->maxHp = 6;
        bool left = false;
        for (int i = 0; i < 4000 && w.unit(raider); ++i) {
            w.advance(0.05);
            w.takeEvents();
            left = left || maths::hypot(w.unit(guard)->x - 100000, w.unit(guard)->y - 100000) > 40000;
        }
        CHECK(left && !w.unit(raider) && w.unit(hub));
        for (int i = 0; i < 4000 && maths::hypot(w.unit(guard)->x - 100000, w.unit(guard)->y - 100000) > 9000; ++i)
            w.advance(0.05);
        CHECK(maths::hypot(w.unit(guard)->x - 100000, w.unit(guard)->y - 100000) <= 9000);
    }
    // The parking groups (STNW.exe's laagers, 0x5e6c80, 0x4f8800): 16
    // places, rows of four 4096 apart from 2560 inside the block's low
    // corner, first free first; the block from the hub's, ring by ring of
    // a square half a block off it, walked from (+r, +r) down, left, up,
    // right, not in the map's outer ring; a full group, the next block.
    {
        Terrain g;
        g.width = g.height = 32;
        g.moveClass.assign(32 * 32, 1);
        g.heightAt = [](float, float) { return 0.0f; };
        g.ground.assign(32 * 32, kOpenGround);
        World open(g);
        std::vector<LaagerPlace> at;
        for (int i = 0; i < 17; ++i)
            at.push_back(joinLaager(open, 0, -1, 20000, 40000));   // the hub in block (1, 2)
        CHECK(at[0].x == 16384 + 2560 && at[0].y == 16384 + 2560); // block (1, 1)
        CHECK(at[5].x == at[0].x + 4096 && at[5].y == at[0].y + 4096);
        CHECK(at[16].laager == 1 && at[16].x == 16384 + 2560 && at[16].y == 32768 + 2560); // then (1, 2)
        CHECK(open.laagers().size() == 2 && open.laagers()[0].bx == 1 && open.laagers()[0].by == 1);
        // Building ground everywhere but two blocks of open ground: (5, 2)
        // and (1, 4), the nearer in the walk (two rings out) taken.
        g.ground.assign(32 * 32, kBuildGround);
        for (const auto &[bx, by] : {std::pair{5, 2}, std::pair{1, 4}})
            for (int i = 0; i < 4; ++i)
                g.ground[size_t(2 * by + (i >> 1)) * 32 + size_t(2 * bx + (i & 1))] = kOpenGround;
        World ground(g);
        const LaagerPlace p = joinLaager(ground, 0, -1, 20000, 40000);
        CHECK(p.x == 16384 * 1 + 2560 && p.y == 16384 * 4 + 2560);
        // A second side's group can't share it: the other block.
        const LaagerPlace q = joinLaager(ground, 1, -1, 20000, 40000);
        CHECK(q.x == 16384 * 5 + 2560 && q.y == 16384 * 2 + 2560);
    }
}

void testSaveState() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int bx, int by) { return (bx + by) % 9 == 0 ? 1 : 0; };
    map.depositAmount = [](int, int) { return 500; };
    auto state = [](MissionSim &sim) {
        save::Serializer s = save::Serializer::saver();
        sim.syncState(s);
        return s.take();
    };
    for (const auto &[mission, side] : {std::pair{"F1", 'F'}, std::pair{"K1", 'K'}, std::pair{"R1", 'R'}}) {
        const std::vector<ColonyBuilding> colony = MissionSim::placedColony(mission, side);
        MissionSim a(mission, side, t, map, 64, 64, colony);
        a.advance(120);
        const std::vector<uint8_t> saved = state(a);
        MissionSim b(mission, side, t, map, 64, 64, colony);
        save::Serializer in = save::Serializer::loader(saved);
        b.syncState(in);
        CHECK(in.ok() && in.atEnd());
        CHECK(state(b) == saved); // loaded whole
        a.advance(180);
        b.advance(180);
        CHECK(state(a) == state(b)); // and on the same way
        CHECK(a.world().units().size() == b.world().units().size() && a.clock() == b.clock());
        // Another mission's state isn't taken.
        MissionSim other("F2", 'F', t, map, 64, 64, MissionSim::placedColony("F2", 'F'));
        save::Serializer wrong = save::Serializer::loader(saved);
        other.syncState(wrong);
        CHECK(!wrong.ok());
    }
}

// Building placement (exe.md#building-placement): footprints of a block,
// a tile or a quarter; building ground for the first two, open ground for
// mines, anything for a quarter; the map's outer ring out; seen blocks
// only; a block's parts taken by what stands there (another side's block
// closed to the smaller ones); no unit in the way.
void testPlacement() {
    Terrain t;
    t.width = t.height = 20; // 10 x 10 blocks
    t.moveClass.assign(400, 1);
    t.ground.assign(400, kBuildGround);
    for (int ty = 0; ty < 20; ++ty)
        for (int tx = 12; tx < 14; ++tx) // block column 6: open ground
            t.ground[size_t(ty) * 20 + size_t(tx)] = kOpenGround;
    World w(t);
    const float B = 16384;
    auto at = [&](float bx, float by) { return std::make_pair(bx * B, by * B); };
    auto test = [&](int type, std::pair<float, float> p, int slot = 0) {
        return placementTest(w, type, p.first, p.second, slot, [](int, int) { return true; });
    };
    CHECK(footprintOf(23) == Footprint::kBlock && footprintOf(53) == Footprint::kTile &&
          footprintOf(80) == Footprint::kQuarter && footprintOf(45) == Footprint::kMine);
    CHECK(snapped(Footprint::kBlock, 3.2f * B, 3.9f * B) == std::make_pair(3.5f * B, 3.5f * B));
    CHECK(snapped(Footprint::kTile, 3.2f * B, 3.9f * B) == std::make_pair(3.25f * B, 3.75f * B));
    CHECK(test(23, at(0.5f, 3.5f)) == PlaceFail::kEdge && test(23, at(9.5f, 3.5f)) == PlaceFail::kEdge);
    CHECK(test(23, at(3.5f, 3.5f)) == PlaceFail::kNone);
    CHECK(test(23, at(6.5f, 3.5f)) == PlaceFail::kGround && test(45, at(6.5f, 3.5f)) == PlaceFail::kNone &&
          test(45, at(3.5f, 3.5f)) == PlaceFail::kGround && test(80, at(6.2f, 3.2f)) == PlaceFail::kNone);
    CHECK(placementTest(w, 23, 3.5f * B, 3.5f * B, 0, [](int, int) { return false; }) == PlaceFail::kUnseen);
    // A hub in block 3,3 fills it; a yard tile beside it in block 3,4 fits,
    // and a gun's quarter next to the yard; another side's tile there doesn't.
    spawnObject(w, 0, 'F', *combatType(23), 3.5f * B, 3.5f * B, {});
    CHECK(test(53, at(3.25f, 3.25f)) == PlaceFail::kTaken && test(80, at(3.1f, 3.1f)) == PlaceFail::kTaken);
    spawnObject(w, 0, 'K', *combatType(53), 3.25f * B, 4.25f * B, {});
    CHECK(test(53, at(3.25f, 4.25f)) == PlaceFail::kTaken && test(80, at(3.6f, 4.1f)) == PlaceFail::kNone);
    CHECK(test(53, at(3.75f, 4.75f), 1) == PlaceFail::kTaken && test(53, at(3.75f, 4.75f), 0) == PlaceFail::kNone);
    CHECK(test(23, at(3.5f, 4.5f)) == PlaceFail::kTaken);
    CHECK(placementBlocker(w, 82, 3.25f * B, 4.25f * B) != 0 && placementBlocker(w, 82, 4.25f * B, 4.25f * B) == 0);
    // A unit standing on the spot.
    spawnObject(w, 0, 'F', *combatType(8), 5.5f * B, 5.5f * B, {});
    CHECK(test(23, at(5.5f, 5.5f)) == PlaceFail::kUnits && test(23, at(4.5f, 7.5f)) == PlaceFail::kNone);
}

// Projectiles (exe.md#sides-and-combat): a disruptor bolt flies 5400
// units a tick and hurts its target only on arrival; a side's own in the
// line of fire stop it firing, but one that drives in after passes the
// shot through (no friendly fire); a shell flies its arc.
void testProjectiles() {
    Terrain t;
    t.width = t.height = 40;
    t.moveClass.assign(1600, 1);
    // A gun's pitch: a target on a cliff 20000 above, 15000 off, is past
    // the phaser tank's 20 degrees up, so never fired on.
    for (const float rise : {0.0f, 20000.0f}) {
        Terrain cliff = t;
        cliff.heightAt = [rise](float x, float) { return x > 150000 ? rise : 0.0f; };
        World c(cliff);
        c.setStance(0, 1, 3);
        const int tank = spawnObject(c, 0, 'F', *combatType(8), 140000, 20 * 8192.0f, {});
        const int above = spawnObject(c, 1, 'K', *combatType(10), 155000, 20 * 8192.0f, {});
        c.unit(above)->holdFire = true;
        bool shot = false;
        for (int i = 0; i < 100; ++i) {
            c.advance(0.05);
            for (const WorldEvent &e : c.takeEvents())
                shot = shot || (e.kind == WorldEvent::kShot && e.from == tank);
        }
        CHECK(shot == (rise == 0)); // (on level ground it fires)
    }
    World w(t);
    w.setStance(1, 0, 3);
    const float y = 20 * 8192.0f;
    const int back = spawnObject(w, 1, 'K', *combatType(10), 100000, y, {});
    const int front = spawnObject(w, 1, 'K', *combatType(10), 106000, y, {});
    const int fed = spawnObject(w, 0, 'F', *combatType(8), 116000, y, {});
    w.unit(front)->holdFire = true;
    const float hp = w.unit(fed)->hp;
    bool fired = false;
    for (int ticks = 0; ticks < 200 && !fired; ++ticks) {
        w.advance(0.05);
        for (const WorldEvent &e : w.takeEvents())
            fired = fired || (e.kind == WorldEvent::kShot && e.from == back);
    }
    CHECK(!fired); // its own tank is in the way
    w.unit(front)->y = w.unit(front)->lastY = y + 8000;
    for (int ticks = 0; ticks < 200 && !fired; ++ticks) {
        w.advance(0.05);
        for (const WorldEvent &e : w.takeEvents())
            fired = fired || (e.kind == WorldEvent::kShot && e.from == back);
    }
    CHECK(fired && !w.projectiles().empty());
    w.unit(front)->y = w.unit(front)->lastY = y; // back into the line, after the shot
    // 16000 away: three ticks out, the front tank no shield.
    CHECK(w.unit(fed)->hp == hp);
    bool hit = false;
    for (int i = 0; i < 8; ++i) {
        w.advance(0.05);
        for (const WorldEvent &e : w.takeEvents())
            hit = hit || (e.kind == WorldEvent::kHit && e.to == fed);
    }
    CHECK(hit && (!w.unit(fed) || w.unit(fed)->hp < hp));
    CHECK(w.unit(front)->hp == w.unit(front)->maxHp);
    // A defensive turret's shots take 300 power each; without it, it's
    // silent; a tank pays nothing.
    {
        World p(t);
        p.setStance(0, 1, 3);
        p.setStance(1, 0, 3);
        int asked = 0;
        p.setShotPower([&](const Unit &, float power) {
            asked += int(power);
            return false;
        });
        const int turret = spawnObject(p, 0, 'F', *combatType(80), 100000, y, {}, {}, true);
        const int tank = spawnObject(p, 1, 'K', *combatType(10), 112000, y, {});
        bool turretFired = false;
        bool tankFired = false;
        for (int i = 0; i < 100; ++i) {
            p.advance(0.05);
            for (const WorldEvent &e : p.takeEvents())
                if (e.kind == WorldEvent::kShot)
                    turretFired = turretFired || e.from == turret, tankFired = tankFired || e.from == tank;
        }
        CHECK(!turretFired && tankFired && asked >= 300);
    }
    // A turret that turns only 60 degrees each way (the Romulan armed APC)
    // won't pick an enemy behind it; told to attack, it drives at it and
    // fires once it's in the arc.
    {
        World r(t);
        r.setStance(2, 0, 3);
        r.setStance(0, 2, 2);
        const int apc = spawnObject(r, 2, 'R', *combatType(64), 100000, y, {}, {}, true);
        CHECK(std::abs(combatType(64)->weapon.arc - 1.047f) < 0.01f);
        r.unit(apc)->heading = 0; // facing east
        const int behind = spawnObject(r, 0, 'F', *combatType(8), 88000, y, {});
        auto apcFired = [&](int ticks) {
            bool any = false;
            for (int i = 0; i < ticks; ++i) {
                r.advance(0.05);
                for (const WorldEvent &e : r.takeEvents())
                    any = any || (e.kind == WorldEvent::kShot && e.from == apc);
            }
            return any;
        };
        CHECK(!apcFired(100) && std::abs(r.unit(apc)->heading) < 0.01f);
        r.select({apc});
        r.attack({apc}, behind);
        CHECK(apcFired(200));
    }
    // A shell: up its arc and down onto a building 18000 away.
    World a(t);
    a.setStance(0, 1, 3);
    const int gun = spawnObject(a, 0, 'F', *combatType(47), 100000, y, {});
    const int hut = spawnObject(a, 1, 'T', *combatType(114), 118000, y, {}, {}, true);
    float highest = 0;
    bool landed = false;
    for (int i = 0; i < 400 && !landed; ++i) {
        a.advance(0.05);
        for (const Projectile &p : a.projectiles())
            highest = std::max(highest, p.z);
        for (const WorldEvent &e : a.takeEvents())
            landed = landed || (e.kind == WorldEvent::kHit && e.to == hut);
    }
    // (The low arc: about 13 degrees up at that range, topping out near 1000.)
    CHECK(gun && landed && highest > 800 && highest < 1300);
    // A shot leads a target crossing in front of it: aimed where the
    // target's last step takes it in the shot's time.
    {
        World l(t);
        const int leadGun = spawnObject(l, 1, 'K', *combatType(10), 100000, 100000, {});
        const int scout = spawnObject(l, 0, 'F', *combatType(97), 100000, 115000, {});
        l.moveTo(scout, 250000, 115000);
        // (Up to its pace first: its curve starts from rest.)
        for (int i = 0; i < 20; ++i)
            l.advance(0.05);
        l.setStance(1, 0, 3);
        float aimX = 0;
        float atX = 0;
        for (int i = 0; i < 200 && aimX == 0; ++i) {
            l.advance(0.05);
            for (const WorldEvent &e : l.takeEvents())
                if (e.kind == WorldEvent::kShot && e.from == leadGun && l.unit(scout))
                    aimX = e.x1, atX = l.unit(scout)->x;
        }
        CHECK(aimX > atX + 100);
    }
}

// The simulation runs in fixed ticks (mission_sim.h): moved on a frame at
// a time or a tenth of a second at a time, a mission ends up the same.
void testFixedTicks() {
    Terrain t;
    t.width = t.height = 128;
    t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
    t.heightAt = [](float, float) { return 0.0f; };
    ColonyMap map;
    map.depositKind = [](int bx, int by) { return (bx + by) % 9 == 0 ? 1 : 0; };
    map.depositAmount = [](int, int) { return 500; };
    auto state = [](MissionSim &sim) {
        save::Serializer s = save::Serializer::saver();
        sim.syncState(s);
        return s.take();
    };
    for (const auto &[mission, side] : {std::pair{"F1", 'F'}, std::pair{"K1", 'K'}}) {
        const std::vector<ColonyBuilding> colony = MissionSim::placedColony(mission, side);
        MissionSim tenths(mission, side, t, map, 64, 64, colony);
        MissionSim frames(mission, side, t, map, 64, 64, colony);
        constexpr int kSeconds = 150;
        for (int i = 0; i < kSeconds * 10; ++i)
            tenths.advance(0.1);
        for (int i = 0; i < kSeconds * 60; ++i)
            frames.advance(1.0 / 60);
        CHECK(std::abs(tenths.clock() - kSeconds) < 1e-9 && tenths.clock() == frames.clock());
        CHECK(tenths.world().tick() == kSeconds * 20 && frames.world().tick() == kSeconds * 20);
        CHECK(state(tenths) == state(frames));
        CHECK(tenths.world().units().size() == frames.world().units().size());
    }
}

void testWorldPathCaches() {
    Terrain t;
    t.width = 24, t.height = 20;
    t.moveClass.assign(size_t(t.width * t.height), 1);
    uint32_t seed = 12345;
    auto rnd = [&] { return (seed = seed * 1664525u + 1013904223u) >> 8; };
    for (int &c : t.moveClass)
        if (rnd() % 7 == 0)
            c = 0;
    // A pit walled round (columns and rows 2-7), open inside.
    for (int y = 2; y <= 7; ++y)
        for (int x = 2; x <= 7; ++x)
            t.moveClass[size_t(y * t.width + x)] = (x == 2 || x == 7 || y == 2 || y == 7) ? 0 : 1;
    // Ramps and a plateau behind a cliff.
    t.heightAt = [](float x, float y) {
        return x > 12 * kTile && y > 10 * kTile ? 3000.0f : float(int(x / 3000) % 3) * 700;
    };
    World warm(t);
    for (int ty = -1; ty <= t.height; ++ty)
        for (int tx = -1; tx <= t.width; ++tx)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const World cold(t);
                    CHECK(cold.canStep(tx, ty, dx, dy) == warm.canStep(tx, ty, dx, dy));
                }
    // Paths, warm and cold, each asked twice; and from where each ends
    // (a unit stuck short of a goal it can't reach asks again).
    int stuck = 0;
    for (int q = 0; q < 300; ++q) {
        float x0 = float(rnd() % uint32_t(t.width * 8192));
        float y0 = float(rnd() % uint32_t(t.height * 8192));
        const float x1 = float(rnd() % uint32_t(t.width * 8192));
        const float y1 = float(rnd() % uint32_t(t.height * 8192));
        if (q % 4 == 0) // from inside the pit
            x0 = (3.5f + float(q % 3)) * kTile, y0 = (3.5f + float(q % 4)) * kTile;
        const auto path = World(t).findPath(x0, y0, x1, y1);
        CHECK(warm.findPath(x0, y0, x1, y1) == path && warm.findPath(x0, y0, x1, y1) == path);
        if (!path.empty()) {
            const auto [ex, ey] = path.back();
            const auto again = World(t).findPath(ex, ey, x1, y1);
            CHECK(warm.findPath(ex, ey, x1, y1) == again);
            stuck += again.empty() && (int(ex / kTile) != int(x1 / kTile) || int(ey / kTile) != int(y1 / kTile));
        }
    }
    CHECK(stuck > 0);
    // What's worked out goes with the terrain it came from: a unit in the
    // pit finds no way out (and, from where it ends, no way again, the
    // region known), then the pit opened (a new pathGeneration) finds one,
    // as a world that only ever had the opened terrain does.
    World changing(t);
    const float px = 4.5f * kTile;
    const float py = 4.5f * kTile;
    const float gx = 20.5f * kTile;
    const float gy = 4.5f * kTile;
    const auto inPit = changing.findPath(px, py, gx, gy);
    CHECK(!inPit.empty() && inPit.back().first < 7 * kTile);
    const auto [sx, sy] = inPit.back();
    CHECK(changing.findPath(sx, sy, gx, gy).empty());
    Terrain opened = t;
    for (int x = 7; x <= 21; ++x)
        opened.moveClass[size_t(4 * t.width + x)] = 1;
    const uint32_t before = changing.pathGeneration();
    changing.setTerrain(opened);
    CHECK(changing.pathGeneration() != before);
    const auto wayOut = changing.findPath(sx, sy, gx, gy);
    CHECK(!wayOut.empty() && wayOut.back().first > 20 * kTile);
    CHECK(wayOut == World(opened).findPath(sx, sy, gx, gy));
    // (Nodes: the pit's east wall's west edge, tile 6's east column, row 4.)
    CHECK(changing.canStep(6 * 8 + 7, 4 * 8 + 4, 1, 0) && !World(t).canStep(6 * 8 + 7, 4 * 8 + 4, 1, 0));
    // The id index: through adding, removing and a save loaded.
    std::vector<int> ids;
    for (int i = 0; i < 8; ++i)
        ids.push_back(warm.addUnit('F', groundScout('F'), (1.5f + float(i)) * kTile, 0.5f * kTile));
    warm.remove(ids[2]);
    warm.remove(ids[5]);
    auto indexed = [](const World &w, int id) {
        const Unit *found = nullptr;
        for (const Unit &u : w.units())
            if (u.id == id)
                found = &u;
        return w.unit(id) == found;
    };
    for (int id = -1; id < 12; ++id)
        CHECK(indexed(warm, id));
    CHECK(!warm.unit(ids[2]) && warm.unit(ids[3]) && warm.unit(ids[3])->x == 4.5f * kTile);
    save::Serializer out = save::Serializer::saver();
    warm.syncState(out);
    World loaded(t);
    save::Serializer in = save::Serializer::loader(out.take());
    loaded.syncState(in);
    CHECK(in.ok());
    for (int id = -1; id < 12; ++id)
        CHECK(indexed(loaded, id));
    CHECK(loaded.unit(ids[7]) && loaded.unit(ids[7])->x == 8.5f * kTile && !loaded.unit(ids[5]));
    const int added = loaded.addUnit('K', groundScout('K'), 0.5f * kTile, 0.5f * kTile);
    CHECK(added == ids.back() + 1 && loaded.unit(added) && loaded.unit(added)->side == 'K');
}

// The map's movement nodes (exe-tables.md#movement-nodes): 8 x 8 a tile,
// on its layers; a step stays on its layer within a tile unless the tile
// joins two, crosses an edge onto the layer open there, and the solid
// decor's nodes are closed.
void testMovementNodes() {
    // Two tiles: the west one a cliff (layer 0 the south half, layer 1 the
    // north), the east one open on one layer.
    GmfMap map;
    map.width = 1, map.height = 1;
    GmfMap::Tile cliff;
    GmfMap::Tile open;
    cliff.walkLayers = 2, open.walkLayers = 1;
    for (int row = 0; row < 8; ++row) {
        cliff.walk[size_t(row < 4 ? 0 : 1)][size_t(row)] = 0xff;
        open.walk[0][size_t(row)] = 0xff;
    }
    map.tiles = {cliff, open};
    map.blocks = {{0, 1, 1, 0}}; // (tiles 0 and 3 west, 1 and 2 east; both rows alike)
    map.cells = {GmfMap::Cell{}};
    // A tree (slot 16: group 4) on layer 0 at the east tile's node (2, 1);
    // a bush (slot 0) at (4, 1) doesn't close its node.
    GmfMap::Scenery tree;
    GmfMap::Scenery bush;
    tree.x = 8 + 2, tree.y = 1, tree.slot = 16, tree.type = 1;
    bush.x = 8 + 4, bush.y = 1, bush.slot = 0;
    map.scenery = {tree, bush};
    const Terrain t = terrainOf(map, [](float, float) { return 0.0f; });
    CHECK(t.width == 2 && t.height == 2 && t.nodes.size() == 4 && t.nodes[0].layers == 2);
    const World w(t);
    CHECK(w.passable(3, 3) && w.passable(3, 4) && !w.passable(10, 1) && w.passable(12, 1));
    CHECK(!w.canStep(3, 3, 0, 1) && !w.canStep(3, 4, 0, -1)); // up or down the cliff
    CHECK(w.canStep(7, 2, 1, 0) && w.canStep(7, 5, 1, 0));    // into the open tile from either layer
    CHECK(w.canStep(8, 5, -1, 0) && w.canStep(8, 2, -1, 0));
    // Round the cliff through the open tile.
    const auto path = w.findPath(3.5f * kCell, 2.5f * kCell, 3.5f * kCell, 5.5f * kCell);
    bool east = false;
    for (const auto &[x, y] : path)
        east = east || x >= kTile;
    CHECK(!path.empty() && east && std::fabs(path.back().second - 5.5f * kCell) < 1);
    // A tile joining its two layers: straight up.
    Terrain joined = t;
    joined.nodes[0].links = 1 << 1 | 1 << 3;
    const World j(joined);
    CHECK(j.canStep(3, 3, 0, 1) && j.canStep(3, 4, 0, -1));
    const auto up = j.findPath(3.5f * kCell, 2.5f * kCell, 3.5f * kCell, 5.5f * kCell);
    CHECK(up.size() == 1 && std::fabs(up.back().first - 3.5f * kCell) < 1);
    // A building placed in play knocks the tree down (its node opens); not
    // before play is on, and each block once.
    World k(t);
    k.knockDown(1.5f * kTile, 0.5f * kTile);
    CHECK(!k.passable(10, 1) && k.knockedDown().empty());
    k.setKnockDown(true);
    const uint32_t generation = k.pathGeneration();
    k.knockDown(1.5f * kTile, 0.5f * kTile);
    k.knockDown(0.5f * kTile, 1.5f * kTile);
    CHECK(k.passable(10, 1) && k.knockedDown().size() == 1 && k.knockedDown()[0] == std::make_pair(0, 0));
    CHECK(k.pathGeneration() != generation);
    k.setTerrain(t); // (as made again: the blocks knocked down stay down)
    CHECK(k.passable(10, 1));

    // A bridge: three tiles in a row, the middle one's deck (layer 1, rows
    // 3-4) over open ground (layer 0); its west and east edges' only
    // segments are the deck's. A unit driving across is on the deck there,
    // and on the ground again beyond; its paths start on its layer.
    // (On open ground 16 tiles square: the route planner's budget is an
    // eighth of the map's blocks, none on a map of a few tiles.)
    Terrain b;
    b.width = 16, b.height = 16;
    b.moveClass.assign(256, 1);
    b.nodes.resize(256);
    for (TileNodes &n : b.nodes) {
        n.layers = 1;
        n.rows[0].fill(0xff);
        for (auto &e : n.edgeLayer)
            e = {0, -1};
    }
    b.nodes[1].layers = 2;
    b.nodes[1].rows[1][3] = b.nodes[1].rows[1][4] = 0xff;
    b.nodes[1].edgeLayer[1] = b.nodes[1].edgeLayer[3] = {1, -1};
    World bridge(b);
    const int car = bridge.addUnit('F', groundScout('F'), 2.5f * kCell, 3.5f * kCell);
    bridge.moveTo(car, 20.5f * kCell, 3.5f * kCell);
    int onDeck = 0;
    int offDeck = 0;
    for (int i = 0; i < 200 && bridge.unit(car)->moving(); ++i) {
        bridge.advance(0.05);
        const Unit &c = *bridge.unit(car);
        if (int(c.x / kTile) == 1)
            ++(c.layer == 1 ? onDeck : offDeck);
    }
    CHECK(onDeck > 0 && offDeck == 0 && !bridge.unit(car)->moving() && bridge.unit(car)->layer == 0);

    // Crossing costs: 3 x 3 open tiles, the middle one dear to cross into
    // and out of (0x200 links and segments, the rest 0x80). From the west
    // tile to the east one the way goes round it; with it cheap, through.
    Terrain c;
    c.width = c.height = 3;
    c.moveClass.assign(9, 1);
    c.nodes.resize(9);
    for (size_t i = 0; i < 9; ++i) {
        TileNodes &n = c.nodes[i];
        n.layers = 1;
        n.rows[0].fill(0xff);
        const uint16_t cost = i == 4 ? 0x200 : 0x80;
        for (size_t e = 0; e < 4; ++e)
            n.edgeLayer[e] = {0, -1}, n.edgeCost[0][e][0] = cost, n.segmentCost[e][0] = cost;
    }
    // (Along the straight lines between its waypoints too.)
    auto through = [](const std::vector<std::pair<float, float>> &p) {
        std::pair<float, float> at{4.5f * kCell, 12.5f * kCell};
        for (const auto &[x, y] : p) {
            for (int q = 0; q <= 64; ++q) {
                const float sx = at.first + (x - at.first) * float(q) / 64;
                const float sy = at.second + (y - at.second) * float(q) / 64;
                if (sx > kTile && sx < 2 * kTile && sy > kTile && sy < 2 * kTile)
                    return true;
            }
            at = {x, y};
        }
        return false;
    };
    const auto round = World(c).findPath(4.5f * kCell, 12.5f * kCell, 19.5f * kCell, 12.5f * kCell);
    CHECK(!round.empty() && !through(round));
    for (auto &e : c.nodes[4].edgeCost[0])
        e[0] = 0x80;
    for (auto &e : c.nodes[4].segmentCost)
        e[0] = 0x80;
    const auto straight = World(c).findPath(4.5f * kCell, 12.5f * kCell, 19.5f * kCell, 12.5f * kCell);
    CHECK(straight.size() == 1);
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.world",
           {
               {"world", [](const std::filesystem::path &) { testWorld(); }},
               {"building paths", [](const std::filesystem::path &) { testBuildingPaths(); }},
               {"reservations", [](const std::filesystem::path &) { testReservations(); }},
               {"braking", [](const std::filesystem::path &) { testBraking(); }},
               {"back to places", [](const std::filesystem::path &) { testBackToPlaces(); }},
               {"combat", [](const std::filesystem::path &) { testCombat(); }},
               {"fog", [](const std::filesystem::path &) { testFog(); }},
               {"repairs shields cloaking", [](const std::filesystem::path &) { testRepairsShieldsCloaking(); }},
               {"orders", [](const std::filesystem::path &) { testOrders(); }},
               {"save state", [](const std::filesystem::path &) { testSaveState(); }},
               {"placement", [](const std::filesystem::path &) { testPlacement(); }},
               {"projectiles", [](const std::filesystem::path &) { testProjectiles(); }},
               {"fixed ticks", [](const std::filesystem::path &) { testFixedTicks(); }},
               {"world path caches", [](const std::filesystem::path &) { testWorldPathCaches(); }},
               {"movement nodes", [](const std::filesystem::path &) { testMovementNodes(); }},
           });

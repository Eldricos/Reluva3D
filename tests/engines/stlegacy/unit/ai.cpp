// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: the AI's attacks (game/ai.h), their
// manoeuvre drawn, a flyby's goal and a cloverleaf's loops worked by
// hand from made-up figures; the settings and definitions they read; the
// trace's draw lines; and an attack in the world, its draw given.

#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/game/ai.h"
#include "engines/stlegacy/game/world.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/missions/interface_trace.h"

#include "tests/engines/stlegacy/fixtures.h"
#include "tests/engines/stlegacy/mission_dlls.h"
#include "tests/support/test.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;
using namespace reluva::stlegacy::testing;

namespace {

bool near(float a, float b, float tolerance = 1e-3f) {
    return std::fabs(a - b) <= tolerance;
}

bool near3(const std::array<float, 3> &v, float x, float y, float z) {
    return near(v[0], x) && near(v[1], y) && near(v[2], z);
}

void writeText(const std::filesystem::path &file, const std::string &s) {
    put(file, std::vector<uint8_t>(s.begin(), s.end()));
}

// Draws from one generator, whatever they're for.
struct OneRandom {
    ProgramRandom random;
    std::vector<AiDraw> asked;
    AiRandom source() {
        return [this](AiDraw what) -> ProgramRandom & {
            asked.push_back(what);
            return random;
        };
    }
};

// The reaches by hand: a range of 100 times 4 is 400, by a level of
// 1000 of 2000 weighed 0.5, 300; at half performance, 150.
void testReach(const std::filesystem::path &) {
    AttackSettings s;
    s.weaponRange = 4;
    s.weaponRangeWeight = 0.5f;
    WeaponDefinition beam;
    beam.range = 100;
    CHECK(near(weaponReach(beam, 1000, 0.5f, s), 150) && near(weaponReach(beam, 1000, 1, s), 300));
    WeaponDefinition tube;
    tube.kind = WeaponKind::kPhoton;
    tube.range = 50;
    WeaponDefinition tractor;
    tractor.kind = WeaponKind::kPhoton;
    tractor.special = true;
    tractor.range = 1000;
    const WeaponReaches r = weaponReaches({beam, tube, tractor}, 1000, 1, s);
    CHECK(near(r.least, 150) && near(r.most, 300) && near(r.photon, 150) && near(r.flyBy(), 150));
    const WeaponReaches beams = weaponReaches({beam}, 1000, 1, s);
    CHECK(beams.photon == 0 && near(beams.flyBy(), 300));
    // Sensors: a level of 500 of 2000 times 8000.
    s.sensorRange = 8000;
    CHECK(near(sensorReach(500, false, s), 2000) && sensorReach(500, true, s) == 0);
}

// The draw against chances of 0.2, 0.1 and 0.3: from the generator's
// states 1, 100, 2304 and 1000, 0.02304, 0.27329, 0.36971 and 0.73009.
void testManoeuvre(const std::filesystem::path &) {
    AttackSettings s;
    s.defaultManoeuvre = 0;
    AttackDefinition d;
    d.cloverleaf = 0.2f;
    d.circle = 0.1f;
    d.chase = 0.3f;
    const auto draw = [&](uint32_t state) {
        OneRandom r{ProgramRandom(state), {}};
        return chooseManoeuvre(false, true, d, s, r.source());
    };
    CHECK(draw(1) == Manoeuvre::kCloverleaf && draw(100) == Manoeuvre::kCircle);
    CHECK(draw(2304) == Manoeuvre::kChase && draw(1000) == Manoeuvre::kFlyBy);
    // The player's, and every one by the setting, fly by without a draw; none without a target.
    OneRandom r{ProgramRandom(1), {}};
    CHECK(chooseManoeuvre(true, true, d, s, r.source()) == Manoeuvre::kFlyBy && r.asked.empty());
    CHECK(chooseManoeuvre(false, false, d, s, r.source()) == Manoeuvre::kNone && r.asked.empty());
    s.defaultManoeuvre = 1;
    CHECK(chooseManoeuvre(false, true, d, s, r.source()) == Manoeuvre::kFlyBy && r.asked.empty());
    CHECK(r.random.state() == 1);
}

// A flyby of a target at (0, 0, 100) from the middle, 10 aside: a side
// drawn (0 from the state 1), then (10, 0, 100) aside and beyond it by
// 0.75 of a reach of 40, 30 along the way there.
void testFlyBy(const std::filesystem::path &) {
    const AttackSettings s;
    CHECK(near(flyByRadius(20, 10, true, false, 100, s), 45) && near(flyByRadius(20, 10, true, false, 10, s), 30));
    CHECK(near(flyByRadius(20, 10, false, true, 100, s), 10) && near(flyByRadius(20, 10, false, false, 100, s), 30));
    CHECK(near3(flyByAim({1, 160, 2}), 1, -40, 2) && near3(flyByAim({0, -151, 0}), 0, 49, 0));
    CHECK(near3(flyByAim({0, 150, 0}), 0, 150, 0));

    WeaponReaches reach;
    reach.most = 40;
    const std::array<float, 3> aim = {0, 0, 100};
    FlyBy f;
    OneRandom r{ProgramRandom(1), {}};
    std::array<float, 3> goal = flyByGoal(f, {0, 0, 0}, aim, 10, reach, 5, true, aim, s, r.source());
    CHECK(f.active && !f.side && near3(f.aside, 10, 0, 100) && near3(goal, 12.9851f, 0, 129.8511f));
    CHECK(r.asked == std::vector<AiDraw>{AiDraw::kSide});
    // Chosen, it holds: the node moved, nothing drawn.
    goal = flyByGoal(f, {0, 0, 50}, aim, 10, reach, 5, true, aim, s, r.source());
    CHECK(f.active && near3(goal, 12.9851f, 0, 129.8511f) && r.asked.size() == 1);
    // Within 20 of the goal it's let go, the other side's next.
    goal = flyByGoal(f, {10, 0, 120}, aim, 10, reach, 5, true, aim, s, r.source());
    CHECK(!f.active && f.side && near3(f.start, 10, 0, 120));
    // From the other side, drawn 1 (the state 2304): (-10, 0, 100).
    FlyBy other;
    OneRandom r2{ProgramRandom(2304), {}};
    goal = flyByGoal(other, {0, 0, 0}, aim, 10, reach, 5, true, aim, s, r2.source());
    CHECK(other.side && near3(goal, -12.9851f, 0, 129.8511f));
    // A craft with torpedoes goes the target's sphere beyond, 5.
    reach.photon = 20;
    FlyBy torpedoes;
    OneRandom r3{ProgramRandom(1), {}};
    goal = flyByGoal(torpedoes, {0, 0, 0}, aim, 10, reach, 5, true, aim, s, r3.source());
    CHECK(near3(goal, 10.4975f, 0, 104.9752f));
    // Further from the target than the recalculation's share, 1 * 40 * 0.75: let go at once.
    AttackSettings near1 = s;
    near1.flybyRecalc = 1;
    reach.photon = 0;
    FlyBy far;
    OneRandom r4{ProgramRandom(1), {}};
    flyByGoal(far, {0, 0, 0}, aim, 10, reach, 5, true, aim, near1, r4.source());
    CHECK(!far.active && far.side);
}

// A cloverleaf of a target's sphere of 50, 71 at 1.42 times; its loops
// 1.1 times that, 78.1, unless less reach or sensors; 105 out, that and
// 71 over 1.42.
void testCloverleaf(const std::filesystem::path &) {
    const AttackSettings s;
    Cloverleaf c = cloverleafSize(50, 1000, 10000, s);
    CHECK(near(c.radius, 78.1f) && near(c.offset, 105));
    c = cloverleafSize(50, 60, 10000, s);
    CHECK(near(c.radius, 60) && near(c.offset, 92.2535f));
    CHECK(near(cloverleafSize(50, 1000, 200, s).radius, 64.5f) && near(cloverleafSize(50, 1000, 100, s).radius, 50));

    // Loops of 50, 100 out, about the middle; the map 1000 each way.
    c = {50, 100};
    const std::array<float, 3> low = {-1000, -1000, -1000};
    const std::array<float, 3> high = {1000, 1000, 1000};
    OneRandom r{ProgramRandom(1), {}};
    // West of it and north, going north: the north-west loop, backwards, at its own height.
    Orbit o = cloverleafOrbit(c, {0, 0, 0}, {-50, 10, 30}, {0, 0, 1}, low, high, s, r.source());
    CHECK(near3(o.centre, -100, 10, 100) && o.radius == 50 && o.back && r.asked.empty());
    // Going east, the south-west.
    o = cloverleafOrbit(c, {0, 0, 0}, {-50, 10, 30}, {1, 0, 0}, low, high, s, r.source());
    CHECK(near3(o.centre, -100, 10, -100));
    // East and south, going south: the south-east; going north-east, the north-east.
    o = cloverleafOrbit(c, {0, 0, 0}, {50, 10, -30}, {0, 0, -1}, low, high, s, r.source());
    CHECK(near3(o.centre, 100, 10, -100));
    o = cloverleafOrbit(c, {0, 0, 0}, {50, 10, -30}, {1, 0, 2}, low, high, s, r.source());
    CHECK(near3(o.centre, 100, 10, 100));
    // Over 500 above: within 100 of the middle's height, 100 less 104 drawn of 200.
    o = cloverleafOrbit(c, {0, 0, 0}, {-50, 600, 30}, {0, 0, 1}, low, high, s, r.source());
    CHECK(near(o.centre[1], -4) && r.asked == std::vector<AiDraw>{AiDraw::kHeight});
    // A corner beyond the loops, 200 out, past the map's edge: round the middle itself, at 100.
    const std::array<float, 3> narrow = {1000, 1000, 150};
    o = cloverleafOrbit(c, {0, 0, 0}, {-50, 10, 30}, {0, 0, 1}, low, narrow, s, r.source());
    CHECK(near3(o.centre, 0, 0, 0) && o.radius == 100 && !o.back);

    CHECK(near3(withinExtent({5, 0, 2000}, {0, 0, 0}, {1000, 1000, 1000}, 10), 10, 10, 990));
}

// The settings and definitions read; the trace's draw lines.
void testRead(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "config.cfg",
              "cfg_AICONTROLLED_DEFAULT_MANEUVER = 0\r\ncfgFLYBY_RADIUS_MODIFIER = 2.0\r\n"
              "cfgCLOVERLEAF_RADIUS_MODIFIER = 1.5\r\ncfg_weaponRange = 3.0\r\ncfg_baseSensorRange = 5000\r\n");
    writeText(game / "odf" / "ships" / "raider.odf",
              "classLabel = \"Craft\"\r\nchanceFlyBy = 0.1\r\nchanceCloverleaf = 0.6\r\nweaponsLevel = 300\r\n"
              "sensorsLevel = 700\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    const AttackSettings s = readAttackSettings(files);
    CHECK(s.defaultManoeuvre == 0 && s.flybyRadius == 2 && s.cloverleafRadius == 1.5f && s.weaponRange == 3);
    CHECK(s.sensorRange == 5000 && s.flybyLength == 0.75f && s.flybyRecalc == 2);
    OdfObject o;
    CHECK(!files.readOdf("raider", o));
    const AttackDefinition d = readAttackDefinition(o);
    CHECK(near(d.flyBy, 0.1f) && near(d.cloverleaf, 0.6f) && d.circle == 0.25f && d.chase == 0.25f);
    CHECK(d.weaponsLevel == 300 && d.sensorsLevel == 700);

    TracedDraw draw;
    draw.kind = TracedDraw::Kind::kSide;
    draw.state = 0x4ac5f65;
    CHECK(traceDrawLine(draw) == "draw side 0x4ac5f65");
    const InterfaceTrace t = readTrace("pass 1 0.05\ndraw manoeuvre 0x170fcc0a\npass 2 0.05\n" + traceDrawLine(draw) +
                                       "\ndraw height 0x2\ndraw shot 0x3\ndraw weapons 0x4\n");
    CHECK(t.draws.size() == 5);
    if (t.draws.size() == 5) {
        CHECK(t.draws[0].first == 1 && t.draws[0].second.kind == TracedDraw::Kind::kManoeuvre);
        CHECK(t.draws[0].second.state == 0x170fcc0a && t.draws[1].first == 2 && t.draws[1].second.state == 0x4ac5f65);
        CHECK(t.draws[2].second.kind == TracedDraw::Kind::kHeight && t.draws[2].second.state == 2);
        CHECK(t.draws[3].second.kind == TracedDraw::Kind::kShot &&
              t.draws[4].second.kind == TracedDraw::Kind::kWeapons);
    }
    // The next choice of weapons: a draw of 1.5's share, and a half, by the timer's 2.
    AttackSettings timed;
    timed.weaponDecisionTimer = 2;
    ProgramRandom r(1);
    const float share = ProgramRandom(1).real(1.5f);
    CHECK(near(nextWeaponTimer(r, timed), share * 2 + 1) && r.state() != 1);
}

// An attack in the world: its manoeuvre drawn at its first pass, from the
// state given for that pass's draw of its kind (100: 0.27329, a circle
// against chances of 0.2, 0.1 and 0.3), or from the world's own.
void testWorld(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "config.cfg", "cfg_AICONTROLLED_DEFAULT_MANEUVER = 0\r\n");
    writeText(game / "odf" / "ships" / "raider.odf", "classLabel = \"Craft\"\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    World w;
    w.spawn(files, SolMap{});
    const GameObject *t = w.spawnObject(files, "raider", 2, {0, 0, 100});
    CHECK(t != nullptr);
    if (!t)
        return;
    const int32_t target = t->id;
    const auto attacker = [&] {
        GameObject o;
        o.id = 0x99;
        o.type = ObjectClass::kCraft;
        o.radius = 1;
        o.flightDefinition.found = true;
        o.flightDefinition.maxShipSpeed = 4;
        o.flightDefinition.maxForwardAccel = 4;
        o.flightDefinition.enginesLevel = 1;
        o.attackDefinition.cloverleaf = 0.2f;
        o.attackDefinition.circle = 0.1f;
        o.attackDefinition.chase = 0.3f;
        o.order.kind = CraftOrder::Kind::kObject;
        o.order.type = CraftOrder::kAttackOrder;
        o.order.target = target;
        return o;
    };
    const std::vector<SolPath> paths;
    w.pass = 7;
    w.giveDraws({{6, AiDraw::kManoeuvre, 1}, {7, AiDraw::kSide, 1}, {7, AiDraw::kManoeuvre, 100}});
    GameObject o = attacker();
    w.stepCraft(o, 0.05f, paths);
    CHECK(o.order.begun && o.order.manoeuvre == Manoeuvre::kCircle);
    // It fires at what it attacks, its weapons chosen as it does, and a
    // flyby stands in for the circle.
    CHECK(o.combat.target == target && o.combat.weaponTimer > 0 && o.order.flyBy.active && o.flight.steering);
    // The player's flies by, its weapons by its keys.
    w.playerCraft = 0x1234;
    GameObject p = attacker();
    p.id = 0x1234;
    w.stepCraft(p, 0.05f, paths);
    CHECK(p.order.manoeuvre == Manoeuvre::kFlyBy && p.combat.weaponTimer == 0 && p.combat.target == 0);
    // With none given, the world's own numbers: from 1, 0.02304, a cloverleaf.
    World own;
    own.spawn(files, SolMap{});
    t = own.spawnObject(files, "raider", 2, {0, 0, 100});
    GameObject q = attacker();
    q.order.target = t ? t->id : 0;
    own.stepCraft(q, 0.05f, paths);
    CHECK(q.order.manoeuvre == Manoeuvre::kCloverleaf && q.flight.steering);
    // Its target gone, the order is given up.
    own.remove(q.order.target);
    own.stepCraft(q, 0.05f, paths);
    CHECK(q.order.kind == CraftOrder::Kind::kNone);
}

// The world's pass in the program's order: every AI first, the oldest
// first, then every craft's flight. A runner made first flies for a point
// 1,000 ahead; an attacker made after it flies by it (the settings'
// default manoeuvre), its goal chosen
// about the runner where the pass began, not where it has flown to; the
// runner's engines fly by their system's health.
void testWorldOrder(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "config.cfg", "cfg_AICONTROLLED_DEFAULT_MANEUVER = 1\r\n");
    writeText(game / "odf" / "ships" / "raider.odf", "classLabel = \"Craft\"\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    World w;
    w.spawn(files, SolMap{});
    const GameObject *a = w.spawnObject(files, "raider", 2, {0, 0, 100});
    const int32_t runner = a ? a->id : 0;
    const GameObject *b = w.spawnObject(files, "raider", 1, {0, 0, 0});
    const int32_t attacker = b ? b->id : 0;
    CHECK(runner && attacker);
    if (!runner || !attacker)
        return;
    const auto flier = [](GameObject &o) {
        o.radius = 1;
        o.flightDefinition.found = true;
        o.flightDefinition.maxShipSpeed = 40;
        o.flightDefinition.maxForwardAccel = 40;
        o.flightDefinition.enginesLevel = 1;
    };
    GameObject &r = *w.find(runner);
    flier(r);
    faceAlong(r.transform, {0, 0, 1});
    r.flight.velocity = {0, 0, 40};
    r.order.kind = CraftOrder::Kind::kPoint;
    r.order.to = {0, 0, 1100};
    // Its engines at half their health, which their figures go by.
    r.combat.engines.present = true;
    r.combat.engines.max = 100;
    r.combat.engines.current = 50;
    GameObject &o = *w.find(attacker);
    flier(o);
    o.order.kind = CraftOrder::Kind::kObject;
    o.order.type = CraftOrder::kAttackOrder;
    o.order.target = runner;
    // Its weapons chosen before its flyby's side is drawn, as the draws
    // come in the program's pass.
    w.pass = 3;
    w.giveDraws({{3, AiDraw::kWeapons, 5}, {3, AiDraw::kSide, 9}});
    const std::vector<SolPath> paths;
    w.step(0.5f, paths);
    ProgramRandom given(5);
    CHECK(o.combat.weaponTimer == float(double(nextWeaponTimer(given, AttackSettings{})) - 0.5));
    CHECK(r.transform[11] > 100.5f && o.order.manoeuvre == Manoeuvre::kFlyBy && r.flight.engines.health == 0.5f);
    CHECK(o.order.flyBy.point[0] == 0 && o.order.flyBy.point[2] == 100);
    // Straight for its goal from where it was, not for a point ahead on the way there.
    CHECK(o.flight.steer == o.order.to);
}

// A craft of two beams' banks and one beam at once, its weapons' level
// 1000 weighed 0.5: one beam held, hitting in the pass it is fired for
// 0.4 of its 4 * 2 * (1 + 0.5), its target a twenty-fifth of its reach
// squared away (250: 200 by cfg_weaponRange 2.5 at half the level),
// by the level's 0.75: 3.6. Its energy goes from 1 to 0.75, 0.5 of a
// second by g_weaponsDiminish's 0.5.
void testFiring(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "config.cfg", "cfg_weaponDamageWeight = 0.5\r\n");
    writeText(game / "odf" / "ships" / "gunner.odf",
              "classLabel = \"Craft\"\r\nhasHull = 1\r\nweaponsLevel = 1000\r\nnumberOfPhaserBeams = 1\r\n"
              "weapon1 = \"bank\"\r\nweapon2 = \"bank\"\r\nweapon3 = \"grab\"\r\n");
    writeText(game / "odf" / "ships" / "mark.odf", "classLabel = \"Craft\"\r\nhasHull = 1\r\n");
    writeText(game / "odf" / "other" / "bank.odf",
              "classLabel = \"cannon\"\r\nweaponType = phaser\r\nrange = 200\r\nweaponDamage = 4\r\n"
              "fireArc = 90\r\nlifeSpan = 2\r\nshotDelay = 1\r\n");
    writeText(game / "odf" / "other" / "grab.odf",
              "classLabel = \"launcher\"\r\nweaponType = special\r\nrange = 300\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    World w;
    w.spawn(files, SolMap{});
    const GameObject *a = w.spawnObject(files, "gunner", 1, {0, 0, 0});
    const int32_t gunner = a ? a->id : 0;
    const GameObject *b = w.spawnObject(files, "mark", 2, {0, 0, 50});
    const int32_t mark = b ? b->id : 0;
    CHECK(gunner && mark);
    if (!gunner || !mark)
        return;
    GameObject *g = w.find(gunner);
    CHECK(g->combatDefinition.phaserBeams == 1 && g->combatDefinition.weapons.size() == 3);
    CHECK(g->combatDefinition.weapons.size() == 3 && g->combatDefinition.weapons[2].special);
    faceAlong(g->transform, {0, 0, 1});
    g->combat.target = mark;
    g->combat.attacking = true;
    g->combat.firingPhotons = true;
    const std::vector<SolPath> paths;
    w.step(0.5f, paths);
    CHECK(g->combat.shots.size() == 1 && g->combat.shots[0].kind == WeaponKind::kPhaser &&
          g->combat.shots[0].weapon == 1 && g->combat.beamsFiring);
    CHECK(w.hitsTaken().size() == 1 && near(w.hitsTaken()[0].hit.amount, 3.6f));
    CHECK(near(g->combat.weaponsEnergy, 0.75f));
    // Its weapons chosen, the next choice between half a second and two,
    // run down by the pass's half in the craft's step that follows.
    CHECK(g->combat.weaponTimer >= 0 && g->combat.weaponTimer <= 1.5f);
    // Chosen again with its energy at 0.75, no more than the AI's
    // threshold, its beam is let go without a hit, and the energy restored
    // by a third of the rate 1, 0.5 of a second.
    g->combat.weaponTimer = 0;
    g->combat.attacking = true;
    w.step(0.5f, paths);
    CHECK(g->combat.shots.empty() && !g->combat.beamsFiring && w.hitsTaken().empty());
    CHECK(near(g->combat.weaponsEnergy, 0.75f + 0.5f / 3));
}

// A pulse cannon's: reach 40 (range 40 by cfg_weaponRange 1, at the full
// level), with radii of 5 and 10 to a target 50 away; fired as the AI
// chooses its weapons, and then each pass it can, a shot each time its
// wait of 0.3 or a little more is done, run down by a pass's 0.1 and
// its third of the craft's power: 0.1333 a pass.
void testPulses(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "config.cfg", "cfg_weaponRange = 1\r\ncfg_weaponDamageWeight = 0.5\r\n");
    writeText(game / "odf" / "ships" / "pulser.odf",
              "classLabel = \"Craft\"\r\nhasHull = 1\r\nweaponsLevel = 2000\r\nenergyPerPulsePhaser = 0.05\r\n"
              "weapon1 = \"blaster\"\r\n");
    writeText(game / "odf" / "ships" / "mark.odf", "classLabel = \"Craft\"\r\nhasHull = 1\r\n");
    writeText(game / "odf" / "other" / "blaster.odf",
              "classLabel = \"cannon\"\r\nweaponType = phaser\r\nrange = 40\r\nweaponDamage = 2\r\n"
              "fireArc = 90\r\nshotDelay = 0.3\r\nordName = \"pellet\"\r\n");
    writeText(game / "odf" / "other" / "pellet.odf",
              "classLabel = \"pphaser\"\r\nshotSpeed = 1000\r\nlifeSpan = 2\r\n");
    GameFiles files;
    CHECK(!files.open(game));
    World w;
    w.spawn(files, SolMap{});
    const GameObject *a = w.spawnObject(files, "pulser", 1, {0, 0, 0});
    const int32_t pulser = a ? a->id : 0;
    const GameObject *b = w.spawnObject(files, "mark", 2, {0, 0, 50});
    const int32_t mark = b ? b->id : 0;
    CHECK(pulser && mark);
    if (!pulser || !mark)
        return;
    GameObject *g = w.find(pulser);
    GameObject *m = w.find(mark);
    CHECK(g->combatDefinition.weapons.size() == 1 && g->combatDefinition.weapons[0].kind == WeaponKind::kPulse);
    g->radius = 5;
    m->radius = 10;
    faceAlong(g->transform, {0, 0, 1});
    g->combat.target = mark;
    g->combat.attacking = true;
    const std::vector<SolPath> paths;
    w.step(0.1f, paths);
    CHECK(g->combat.shots.size() == 1 && g->combat.pulsesFiring);
    CHECK(g->combat.cooldown[0] > 0.16f && g->combat.cooldown[0] < 0.19f);
    // Its shot spends energyPerPulsePhaser, 0.05.
    CHECK(near(g->combat.weaponsEnergy, 0.95f, 1e-5f));
    // Not chosen again, it fires on: the shot meets its target, which
    // it passes in the pass, for all its damage; its wait runs down.
    w.step(0.1f, paths);
    CHECK(g->combat.shots.empty() && g->combat.pulsesFiring);
    CHECK(w.hitsTaken().size() == 1 && near(w.hitsTaken()[0].hit.amount, 2));
    CHECK(g->combat.cooldown[0] > 0.03f && g->combat.cooldown[0] < 0.06f);
    // Out of its reach, it stops; back in it, it waits for its next choice.
    m->transform[11] = 56;
    w.step(0.1f, paths);
    CHECK(!g->combat.pulsesFiring);
    m->transform[11] = 50;
    w.step(0.1f, paths);
    CHECK(!g->combat.pulsesFiring && g->combat.shots.empty() && g->combat.weaponTimer > 0);
    // Chosen with its energy no more than a pulse's, nothing fires.
    g->combat.weaponsEnergy = 0.05f;
    g->combat.weaponTimer = 0;
    g->combat.attacking = true;
    w.step(0.1f, paths);
    CHECK(!g->combat.pulsesFiring && g->combat.shots.empty() && g->combat.weaponTimer > 0);
}

// A craft's beams by their hardpoints, in a model of its own: "aft"
// 2 behind its origin and turned to face back, "ahead" facing its way.
// The first bank fires from "aft" only, at the quarter arc of 90, 45
// degrees; the second from one the model hasn't, so never; the third
// from "ahead" at its own arc of none: any way.
void testHardpoints(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeText(game / "odf" / "ships" / "gunner.odf",
              "classLabel = \"Craft\"\r\nbaseName = \"gunship\"\r\nscaleM3D = 2\r\nhasHull = 1\r\n"
              "numberOfPhaserBeams = 1\r\nweapon1 = \"bank\"\r\nweaponHardpoints1 = \"aft\"\r\n"
              "weapon2 = \"bank\"\r\nweaponHardpoints2 = \"nowhere\"\r\nweapon3 = \"bank\"\r\n"
              "weaponHardpoints3 = \"ahead,0\" \"aft\"\r\n");
    writeText(game / "odf" / "ships" / "mark.odf", "classLabel = \"Craft\"\r\nhasHull = 1\r\n");
    writeText(game / "odf" / "other" / "bank.odf",
              "classLabel = \"cannon\"\r\nweaponType = phaser\r\nrange = 200\r\nweaponDamage = 4\r\n"
              "fireArc = 90\r\nlifeSpan = 2\r\nshotDelay = 1\r\n");
    put(game / "M3D" / "gunship.m3d",
        makeModel(2.06f, 0,
                  {{"hardpoints", 10, 1}, {"aft", 11, 10, {-1, 0, 0, 0, 1, 0, 0, 0, -1, 0, 0, -2}}, {"ahead", 12, 10}})
            .data);
    GameFiles files;
    CHECK(!files.open(game));
    World w;
    w.spawn(files, SolMap{});
    const GameObject *a = w.spawnObject(files, "gunner", 1, {0, 0, 0});
    const int32_t gunner = a ? a->id : 0;
    const GameObject *b = w.spawnObject(files, "mark", 2, {0, 0, -50});
    const int32_t mark = b ? b->id : 0;
    CHECK(gunner && mark);
    if (!gunner || !mark)
        return;
    GameObject *g = w.find(gunner);
    const std::vector<WeaponDefinition> &weapons = g->combatDefinition.weapons;
    CHECK(weapons.size() == 3 && weapons[0].placed && weapons[1].placed);
    if (weapons.size() != 3)
        return;
    // At the model's scale, 2: "aft" 4 behind, its z axis back.
    CHECK(weapons[0].hardpoints.size() == 1 && near3(weapons[0].hardpoints[0].at, 0, 0, -4) &&
          near3(weapons[0].hardpoints[0].axis, 0, 0, -1) && near(weapons[0].hardpoints[0].halfArc, 0.7854f));
    CHECK(weapons[1].hardpoints.empty());
    CHECK(weapons[2].hardpoints.size() == 2 && weapons[2].hardpoints[0].halfArc == 0);
    // Facing its way, +z, its target behind it: the first bank reaches
    // it, the last to first taken and the third holding to its arc of
    // none, the third's beam held.
    faceAlong(g->transform, {0, 0, 1});
    g->combat.target = mark;
    g->combat.attacking = true;
    const std::vector<SolPath> paths;
    w.step(0.1f, paths);
    CHECK(g->combat.shots.size() == 1 && g->combat.shots[0].weapon == 2);
    // The third's arc of none taken away: now the first's, from "aft".
    g->combatDefinition.weapons[2].hardpoints = {weapons[0].hardpoints[0]};
    g->combat.shots.clear();
    g->combat.beamsFiring = false;
    g->combat.weaponsEnergy = 1;
    g->combat.weaponTimer = 0;
    g->combat.attacking = true;
    w.step(0.1f, paths);
    CHECK(g->combat.shots.size() == 1 && g->combat.shots[0].weapon == 2);
    // Faced aside, 90 degrees from the way to it: none reaches.
    faceAlong(g->transform, {1, 0, 0});
    g->combat.shots.clear();
    g->combat.beamsFiring = false;
    g->combat.weaponsEnergy = 1;
    g->combat.weaponTimer = 0;
    g->combat.attacking = true;
    w.step(0.1f, paths);
    CHECK(g->combat.shots.empty() && !g->combat.beamsFiring);
}

// The angle from a hardpoint's axis: the way's cosine by its size and the
// dot product's sign; none for a way of nothing.
void testHardpointAngle(const std::filesystem::path &) {
    CHECK(std::fabs(hardpointAngle({0, 0, 1}, {0, 3, 3}) - 0.785398) < 1e-6);
    CHECK(std::fabs(hardpointAngle({0, 0, 2}, {0, 3, -3}) - 2.356194) < 1e-6);
    CHECK(hardpointAngle({0, 0, 1}, {0, 0, 0}) == 0 && hardpointAngle({0, 0, 1}, {0, 0, 5}) == 0);
    CHECK(std::fabs(hardpointAngle({0, 0, 1}, {0, 0, -5}) - 3.1415927) < 1e-6);
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.ai", {
                                                                {"reaches", testReach},
                                                                {"the manoeuvre's draw", testManoeuvre},
                                                                {"a flyby", testFlyBy},
                                                                {"a cloverleaf", testCloverleaf},
                                                                {"settings and the trace", testRead},
                                                                {"an attack in the world", testWorld},
                                                                {"the world's order", testWorldOrder},
                                                                {"firing", testFiring},
                                                                {"pulses", testPulses},
                                                                {"hardpoints", testHardpoints},
                                                                {"a hardpoint's angle", testHardpointAngle},
                                                            });

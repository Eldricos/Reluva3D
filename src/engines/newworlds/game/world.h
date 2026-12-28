// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/ai_data.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <map>
#include <vector>

namespace reluva::newworlds {

// The game being played on a map: its units, where they can go, and the
// player's selection and battle groups. Positions are in world units, x
// east and y north as the map viewer draws the map (a tile is 8192, a
// block 16384; a map position <a:b> is y = a / 8 blocks, x = b / 8). Only
// what recordings of play show is modelled (docs/engines/newworlds/research/play.md
// and docs/engines/newworlds/research/play-tutorials.md); figures not yet measured in the game are named
// placeholders (docs/engines/newworlds/research/vm-checklist.md).

// The ground units drive over: per tile, its movement class (the tile
// flags' bits 16-17, one value per ground model: 0 for holes, water_01
// and rock formations, which nothing in the recordings crosses; docs/engines/newworlds/formats/gmf.md),
// and the ground's height anywhere.
// A tile's movement nodes as STNW.exe moves on them (docs/engines/newworlds/systems/movement.md#movement-nodes
// nodes): 8 x 8 nodes of kCell, on each of up to three walkable layers.
struct TileNodes {
    uint8_t layers = 0;                            // walkable layers, 0-3
    std::array<std::array<uint8_t, 8>, 3> rows{};  // [layer][row from the south]: bit 7 - column open
    std::array<std::array<uint8_t, 8>, 3> decor{}; // as rows: the nodes its solid decor closes (open in the masks)
    uint16_t links = 0;                            // layer a joins layer b within the tile: bit a * 3 + b
    // [edge: S, E, N, W][segment]: the layer of each segment (a run of open
    // nodes along the edge, in order), -1 none, -2 one no layer reaches.
    std::array<std::array<int8_t, 2>, 4> edgeLayer{{{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}}};
    // Crossing costs (STNW.exe's link costs: 0x80, 0x100, 0x200; 0 none):
    // each layer's link to each edge's segment, each segment's own (the
    // facing tile's side of a crossing), each layer's link to another.
    std::array<std::array<std::array<uint16_t, 2>, 4>, 3> edgeCost{};
    std::array<std::array<uint16_t, 2>, 4> segmentCost{};
    std::array<uint16_t, 9> layerCost{};
    bool open(int layer, int col, int row) const {
        return layer >= 0 && layer < layers && (rows[size_t(layer)][size_t(row)] >> (7 - col) & 1) != 0;
    }
};
constexpr float kCell = 1024; // a movement node
constexpr int kCellsPerTile = 8;

struct Terrain {
    // in tiles
    int width = 0;
    int height = 0;
    std::vector<int> moveClass; // width x height, row by row from the south
    std::function<float(float x, float y)> heightAt;
    // The surface of a node layer at a point (STNW.exe's node heights,
    // 0x4f4a60: a layer's own faces; -1 plain ground); empty: heightAt.
    std::function<float(float x, float y, int layer)> layerHeightAt;
    // What may be built on each tile (as moveClass; empty: not known): its
    // map flags (docs/engines/newworlds/systems/construction.md#building-placement).
    std::vector<uint8_t> ground;
    // Each tile's movement nodes (width x height, as moveClass), from the
    // map: its node rows and links, the solid decor's nodes closed. Empty:
    // every node of a tile whose moveClass isn't 0 is open, on one layer,
    // and a step is closed where heightAt climbs too steeply (kMaxStep).
    std::vector<TileNodes> nodes;
};
constexpr uint8_t kPadGround = 1;
constexpr uint8_t kBuildGround = 2;
constexpr uint8_t kOpenGround = 4;

// Without the map's nodes (Terrain::nodes), a node can be entered from its
// neighbour if the ground doesn't climb more than half this in a quarter
// tile on the way (a level is about 1840 units: a cliff between levels is a
// wall, a ramp isn't; F1's ramps up to the Federation colony climb up to
// 1800 a quarter tile). With them, the nodes say where the ground goes.
constexpr float kMaxStep = 3600;
constexpr float kTile = 8192;

// What a unit is. speed: world units a second (placeholder until measured).
struct UnitKind {
    std::string name;  // as the selection panel names it ("GROUND SCOUT")
    std::string model; // "geo/fed/ffs.geo"
    float speed = 0;
    friend void syncState(save::Serializer &s, UnitKind &v) { s(v.name)(v.model)(v.speed); }
};

// A unit's speed, world units a second, for each path step a tick of its
// pace (docs/engines/newworlds/systems/combat.md#vehicles-and-turrets): a step is a 1024-unit cell, at the
// game's 20 ticks a second.
constexpr float kPaceSpeed = 1024.0f * 20;

// The side's ground scout: the four vehicles each recorded colony starts
// with are of one kind (F1, R1; which kind isn't known).
UnitKind groundScout(char side);

// What a unit was last told to do (docs/engines/newworlds/systems/interface.md#orders), for how it fights:
// a move fires on the way (but a cloaking unit doesn't); attack en route
// too, cloaking units included; an assault fires from where the unit
// stands; protecting holds a spot and goes after whoever attacks the
// side (or, protecting an area, the buildings named), then comes back;
// parked at the rally point it holds there. None: it fights from where
// it stands (as after any order once it's done).
enum class UnitOrder { kNone, kMove, kEnRoute, kAssault, kProtect, kProtectArea, kRally };

// Something on the map that can fight or be fought: a vehicle, or a
// building or turret (which doesn't move).
struct Unit {
    int id = 0;
    char side = 'F'; // its race (ai_data.h)
    int slot = 0;    // its side's slot, 0-6
    UnitKind kind;
    int type = 0;      // the game's type id (0: not known)
    std::string name;  // as the scripts name it ("taubat-hangar")
    std::string label; // the mission's name for it ("taubat-colony"), if any
    bool building = false;
    float built = 1;      // a building's share put up: below 1 a site, which neither fights nor is harmed
    float efficiency = 1; // a colony building's (its economy's figure; a shield generator's field follows it)
    float x = 0;
    float y = 0;
    float heading = 0;                         // radians anticlockwise from east
    std::vector<std::pair<float, float>> path; // waypoints still to reach
    bool selected = false;
    bool moving() const { return !path.empty(); }
    // Combat (docs/engines/newworlds/systems/combat.md#sides-and-combat): hit points, its weapon, what it's shooting at
    // (by id; 0 none) and whether it was told to (then it gives chase).
    float hp = 1;
    float maxHp = 1;
    Weapon weapon;
    int target = 0;
    bool ordered = false;
    bool ai = false;       // run by a side's AI: it stops to fight what it meets
    bool holdFire = false; // fires at nothing (an APC sending its away team in)
    bool flies = false;    // a craft (a Bird of Prey): straight over everything
    // ticks
    int cooldown = 0;
    int burstLeft = 0;
    int burstGap = 0;
    bool firing = false;  // stopped to shoot
    float turretYaw = 0;  // from straight ahead, anticlockwise
    float turretSpin = 0; // its turning speed, 65536ths of a turn a tick (the weapon's +0xfa)
    // its gun's elevation (up +) and its speed (65536ths a tick, +0x108)
    float gunPitch = 0;
    float gunSpin = 0;
    int tracking = 0; // nothing in range: the nearest enemy in its box, its turret kept on it
    int lastAttacker = 0;
    // A cloaking device (docs/engines/newworlds/systems/combat.md#cloaking): it cloaks after 300 ticks seen,
    // fading 63 ticks either way. Cloaked, other sides don't see it and
    // nothing picks it as a target; to fire it decloaks.
    bool cloaks = false;
    bool cloaked = false;
    int cloakClock = 0;    // ticks seen since it last decloaked
    int fading = 0;        // ticks of a fade left
    bool cloaking = false; // the fade's way: out of sight (else back)
    UnitOrder order = UnitOrder::kNone;
    // a protecting unit's spot
    float holdX = 0;
    float holdY = 0;
    std::vector<int> protects;  // protecting an area: the buildings
    int chasing = 0;            // protecting: the attacker it's gone after
    int attackedTick = -100000; // when it was last hit
    int reportedTick = -100000; // when it last sent a report (a mine's exhaustion, a hub's crew down)
    int heldBy = -1;            // a building another side's away team holds: that side's slot
    // How far it moved last tick (for leading it), and where it was.
    float vx = 0;
    float vy = 0;
    float lastX = 0;
    float lastY = 0;
    // Its heading and turret then too: for the screen, drawing it between
    // ticks (not saved; on load, as they are).
    float lastHeading = 0;
    float lastTurretYaw = 0;
    // Its size to shots (docs/engines/newworlds/systems/combat.md#sides-and-combat): set on first use.
    mutable float radius = 0;
    mutable float lift = -1; // liftOf's, worked out once (not saved: it's the model's)
    // Its gun's turret axis and elevation point in its model's axes, once
    // asked (not saved: the model's); pivotsKnown -1 not yet, 0 none.
    mutable std::array<float, 6> pivots{};
    mutable int8_t pivotsKnown = -1;
    // Its line of fire to its target, as last checked (every 8-11 ticks).
    int sightTarget = 0;
    int sightTick = -1000;
    int planTick = -1000; // when it last planned a way after its target
    bool sightClear = true;
    // The layer of its tile it's on (Terrain::nodes; STNW.exe's points
    // carry theirs): kept as it moves from node to node, and where its
    // paths start. -1 not known yet (any layer open where it stands).
    int8_t layer = -1;
    // Its place in STNW.exe's spatial index (docs/engines/newworlds/systems/combat.md#shots): the
    // 65536-unit cell its middle is in, and when it entered it (the
    // cell's list order; a shot hits the first in that order).
    int cellX = 0;
    int cellY = 0;
    uint32_t cellEntry = 0;
    // The movement nodes it holds (STNW.exe's reservations, 0x4f9d50):
    // moving, the nodes of its curve's five points (ctrlNodes, a node as
    // often as points lie in it); stopped, the one it's on. None till its
    // first move (reserving). waited: span ends held up in a row (the
    // follower's +0x71 / +0x74).
    std::vector<int32_t> holds;
    // Each held node's surface height on the layer it was taken on (the
    // game's reservation boxes are 3-D, 0x4f60a0), as holds.
    std::vector<float> holdZ;
    // Each held node's place in the game's lists (its block's reservation
    // list, appended to, 0x4fb5f0): a release at a node lets go the first
    // box there, whoever's (0x4fb730).
    std::vector<uint32_t> holdSeq;
    bool reserving = false;
    int waited = 0;
    int replanned = 0;  // re-plans since it last moved
    int blockedBy = 0;  // the unit whose node held it up last (0: none)
    int blockedAt = -1; // the node it was held up entering
    // The ground mover's B-spline (STNW.exe's mover, vtable 0x6272f0: a
    // uniform cubic B-spline of four points, 0x5f9690, one span of it each
    // 1/pace ticks, 0x5fa2f0): its four points (x, y each; +0xd0 .. +0x100)
    // while spline; the point its curve heads for next (the follower's
    // +0xb8) is path's first. ctrlNodes: the node held for each of the four
    // and that fifth (-1 none: another's was near). spanTicks: ticks it has
    // driven along the curve; spans: spans begun after the first; tail: the
    // last point repeated so far (+0x64, three at most).
    bool spline = false;
    std::array<float, 8> ctrl{};
    std::array<int32_t, 5> ctrlNodes{-1, -1, -1, -1, -1};
    int spanTicks = 0;
    int spans = 0;
    int tail = 0;
    // The point its curve heads for (path's first while it drives), kept
    // for when its move is dropped mid-span (brake 3) and it's sent on.
    float aheadX = 0;
    float aheadY = 0;
    // Braking: its move dropped mid-way (stopped to fire, an approach
    // over, a new plan's stop task, 0x5f6da0: the mover's stop request,
    // 0x5f99f0, then its stop step, 0x5f9040, each tick till done). 1: the
    // mover's timed move (0x5f9790), from where it was, its way and that
    // way's change a tick (brakeFrom: x, y, vx, vy, ax, ay) to 20 ticks of
    // that way on, at rest, in brakeTicks ticks (max(20, |v| / 5)), its
    // curve's nodes still held; brakeTick: ticks of it run. 2: at a span's
    // end, its curve run out (ctrl as [P1, P2, P3, P3], then [P2, P3, P3,
    // P3], a span each, spanTicks the span's ticks); brakeTick: spans run
    // out (+0x13c). 3: its move dropped mid-span, the span it's on driven
    // to its end first (the stop flag, 0x5f7350 -> 0x5f7200: the span task
    // runs on to s >= 1 - pace before the plan ends), then 2.
    int8_t brake = 0;
    int brakeTicks = 0;
    int brakeTick = 0;
    std::array<float, 6> brakeFrom{};
    // Its facing's spin (the mover's +0x24, 65536ths of a turn a tick,
    // about up; World::faceWay): eased towards its way's, kept between
    // moves.
    float spin = 0;
    // The crossings its way round has found no way past this move
    // (STNW.exe's list, +0xc8, 0x5f5710): pairs of areas (World::areaOf),
    // from and to, its routes never stepping from the one into the other.
    std::vector<int32_t> shut;
    int32_t shutFor = -1; // the goal's node they were found going to
    // A ground unit's route (STNW.exe's follower, 0x5f5410 / 0x5f54c0): the
    // state (World's node and layer, as findPath's) of each of path's
    // points, path's first the point its curve heads for (+0xb8); the
    // legLeft after it are the nodes of the fine leg it's on (0x4f6950 mode
    // 3: within the two tiles, planned as the leg before is used up), the
    // rest the coarse route's points still ahead (mode 2: a tile's middle
    // node each, its goal last), each a leg's end. legGoal: the route point
    // the leg it's on goes to. Empty (or not path's size): a plain path
    // (a flier's; a map without nodes).
    std::vector<int32_t> pathStates;
    int legLeft = 0;
    int32_t legGoal = -1;
    bool routed() const { return !pathStates.empty() && pathStates.size() == path.size(); }
    // A building's breach (its health component's +0x10, STNW.exe
    // 0x5c4b20, 0x5c4a40, 0x5c5030): opened as its health falls to 80% or
    // below, its ground opened to every side's paths (buildingClosed);
    // sealed again only once it's above 80% and no ground unit holds a node
    // in its block.
    bool breached = false;
    // An attack order's approach (STNW.exe 0x5fed30): the still ticks
    // since its spot was planned (the watchdog's +0x1c), and the ticks it
    // has stood in reach without firing (the fire task's give-up count,
    // 0x5c2c91).
    bool approaching = false; // its path is that approach, which ends with the target
    // A capture pending on it (STNW.exe's +0x1e, set with a capture order,
    // 0x5e5475/0x5e554f, cleared when it's done or dropped): no one's own
    // pick of a target takes it (0x5d18c0); an order still can.
    bool capturePending = false;
    int standing = 0;
    static constexpr int kPlanNow = 6; // (standing so: its approach planned on its next tick)
    int idleShots = 0;
    bool hunting = false; // on an AI assault's hunt (kind 9, 0x5ff500): goes after its target round a blocked line
    // A non-ground mover once it has had a path (the unarmed transports):
    // lifted to its path's height, node + depth + radius; before, it sits
    // with its bottom on the ground (0x5d66c2, 0x5f5a0f).
    bool lifted = false;
    // A transport's door (its model's animated sheet, kind 0x13): the frame
    // shown, 0 shut to 7 open, stepped one a tick towards doorOpen's
    // (0x5d89b0 / 0x5d8a10, the plan's open and close steps).
    int door = 0;
    bool doorOpen = false;
    // A transport aloft on its leg (STNW.exe's flight plan, 0x5e8970): its
    // height over the ground under it, set by the leg's flight
    // (MissionSim::runTransports), the tick before's for drawing between.
    float alt = 0;
    float lastAlt = 0;
    // The fire task's line from its muzzle (0x5c36e0): tested again once
    // the count runs out, then kept 8 + id mod 4 ticks more; the count is
    // set to 0 as the fire task ends.
    int muzzleCount = 0;
    bool muzzleClear = false;
    uint32_t updated = 0; // the tick it was last updated (the index walk's stamp, +0x50)
    // Ticks left settling after a player's move or attack en route (the group
    // plan's settle task, 0x5f6880: 32 ticks on level ground, fire held
    // by its cease-fire partner), before fire at will.
    int settle = 0;
    int settleTotal = 0;
    // where it began, and its way a tick then
    float settleX = 0;
    float settleY = 0;
    float settleVx = 0;
    float settleVy = 0;
    friend void syncState(save::Serializer &s, Unit &v) {
        s(v.id)(v.side)(v.slot)(v.kind)(v.type)(v.name)(v.label)(v.building)(v.built)(v.efficiency)(v.x)(v.y)(
            v.heading)(v.path)(v.selected)(v.hp)(v.maxHp)(v.weapon)(v.target)(v.ordered)(v.ai)(v.holdFire)(v.flies)(
            v.cooldown)(v.burstLeft)(v.burstGap)(v.firing)(v.turretYaw)(v.turretSpin)(v.gunPitch)(v.gunSpin)(
            v.tracking)(v.lastAttacker)(v.cloaks)(v.cloaked)(v.cloakClock)(v.fading)(v.cloaking)(v.order)(v.holdX)(
            v.holdY)(v.protects)(v.chasing)(v.attackedTick)(v.reportedTick)(v.heldBy)(v.vx)(v.vy)(v.lastX)(v.lastY)(
            v.radius)(v.sightTarget)(v.sightTick)(v.planTick)(v.sightClear)(v.layer)(v.cellX)(v.cellY)(v.cellEntry)(
            v.holds)(v.holdZ)(v.holdSeq)(v.reserving)(v.waited)(v.replanned)(v.blockedBy)(v.blockedAt)(v.shut)(
            v.breached)(v.approaching)(v.capturePending)(v.standing)(v.idleShots)(v.muzzleCount)(v.muzzleClear)(
            v.updated)(v.settle)(v.settleTotal)(v.settleX)(v.settleY)(v.settleVx)(v.settleVy)(v.lifted)(v.door)(
            v.doorOpen)(v.alt)(v.lastAlt)(v.hunting)(v.spline)(v.ctrl)(v.ctrlNodes)(v.spanTicks)(v.spans)(v.tail)(
            v.brake)(v.brakeTicks)(v.brakeTick)(v.brakeFrom)(v.pathStates)(v.legLeft)(v.legGoal)(v.shutFor)(v.spin)(
            v.aheadX)(v.aheadY);
    }
};

// What combat did in a step: a shot (from, to, its ends) or something
// destroyed (a copy of it as it was).
// A shot on its way (docs/engines/newworlds/systems/combat.md#sides-and-combat): a phaser pulse running out
// from its muzzle, a disruptor bolt, or a shell on its arc. It hits the
// first object of another side its path crosses, or nothing.
struct Projectile {
    int from = 0;
    int fromSlot = 0;
    WeaponKind kind = WeaponKind::kNone;
    float damage = 0;
    // where it is
    float x = 0;
    float y = 0;
    float z = 0;
    // where it was a tick ago
    float px = 0;
    float py = 0;
    float pz = 0;
    // its way (beams and bolts)
    float dx = 0;
    float dy = 0;
    // a shell's speed, units a tick (vz for a bolt or pulse: its rise a unit along)
    float vx = 0;
    float vy = 0;
    float vz = 0;
    // beams and bolts: units a tick, how far it goes
    float speed = 0;
    float range = 0;
    // a pulse's muzzle, as the turret was last
    float ox = 0;
    float oy = 0;
    int age = 0; // ticks
    // Its place in the spatial index (as a unit's), and the tick it was
    // last updated; spent: gone this tick (never saved so).
    int cellX = 0;
    int cellY = 0;
    uint32_t cellEntry = 0;
    uint32_t updated = 0;
    bool spent = false;
    friend void syncState(save::Serializer &s, Projectile &v) {
        s(v.from)(v.fromSlot)(v.kind)(v.damage)(v.x)(v.y)(v.z)(v.px)(v.py)(v.pz)(v.dx)(v.dy)(v.vx)(v.vy)(v.vz)(v.speed)(
            v.range)(v.ox)(v.oy)(v.age)(v.cellX)(v.cellY)(v.cellEntry)(v.updated);
    }
};

struct WorldEvent {
    // Shot: fired (from, to: its target, the line to where it was aimed);
    // Hit: a projectile struck (to: what it hit, at x1, y1); Destroyed;
    // Moved: a unit set off on a new path (from, at x0, y0; the game's
    // start-up sound, docs/engines/newworlds/systems/sound.md#sounds); Burst: a shell came down on the
    // ground, hitting nothing (from, at x1, y1).
    enum Kind { kShot, kHit, kDestroyed, kMoved, kBurst } kind = kShot;
    int from = 0;
    int to = 0;
    int fromSlot = 0;
    int toSlot = 0;
    float x0 = 0;
    float y0 = 0;
    float x1 = 0;
    float y1 = 0;
    WeaponKind weapon = WeaponKind::kNone;
    Unit what;
    friend void syncState(save::Serializer &s, WorldEvent &v) {
        save::syncEnum(s, v.kind, kBurst);
        s(v.from)(v.to)(v.fromSlot)(v.toSlot)(v.x0)(v.y0)(v.x1)(v.y1)(v.weapon)(v.what);
    }
};

// A colony's parking group (STNW.exe's laager, 0x5e6c80): its block, kept
// once chosen and reserved (no other laager or mine takes it), and its 16
// places in rows of four from the block's low corner, each a member's id
// (0 free, -1 kept for one being placed).
struct Laager {
    int slot = 0;
    int bx = 0;
    int by = 0;
    std::array<int, 16> place{};
    // A place's spot: rows of four along x from the block's low corner
    // (0x5e6c80).
    std::pair<float, float> spot(int i) const {
        return {float(bx) * 16384 + 2560 + 4096 * float(i % 4), float(by) * 16384 + 2560 + 4096 * float(i / 4)};
    }
    friend void syncState(save::Serializer &s, Laager &v) { s(v.slot)(v.bx)(v.by)(v.place); }
};

class World {
public:
    // A savestate's part (docs/engines/newworlds/systems/saves.md#savestates): what play changes, saved or
    // loaded; the rest is made again as the mission starts.
    void syncState(save::Serializer &s);
    explicit World(Terrain terrain);

    const Terrain &terrain() const { return _terrain; }
    // Units move on the terrain's nodes (Terrain::nodes, kCell apart: 8 a
    // tile each way), each on one of its tile's layers. A step goes to one
    // of the eight neighbours: on the same layer within a tile, onto a layer
    // the tile joins it to, or across a tile's edge onto the layer open
    // there (by the edges' levels where two are); a diagonal needs both
    // nodes beside it open too. What findPath, canStep and passable read is
    // the terrain alone (its nodes, or tile classes and heightAt, which must
    // give the same height for a point while the world has it): no units,
    // buildings or sites. What's
    // worked out from it is kept (steps_, regions_ below; AiSides' noWay_
    // too), keyed by pathGeneration(), which changes whenever what they
    // read does: only through setTerrain. Anything findPath comes to read
    // besides must bump it too (pathInputsChanged) when it changes.
    void setTerrain(Terrain terrain);
    uint32_t pathGeneration() const { return _pathGeneration; }
    // Works out now what findPath otherwise works out on its first search
    // (the coarse map of a map's nodes, a fifth of a second for a big map),
    // as a mission loads. It changes no answer.
    // An object placed as the level loads knocks down the solid decor in
    // the block at its middle (STNW.exe's object placement, 0x5c8917, for
    // classes 0x20001e or bit 16, only while the level's loader has its
    // flag set, 0x58626b / 0x5a6c18; 0x4f55c0): each piece's slot drops by
    // 16 - a tree becomes its group's low piece - and its node opens.
    // Nothing placed in play does. On while setKnockDown(true) (the
    // mission's start being placed);
    // knockDown(x, y) does it; the blocks done so far, as the map viewer
    // shows them (saved, and done again on the terrain as a save loads).
    void setKnockDown(bool on) { _knockDown = on; }
    void knockDown(float x, float y);
    const std::vector<std::pair<int, int>> &knockedDown() const { return _knockedDown; }
    // The colonies' parking groups (placement.h: joinLaager).
    std::vector<Laager> &laagers() { return _laagers; }
    const std::vector<Laager> &laagers() const { return _laagers; }
    void preparePaths() const {
        if (!_terrain.nodes.empty() && cellsWide() > 0 && cellsHigh() > 0)
            tileField(0);
    }
    // Whether a node (cx, cy: kCell units from the map's south-west) is
    // open on any layer; passableAt, the node at a point.
    bool passable(int cx, int cy) const;
    bool passableAt(float x, float y) const { return passable(cellOf(x), cellOf(y)); }
    int tick() const { return _tick; } // combat ticks so far
    const std::vector<Projectile> &projectiles() const { return _projectiles; }
    // Whether a unit on a node can step to a neighbour (8 ways), on any of
    // the node's layers.
    bool canStep(int cx, int cy, int dx, int dy) const;
    // A path of node centres from one point to another (A*), the last one
    // the goal itself. The goal moves to the nearest open node if it is
    // closed; if it can't be reached, the path goes as near as it can.
    std::vector<std::pair<float, float>> findPath(float x0, float y0, float x1, float y1) const {
        return findPath(x0, y0, x1, y1, -1);
    }
    // A side's path between two points, round buildings as its units go
    // (buildingClosed), on any layer.
    std::vector<std::pair<float, float>> findPathFor(int slot, float x0, float y0, float x1, float y1) const {
        return findPath(x0, y0, x1, y1, -1, slot);
    }
    // A unit's path: from where it stands, on its layer, round buildings
    // as STNW.exe's planners go (buildingClosed). A ground unit's is its
    // nodes (its B-spline's points); one already driving plans from the
    // node its curve heads for after the four it runs on (the follower's
    // +0xb8, which a new route starts from, 0x5f58e0 -> 0x5f9d80), so its
    // curve runs on unbroken.
    // On a map's nodes, a ground unit's is the game's two-level route
    // (routePath): its first leg's nodes, then the coarse route's points,
    // the later legs planned as it reaches them.
    std::vector<std::pair<float, float>> findPath(const Unit &u, float x1, float y1) const;
    // Whether a building closes a node to a side's units (STNW.exe's
    // planners, docs/engines/newworlds/systems/movement.md#movement-nodes): another side's intact one
    // its tiles whole (the coarse route, 0x4fc390); one's own, or one
    // breached (Unit::breached), its footprint but the one-node ring along
    // its block's outer edge (the fine legs, 0x4ff1d0).
    bool buildingClosed(int cell, int slot) const;
    // Where a unit goes to reach a target from (STNW.exe 0x5ffc10, as a
    // scan or an attack order plans its approach): out from the target
    // towards the unit, at 8192 for a tile building, 16384 for a block one,
    // else the target's radius (at least 500), turned 10 degrees
    // anticlockwise a try, 37 tries a ring, each ring 1.25 times further
    // out while within `range`; the first spot on a free node (open, no
    // other unit's reservation near, no building in its tile) within range
    // + the target's radius, and, given `reachable`, one a path reaches.
    // None: where the unit stands.
    std::pair<float, float> approachSpot(const Unit &u, const Unit &t, float range, bool reachable) const;
    // The nearest spot a unit can drive away from: an open node with at
    // least four ways out (not a pit, such as F1's frozen pools), where
    // no other vehicle stands within half a tile if it has to look further.
    std::pair<float, float> openSpot(float x, float y) const;

    int addUnit(char side, const UnitKind &kind, float x, float y, float heading = 0);
    const std::vector<Unit> &units() const { return _units; }
    Unit *unit(int id);
    const Unit *unit(int id) const;
    void remove(int id);

    // Stances between side slots, each side's own towards each: 1 self or
    // ally, 2 neutral, 3 hostile. A side fires at those it's hostile to,
    // the player's units also at those hostile to the player; otherwise
    // only to fire back.
    int stance(int from, int to) const;
    void setStance(int from, int to, int stance);
    // Orders units to attack something: they give chase and fire.
    void attack(const std::vector<int> &ids, int target);
    // Units sent somewhere: they drop an ordered target.
    std::vector<std::pair<float, float>> pathFor(const Unit &u, float x, float y) const;
    void moveTo(int id, float x, float y);
    // Put a ground unit straight at a point (STNW.exe's ground mover's
    // place step, 0x5fa990, done in the tick): the point if it's free (an
    // open node, no building, no unit holding a node beside it, 0x4fa520),
    // else the first free one on rings round it (0x4f6430); its old nodes
    // let go and its new one taken. A flier isn't moved (0x5fad20).
    void placeNear(int id, float x, float y);
    // A unit's new path; a Moved event when it has one to follow.
    void setPath(int id, std::vector<std::pair<float, float>> path);
    // Orders from the playbook (docs/engines/newworlds/systems/interface.md#orders), for the units named: an
    // assault on a target (firing from where they stand); protecting the
    // spot each stands on, or (a mobile shield generator) the buildings
    // named; sent to a spot at the rally point.
    void assault(const std::vector<int> &ids, int target);
    void protect(const std::vector<int> &ids, const std::vector<int> &buildings = {});
    void rally(int id, float x, float y);
    // A unit whose plan a new order can't stop now (STNW.exe 0x5caf60: an
    // order given while a plan runs is kept as the unit's pending plan, the
    // last given only, and the running one asked to stop, its +0x10; the
    // unit's tick, 0x5cabd0, starts the pending one once the running one
    // is done. A capture in its states 2-5 goes on, 0x5fe4c9): while held,
    // the orders above and moveSelected's are kept for it, not carried
    // out, the last given (with the protect that goes with a move), and
    // given as the hold ends. stopAsked: one has been kept. A capture
    // order kept so (holdCapture) is given back through setCaptureOrder's.
    void holdOrders(int id, bool held);
    bool ordersHeld(int id) const { return _held.count(id) != 0; }
    bool stopAsked(int id) const {
        const auto it = _held.find(id);
        return it != _held.end() && !it->second.empty();
    }
    void holdCapture(int id, int target);
    void setCaptureOrder(std::function<bool(int unit, int target)> order) { _captureOrder = std::move(order); }

    // Selection, as the game's: a click selects one unit (or none), a box
    // the units inside it; right-click drops it.
    void select(const std::vector<int> &ids);
    void clearSelection();
    std::vector<int> selection() const;
    // Orders the selected units to a point: each finds its own path to a
    // spot round it, so they don't all pile onto one.
    void moveSelected(float x, float y, UnitOrder order = UnitOrder::kMove);

    // Battle groups 1-5 (the game's; room for 9): Ctrl+N makes the
    // selection group N, N selects it.
    void setGroup(int n);
    void setGroup(int n, std::vector<int> ids); // (the game stores its last pushed selection)
    bool selectGroup(int n);
    const std::vector<int> &group(int n) const { return _groups[size_t(std::clamp(n, 0, 9))]; }
    // The middle of group N (or of the selection, for n = 0); false if empty.
    bool groupCentre(int n, float &x, float &y) const;

    // Moves time on, in the game's ticks (20 a second: a combat tick, then
    // a tick's movement); the rest of a tick waits for the next call. True
    // if a tick ran.
    bool advance(double seconds);
    // What combat did since last asked.
    std::vector<WorldEvent> takeEvents();
    // What a hit does to its target: the weapon's damage in, the hit points
    // it takes out (shields and security officers lessen it; none: all).
    void setDamage(std::function<float(const Unit &target, float damage)> damage) { _damage = std::move(damage); }
    // A shooter's best security skill (its officers'; 0 none): its shots
    // do (skill + 1) times their damage, artillery's excepted.
    void setMarksmanship(std::function<float(const Unit &shooter)> skill) { _marksmanship = std::move(skill); }
    // What one of u's shots carries (its pulse times its guns, times its
    // security skill + 1 but artillery's), and the hit points one takes
    // out of t. That can be 0 (a shield field and a good security officer):
    // the game doesn't mind, it fires on (docs/engines/newworlds/systems/combat.md#sides-and-combat).
    float shotDamage(const Unit &u) const;
    float hitDamage(const Unit &u, const Unit &t) const;
    // Each object's size to shots and lines of fire: its model's bounds
    // radius, 0.9 of it for a vehicle (docs/engines/newworlds/systems/combat.md#sides-and-combat). Without
    // one, 6000 for buildings and 1000 for vehicles.
    void setRadius(std::function<float(const Unit &)> radius) { _radius = std::move(radius); }
    float radiusOf(const Unit &u) const;
    // How far an object's origin stands above the ground under it: as far
    // as its model reaches below its origin, times its scale (STNW.exe's
    // model component +0x18, 0x5d64e2: the model's bottom on the ground).
    // 0 where the model isn't known.
    void setOriginLift(std::function<float(const Unit &)> lift) { _lift = std::move(lift); }
    // A unit's gun's muzzle in its model's own axes (unscaled, the model
    // standing unturned), its turret turned by yaw; false if it has none:
    // the fire task's line starts there (0x5c36e0).
    // A gun's turret axis and elevation point in the unit's model's axes
    // (model_pose.h gunPivots).
    void setPivots(std::function<bool(const Unit &, int gun, std::array<float, 6> &out)> pivots) {
        _pivots = std::move(pivots);
    }
    // The target's origin as gun `gun` of the unit sees it (-1 the only
    // one): its turn left of straight ahead from the turret's axis, and its
    // lift from the gun's elevation point turned that way, both in the
    // unit's own frame, tilted with the ground as it stands.
    void gunAngles(const Unit &u, int gun, const Unit &t, float &yaw, float &pitch) const;
    void
    setMuzzle(std::function<bool(const Unit &, int gun, float yaw, float pitch, float &x, float &y, float &z)> muzzle) {
        _muzzle = std::move(muzzle);
    }
    float liftOf(const Unit &u) const;
    // An object's live attacker (docs/engines/newworlds/systems/interface.md#orders): the one it recorded, while
    // that's alive, built, uncloaked and hostile to it; no timer, no
    // distance.
    const Unit *liveAttacker(const Unit &v) const;
    // Whether u has a clear line of fire to t: no object it doesn't count
    // as an enemy in the way (nor, for the colonies, an enemy's building).
    bool lineClear(const Unit &u, const Unit &t);
    // The pitch its gun wants for a target: up the line from its origin to
    // the target's (each model's bottom on the ground).
    float gunWant(const Unit &u, const Unit &t) const;
    // How many of u's guns bear on t now (each within its own turn and
    // lift, ai_data.h gunArcs; a type with one set, its weapon's: all its
    // guns or none).
    int gunsOn(const Unit &u, const Unit &t) const;
    // The same line from a point (the fire task's, from the muzzle).
    bool lineClearFrom(const Unit &u, const Unit &t, float x0, float y0, float z0);
    // Where u's gun's muzzle is now (the turret as it stands), in the
    // world: gun -1 the plain one, k the k-th of several; false if none.
    bool muzzleAt(const Unit &u, int gun, float &x, float &y, float &z) const;
    // A defensive turret's power for its shots (docs/engines/newworlds/systems/combat.md#sides-and-combat):
    // 300 a fire, taken from its buffer; false if it hasn't that much
    // (then it doesn't fire). Vehicles and the natives' guns need none.
    void setShotPower(std::function<bool(const Unit &turret, float power)> pay) { _shotPower = std::move(pay); }

private:
    int cellOf(float v) const { return int(std::floor(v / kCell)); }
    void combatTick();
    void backToPlaces();
    void fire(Unit &u, Unit &t);

public:
    float groundAt(float x, float y) const; // the ground's height there (0 without one)
private:
    bool turnTurret(Unit &u, float want);
    // Its gun raised or lowered towards a pitch (up +), within its type's
    // limits, as the turret turns but at half its pace (the game's 64 of
    // 65536ths of a turn a tick against 128); true once on it.
    bool turnGun(Unit &u, float want);
    void protectTick(Unit &u);
    // Whom a unit fires at unprovoked: those its own side is hostile to,
    // whatever their side thinks of it (STNW.exe 0x5d18c0 asks the
    // shooter's side alone). So F1's Federation, neutral to the Klingons
    // at the start, leaves their scout be until a Klingon shot turns it
    // hostile (the attack tolerance, MissionSim::step), as the recording.
    bool hostile(const Unit &u, const Unit &v) const { return stance(u.slot, v.slot) == 3; }

public:
    // Whom an AI side's units go for of themselves: those it's hostile to,
    // but a colony's AI (slots 0-2) only other colonies - the natives only
    // if they fire on it (the recordings show F1's Klingon attacks pass the
    // Taubat by, though the Klingons are hostile to every slot).
    bool prey(int from, int to) const { return stance(from, to) == 3 && (from > 2 || to <= 2); }
    // A unit's facing turned a tick towards its way (vx, vy, a tick's), as
    // the mover's (0x5f9de0 -> 0x514eb0): a ground unit's on its level
    // way, a flier's and a transport's (its non-ground case) on its way in
    // three dimensions, the same eased turn (here its level way: Reluva's
    // fliers keep their height).
    static void faceWay(Unit &u, float vx, float vy);
    // A unit leaving the ground (a transport taking off): the nodes it
    // holds let go.
    void letGoAll(Unit &u) {
        while (!u.holds.empty())
            letGo(u, u.holds.back());
        u.reserving = false;
        u.spline = false; // (its curve's points held no more: a move from here starts afresh)
        u.brake = 0;
    }

private:
    // An order kept for a unit whose plan is held (holdOrders).
    struct HeldCall {
        enum Kind : uint8_t { kAttack, kAssault, kProtect, kRally, kMove, kPath, kCapture } kind = kMove;
        int target = 0;
        float x = 0;
        float y = 0;
        UnitOrder order = UnitOrder::kNone;
        std::vector<int> buildings;
        std::vector<std::pair<float, float>> path;
        friend void syncState(save::Serializer &s, HeldCall &v) {
            save::syncEnum(s, v.kind, kCapture);
            s(v.target)(v.x)(v.y);
            save::syncEnum(s, v.order, UnitOrder::kRally);
            s(v.buildings)(v.path);
        }
    };
    // The units held, each with what it's been ordered meanwhile (its
    // calls in turn; empty: nothing).
    std::map<int, std::vector<HeldCall>> _held;
    std::function<bool(int, int)> _captureOrder;
    // Whether a unit is held: then the call is kept for it (a protect added
    // to the order it goes with, anything else in place of the last).
    bool keep(int id, HeldCall call);
    // The orders as given, not kept (the unit's own plan's calls too).
    void attackNow(const std::vector<int> &ids, int target);
    void moveNow(int id, float x, float y);
    void setPathNow(int id, std::vector<std::pair<float, float>> path);
    void protectNow(const std::vector<int> &ids, const std::vector<int> &buildings);

    std::array<std::array<int, 7>, 7> _stances{};
    std::vector<WorldEvent> _events;
    std::function<float(const Unit &, float)> _damage;
    std::function<float(const Unit &)> _marksmanship;
    std::function<float(const Unit &)> _radius;
    std::function<float(const Unit &)> _lift;
    std::function<bool(const Unit &, int, float, float, float &, float &, float &)> _muzzle;
    std::function<bool(const Unit &, int, std::array<float, 6> &)> _pivots;
    // The unit's frame as it stands: forward, left and up (its model's -y,
    // +x and +z), a ground vehicle's tilted to the ground's slope.
    void bodyFrame(const Unit &u, float f[3], float l[3], float up[3]) const;
    std::vector<Projectile> _projectiles;
    std::function<bool(const Unit &, float)> _shotPower;
    double _tickClock = 0;
    int _tick = 0;

    Terrain _terrain;
    std::vector<TileNodes> _nodesAtStart; // the terrain's nodes before any decor was knocked down
    bool _knockDown = false;
    std::vector<std::pair<int, int>> _knockedDown; // blocks (x, y), in order
    std::vector<Laager> _laagers;
    bool openDecor(int bx, int by); // whether a node opened
    std::vector<Unit> _units;
    std::array<std::vector<int>, 10> _groups;
    int _nextId = 1;
    uint32_t _cellClock = 0; // the spatial index's entries so far (Unit::cellEntry)
    // The index's occupied cells, in the order each was first occupied (the
    // objects' update order, 0x5ce3f0); a cell leaves it when the walk
    // finds it empty.
    std::vector<std::pair<int, int>> _cellOrder;
    void occupy(std::pair<int, int> cell);
    // A node state's area: its tile and its layer (the coarse planner's
    // patch, 0x4f5ba0), as a shut crossing's ends are kept in Unit::shut.
    int areaOf(int state) const;
    // During a tick's walk: each cell's objects by entry (unit id, or
    // -(projectile index + 1)), for objects made meanwhile.
    std::map<std::pair<int, int>, std::map<uint32_t, int>> *_walk = nullptr;
    void moveOne(Unit &u);
    // A ground unit's tick along its B-spline (the mover's span, 0x5fa2f0,
    // and the follower's step at each span's end, 0x5f60a0 -> 0x5f5c20).
    void splineStep(Unit &u);
    // Its way a tick as the mover has it (+0x8c): on its curve the curve's
    // slope where it is (0x5f9690's second output, x the pace), braking the
    // brake's, else its last tick's move (a flier's, a straight leg's).
    std::pair<float, float> wayOf(const Unit &u) const;
    // At a span's end: the window moved on a point, held up, or the move
    // done (0x5f5c20).
    void splineBoundary(Unit &u);
    // Its curve given up where it stands, a brake cut short by a new move
    // (Reluva's): its nodes let go but the one it's on, which it takes if
    // free.
    void splineStop(Unit &u);
    // Its curve over (no nodes taken or let go: the releases are the
    // callers').
    static void curveOver(Unit &u);
    // Its move dropped while driving its curve (the stop request, 0x5f99f0):
    // at rest, it stops there (at a span's end its points' nodes released,
    // the one it's on taken); at a span's end, its curve run out; else its
    // span driven to its end first (Unit::brake 3).
    void splineBrake(Unit &u);
    // A tick of its brake (the stop step, 0x5f9040; brake 3 the span task
    // run on), its nodes released as the mover's.
    void brakeStep(Unit &u);
    // Its node at a point, clamped to the map.
    int nodeAt(float x, float y) const;
    // A new path taken: for a ground unit already driving, after the point
    // its curve heads for (findPath(const Unit&) plans from it); a route
    // routePath planned for it, with its states.
    void takePath(Unit &u, std::vector<std::pair<float, float>> path);
    // The game's two-level route (STNW.exe's follower, 0x5f5410: the planner
    // 0x4f6950 in mode 2, then mode 3 a leg at a time, 0x5f54c0). States are
    // findPath's (node * 3 + layer).
    // The coarse route (mode 2; mode 6 with crossings shut, 0x4fe1f0): an A*
    // over tiles' layers by their link records, its points' states (the
    // start, each tile's middle node moved onto its layer, the goal); none
    // if it found no way (its budget of blocks spent, or none at all).
    std::vector<int32_t> coarseRoute(int start, int goal, int slot, const std::vector<int32_t> *shut) const;
    // A fine leg (mode 3; avoiding a unit's others, mode 5): within the
    // start's tile and layer and the goal's, from the start to the goal's
    // tile and layer (exact: to the goal's node), headed for hint if given
    // (-1 none); its nodes' states, the start (or the node it steps back
    // onto first) first. False: none.
    bool fineLeg(int start, int goal, int hint, bool exact, int slot, int avoiding, std::vector<int32_t> &out) const;
    // A node moved onto the nearest open one of its tile's layer (0x4fce90).
    int spiral(int state) const;
    // A ground unit's path by its route (findPath(const Unit&) on a map's
    // nodes): what it plans is kept (planned_) for takePath.
    std::vector<std::pair<float, float>> routePath(const Unit &u, float x1, float y1) const;
    // A unit's path by the whole map's search (findPath's nodes for a ground
    // unit), as findPath(const Unit&) is off a map's nodes.
    std::vector<std::pair<float, float>> plainPath(const Unit &u, float x1, float y1) const;
    // The leg after the one used up planned (0x5f54c0), its route point
    // replaced by its nodes; false, and its path cut to the point its curve
    // heads for, if there's none.
    bool nextLeg(Unit &u);
    std::pair<float, float> stateMiddle(int state) const {
        const int c = state / 3;
        const int w = cellsWide();
        return {(float(c % w) + 0.5f) * kCell, (float(c / w) + 0.5f) * kCell};
    }
    struct Planned {
        int id = 0;
        std::vector<std::pair<float, float>> path;
        std::vector<int32_t> states; // the start's first, then path's
        int legLeft = 0;             // the first leg's nodes after the start
        int32_t legGoal = -1;
    };
    mutable Planned _planned;
    // The last route each unit found none for (findPath(const Unit&)): all
    // that route depends on, so the same ask comes back empty at once (an
    // approach to a spot it can't reach is planned again each tick).
    struct NoRoute {
        std::vector<float> ask;
        std::vector<int32_t> shut;
        uint64_t buildings = 0;
        uint32_t generation = 0;
    };
    mutable std::unordered_map<int, NoRoute> _noRoute;
    // coarseRoute's working space, kept between searches (stamped).
    mutable std::vector<int> _coarseG;
    mutable std::vector<int> _coarseFrom;
    mutable std::vector<uint32_t> _coarseStamp;
    mutable std::vector<uint32_t> _coarseShut;
    mutable std::vector<uint32_t> _coarseSeq;
    mutable std::vector<uint32_t> _blockStamp;
    mutable std::vector<uint32_t> _tileStamp;
    mutable std::vector<uint8_t> _coarseAt;
    mutable std::vector<uint8_t> _tileRefused;
    mutable uint32_t _coarseSearch = 0;
    bool flyOne(Projectile &p);
    // The spatial index's cell of a point (0x5ce038: offset, then 65536 a
    // cell), in the game's world, whose origin is the map's middle (0x4f62e0:
    // x = (bx - W / 2 + 0.5) 16384 for a block's middle; y alike).
    std::pair<int, int> indexCell(float x, float y) const {
        const float halfW = float(_terrain.width) * 4096.0f;
        const float halfH = float(_terrain.height) * 4096.0f;
        return {int(std::floor((x - halfW + 2605056.0f) / 65536.0f)),
                int(std::floor((y - halfH + 4276224.0f) / 65536.0f))};
    }
    static constexpr int kMaxIds = 1 << 22; // a save's most (its index then 16 MB)

    // Derived, never saved (made again as needed, and on load):
    // each id's place in units_ (-1 none), for unit()'s lookups;
    std::vector<int> _index;
    void reindex();
    // and, made as needed from the terrain alone (dropped by setTerrain),
    // for each state (a node and a layer: (cy * cells wide + cx) * 3 +
    // layer) its steps out (bit k: the k-th way open, kStepWays' order;
    // bits 8 + 2k: the layer it lands on; bit 31: worked out) and the
    // regions searches found closed (what a search from any state of one
    // reaches is the region: index into regionStates_, -1 none known), so
    // findPath can tell a goal it can't reach and, if the start is then the
    // nearest it gets, give up without searching again (as a unit stuck
    // short of where it's sent asks again and again).
    mutable std::vector<uint32_t> _steps;
    mutable std::vector<int> _regions;
    mutable std::vector<std::vector<int>> _regionStates;      // each region's states, in order
    mutable std::unordered_map<uint64_t, int> _regionNearest; // (region, goal node): its state nearest the goal
    mutable std::unordered_map<uint64_t, int> _floodNearest;  // (start patch, goal node): as near as it gets
    // A coarse map for findPath: each tile's layer split into patches (the
    // nodes a unit goes between without leaving the tile or the layer); for
    // each patch, those a step leads into it from (and the cheapest such step's
    // cost over a tile's breadth); and, for a goal node,
    // each patch's least cost of such moves to it (made as needed, a few
    // kept: a pure function of the terrain and the goal, so findPath gives
    // the same with or without them).
    mutable std::vector<std::vector<std::pair<int, float>>> _tileBack; // (from, the move's cost in nodes)
    mutable std::vector<uint8_t> _patchLabel; // per tile's layer, per node: its patch there (0xff none)
    mutable std::vector<int> _patchBase;      // per tile's layer: its first patch's number
    int patchOf(int state) const;             // -1 for a closed node
    mutable std::unordered_map<uint64_t, std::vector<float>> _tileFields; // by the goal's patches
    mutable std::deque<uint64_t> _tileFieldOrder;                         // their keys, oldest first
    const std::vector<float> &tileField(int goalCell) const;
    // findPath's working space, kept between searches (stamped by search).
    mutable std::vector<float> _searchCost;
    mutable std::vector<int> _searchFrom;
    mutable std::vector<uint32_t> _searchStamp;
    mutable std::vector<uint32_t> _searchClosed;
    mutable uint32_t _search = 0;
    uint32_t _pathGeneration = 0; // bumped as what paths are made from changes
    void pathInputsChanged();     // (and the lookups above dropped)
    int cellsWide() const { return _terrain.width * kCellsPerTile; }
    int cellsHigh() const { return _terrain.height * kCellsPerTile; }
    // The open layers of a node (bit per layer; 0 outside the map).
    int layersAt(int cx, int cy) const;
    uint32_t stepsAt(int state) const;
    // The state a step from one lands on, -1 if closed.
    int stepFrom(int state, int dx, int dy) const;
    int stepUncached(int state, int dx, int dy, float *extra = nullptr) const;
    // A step's cost in the search (stepsAt's bits for the state; to, where
    // it lands): a node, or 1.41 a diagonal, and a crossing's or layer
    // link's own cost over it.
    float stepCost(int state, uint32_t steps, int dx, int dy, int to) const;
    // (nodes: the search's nodes as they are, for a ground mover's B-spline,
    // not the straight legs between the corners a line can't skip.)
    std::vector<std::pair<float, float>> findPath(float x0, float y0, float x1, float y1, int layer, int slot = -1,
                                                  int avoiding = 0, const std::vector<int32_t> *shut = nullptr,
                                                  bool nodes = false) const;
    // Reservations (Unit::holds): whether another unit holds the node or
    // one of its eight neighbours (the game's boxes of 512 round node
    // middles touching, 0x4fba00); a node taken, or let go.
    // The test is the game's (0x4f9d50 -> 0x4f9f00 -> 0x4fba00): boxes of
    // 512 half-size on x, y and z, so a node held more than 1024 above or
    // below (each node's surface on its own layer) doesn't count; and only
    // the node's own block's list and the one beside it each way are read,
    // so a node across a block's corner, diagonally, isn't seen.
    bool reservedNear(int cell, int self, int layer) const { return holderNear(cell, self, layer) != 0; }
    // The unit holding a node within one of a node (reservedNear's), 0 none.
    int holderNear(int cell, int self, int layer) const;
    // A node's middle's surface height on a layer (-1 the top).
    float nodeZ(int cell, int layer) const;
    void hold(Unit &u, int cell);
    void letGo(Unit &u, int cell);
    // The point a ground unit's curve heads for (its path's first; its move
    // dropped, the one it kept, Unit::aheadX).
    static std::pair<float, float> aheadOf(const Unit &u) {
        return u.path.empty() ? std::pair<float, float>{u.aheadX, u.aheadY} : u.path.front();
    }
    // A release at a node (0x4f9d00 -> 0x4f9e60 -> 0x4fb730): the first box
    // in its block's list on that node's middle and layer (0x4fab80), its
    // owner whoever it is; none, nothing. The follower's and the mover's
    // only way of letting a node go (the object's own destruction aside,
    // 0x5c9510 -> 0x4fa680: World::remove).
    void releaseAt(int cell, int layer);
    uint32_t _holdClock = 0;                   // the boxes' order (Unit::holdSeq)
    std::unordered_multimap<int, int> _heldBy; // node -> the units holding it
    // The buildings on the nodes (buildingClosed), made again when they
    // change: per node 0 or its building's number + 1 (bits 0-15), in its
    // footprint (16), on its block's outer ring (17).
    void refreshBuildingCells() const;
    // Each tick: buildings' breaches opened and sealed (Unit::breached).
    void breachTick();
    struct BuildingMark {
        int slot;
        bool breached;
    };
    mutable std::vector<uint32_t> _buildingCells;
    mutable std::vector<BuildingMark> _buildingMarks;
    mutable uint64_t _buildingsSeen = 0;
    mutable std::vector<uint32_t> _buildingMarked; // the nodes marked, to clear
    // Its layer after a move from (x0, y0) to where it is, node by node.
    void followLayer(Unit &u, float x0, float y0) const;
    std::vector<std::pair<float, Unit *>> _candidates; // combatTick's targets to try, nearest first
};

} // namespace reluva::newworlds

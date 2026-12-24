// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/world.h"
#include "common/maths.h"
#include "engines/newworlds/game/placement.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace reluva::newworlds {

namespace {

// A ground scout: its pace of 0.3 path steps a tick, a block in 2.7 s.
constexpr float kScoutSpeed = 0.3f * kPaceSpeed;
// Units sent to one point: the game sends them all to it, and they pack
// round it by the nodes each holds (World::reservedNear: none within a
// node of another's), so two nodes apart; Reluva sends each straight to
// its place in that packing.
constexpr float kSpread = 2048;
// Turrets (docs/engines/newworlds/systems/combat.md#sides-and-combat): they turn speeding up and then
// slowing down onto their target, at 128 of the game's 65536ths of a turn
// a tick each tick, and fire only when on it. They look for a target
// every 8-11 ticks.
constexpr int kRescan = 8;
// A defensive turret's power a fire (docs/engines/newworlds/systems/combat.md#sides-and-combat), and which
// types pay it: the empires' defensive weapons and artillery (and their
// copies for slots 3-5).
constexpr float kShotPower = 300;
bool paysForShots(int type) {
    for (int t : {54, 80, 81, 82, 83, 84, 276, 277, 281, 282, 287, 288})
        if (t == type)
            return true;
    return false;
}
// Projectiles: a disruptor bolt's speed and a shell's (units a tick), the
// shells' gravity and longest flight; a phaser pulse runs a beam's length
// a tick (its model's; Reluva's figure here, the model not measured).
// A bolt is aimed as if it flew 2700 a tick, but flies twice that (the
// game doubles its launch once); a beam pulse moves its piece's length a
// tick (STNW.exe 0x5c233a: the beam model's muzzle_flash to front_lock,
// 1053.55, times its scale, the Metar's 1.5), so a burst's pulses, fired a
// tick apart, join into one beam.
constexpr float kBoltSpeed = 2700;
constexpr float kBoltFlight = 5400;
constexpr float kShellSpeed = 350;
constexpr float kGravity = 3;
constexpr float kBeamLength = 1053.55f;
// What a shot passes through and what never blocks a line (docs/engines/newworlds/systems/combat.md#sides-and-combat
// and-combat): bees, unarmed APCs, effects and a few others by class.
constexpr int kNotHit = 0x1dea0;
// The classes that count as units or turrets (an enemy's never blocks).
constexpr int kUnitClasses = 0x4560110;
constexpr int kShellLife = 1000;
// An object's size to shots where its model's isn't known (World::setRadius
// gives the game's: its model's bounds radius).
constexpr float kBuildingRadius = 6000;
constexpr float kVehicleRadius = 1000;
// Cloaking (docs/engines/newworlds/systems/combat.md#cloaking): ticks seen before it cloaks, and a fade's.
constexpr int kCloakAfter = 300;
constexpr int kCloakFade = 63;
// Protecting (docs/engines/newworlds/systems/interface.md#orders): how often it looks for an attack on the
// side (an object counts as attacked while its attacker is live).
constexpr int kProtectEvery = 8;

// Whether a unit keeps driving while it fires: one moving on the
// player's move or attack-en-route order (a cloaking unit not on a move).
// Its class bits (docs/engines/newworlds/systems/ai.md#group-counts), from its type.
int classOf(const Unit &u) {
    const CombatType *t = combatType(u.type);
    return t ? t->mask : 0;
}

bool firesOnTheMove(const Unit &u) {
    return !u.ai && u.moving() &&
           ((u.order == UnitOrder::kMove && !u.cloaks) || u.order == UnitOrder::kEnRoute ||
            u.order == UnitOrder::kProtect || u.order == UnitOrder::kRally);
}

} // namespace

UnitKind groundScout(char side) {
    if (side == 'K')
        return {"GROUND SCOUT", "geo/kln/gscout.geo", kScoutSpeed};
    if (side == 'R')
        return {"GROUND SCOUT", "geo/rom/rfgs.geo", kScoutSpeed};
    return {"GROUND SCOUT", "geo/fed/ffs.geo", kScoutSpeed};
}

World::World(Terrain terrain) : _terrain(std::move(terrain)), _nodesAtStart(_terrain.nodes) {
}

void World::setTerrain(Terrain terrain) {
    _terrain = std::move(terrain);
    _nodesAtStart = _terrain.nodes;
    for (const auto &[bx, by] : _knockedDown)
        openDecor(bx, by);
    pathInputsChanged();
}

bool World::openDecor(int bx, int by) {
    bool opened = false;
    for (int ty = by * 2; ty < by * 2 + 2; ++ty)
        for (int tx = bx * 2; tx < bx * 2 + 2; ++tx) {
            if (tx < 0 || ty < 0 || tx >= _terrain.width || ty >= _terrain.height || _terrain.nodes.empty())
                continue;
            TileNodes &n = _terrain.nodes[size_t(ty) * size_t(_terrain.width) + size_t(tx)];
            for (size_t l = 0; l < 3; ++l)
                for (size_t r = 0; r < 8; ++r) {
                    opened = opened || n.decor[l][r] != 0;
                    n.rows[l][r] = uint8_t(n.rows[l][r] | n.decor[l][r]), n.decor[l][r] = 0;
                }
        }
    return opened;
}

void World::knockDown(float x, float y) {
    if (!_knockDown || _terrain.width <= 0)
        return;
    const int bx = int(std::floor(x / (2 * kTile)));
    const int by = int(std::floor(y / (2 * kTile)));
    if (bx < 0 || by < 0 || bx * 2 >= _terrain.width || by * 2 >= _terrain.height)
        return;
    if (std::find(_knockedDown.begin(), _knockedDown.end(), std::pair{bx, by}) != _knockedDown.end())
        return;
    _knockedDown.push_back({bx, by});
    if (openDecor(bx, by)) // (paths change only where a node opened)
        pathInputsChanged();
}

void World::pathInputsChanged() {
    ++_pathGeneration;
    _noRoute.clear();
    _steps.clear();
    _regions.clear();
    _regionStates.clear();
    _regionNearest.clear();
    _tileBack.clear();
    _tileFields.clear();
    _tileFieldOrder.clear();
    _floodNearest.clear();
    _patchLabel.clear();
    _patchBase.clear();
}

namespace {
// A step's bit in a state's steps (World::steps_): the eight ways, row by
// row from the south-west.
constexpr std::array<std::pair<int, int>, 8> kStepWays{
    {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}};
int stepBit(int dx, int dy) {
    const int k = (dy + 1) * 3 + (dx + 1);
    return k < 4 ? k : k - 1;
}
constexpr int kLayers = 3;
constexpr float kGreed = 1.5f;
constexpr uint32_t kKnown = 1u << 31;
// Without the map's nodes, the most the ground may climb from one node's
// middle to its neighbour's (as from one quarter tile to the next before).
constexpr float kNodeClimb = kMaxStep / 2;
} // namespace

int World::layersAt(int cx, int cy) const {
    if (cx < 0 || cy < 0 || cx >= cellsWide() || cy >= cellsHigh())
        return 0;
    const int tx = cx / kCellsPerTile;
    const int ty = cy / kCellsPerTile;
    const int col = cx % kCellsPerTile;
    const int row = cy % kCellsPerTile;
    const size_t tile = size_t(ty) * size_t(_terrain.width) + size_t(tx);
    if (_terrain.nodes.empty())
        return tile < _terrain.moveClass.size() && _terrain.moveClass[tile] != 0 ? 1 : 0;
    if (tile >= _terrain.nodes.size())
        return 0;
    const TileNodes &n = _terrain.nodes[tile];
    int m = 0;
    for (int l = 0; l < n.layers; ++l)
        m |= n.open(l, col, row) ? 1 << l : 0;
    return m;
}

bool World::passable(int cx, int cy) const {
    return layersAt(cx, cy) != 0;
}

bool World::canStep(int cx, int cy, int dx, int dy) const {
    if (cx < 0 || cy < 0 || cx >= cellsWide() || cy >= cellsHigh())
        return false;
    const int cell = cy * cellsWide() + cx;
    const int open = layersAt(cx, cy);
    for (int l = 0; l < kLayers; ++l)
        if ((open >> l & 1) || (l == 0 && open == 0))
            if (stepFrom(cell * kLayers + l, dx, dy) >= 0)
                return true;
    return false;
}

int World::stepFrom(int state, int dx, int dy) const {
    if (dx < -1 || dx > 1 || dy < -1 || dy > 1 || (dx == 0 && dy == 0))
        return -1;
    const uint32_t m = stepsAt(state);
    const int k = stepBit(dx, dy);
    if (!(m >> k & 1))
        return -1;
    const int cell = state / kLayers;
    const int w = cellsWide();
    const int to = (cell / w + dy) * w + cell % w + dx;
    return to * kLayers + int(m >> (8 + 2 * k) & 3);
}

uint32_t World::stepsAt(int state) const {
    if (_steps.empty())
        _steps.assign(size_t(cellsWide()) * size_t(cellsHigh()) * kLayers, 0);
    if (_steps[size_t(state)] & kKnown)
        return _steps[size_t(state)];
    uint32_t m = kKnown;
    // Straight steps first: a diagonal needs both of its sides.
    for (int k : {1, 3, 4, 6, 0, 2, 5, 7}) {
        const auto [dx, dy] = kStepWays[size_t(k)];
        int to = -1;
        if (dx != 0 && dy != 0) {
            const bool sides = (m >> stepBit(dx, 0) & 1) && (m >> stepBit(0, dy) & 1);
            to = sides ? stepUncached(state, dx, dy) : -1;
        } else {
            float extra = 0;
            to = stepUncached(state, dx, dy, &extra);
            // A crossing's extra cost, in fours of nodes (bits 24-26 east
            // or west, 27-29 north or south).
            if (to >= 0 && extra > 0)
                m |= uint32_t(std::min(7, int(std::lround(extra / 4)))) << (dx != 0 ? 24 : 27);
        }
        if (to >= 0)
            m |= 1u << k | uint32_t(to % kLayers) << (8 + 2 * k);
    }
    _steps[size_t(state)] = m;
    return m;
}

int World::stepUncached(int state, int dx, int dy, float *extra) const {
    if (extra)
        *extra = 0;
    const int w = cellsWide();
    const int cell = state / kLayers;
    const int layer = state % kLayers;
    const int cx = cell % w;
    const int cy = cell / w;
    const int nx = cx + dx;
    const int ny = cy + dy;
    const int open = layersAt(nx, ny);
    if (!open)
        return -1;
    const int to = ny * w + nx;
    if (_terrain.nodes.empty()) {
        // A plain terrain: one layer, and the ground mustn't climb too steeply.
        if (_terrain.heightAt) {
            const float x0 = (float(cx) + 0.5f) * kCell;
            const float y0 = (float(cy) + 0.5f) * kCell;
            const float h0 = _terrain.heightAt(x0, y0);
            const float h1 = _terrain.heightAt(x0 + float(dx) * kCell, y0 + float(dy) * kCell);
            if (std::fabs(h1 - h0) > kNodeClimb)
                return -1;
        }
        return to * kLayers;
    }
    const int tx = cx / kCellsPerTile;
    const int ty = cy / kCellsPerTile;
    const int ntx = nx / kCellsPerTile;
    const int nty = ny / kCellsPerTile;
    const TileNodes &here = _terrain.nodes[size_t(ty) * size_t(_terrain.width) + size_t(tx)];
    if (tx == ntx && ty == nty) {
        // Within the tile: the same layer, else one the tile joins it to.
        if (open >> layer & 1)
            return to * kLayers + layer;
        for (int l = 0; l < kLayers; ++l)
            if ((open >> l & 1) && (here.links >> (layer * kLayers + l) & 1))
                return to * kLayers + l;
        return -1;
    }
    if (dx != 0 && dy != 0) {
        // Across a tile's corner: as across its two sides in turn.
        const int side = stepUncached(state, dx, 0);
        if (side < 0)
            return -1;
        const int landed = stepUncached(side, 0, dy);
        return landed >= 0 && landed / kLayers == to ? landed : -1;
    }
    // Across an edge (STNW.exe's 0x4fd4e0): from this edge's segment the
    // node is on to the facing edge's segment of the same number, onto its
    // layer; none, no way. (Where that layer isn't open at the node the
    // masks and the segments disagree: the node's only open layer.)
    const TileNodes &there = _terrain.nodes[size_t(nty) * size_t(_terrain.width) + size_t(ntx)];
    const int edge = ntx > tx ? 1 : ntx < tx ? 3 : nty > ty ? 2 : 0;
    const int facing = (edge + 2) % 4;
    const int along = edge == 1 || edge == 3 ? cy % kCellsPerTile : cx % kCellsPerTile;
    // The segment: the edge's one on this layer; where both are (two runs
    // of it along the edge, split by closed nodes), the run the node is in
    // (and where neither, the runs of any open nodes).
    const int mine = int(here.edgeLayer[size_t(edge)][0] == layer) + int(here.edgeLayer[size_t(edge)][1] == layer);
    int segment = mine == 1 ? (here.edgeLayer[size_t(edge)][0] == layer ? 0 : 1) : -1;
    if (mine != 1) {
        bool inRun = false;
        for (int i = 0; i <= along; ++i) {
            const int ex = edge == 1   ? tx * kCellsPerTile + kCellsPerTile - 1
                           : edge == 3 ? tx * kCellsPerTile
                                       : tx * kCellsPerTile + i;
            const int ey = edge == 2   ? ty * kCellsPerTile + kCellsPerTile - 1
                           : edge == 0 ? ty * kCellsPerTile
                                       : ty * kCellsPerTile + i;
            const int o = layersAt(ex, ey);
            const bool on = mine == 2 ? (o >> layer & 1) != 0 : o != 0;
            if (on && !inRun)
                ++segment;
            inRun = on;
        }
    }
    const int lands = segment >= 0 && segment < 2 ? there.edgeLayer[size_t(facing)][size_t(segment)] : -1;
    if (lands == -2)
        return -1;
    if (extra && segment >= 0 && segment < 2) {
        // The crossing's cost as the exe's planner sums it, in nodes: a
        // tile costs (link + facing segment) / 32, eight nodes on the
        // flattest ground, so this adds what's over its eight steps.
        const int cost = here.edgeCost[size_t(layer)][size_t(edge)][size_t(segment)] +
                         there.segmentCost[size_t(facing)][size_t(segment)];
        *extra = cost > 0 ? std::max(0.0f, float(cost) / 32 - kCellsPerTile) : 0;
    }
    if (lands >= 0 && (open >> lands & 1))
        return to * kLayers + lands;
    if ((open & (open - 1)) == 0)
        return to * kLayers + (open == 1 ? 0 : open == 2 ? 1 : 2);
    if (open >> layer & 1)
        return to * kLayers + layer;
    for (int l = 0; l < kLayers; ++l)
        if (open >> l & 1)
            return to * kLayers + l;
    return -1;
}

int World::patchOf(int state) const {
    const int w = cellsWide();
    const int c = state / kLayers;
    const int cx = c % w;
    const int cy = c / w;
    const int tl = ((cy / kCellsPerTile) * _terrain.width + cx / kCellsPerTile) * kLayers + state % kLayers;
    const uint8_t p = _patchLabel[size_t(tl) * 64 + size_t(cy % kCellsPerTile * kCellsPerTile + cx % kCellsPerTile)];
    return p == 0xff ? -1 : _patchBase[size_t(tl)] + p;
}

const std::vector<float> &World::tileField(int goalCell) const {
    const int w = cellsWide();
    const int tw = _terrain.width;
    const int th = _terrain.height;
    if (_patchBase.empty()) {
        // Each tile's layer split into its patches: the nodes on it a unit
        // can go between without leaving the tile or the layer.
        const size_t tls = size_t(tw) * size_t(th) * kLayers;
        _patchLabel.assign(tls * 64, 0xff);
        _patchBase.assign(tls, 0);
        int patches = 0;
        std::vector<int> queue;
        for (size_t tl = 0; tl < tls; ++tl) {
            _patchBase[tl] = patches;
            const int tile = int(tl / kLayers);
            const int l = int(tl % kLayers);
            const int tx = tile % tw;
            const int ty = tile / tw;
            int next = 0;
            for (int node = 0; node < 64; ++node) {
                const int cx = tx * kCellsPerTile + node % kCellsPerTile;
                const int cy = ty * kCellsPerTile + node / kCellsPerTile;
                if (_patchLabel[tl * 64 + size_t(node)] != 0xff || !(layersAt(cx, cy) >> l & 1))
                    continue;
                _patchLabel[tl * 64 + size_t(node)] = uint8_t(next);
                queue.assign(1, (cy * w + cx) * kLayers + l);
                if (!_terrain.nodes.empty()) {
                    // (On the map's nodes a step within a tile's layer is to
                    // an open node, a diagonal's sides open too: read off the
                    // rows.)
                    const TileNodes &n = _terrain.nodes[size_t(tile)];
                    std::vector<int> nodes{node};
                    for (size_t q = 0; q < nodes.size(); ++q) {
                        const int c0 = nodes[q] % kCellsPerTile;
                        const int r0 = nodes[q] / kCellsPerTile;
                        for (const auto &[dx, dy] : kStepWays) {
                            const int c1 = c0 + dx;
                            const int r1 = r0 + dy;
                            if (c1 < 0 || r1 < 0 || c1 >= kCellsPerTile || r1 >= kCellsPerTile || !n.open(l, c1, r1))
                                continue;
                            if (dx != 0 && dy != 0 && (!n.open(l, c1, r0) || !n.open(l, c0, r1)))
                                continue;
                            uint8_t &label = _patchLabel[tl * 64 + size_t(r1 * kCellsPerTile + c1)];
                            if (label == 0xff)
                                label = uint8_t(next), nodes.push_back(r1 * kCellsPerTile + c1);
                        }
                    }
                    ++next;
                    continue;
                }
                for (size_t q = 0; q < queue.size(); ++q)
                    for (const auto &[dx, dy] : kStepWays) {
                        const int to = stepFrom(queue[q], dx, dy);
                        if (to < 0 || to % kLayers != l)
                            continue;
                        const int tc = to / kLayers;
                        const int tcx = tc % w;
                        const int tcy = tc / w;
                        if (tcx / kCellsPerTile != tx || tcy / kCellsPerTile != ty)
                            continue;
                        uint8_t &label =
                            _patchLabel[tl * 64 + size_t(tcy % kCellsPerTile * kCellsPerTile + tcx % kCellsPerTile)];
                        if (label == 0xff)
                            label = uint8_t(next), queue.push_back(to);
                    }
                ++next;
            }
            patches += next;
        }
        // Every move from one patch into another: across a tile's edge (by
        // the nodes on its rim) or onto another layer (in a tile joining
        // them).
        // Each move's cost: a tile's breadth of steps (8) and the cheapest
        // crossing's own cost over them (stepCost).
        _tileBack.assign(size_t(patches), {});
        auto link = [&](int from, int to, float cost) {
            if (from < 0 || to < 0 || from == to)
                return;
            auto &v = _tileBack[size_t(to)];
            auto it = std::find_if(v.begin(), v.end(), [&](const std::pair<int, float> &e) { return e.first == from; });
            if (it == v.end())
                v.push_back({from, cost});
            else
                it->second = std::min(it->second, cost);
        };
        for (int ty = 0; ty < th; ++ty)
            for (int tx = 0; tx < tw; ++tx) {
                const int tile = ty * tw + tx;
                const bool joins = !_terrain.nodes.empty() && _terrain.nodes[size_t(tile)].links != 0;
                for (int node = 0; node < 64; ++node) {
                    const int col = node % kCellsPerTile;
                    const int row = node / kCellsPerTile;
                    const bool rim = col == 0 || col == kCellsPerTile - 1 || row == 0 || row == kCellsPerTile - 1;
                    if (!rim && !joins)
                        continue;
                    const int cx = tx * kCellsPerTile + col;
                    const int cy = ty * kCellsPerTile + row;
                    const int openHere = layersAt(cx, cy);
                    for (int l = 0; l < kLayers; ++l) {
                        if (!(openHere >> l & 1))
                            continue;
                        const int state = (cy * w + cx) * kLayers + l;
                        for (const auto &[dx, dy] : kStepWays) {
                            const int to = stepFrom(state, dx, dy);
                            if (to >= 0 && patchOf(to) != patchOf(state))
                                link(patchOf(state), patchOf(to),
                                     kCellsPerTile + stepCost(state, stepsAt(state), dx, dy, to) -
                                         (dx != 0 && dy != 0 ? 1.4142f : 1.0f));
                        }
                    }
                }
            }
    }
    const int open = layersAt(goalCell % w, goalCell / w);
    // (The field is the goal's patches': kept by them, which nodes nearby
    // share.)
    uint64_t key = 0;
    for (int l = kLayers - 1; l >= 0; --l)
        key = key << 21 | uint64_t((open >> l & 1) ? patchOf(goalCell * kLayers + l) + 1 : 0);
    if (auto it = _tileFields.find(key); it != _tileFields.end())
        return it->second;
    // (Up to 128 kept, the oldest dropped first.)
    if (_tileFields.size() >= 128 && !_tileFieldOrder.empty()) {
        _tileFields.erase(_tileFieldOrder.front());
        _tileFieldOrder.pop_front();
    }
    _tileFieldOrder.push_back(key);
    std::vector<float> &field = _tileFields[key];
    field.assign(_tileBack.size(), 1e30f);
    using Entry = std::pair<float, int>; // cost so far, patch
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    for (int l = 0; l < kLayers; ++l)
        if (open >> l & 1)
            if (const int p = patchOf(goalCell * kLayers + l); p >= 0 && field[size_t(p)] > 0)
                field[size_t(p)] = 0, queue.push({0.0f, p});
    while (!queue.empty()) {
        const auto [c, at] = queue.top();
        queue.pop();
        if (c > field[size_t(at)])
            continue;
        for (const auto &[from, cost] : _tileBack[size_t(at)])
            if (field[size_t(from)] > c + cost) {
                field[size_t(from)] = c + cost;
                queue.push({c + cost, from});
            }
    }
    return field;
}

float World::stepCost(int state, uint32_t steps, int dx, int dy, int to) const {
    float c = dx != 0 && dy != 0 ? 1.4142f : 1.0f;
    // (And what crossing a tile's edge costs over the steps, or a layer the
    // tile joins: the link records' costs.)
    const int w = cellsWide();
    const int cell = state / kLayers;
    const int col = cell % w % kCellsPerTile;
    const int row = cell / w % kCellsPerTile;
    const bool acrossX = (dx > 0 && col == kCellsPerTile - 1) || (dx < 0 && col == 0);
    const bool acrossY = (dy > 0 && row == kCellsPerTile - 1) || (dy < 0 && row == 0);
    if (acrossX)
        c += 4 * float(steps >> 24 & 7);
    if (acrossY)
        c += 4 * float(steps >> 27 & 7);
    if (!acrossX && !acrossY && to % kLayers != state % kLayers && !_terrain.nodes.empty())
        c += float(_terrain.nodes[size_t((cell / w / kCellsPerTile) * _terrain.width + cell % w / kCellsPerTile)]
                       .layerCost[size_t(state % kLayers * kLayers + to % kLayers)]) /
             32;
    return c;
}

int World::holderNear(int cell, int self, int layer) const {
    const int w = cellsWide();
    const int h = cellsHigh();
    if (w <= 0)
        return 0;
    constexpr int kBlockCells = 16; // (a block's lists: 16384 / a node)
    const int cx = cell % w;
    const int cy = cell / w;
    float z = 0;
    bool zKnown = false;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const int nx = cx + dx;
            const int ny = cy + dy;
            if (nx < 0 || ny < 0 || nx >= w || ny >= h)
                continue;
            if (dx != 0 && dy != 0 && nx / kBlockCells != cx / kBlockCells && ny / kBlockCells != cy / kBlockCells)
                continue; // (the diagonal block's list isn't read)
            const auto [a, b] = _heldBy.equal_range(ny * w + nx);
            for (auto it = a; it != b; ++it) {
                if (it->second == self)
                    continue;
                const Unit *o = unit(it->second);
                if (!o || o->hp <= 0)
                    continue;
                const auto at = std::find(o->holds.begin(), o->holds.end(), ny * w + nx);
                const size_t k = size_t(at - o->holds.begin());
                if (k < o->holdZ.size()) {
                    if (!zKnown)
                        z = nodeZ(cell, layer), zKnown = true;
                    if (std::abs(o->holdZ[k] - z) > 1024)
                        continue;
                }
                return o->id;
            }
        }
    return 0;
}

float World::nodeZ(int cell, int layer) const {
    const int w = cellsWide();
    if (w <= 0)
        return 0;
    const float x = (float(cell % w) + 0.5f) * kCell;
    const float y = (float(cell / w) + 0.5f) * kCell;
    return _terrain.layerHeightAt ? _terrain.layerHeightAt(x, y, layer) : groundAt(x, y);
}

void World::hold(Unit &u, int cell) {
    _heldBy.emplace(cell, u.id);
    u.holds.push_back(cell);
    u.holdZ.resize(u.holds.size() - 1);
    u.holdZ.push_back(nodeZ(cell, u.layer));
    u.holdSeq.resize(u.holds.size() - 1);
    u.holdSeq.push_back(++_holdClock);
}

void World::letGo(Unit &u, int cell) {
    const auto [a, b] = _heldBy.equal_range(cell);
    for (auto it = a; it != b; ++it)
        if (it->second == u.id) {
            _heldBy.erase(it);
            break;
        }
    if (auto it = std::find(u.holds.begin(), u.holds.end(), cell); it != u.holds.end()) {
        const size_t k = size_t(it - u.holds.begin());
        if (k < u.holdZ.size())
            u.holdZ.erase(u.holdZ.begin() + long(k));
        if (k < u.holdSeq.size())
            u.holdSeq.erase(u.holdSeq.begin() + long(k));
        u.holds.erase(it);
    }
}

void World::releaseAt(int cell, int layer) {
    // (The box's middle and layer as the release's: here its node and the
    // surface height on that layer, as hold keeps it. The dead's boxes are
    // gone with them, 0x4fa680.)
    if (cell < 0 || cellsWide() <= 0)
        return;
    const float z = nodeZ(cell, layer);
    Unit *owner = nullptr;
    size_t at = 0;
    uint32_t first = 0;
    const auto [a, b] = _heldBy.equal_range(cell);
    for (auto it = a; it != b; ++it) {
        Unit *o = unit(it->second);
        if (!o || o->hp <= 0)
            continue;
        for (size_t k = 0; k < o->holds.size(); ++k) {
            if (o->holds[k] != cell || (k < o->holdZ.size() && std::abs(o->holdZ[k] - z) > 1))
                continue;
            const uint32_t seq = k < o->holdSeq.size() ? o->holdSeq[k] : 0;
            if (!owner || seq < first)
                owner = o, at = k, first = seq;
        }
    }
    if (!owner)
        return;
    for (auto it = a; it != b; ++it)
        if (it->second == owner->id) {
            _heldBy.erase(it);
            break;
        }
    if (at < owner->holdZ.size())
        owner->holdZ.erase(owner->holdZ.begin() + long(at));
    if (at < owner->holdSeq.size())
        owner->holdSeq.erase(owner->holdSeq.begin() + long(at));
    owner->holds.erase(owner->holds.begin() + long(at));
}

void World::refreshBuildingCells() const {
    // (What the closures read: each building's id, slot, place and whether
    // it's breached; made again only when that changes.)
    uint64_t sig = 1469598103934665603ull;
    auto mix = [&](uint64_t v) { sig = (sig ^ v) * 1099511628211ull; };
    for (const Unit &u : _units)
        if (u.building && u.hp > 0)
            mix(uint64_t(u.id)), mix(uint64_t(u.slot)), mix(uint64_t(int64_t(u.x))), mix(uint64_t(int64_t(u.y))),
                mix(u.breached ? 1 : 0), mix(uint64_t(u.type));
    const int w = cellsWide();
    const int h = cellsHigh();
    if (sig == _buildingsSeen && _buildingCells.size() == size_t(w) * size_t(h))
        return;
    _buildingsSeen = sig;
    if (_buildingCells.size() != size_t(std::max(0, w)) * size_t(std::max(0, h))) {
        _buildingCells.assign(size_t(std::max(0, w)) * size_t(std::max(0, h)), 0);
        _buildingMarked.clear();
    }
    for (uint32_t c : _buildingMarked)
        _buildingCells[c] = 0;
    _buildingMarked.clear();
    _buildingMarks.clear();
    constexpr int kPerBlock = 2 * kCellsPerTile;
    for (const Unit &u : _units) {
        if (!u.building || u.hp <= 0 || _buildingMarks.size() >= 0xffff)
            continue;
        const Footprint f = footprintOf(u.type);
        const int half = f == Footprint::kTile      ? kCellsPerTile / 2
                         : f == Footprint::kQuarter ? kCellsPerTile / 4
                                                    : kPerBlock / 2;
        const int cx = int(std::lround(u.x / kCell));
        const int cy = int(std::lround(u.y / kCell));
        const int bx = int(std::floor(u.x / (kCell * kPerBlock)));
        const int by = int(std::floor(u.y / (kCell * kPerBlock)));
        _buildingMarks.push_back({u.slot, u.breached});
        const uint32_t mark = uint32_t(_buildingMarks.size());
        // Its footprint's nodes, and the rest of the tiles they're in.
        const int x0 = cx - half;
        const int x1 = cx + half;
        const int y0 = cy - half;
        const int y1 = cy + half;
        const int tx0 = x0 / kCellsPerTile * kCellsPerTile;
        const int ty0 = y0 / kCellsPerTile * kCellsPerTile;
        const int tx1 = (x1 - 1) / kCellsPerTile * kCellsPerTile + kCellsPerTile;
        const int ty1 = (y1 - 1) / kCellsPerTile * kCellsPerTile + kCellsPerTile;
        for (int y = std::max(0, ty0); y < std::min(h, ty1); ++y)
            for (int x = std::max(0, tx0); x < std::min(w, tx1); ++x) {
                const bool inside = x >= x0 && x < x1 && y >= y0 && y < y1;
                const int ix = x - bx * kPerBlock;
                const int iy = y - by * kPerBlock;
                const bool ring = ix == 0 || iy == 0 || ix == kPerBlock - 1 || iy == kPerBlock - 1;
                _buildingCells[size_t(y) * size_t(w) + size_t(x)] =
                    mark | (inside ? 1u << 16 : 0) | (ring ? 1u << 17 : 0);
                _buildingMarked.push_back(uint32_t(size_t(y) * size_t(w) + size_t(x)));
            }
    }
}

void World::breachTick() {
    constexpr int kPerBlock = 2 * kCellsPerTile;
    const int w = cellsWide();
    const int h = cellsHigh();
    for (Unit &u : _units) {
        if (!u.building || u.hp <= 0 || u.built < 1)
            continue;
        if (u.hp <= 0.8f * u.maxHp) {
            u.breached = true; // (falling to 80% opens it)
            continue;
        }
        if (!u.breached)
            continue;
        // Mended above 80%: sealed once no ground unit, of any side, holds
        // a node in its block (0x4f9da0: a box the block's size round its
        // middle, its reservation list, 0x4fba00); tried each tick till so.
        const int bx = int(std::floor(u.x / (kCell * kPerBlock)));
        const int by = int(std::floor(u.y / (kCell * kPerBlock)));
        bool occupied = false;
        for (int y = by * kPerBlock; y < (by + 1) * kPerBlock && y < h && !occupied; ++y)
            for (int x = bx * kPerBlock; x < (bx + 1) * kPerBlock && x < w && !occupied; ++x) {
                if (x < 0 || y < 0)
                    continue;
                const auto [a, b] = _heldBy.equal_range(y * w + x);
                for (auto it = a; it != b && !occupied; ++it)
                    if (const Unit *o = unit(it->second); o && o->hp > 0)
                        occupied = true;
            }
        if (!occupied)
            u.breached = false;
    }
}

bool World::buildingClosed(int cell, int slot) const {
    if (slot < 0 || cell < 0 || size_t(cell) >= _buildingCells.size())
        return false;
    const uint32_t c = _buildingCells[size_t(cell)];
    if ((c & 0xffff) == 0)
        return false;
    const BuildingMark &b = _buildingMarks[(c & 0xffff) - 1];
    if (b.slot != slot && !b.breached)
        return true; // (its tiles whole)
    return (c >> 16 & 1) && !(c >> 17 & 1);
}

std::vector<std::pair<float, float>> World::findPath(float x0, float y0, float x1, float y1, int layer, int slot,
                                                     int avoiding, const std::vector<int32_t> *shut, bool nodes) const {
    const int w = cellsWide();
    const int h = cellsHigh();
    if (w <= 0 || h <= 0)
        return {};
    if (slot >= 0 || avoiding)
        refreshBuildingCells();
    // (Closed to the slot by a building: not entered but from another so
    // closed, so a unit inside one gets out; nor the building the goal is
    // in, which the route has to reach.)
    uint32_t goalMark = 0;
    if (slot >= 0 && !_buildingCells.empty()) {
        const int gc = std::clamp(cellOf(y1), 0, h - 1) * w + std::clamp(cellOf(x1), 0, w - 1);
        if (size_t(gc) < _buildingCells.size())
            goalMark = _buildingCells[size_t(gc)] & 0xffff;
    }
    auto closed = [&](int c) {
        return slot >= 0 && buildingClosed(c, slot) && !(goalMark && (_buildingCells[size_t(c)] & 0xffff) == goalMark);
    };
    // The move's shut crossings (the coarse planner's mode 6 step,
    // 0x4fe2f0): from one tile's layer into another's, one way only;
    // pairs in the list (World::areaOf).
    auto crossingShut = [&](int from, int to) {
        if (!shut || shut->empty())
            return false;
        const int a = areaOf(from);
        const int b = areaOf(to);
        if (a == b)
            return false;
        for (size_t k = 0; k + 1 < shut->size(); k += 2)
            if ((*shut)[k] == a && (*shut)[k + 1] == b)
                return true;
        return false;
    };
    // Going round others (STNW.exe's planner mode 5: its node hook,
    // 0x4ff280, tests each node it would enter, the goal too, against the
    // others' reservation boxes, touching counting, 0x4fa0f0): every node
    // within one of a node another holds is shut, with no way out; the
    // start isn't tested.
    auto clampC = [](int v, int n) { return std::clamp(v, 0, n - 1); };
    const int sx = clampC(cellOf(x0), w);
    const int sy = clampC(cellOf(y0), h);
    int gx = clampC(cellOf(x1), w);
    int gy = clampC(cellOf(y1), h);
    if (avoiding && reservedNear(gy * w + gx, avoiding, layer))
        return {}; // (its goal beside another's node: no way round, 0x5f5710 follows)
    bool moved = false;
    if (!passable(gx, gy) || (closed(gy * w + gx) && !closed(sy * w + sx))) {
        // The nearest open node, ring by ring.
        bool found = false;
        for (int r = 1; r < std::max(w, h) && !found; ++r)
            for (int dy = -r; dy <= r && !found; ++dy)
                for (int dx = -r; dx <= r && !found; ++dx)
                    if (std::max(std::abs(dx), std::abs(dy)) == r && passable(gx + dx, gy + dy) &&
                        !closed((gy + dy) * w + gx + dx))
                        gx += dx, gy += dy, found = true;
        if (!found)
            return {};
        moved = true;
    }
    const auto cellIndex = [w](int x, int y) { return y * w + x; };
    auto guess = [&](int state) {
        const int c = state / kLayers;
        const float dx = float(std::abs(c % w - gx));
        const float dy = float(std::abs(c / w - gy));
        // (Over the octile distance by kGreed: the search heads for the
        // goal and spreads round obstacles only as it must, its path a
        // little longer than the shortest at worst.)
        return (std::max(dx, dy) + 0.4142f * std::min(dx, dy)) * kGreed;
    };
    int goalCell = cellIndex(gx, gy);
    const int startCell = cellIndex(sx, sy);
    // The start's states: each layer open there (layer 0 if none is, as a
    // unit standing where it shouldn't).
    std::vector<int> starts;
    const int startOpen = layersAt(sx, sy);
    if (layer >= 0 && layer < kLayers && (startOpen >> layer & 1))
        starts.push_back(startCell * kLayers + layer); // (its own, where it's known and open)
    else
        for (int l = 0; l < kLayers; ++l)
            if (startOpen >> l & 1)
                starts.push_back(startCell * kLayers + l);
    if (starts.empty())
        starts.push_back(startCell * kLayers);
    const size_t states = size_t(w) * size_t(h) * kLayers;
    if (_searchCost.size() != states) {
        _searchCost.assign(states, 0);
        _searchFrom.assign(states, -1);
        _searchStamp.assign(states, 0);
        _searchClosed.assign(states, 0);
        _search = 0;
    }
    if (++_search == 0) { // (wrapped: start the stamps again)
        std::fill(_searchStamp.begin(), _searchStamp.end(), 0);
        std::fill(_searchClosed.begin(), _searchClosed.end(), 0);
        _search = 1;
    }
    auto costOf = [&](int i) { return _searchStamp[size_t(i)] == _search ? _searchCost[size_t(i)] : 1e30f; };
    auto setCost = [&](int i, float c, int from) {
        _searchStamp[size_t(i)] = _search, _searchCost[size_t(i)] = c, _searchFrom[size_t(i)] = from;
    };
    int regionOfStart = -1;
    if (!_regions.empty())
        for (int s : starts)
            if (_regions[size_t(s)] >= 0)
                regionOfStart = _regions[size_t(s)];
    if (regionOfStart >= 0 && starts.size() == 1) {
        bool goalIn = false;
        for (int l = 0; l < kLayers && !goalIn; ++l)
            goalIn = _regions[size_t(goalCell * kLayers + l)] == regionOfStart;
        if (!goalIn) {
            // A goal out of the start's region: the region's nearest state
            // to it, which a search over all the region would stop at, is
            // where to go instead (nowhere, if that's the start).
            const uint64_t key = uint64_t(uint32_t(regionOfStart)) << 32 | uint32_t(goalCell);
            auto known = _regionNearest.find(key);
            if (known == _regionNearest.end()) {
                float best = 1e30f;
                int nearest = -1;
                for (const int i : _regionStates[size_t(regionOfStart)])
                    if (guess(i) < best || (guess(i) == best && i < nearest))
                        best = guess(i), nearest = i;
                known = _regionNearest.emplace(key, nearest).first;
            }
            const int nearest = known->second;
            if (nearest < 0 || nearest == starts[0])
                return {};
            gx = nearest / kLayers % w, gy = nearest / kLayers / w, goalCell = nearest / kLayers;
            moved = true;
        }
    }
    // Guided by the tiles' coarse map where a start can reach the goal on
    // it: the estimate is the more of the straight way and three quarters
    // of the coarse cost left past this tile, and a state whose patch can't reach
    // the goal isn't tried (nor can it on the nodes).
    const std::vector<float> *field = &tileField(goalCell);
    auto fieldAt = [&](int s) {
        const int p = patchOf(s);
        return p < 0 ? 1e30f : (*field)[size_t(p)];
    };
    bool guided = false;
    for (int s : starts)
        guided = guided || fieldAt(s) < 1e30f;
    // Out of reach on the coarse map (so on the nodes): where a search
    // from the start's patch got nearest before, go there instead (every
    // state of a patch reaches what the others do).
    const int startPatch = starts.size() == 1 ? patchOf(starts[0]) : -1;
    const uint64_t floodKey = uint64_t(uint32_t(startPatch)) << 32 | uint32_t(goalCell);
    if (!guided && startPatch >= 0) {
        if (auto known = _floodNearest.find(floodKey); known != _floodNearest.end()) {
            const int nearest = known->second;
            if (nearest < 0 || nearest / kLayers == startCell)
                return {};
            gx = nearest / kLayers % w, gy = nearest / kLayers / w, goalCell = nearest / kLayers;
            moved = true;
            field = &tileField(goalCell);
            for (int s : starts)
                guided = guided || fieldAt(s) < 1e30f;
        }
    }
    // (Out of reach on the terrain alone: the terrain's search finds and
    // remembers where it gets nearest, and the way there is planned as
    // above, round the buildings, the same whether that was remembered
    // already or not: a loaded savestate, which doesn't keep it, plans as
    // the run it was saved from.)
    if (!guided && (slot >= 0 || avoiding)) {
        if (startPatch >= 0 && !_floodNearest.count(floodKey)) {
            const auto terrain = findPath(x0, y0, x1, y1, layer, -1, 0, nullptr, nodes);
            if (_floodNearest.count(floodKey))
                return findPath(x0, y0, x1, y1, layer, slot, avoiding, shut, nodes);
            return terrain;
        }
        return findPath(x0, y0, x1, y1, layer, -1, 0, nullptr, nodes);
    }
    auto estimate = [&](int s) {
        if (!guided)
            return guess(s);
        return std::max(guess(s), (fieldAt(s) - kCellsPerTile) * 0.75f * kGreed);
    };
    using Open = std::pair<float, int>; // estimate, state
    std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
    int reached = startCell == goalCell ? starts[0] : -1;
    std::vector<int> seen; // every state the search reached, for a region
    for (int s : starts) {
        setCost(s, 0, -1);
        open.push({estimate(s), s});
    }
    while (!open.empty() && reached < 0) {
        // (A way round other units is looked for nearby only: past that,
        // there's none, 0x5f5610's planner being the fine legs'.)
        if (avoiding && seen.size() > 20000)
            return {};
        const auto [est, i] = open.top();
        open.pop();
        if (_searchClosed[size_t(i)] == _search)
            continue; // expanded already (a state isn't opened again)
        _searchClosed[size_t(i)] = _search;
        seen.push_back(i);
        const uint32_t m = stepsAt(i);
        const int cell = i / kLayers;
        const float here = costOf(i);
        // (Off a tile's rim a step costs only its length, but for a layer
        // change.)
        const int col = cell % w % kCellsPerTile;
        const int row = cell / w % kCellsPerTile;
        const bool rim = col == 0 || row == 0 || col == kCellsPerTile - 1 || row == kCellsPerTile - 1;
        for (int k = 0; k < 8; ++k) {
            if (!(m >> k & 1))
                continue;
            const auto [dx, dy] = kStepWays[size_t(k)];
            const int j = (cell + dy * w + dx) * kLayers + int(m >> (8 + 2 * k) & 3);
            const float c = here + (rim || j % kLayers != i % kLayers ? stepCost(i, m, dx, dy, j)
                                    : dx != 0 && dy != 0              ? 1.4142f
                                                                      : 1.0f);
            if (_searchClosed[size_t(j)] == _search || c >= costOf(j) || (guided && fieldAt(j) >= 1e30f) ||
                (closed(j / kLayers) && !closed(cell)) || crossingShut(i, j) ||
                (avoiding && reservedNear(j / kLayers, avoiding, j % kLayers)))
                continue;
            setCost(j, c, i);
            if (j / kLayers == goalCell) {
                reached = j;
                break;
            }
            open.push({c + estimate(j), j});
        }
    }
    // (A guided search that didn't reach the goal - the patches joined but
    // their nodes not - has tried only part of what the start reaches: no
    // region from it; the nearest it got is as near as it goes.)
    if (reached < 0 && !guided && passable(sx, sy) && regionOfStart < 0 && slot < 0 && !avoiding) {
        // All the start reaches searched: a region, if each step in it goes
        // both ways (then a search from any state of it reaches just it).
        bool both = true;
        for (size_t n = 0; n < seen.size() && both; ++n) {
            const int i = seen[n];
            const uint32_t m = stepsAt(i);
            for (int k = 0; k < 8 && both; ++k)
                if (m >> k & 1) {
                    const auto [dx, dy] = kStepWays[size_t(k)];
                    both = stepFrom(stepFrom(i, dx, dy), -dx, -dy) == i;
                }
        }
        if (both) {
            if (_regions.empty())
                _regions.assign(states, -1);
            for (const int i : seen)
                _regions[size_t(i)] = int(_regionStates.size());
            _regionStates.push_back(seen);
        }
    }
    if (reached < 0) {
        // Out of reach (in a pit, say): as near as it can get instead (of
        // the nearest, the first state by number: the same whatever order
        // the search went in).
        float best = 1e30f;
        for (const int i : seen)
            if (guess(i) < best || (guess(i) == best && i < reached))
                best = guess(i), reached = i;
        if (!guided && startPatch >= 0 && slot < 0 && !avoiding)
            _floodNearest[floodKey] = reached;
        if (reached < 0 || reached / kLayers == startCell)
            return {};
        // (The way there as a search knowing where it's going finds it,
        // as it does once the nearest is known.)
        if (!guided && startPatch >= 0) {
            const int c = reached / kLayers;
            return findPath(x0, y0, (float(c % w) + 0.5f) * kCell, (float(c / w) + 0.5f) * kCell, layer, slot, avoiding,
                            nullptr, nodes);
        }
        gx = reached / kLayers % w, gy = reached / kLayers / w;
        moved = true;
    }
    std::vector<std::pair<float, float>> path;
    std::vector<int> pathStates;
    for (int i = reached; i >= 0 && _searchFrom[size_t(i)] >= 0; i = _searchFrom[size_t(i)]) {
        path.push_back({(float(i / kLayers % w) + 0.5f) * kCell, (float(i / kLayers / w) + 0.5f) * kCell});
        pathStates.push_back(i);
    }
    int first = reached;
    while (first >= 0 && _searchFrom[size_t(first)] >= 0)
        first = _searchFrom[size_t(first)];
    std::reverse(path.begin(), path.end());
    std::reverse(pathStates.begin(), pathStates.end());
    // End on the point itself where it was open, not its node's middle.
    if (!moved && !path.empty())
        path.back() = {x1, y1};
    else if (!moved) {
        path.push_back({x1, y1});
        pathStates.push_back(reached);
    }
    // A ground mover's path is the nodes themselves: it runs a B-spline
    // through them, a node a span (World::splineStep).
    if (nodes)
        return path;
    // Drop the waypoints a straight line could skip (stepping node by node
    // along it lands where the path does), so units don't zigzag.
    std::vector<std::pair<float, float>> out;
    // (Nor where the straight way costs more than the path's: across a
    // tile dearer to cross than the way round it.)
    auto clear = [&](std::pair<float, float> a, int sa, std::pair<float, float> b, int sb) {
        // (Every node the line crosses, as a unit driving it in small steps
        // enters them: half a node apart, a sample could skip the corner
        // node of a diagonal and the unit be held up there.)
        const float d = maths::hypot(b.first - a.first, b.second - a.second);
        const int n = std::max(1, int(d / (kCell / 16)));
        int st = sa;
        float cost = 0;
        for (int k = 1; k <= n; ++k) {
            const float t = float(k) / float(n);
            const int qx = cellOf(a.first + (b.first - a.first) * t);
            const int qy = cellOf(a.second + (b.second - a.second) * t);
            const int px = st / kLayers % w;
            const int py = st / kLayers / w;
            if (qx != px || qy != py) {
                if (std::abs(qx - px) > 1 || std::abs(qy - py) > 1)
                    return false;
                const int next = stepFrom(st, qx - px, qy - py);
                if (next < 0 || (closed(next / kLayers) && !closed(st / kLayers)) || crossingShut(st, next))
                    return false;
                // (Going round others, a shortcut keeps off their nodes as
                // the search did.)
                if (avoiding && reservedNear(next / kLayers, avoiding, next % kLayers))
                    return false;
                cost += stepCost(st, stepsAt(st), qx - px, qy - py, next);
                st = next;
            }
        }
        return st == sb && cost <= costOf(sb) - costOf(sa) + 0.5f;
    };
    std::pair<float, float> at{x0, y0};
    int atState = first;
    // (From off its node's middle, where even the first node isn't
    // straight on, by the middle first: else the way from where it stands
    // could cut a corner into a node by another's.)
    if (!path.empty() && !clear(at, atState, path[0], pathStates[0])) {
        const std::pair<float, float> middle{(float(sx) + 0.5f) * kCell, (float(sy) + 0.5f) * kCell};
        if (maths::hypot(middle.first - x0, middle.second - y0) > 1)
            out.push_back(middle);
        at = middle;
    }
    // (Straight to the end if it can; else looking no more than four tiles
    // ahead.)
    constexpr float kLookAhead = 4 * kTile;
    size_t k = 0;
    while (k < path.size()) {
        if (k + 1 < path.size() && clear(at, atState, path.back(), pathStates.back())) {
            out.push_back(path.back());
            break;
        }
        size_t far = k;
        while (far + 1 < path.size() &&
               maths::hypot(path[far + 1].first - at.first, path[far + 1].second - at.second) <= kLookAhead &&
               clear(at, atState, path[far + 1], pathStates[far + 1]))
            ++far;
        out.push_back(path[far]);
        at = path[far], atState = pathStates[far];
        k = far + 1;
    }
    return out;
}

std::pair<float, float> World::openSpot(float x, float y) const {
    const int cx = cellOf(x);
    const int cy = cellOf(y);
    // Its ways out (0 if a vehicle already stands within half a tile).
    auto ways = [&](int px, int py, bool own) {
        if (!passable(px, py))
            return 0;
        int n = 0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                n += (dx || dy) && canStep(px, py, dx, dy);
        if (!own)
            for (const Unit &u : _units)
                if (!u.building && std::max(std::fabs(u.x - (float(px) + 0.5f) * kCell),
                                            std::fabs(u.y - (float(py) + 0.5f) * kCell)) < kTile / 2)
                    return 0;
        return n;
    };
    if (ways(cx, cy, true) >= 4)
        return {x, y};
    for (int r = 1; r < 8 * kCellsPerTile; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx)
                if (std::max(std::abs(dx), std::abs(dy)) == r && ways(cx + dx, cy + dy, false) >= 4)
                    return {(float(cx + dx) + 0.5f) * kCell, (float(cy + dy) + 0.5f) * kCell};
    return {x, y};
}

int World::addUnit(char side, const UnitKind &kind, float x, float y, float heading) {
    Unit u;
    u.id = _nextId++;
    u.side = side;
    u.kind = kind;
    u.x = u.lastX = x, u.y = u.lastY = y, u.heading = u.lastHeading = heading;
    std::tie(u.cellX, u.cellY) = indexCell(x, y);
    u.cellEntry = ++_cellClock; // (appended to its cell's list, 0x5ce980)
    occupy({u.cellX, u.cellY});
    _units.push_back(std::move(u));
    const int id = _units.back().id;
    if (id >= 0) {
        if (size_t(id) >= _index.size())
            _index.resize(size_t(id) + 1, -1);
        _index[size_t(id)] = int(_units.size()) - 1;
    }
    return id;
}

void World::reindex() {
    _index.assign(size_t(std::max(_nextId, 0)), -1);
    for (size_t i = 0; i < _units.size(); ++i) {
        const int id = _units[i].id;
        if (id < 0)
            continue;
        if (size_t(id) >= _index.size())
            _index.resize(size_t(id) + 1, -1);
        if (_index[size_t(id)] < 0) // (the first, as a search would find)
            _index[size_t(id)] = int(i);
    }
}

Unit *World::unit(int id) {
    return const_cast<Unit *>(std::as_const(*this).unit(id));
}

const Unit *World::unit(int id) const {
    if (id >= 0 && size_t(id) < _index.size()) {
        const int i = _index[size_t(id)];
        if (i >= 0 && size_t(i) < _units.size() && _units[size_t(i)].id == id)
            return &_units[size_t(i)];
    }
    // (Not indexed: none, unless its id was changed from outside.)
    for (const Unit &u : _units)
        if (u.id == id)
            return &u;
    return nullptr;
}

void World::remove(int id) {
    if (Unit *u = unit(id))
        for (const int c : std::vector<int32_t>(u->holds))
            letGo(*u, c);
    _units.erase(std::remove_if(_units.begin(), _units.end(), [&](const Unit &u) { return u.id == id; }), _units.end());
    _held.erase(id);
    reindex();
    for (Unit &u : _units)
        if (u.target == id)
            u.target = 0, u.ordered = false, u.firing = false;
}

int World::stance(int from, int to) const {
    if (from == to)
        return 1;
    if (from < 0 || to < 0 || from > 6 || to > 6)
        return 2;
    const int s = _stances[size_t(from)][size_t(to)];
    return s ? s : 2;
}

void World::setStance(int from, int to, int stance) {
    if (from >= 0 && to >= 0 && from <= 6 && to <= 6)
        _stances[size_t(from)][size_t(to)] = stance;
}

bool World::keep(int id, HeldCall call) {
    const auto it = _held.find(id);
    if (it == _held.end())
        return false;
    if (call.kind != HeldCall::kProtect)
        it->second.clear();
    it->second.push_back(std::move(call));
    return true;
}

void World::holdOrders(int id, bool held) {
    if (held) {
        _held.try_emplace(id);
        return;
    }
    const auto it = _held.find(id);
    if (it == _held.end())
        return;
    const std::vector<HeldCall> calls = std::move(it->second);
    _held.erase(it);
    // (The pending plan started as the running one ends, 0x5cabd0.)
    for (const HeldCall &c : calls)
        switch (c.kind) {
        case HeldCall::kAttack:
            attack({id}, c.target);
            break;
        case HeldCall::kAssault:
            assault({id}, c.target);
            break;
        case HeldCall::kProtect:
            protect({id}, c.buildings);
            break;
        case HeldCall::kRally:
            rally(id, c.x, c.y);
            break;
        case HeldCall::kPath:
            setPath(id, c.path);
            break;
        case HeldCall::kCapture:
            if (_captureOrder)
                _captureOrder(id, c.target);
            break;
        case HeldCall::kMove:
            moveTo(id, c.x, c.y);
            if (c.order != UnitOrder::kNone)
                if (Unit *u = unit(id))
                    u->order = c.order;
            break;
        }
}

void World::holdCapture(int id, int target) {
    HeldCall c;
    c.kind = HeldCall::kCapture, c.target = target;
    keep(id, std::move(c));
}

void World::attack(const std::vector<int> &ids, int target) {
    std::vector<int> now;
    for (int id : ids) {
        HeldCall c;
        c.kind = HeldCall::kAttack, c.target = target;
        if (!keep(id, std::move(c)))
            now.push_back(id);
    }
    attackNow(now, target);
}

void World::attackNow(const std::vector<int> &ids, int target) {
    const Unit *t = unit(target);
    if (!t)
        return;
    for (int id : ids)
        if (Unit *u = unit(id); u && u->id != target && u->weapon.kind != WeaponKind::kNone) {
            u->target = target;
            u->ordered = true;
            u->order = UnitOrder::kNone;
            u->path.clear();
            // (Its approach planned with the order, on its first tick out
            // of reach, not after 5 still ticks: the watchdog's re-plan
            // count, 0x5fe010, is for a move that has stalled. Reluva had
            // held F1's Klingon tanks 6 ticks at their hunt's start.)
            u->approaching = false;
            u->standing = Unit::kPlanNow;
        }
}

void World::assault(const std::vector<int> &ids, int target) {
    std::vector<int> now;
    for (int id : ids) {
        HeldCall c;
        c.kind = HeldCall::kAssault, c.target = target;
        if (!keep(id, std::move(c)))
            now.push_back(id);
    }
    attackNow(now, target);
    for (int id : now)
        if (Unit *u = unit(id); u && u->target == target)
            u->order = UnitOrder::kAssault;
}

void World::protect(const std::vector<int> &ids, const std::vector<int> &buildings) {
    std::vector<int> now;
    for (int id : ids) {
        HeldCall c;
        c.kind = HeldCall::kProtect, c.buildings = buildings;
        if (!keep(id, std::move(c)))
            now.push_back(id);
    }
    protectNow(now, buildings);
}

void World::protectNow(const std::vector<int> &ids, const std::vector<int> &buildings) {
    for (int id : ids)
        if (Unit *u = unit(id); u && !u->building) {
            u->order = buildings.empty() ? UnitOrder::kProtect : UnitOrder::kProtectArea;
            u->protects = buildings;
            u->chasing = 0;
            // The spot: where it's going (protecting a location), or where
            // it stands (protecting an area).
            const auto [hx, hy] = u->path.empty() || !buildings.empty() ? std::pair{u->x, u->y} : u->path.back();
            u->holdX = hx, u->holdY = hy;
        }
}

// A parking group's member sent to its place that has stopped short of it
// (held up and given up, or knocked off its way) is sent there again,
// unless within 4096 of it (0x5e7240, as its order ends). Only one still
// on that errand: an order since takes it off it. Once a second each.
void World::backToPlaces() {
    for (const Laager &l : _laagers)
        for (int i = 0; i < 16; ++i) {
            const int id = l.place[size_t(i)];
            if (id <= 0 || (_tick + id) % 20 != 0)
                continue;
            Unit *u = unit(id);
            if (!u || u->hp <= 0 || u->order != UnitOrder::kRally || u->moving() || u->target)
                continue;
            const auto [px, py] = l.spot(i);
            if (maths::hypot(u->x - px, u->y - py) > 4096 && !ordersHeld(id))
                setPathNow(id, findPath(*u, px, py));
        }
}

void World::rally(int id, float x, float y) {
    HeldCall c;
    c.kind = HeldCall::kRally, c.x = x, c.y = y;
    if (keep(id, std::move(c)))
        return;
    moveNow(id, x, y);
    if (Unit *u = unit(id))
        u->order = UnitOrder::kRally;
}

void World::setPath(int id, std::vector<std::pair<float, float>> path) {
    HeldCall c;
    c.kind = HeldCall::kPath, c.path = path;
    if (keep(id, std::move(c)))
        return;
    setPathNow(id, std::move(path));
}

void World::setPathNow(int id, std::vector<std::pair<float, float>> path) {
    Unit *u = unit(id);
    if (!u)
        return;
    if (!path.empty() && !u->lifted) {
        u->lifted = true;
        u->lift = -1; // (its height worked out again)
    }
    takePath(*u, std::move(path));
    // (A new move: no crossings found shut yet. The list is the follower's,
    // +0xc8, made empty with it, 0x5f52c8: one per move, whoever sends it.
    // Reluva's: but a move sent again to the goal of the last keeps those
    // the last found. A unit carried by its brake (which tests nothing) onto
    // a node beside another's, its next node refused, stands on its curve
    // (its first node offered again, +0x70) and its attack approach plans
    // again each 6 still ticks (0x5fe010), as the game's would; with the
    // list cleared each time it never gets round (J3's Taubat tank, 900 s).)
    const int goal = u->path.empty() ? -1 : nodeAt(u->path.back().first, u->path.back().second);
    if (!u->routed() || goal != u->shutFor)
        u->shut.clear();
    u->shutFor = goal;
    u->approaching = false;
    if (!u->path.empty()) {
        WorldEvent e;
        e.kind = WorldEvent::kMoved;
        e.from = u->id, e.fromSlot = u->slot;
        e.x0 = u->x, e.y0 = u->y;
        e.what = *u;
        _events.push_back(std::move(e));
    }
}

// A move's path: the node planner's for every mover, fliers too (STNW.exe
// gives the planner, 0x4f6950, only the order's kind, never the unit's
// class: a bird of prey routes as a tank does, at its own height); a flier
// with no path there goes straight.
std::vector<std::pair<float, float>> World::pathFor(const Unit &u, float x, float y) const {
    std::vector<std::pair<float, float>> path = findPath(u, x, y);
    if (u.flies && path.empty())
        path = {{x, y}};
    return path;
}

void World::moveTo(int id, float x, float y) {
    HeldCall c;
    c.kind = HeldCall::kMove, c.x = x, c.y = y;
    if (keep(id, std::move(c)))
        return;
    moveNow(id, x, y);
}

void World::moveNow(int id, float x, float y) {
    if (Unit *u = unit(id); u && !u->building) {
        setPathNow(id, pathFor(*u, x, y));
        u->ordered = false;
        u->target = 0;
        u->firing = false;
        if (u->order == UnitOrder::kRally) // (sent elsewhere: off to its parking place no more)
            u->order = UnitOrder::kNone;
    }
}

void World::placeNear(int id, float x, float y) {
    Unit *u = unit(id);
    if (!u || u->building)
        return;
    // (A non-ground mover is put at the point itself, 0x5fa990: no free
    // spot looked for, no snap to the ground.)
    if (u->flies) {
        u->x = x, u->y = y;
        u->vx = u->vy = 0;
        setPathNow(id, {});
        return;
    }
    const int w = cellsWide();
    const int h = cellsHigh();
    refreshBuildingCells();
    // A spot is free if its node is open, holds no building, and no unit
    // (itself too: its own nodes are let go only after) holds one beside it
    // (0x4fa520).
    auto freeAt = [&](float px, float py) {
        const int cx = cellOf(px);
        const int cy = cellOf(py);
        if (w <= 0 || cx < 0 || cy < 0 || cx >= w || cy >= h || !passable(cx, cy))
            return false;
        const int cell = cy * w + cx;
        return !reservedNear(cell, 0, -1) &&
               !(size_t(cell) < _buildingCells.size() && (_buildingCells[size_t(cell)] & 0xffff));
    };
    // The point itself if free, else the first free one round it: 37
    // tries 10 degrees apart (1820 of 65536) at 2000 out, then 1.25 times
    // further each ring while within 50000 (0x4f6430); none, the point.
    float px = x;
    float py = y;
    if (!freeAt(x, y)) {
        const float step = 1820.0f / 65536.0f * 2 * 3.14159265f;
        bool found = false;
        for (float r = 2000; r <= 50000 && !found; r *= 1.25f)
            for (int k = 0; k < 37 && !found; ++k) {
                const float cx = x + r * maths::cos(step * float(k));
                const float cy = y + r * maths::sin(step * float(k));
                if (freeAt(cx, cy))
                    px = cx, py = cy, found = true;
            }
    }
    // Its nodes let go, put there (the point itself, not the node's
    // middle) and its node there taken at once (0x5f8cb0, 0x5f8bd0).
    for (const int c : std::vector<int32_t>(u->holds))
        letGo(*u, c);
    u->path.clear();
    u->spline = false;
    u->brake = 0;
    u->x = u->lastX = px, u->y = u->lastY = py;
    u->waited = 0, u->replanned = 0, u->shut.clear();
    u->layer = -1;
    if (w > 0 && cellOf(px) >= 0 && cellOf(py) >= 0 && cellOf(px) < w && cellOf(py) < h) {
        u->reserving = true;
        hold(*u, cellOf(py) * w + cellOf(px));
    }
}

void World::select(const std::vector<int> &ids) {
    for (Unit &u : _units)
        u.selected = std::find(ids.begin(), ids.end(), u.id) != ids.end();
}

void World::clearSelection() {
    for (Unit &u : _units)
        u.selected = false;
}

std::vector<int> World::selection() const {
    std::vector<int> out;
    for (const Unit &u : _units)
        if (u.selected)
            out.push_back(u.id);
    return out;
}

void World::moveSelected(float x, float y, UnitOrder order) {
    std::vector<Unit *> sel;
    for (Unit &u : _units)
        if (u.selected)
            sel.push_back(&u);
    // Spots on a small grid round the point, nearest first.
    const int n = int(sel.size());
    const int cols = std::max(1, int(std::ceil(std::sqrt(float(n)))));
    for (int i = 0; i < n; ++i) {
        const float ox = (float(i % cols) - float(cols - 1) / 2) * kSpread;
        const float oy = (float(i / cols) - float((n - 1) / cols) / 2) * kSpread;
        HeldCall c;
        c.kind = HeldCall::kMove, c.x = x + ox, c.y = y + oy, c.order = order;
        if (keep(sel[size_t(i)]->id, std::move(c)))
            continue;
        moveNow(sel[size_t(i)]->id, x + ox, y + oy);
        sel[size_t(i)]->order = order;
    }
}

void World::setGroup(int n) {
    if (n < 1 || n > 9)
        return;
    _groups[size_t(n)] = selection();
}

void World::setGroup(int n, std::vector<int> ids) {
    if (n < 1 || n > 9)
        return;
    _groups[size_t(n)] = std::move(ids);
}

bool World::selectGroup(int n) {
    if (n < 1 || n > 9)
        return false;
    auto &g = _groups[size_t(n)];
    g.erase(std::remove_if(g.begin(), g.end(), [&](int id) { return unit(id) == nullptr; }), g.end());
    if (g.empty())
        return false;
    select(g);
    return true;
}

bool World::groupCentre(int n, float &x, float &y) const {
    float sx = 0;
    float sy = 0;
    int count = 0;
    for (const Unit &u : _units) {
        const bool in =
            n == 0
                ? u.selected
                : (n >= 1 && n <= 9 &&
                   std::find(_groups[size_t(n)].begin(), _groups[size_t(n)].end(), u.id) != _groups[size_t(n)].end());
        if (in)
            sx += u.x, sy += u.y, ++count;
    }
    if (count == 0)
        return false;
    x = sx / float(count), y = sy / float(count);
    return true;
}

bool World::advance(double seconds) {
    // Whole ticks only, each a combat tick and then a tick's movement, so
    // shots lead a target by one tick's motion and time cut finer or
    // coarser plays the same (docs/engines/newworlds/systems/game-tick.md#the-simulation-clock).
    bool any = false;
    _tickClock += seconds * 20;
    while (_tickClock >= 1 - 1e-9) {
        _tickClock -= 1;
        combatTick();
        breachTick();
        backToPlaces();
        any = true;
    }
    return any;
}

void World::moveOne(Unit &u) {
    // (A tick of its movement: its move task, 0x5f5060 -> the mover.)
    const bool wasMoving = !u.path.empty();
    // Settling (0x5f6880): brought to rest where its settling began over
    // its ticks, each axis on a cubic from its way then to nothing (the
    // mover's timed move, 0x5f94c0): it runs on a little and comes back.
    if (!u.path.empty())
        u.settle = 0; // (a new order ends it)
    else if (u.settle > 0 && u.settleTotal > 0) {
        const float n = float(u.settleTotal);
        const float t = float(u.settleTotal - u.settle + 1) / n;
        const float k = n * (t - 2 * t * t + t * t * t);
        u.x = u.settleX + u.settleVx * k, u.y = u.settleY + u.settleVy * k;
        --u.settle;
        return;
    }
    World &world = *this;
    struct Settled {
        World &w;
        Unit &u;
        bool was;
        float x0;
        float y0;
        ~Settled() {
            // (A player's move or attack en route over: it settles, fire
            // held, for 32 + 32 (1 - up.z) ticks, up the ground's normal
            // under it: 32 on level ground.)
            if (was && u.path.empty() && !u.ai && (u.order == UnitOrder::kMove || u.order == UnitOrder::kEnRoute)) {
                constexpr float kD = 256;
                const float gx = (w.groundAt(u.x + kD, u.y) - w.groundAt(u.x - kD, u.y)) / (2 * kD);
                const float gy = (w.groundAt(u.x, u.y + kD) - w.groundAt(u.x, u.y - kD)) / (2 * kD);
                const float upZ = 1 / std::sqrt(1 + gx * gx + gy * gy);
                u.settleTotal = u.settle = int(32 + 32 * (1 - upZ));
                u.settleX = u.x, u.settleY = u.y, u.settleVx = u.x - x0, u.settleVy = u.y - y0;
            }
        }
    } settled{world, u, wasMoving, u.x, u.y};
    do {
        const bool ground = !u.flies && u.kind.speed > 0 && cellsWide() > 0;
        // (Sent on again while it finishes the span it was on: the new
        // plan starts at that span's end, its follower keeping the curve
        // there, 0x5f58e0 with vt+0x7c, the new way planned from the point
        // it heads for: here at once, takePath having put that point first.
        // Running out or braking: the game's stop task runs on to its end
        // before the new plan starts (0x5f6da0); here it sets off afresh
        // from where it is, the run-out's nodes let go as the run-out's end
        // would have (Reluva's).)
        if (u.brake == 3 && ground && !u.path.empty())
            u.brake = 0;
        else if (u.brake && (!ground || !u.path.empty())) {
            u.brake = 0;
            splineStop(u);
        }
        // (Its move dropped by others - stopped to fire, its approach over,
        // an order's stop: it brakes as the mover's stop does, firing as it
        // may meanwhile, the stop task running beside the fire task,
        // 0x5fe62c -> 0x5f4db0.)
        if (ground && u.spline && u.path.empty() && !u.brake)
            splineBrake(u);
        if (u.brake) {
            const float fromX = u.x;
            const float fromY = u.y;
            brakeStep(u);
            if (u.x != fromX || u.y != fromY)
                followLayer(u, fromX, fromY);
            continue;
        }
        if ((u.firing && !firesOnTheMove(u)) || u.building)
            continue;
        if (ground) {
            if (u.path.empty())
                continue;
            const float fromX = u.x;
            const float fromY = u.y;
            splineStep(u);
            if (u.x != fromX || u.y != fromY)
                followLayer(u, fromX, fromY);
            continue;
        }
        // A flier (or a mover with no nodes under it): straight on from
        // waypoint to waypoint at its speed. Its nose turned after the step
        // towards the way it went (the mover's facing, 0x5f9de0, after the
        // step in every moving task, 0x5f6ef0 / 0x5f7200: a flier's its
        // non-ground case, 0x5fa0f6, the full way's, eased by 0x514eb0 at
        // 128 and 1 as a ground unit's): not snapped to its leg.
        float left = u.kind.speed / 20;
        const float fromX = u.x;
        const float fromY = u.y;
        while (left > 0 && !u.path.empty()) {
            const auto [tx, ty] = u.path.front();
            const float dx = tx - u.x;
            const float dy = ty - u.y;
            const float d = maths::hypot(dx, dy);
            const float go = std::min(left, d);
            u.x = d <= go ? tx : u.x + dx / d * go, u.y = d <= go ? ty : u.y + dy / d * go;
            left -= go;
            if (d <= go)
                u.path.erase(u.path.begin());
        }
        faceWay(u, u.x - fromX, u.y - fromY);
        if (!u.flies && (u.x != fromX || u.y != fromY))
            followLayer(u, fromX, fromY);
    } while (false);
}

int World::nodeAt(float x, float y) const {
    return std::clamp(cellOf(y), 0, cellsHigh() - 1) * cellsWide() + std::clamp(cellOf(x), 0, cellsWide() - 1);
}

void World::takePath(Unit &u, std::vector<std::pair<float, float>> path) {
    // (Driving on its curve, a ground unit's new route starts at the point
    // its curve heads for, which it keeps: its curve's four points run on
    // into the new nodes, 0x5f58e0 taking the mover's points, 0x5f9d80. Its
    // move dropped already (this tick, or finishing its span, brake 3), the
    // same: a stopped plan ends at its span's end, 0x5f7350 -> 0x5f7200, and
    // the new one's follower keeps the curve there. No route: its move
    // dropped, it stops.)
    // (The route routePath planned for it, if this is its path: the start's
    // state first, then path's.)
    Planned plan;
    if (_planned.id == u.id && !path.empty() && _planned.path == path)
        plan = std::move(_planned);
    _planned = {};
    if (!u.flies && u.spline && !path.empty()) {
        path.insert(path.begin(), aheadOf(u));
    } else if (!plan.states.empty()) {
        plan.states.erase(plan.states.begin()); // (the first leg's first node its path's first)
        --plan.legLeft;
    }
    u.path = std::move(path);
    u.pathStates = std::move(plan.states);
    u.legLeft = std::max(0, plan.legLeft);
    u.legGoal = plan.legGoal;
    if (u.pathStates.size() != u.path.size())
        u.pathStates.clear();
}

void World::splineStop(Unit &u) {
    // (Reluva's: a brake cut short by a new move, the unit setting off
    // afresh where it is: every node it holds let go, the one it's on
    // taken. The game's stop task runs on to its end first, 0x5f6da0.)
    curveOver(u);
    for (const int c : std::vector<int32_t>(u.holds))
        letGo(u, c);
    if (const int here = nodeAt(u.x, u.y); u.reserving && !reservedNear(here, u.id, u.layer))
        hold(u, here);
}

void World::curveOver(Unit &u) {
    u.spline = false;
    u.tail = 0;
    u.waited = 0, u.blockedBy = 0, u.replanned = 0; // (no longer held up)
    u.ctrlNodes.fill(-1);
}

void World::splineBrake(Unit &u) {
    // Its way a tick where it is on its curve (the mover's +0x8c, 0x5f9690's
    // second output: the curve's slope at s, x the pace).
    const double pace = double(u.kind.speed / kPaceSpeed);
    const auto [wx, wy] = wayOf(u);
    const float speed = maths::hypot(wx, wy);
    // (The mover's +0x120: its last step's s at 1 - pace or on, the next
    // span not begun.)
    const bool spanEnd = double(u.spanTicks + 1) * pace >= double(u.spans) + 1;
    // At rest (within 0.0001, 0x4ed7b0): it stops where it is; at a span's
    // end its five points' nodes let go and the one it's on taken
    // (0x5f9c46 .. 0x5f9d65), else nothing (its nodes held as they are).
    if (speed <= 1e-4f) {
        const std::array<int32_t, 5> points = u.ctrlNodes;
        curveOver(u);
        if (spanEnd) {
            for (const int c : points)
                releaseAt(c, u.layer);
            if (const int here = nodeAt(u.x, u.y); !reservedNear(here, u.id, u.layer))
                hold(u, here);
        }
        return;
    }
    // Moving, mid-span: the stop asked (the plan's stop flag, +0x10, which
    // a new plan for it sets on the running one: 0x5caf60, or the attack
    // order's watchdog, 0x5fe0da) doesn't end the span it's on: the span
    // task runs on to its end (0x5f7350 passes the flag down; 0x5f7200
    // ends only once its step's s >= 1 - pace), the follower then ends
    // with no next span (0x5f6310 -> 0x5f60a0 with the flag), and the
    // stopping plan's stop task finds it at a span's end the tick after
    // (+0x120 still set): it runs out. So it drives its span to its end
    // first (brake 3), holding what it holds, then comes back here.
    if (!spanEnd) {
        u.brake = 3;
        return;
    }
    u.spline = false;
    u.tail = 0;
    u.waited = 0, u.blockedBy = 0, u.replanned = 0; // (no longer held up)
    u.brakeTick = 0;
    // At a span's end: its curve runs out from the next point on, the
    // window [P1, P2, P3, P3], the first point's node let go (whoever's box
    // that is) and the last's taken again (0x5f9a8c .. 0x5f9b74), from this
    // tick.
    // (The stop's other case, the mover's timed move from where it is to
    // 20 ticks of its way on, 0x5f9b87 -> 0x5f9790, is for a stop asked
    // with no span just ended, which a follower's move never meets: brake
    // 1, brakeStep, kept for it.)
    releaseAt(u.ctrlNodes[0], u.layer);
    for (size_t k = 0; k + 2 < u.ctrl.size(); ++k)
        u.ctrl[k] = u.ctrl[k + 2];
    u.ctrl[6] = u.ctrl[4], u.ctrl[7] = u.ctrl[5];
    u.ctrlNodes[0] = u.ctrlNodes[1], u.ctrlNodes[1] = u.ctrlNodes[2], u.ctrlNodes[2] = u.ctrlNodes[3];
    const int c = nodeAt(u.ctrl[6], u.ctrl[7]);
    u.ctrlNodes[3] = c;
    if (!reservedNear(c, u.id, u.layer))
        hold(u, c);
    u.spanTicks = 0;
    u.brake = 2;
}

void World::brakeStep(Unit &u) {
    if (u.brake == 3) {
        // Its span driven to its end (its move dropped mid-span: the span
        // task runs on, 0x5f7200, nothing taken or let go), then stopped
        // there (splineBrake, the tick after: it runs out).
        const double pace = double(u.kind.speed / kPaceSpeed);
        ++u.spanTicks;
        const float t = float(double(u.spanTicks) * pace - double(u.spans));
        float way[2];
        for (int k = 0; k < 2; ++k) {
            const float p0 = u.ctrl[size_t(k)];
            const float p1 = u.ctrl[size_t(2 + k)];
            const float p2 = u.ctrl[size_t(4 + k)];
            const float p3 = u.ctrl[size_t(6 + k)];
            const float a = -p0 + 3 * p1 - 3 * p2 + p3;
            const float b = 3 * p0 - 6 * p1 + 3 * p2;
            const float c = 3 * p2 - 3 * p0;
            (k == 0 ? u.x : u.y) = ((a * t + b) * t + c) * t / 6 + (p0 + 4 * p1 + p2) / 6;
            way[k] = (3 * a * t + 2 * b) * t + c;
        }
        faceWay(u, way[0] / 6 * float(pace), way[1] / 6 * float(pace));
        if (double(u.spanTicks + 1) * pace >= double(u.spans) + 1)
            u.brake = 0; // (at its end: splineBrake next tick)
        return;
    }
    if (u.brake == 2) {
        // Its curve run out (0x5f9040's +0x139 case): a span of the window
        // each 1/pace ticks (s from 0 this window's first tick, over once s
        // >= 1 - pace, 0x5fa2f0); a span over, its first point's node let
        // go, then the window [P2, P3, P3, P3] from the next tick, P3's node
        // taken again; that over too, it's set on P3 at rest (0x5f91e1),
        // the nodes of the window's second and third points and of the point
        // it headed for let go (0x5f923f .. 0x5f9285: P3's twice, the
        // boxes its run-out took there; one left, where it stands).
        const float pace = u.kind.speed / kPaceSpeed;
        const float s = float(u.spanTicks) * pace;
        float way[2];
        for (int k = 0; k < 2; ++k) {
            const float p0 = u.ctrl[size_t(k)];
            const float p1 = u.ctrl[size_t(2 + k)];
            const float p2 = u.ctrl[size_t(4 + k)];
            const float p3 = u.ctrl[size_t(6 + k)];
            const float a = -p0 + 3 * p1 - 3 * p2 + p3;
            const float b = 3 * p0 - 6 * p1 + 3 * p2;
            const float c = 3 * p2 - 3 * p0;
            (k == 0 ? u.x : u.y) = ((a * s + b) * s + c) * s / 6 + (p0 + 4 * p1 + p2) / 6;
            way[k] = (3 * a * s + 2 * b) * s + c;
        }
        ++u.spanTicks;
        if (s >= 1 - pace) {
            ++u.brakeTick;
            releaseAt(u.ctrlNodes[0], u.layer); // (0x5f9112)
            if (u.brakeTick >= 2) {
                u.x = u.ctrl[6], u.y = u.ctrl[7];
                u.brake = 0;
                const std::array<int32_t, 3> rest{u.ctrlNodes[1], u.ctrlNodes[2], u.ctrlNodes[4]};
                curveOver(u);
                for (const int c : rest)
                    releaseAt(c, u.layer);
                return;
            }
            for (size_t k = 0; k + 2 < u.ctrl.size(); ++k)
                u.ctrl[k] = u.ctrl[k + 2];
            u.ctrl[6] = u.ctrl[4], u.ctrl[7] = u.ctrl[5];
            u.ctrlNodes[0] = u.ctrlNodes[1], u.ctrlNodes[1] = u.ctrlNodes[2], u.ctrlNodes[2] = u.ctrlNodes[3];
            const int c = nodeAt(u.ctrl[6], u.ctrl[7]);
            u.ctrlNodes[3] = c;
            if (!reservedNear(c, u.id, u.layer))
                hold(u, c); // (0x5f918c)
            u.spanTicks = 0;
        }
        faceWay(u, way[0] / 6 * pace, way[1] / 6 * pace);
        return;
    }
    // The timed brake (0x5f9040's other case, 0x5fa170): its facing from
    // its way the tick before (0x5f9de0 before the step), then a tick on
    // the quintic from its place, way and way's change to its end place at
    // rest, its way and change nothing there (0x5f94c0, 0x5f95a0), done at
    // its last tick, on that place. (Its facing eased towards its way as it
    // drives, faceWay: a brake whose way turns back at its very end, a fast
    // unit's over 60 ticks, starts it turning round.)
    const float n = float(u.brakeTicks);
    auto at = [&](int k, float t, float &way) {
        const float p0 = u.brakeFrom[size_t(k)];
        const float v0 = u.brakeFrom[size_t(2 + k)];
        const float a0 = u.brakeFrom[size_t(4 + k)];
        const float d = 20 * v0; // (its end: 20 ticks of its way on, 0x5f9bab)
        const float c3 = (20 * d - 12 * v0 * n - 3 * a0 * n * n) / (2 * n * n * n);
        const float c4 = (-30 * d + 16 * v0 * n + 3 * a0 * n * n) / (2 * n * n * n * n);
        const float c5 = (12 * d - 6 * v0 * n - a0 * n * n) / (2 * n * n * n * n * n);
        way = v0 + t * (a0 + t * (3 * c3 + t * (4 * c4 + t * 5 * c5)));
        return p0 + t * (v0 + t * (a0 / 2 + t * (c3 + t * (c4 + t * c5))));
    };
    float wx = 0;
    float wy = 0;
    at(0, float(u.brakeTick), wx), at(1, float(u.brakeTick), wy);
    faceWay(u, wx, wy);
    ++u.brakeTick;
    if (u.brakeTick >= u.brakeTicks) {
        u.x = u.brakeFrom[0] + 20 * u.brakeFrom[2], u.y = u.brakeFrom[1] + 20 * u.brakeFrom[3];
        // (Done, at rest, its curve's five nodes still held: nothing on this
        // branch or at its end lets them go, the follower's destructor
        // 0x5f5370 neither, and none is taken where it now stands. The
        // game's boxes go only by the object's (its destruction, 0x5c9510
        // -> 0x4fa680, every box it owns) or by a release at that node
        // (0x4f9d00 -> 0x4f9e60 -> 0x4fb730: the first box on the node's
        // middle and layer, whoever's); a new follower only adds its own
        // (0x5f58e0). Reluva's let go as it next sets off, splineStep, or
        // as it dies.)
        u.brake = 0;
        u.spline = false;
        u.tail = 0;
        u.waited = 0, u.blockedBy = 0, u.replanned = 0;
        u.ctrlNodes.fill(-1);
        return;
    }
    u.x = at(0, float(u.brakeTick), wx), u.y = at(1, float(u.brakeTick), wy);
}

void World::splineStep(Unit &u) {
    if (!u.spline) {
        // Setting off (the follower's start, 0x5f58e0, from where it stands):
        // its four points all where it is, taken if free (0x5f5b88 ..
        // 0x5f5c04, which let a failure pass), its first node the point it
        // heads for, taken if free; else that's where it stands too, the
        // node offered again at the next span's end (+0x70). Then the first
        // span's points at once (0x5f6365 -> 0x5f60a0 -> 0x5f5c20): it
        // starts from rest, still its first tick (below). (Its path's first
        // point is its own node's middle unless it stands there already,
        // routePath: so one on its node's middle, where moves end, sets off
        // for the next at once, and one off it, braked to a stop, eases
        // onto its own node's middle first, never standing a span still.)
        // Nothing is let go as it sets off: the nodes a stop left it holding
        // go only by releases at them, its own as its window's first point
        // leaves each (0x5f5f1f: four at the node it starts from, one more
        // than it takes there, the one its last move ended holding), or with
        // it (0x4fa680). Its takes: the point it heads for, then the window's
        // second to fourth points, where it stands (0x5f5ad8, 0x5f5b88 ..
        // 0x5f5c04; the first, where it stands too, not taken).
        u.reserving = true;
        const int here = nodeAt(u.x, u.y);
        auto take = [&](int c) {
            if (!reservedNear(c, u.id, u.layer))
                hold(u, c);
        };
        // (Holding none at all, the follower takes where it stands as it's
        // made, 0x5f5321 -> 0x4fa6d0, its boxes counted, then vt+0x94: a
        // unit's first move, or one whose last left it none.)
        if (u.holds.empty())
            take(here);
        for (int k = 0; k < 4; ++k) {
            u.ctrl[size_t(2 * k)] = u.x, u.ctrl[size_t(2 * k + 1)] = u.y;
            u.ctrlNodes[size_t(k)] = here;
        }
        const int first = nodeAt(u.path.front().first, u.path.front().second);
        if (!reservedNear(first, u.id, u.layer)) {
            hold(u, first);
            u.ctrlNodes[4] = first;
        } else {
            if (u.routed()) {
                // (Where it stands its route's first point, before its leg's.)
                const int open = layersAt(here % cellsWide(), here / cellsWide());
                const int l = u.layer >= 0 && (open >> u.layer & 1) ? u.layer
                              : open & 1                            ? 0
                              : open & 2                            ? 1
                              : open & 4                            ? 2
                                                                    : 0;
                u.pathStates.insert(u.pathStates.begin(), here * kLayers + l);
                ++u.legLeft;
            }
            u.path.insert(u.path.begin(), {u.x, u.y});
            u.ctrlNodes[4] = here;
            take(here);
        }
        for (int k = 1; k < 4; ++k)
            take(here);
        // Its first span's start the tick it sets off (the follower's +0x68,
        // 0x5f6362, and the span task run at once, 0x5f61c5 -> 0x5f73b0 ->
        // 0x5f7200 -> 0x5f9930): that tick's step at s = 0 (0x5fa2f0, the
        // tick less the start), so it stands where it is that tick, its way
        // nothing, and the curve runs a tick behind its set-off.
        u.spline = true;
        u.spanTicks = -1, u.spans = 0, u.tail = 0;
        splineBoundary(u);
    }
    // A span of the curve each 1/pace ticks however far apart its points
    // (0x5fa2f0: s = (the tick - the span's start, +0xcc) x pace, +0x124;
    // the span over once s >= 1 - pace, the next starting 1/pace after
    // this one, 0x5f60f0, so the curve runs on at the pace without a break,
    // its ticks those it drives).
    const double pace = double(u.kind.speed / kPaceSpeed);
    ++u.spanTicks;
    while (u.spline && double(u.spanTicks) * pace >= double(u.spans) + 1) {
        ++u.spans;
        splineBoundary(u);
    }
    if (!u.spline)
        return;
    if (!u.path.empty())
        u.aheadX = u.path.front().first, u.aheadY = u.path.front().second;
    // Where it is: the uniform cubic B-spline of its four points at s
    // (0x5f9690: (s^3 (-P0 + 3 P1 - 3 P2 + P3) + s^2 (3 P0 - 6 P1 + 3 P2)
    // + s (3 P2 - 3 P0) + P0 + 4 P1 + P2) / 6), facing along its way there
    // (its velocity, the same curve's slope, 0x5f9de0).
    const float t = float(double(u.spanTicks) * pace - double(u.spans));
    float at[2];
    float way[2];
    for (int k = 0; k < 2; ++k) {
        const float p0 = u.ctrl[size_t(k)];
        const float p1 = u.ctrl[size_t(2 + k)];
        const float p2 = u.ctrl[size_t(4 + k)];
        const float p3 = u.ctrl[size_t(6 + k)];
        const float a = -p0 + 3 * p1 - 3 * p2 + p3;
        const float b = 3 * p0 - 6 * p1 + 3 * p2;
        const float c = 3 * p2 - 3 * p0;
        at[k] = ((a * t + b) * t + c) * t / 6 + (p0 + 4 * p1 + p2) / 6;
        way[k] = (3 * a * t + 2 * b) * t + c;
    }
    u.x = at[0], u.y = at[1];
    faceWay(u, way[0] / 6 * float(pace), way[1] / 6 * float(pace));
}

std::pair<float, float> World::wayOf(const Unit &u) const {
    if (u.flies || (!u.spline && !u.brake))
        return {u.vx, u.vy};
    const float pace = u.kind.speed / kPaceSpeed;
    if (u.brake == 1) {
        // (The timed brake's quintic's slope at its tick.)
        const float n = float(u.brakeTicks);
        const float t = float(u.brakeTick);
        float way[2];
        for (int k = 0; k < 2; ++k) {
            const float v0 = u.brakeFrom[size_t(2 + k)];
            const float a0 = u.brakeFrom[size_t(4 + k)];
            const float d = 20 * v0;
            const float c3 = (20 * d - 12 * v0 * n - 3 * a0 * n * n) / (2 * n * n * n);
            const float c4 = (-30 * d + 16 * v0 * n + 3 * a0 * n * n) / (2 * n * n * n * n);
            const float c5 = (12 * d - 6 * v0 * n - a0 * n * n) / (2 * n * n * n * n * n);
            way[k] = v0 + t * (a0 + t * (3 * c3 + t * (4 * c4 + t * 5 * c5)));
        }
        return {way[0], way[1]};
    }
    const float s =
        u.brake == 2 ? float(u.spanTicks) * pace : float(double(u.spanTicks) * double(pace) - double(u.spans));
    float way[2];
    for (int k = 0; k < 2; ++k) {
        const float p0 = u.ctrl[size_t(k)];
        const float p1 = u.ctrl[size_t(2 + k)];
        const float p2 = u.ctrl[size_t(4 + k)];
        const float p3 = u.ctrl[size_t(6 + k)];
        const float a = -p0 + 3 * p1 - 3 * p2 + p3;
        const float b = 3 * p0 - 6 * p1 + 3 * p2;
        const float c = 3 * p2 - 3 * p0;
        way[k] = ((3 * a * s + 2 * b) * s + c) / 6 * pace;
    }
    return {way[0], way[1]};
}

void World::faceWay(Unit &u, float vx, float vy) {
    // The mover's facing (0x5f9de0; a ground mover's case, the other the
    // same turn on the full way, 0x5fa0f6, its pitch with it): only while its
    // way (+0x8c, a tick's) and that way level are more than 0.0001
    // (0x4ecf50); its level facing turned towards its level way by the
    // eased turn (0x514eb0 at 128 and 1, its spin the mover's +0x24): within
    // 64 of 65536 a turn (the angle between them, cut to a whole, 0x4edb90)
    // set on it, the spin their cross (next to nothing); else the spin
    // aimed at sqrt(256 x the angle) that way, changed by at most 128 a
    // tick (0x4ed380), and the facing turned by the spin cut to a whole,
    // less 64 once it's 64 or more, past the way if it's that much. (Its
    // pitch, eased from the same way, is the screen's: WorldView.)
    if (maths::hypot(vx, vy) <= 1e-4f)
        return;
    constexpr float kTurn = 6.28318531f;
    constexpr float kUnit = kTurn / 65536;
    const float want = maths::atan2(vy, vx);
    const float diff = std::remainder(want - u.heading, kTurn) / kUnit;
    const float angle = std::trunc(std::fabs(diff));
    const float sign = diff < 0 ? -1.0f : 1.0f;
    if (angle <= 64) {
        u.heading = want;
        u.spin = sign * maths::sin(std::fabs(diff) * kUnit);
        return;
    }
    u.spin += std::clamp(sign * std::sqrt(256 * angle) - u.spin, -128.0f, 128.0f);
    const float spin = std::trunc(std::fabs(u.spin));
    const float step = spin >= 64 ? spin - 64 : spin;
    u.heading = std::remainder(u.heading + (u.spin < 0 ? -step : step) * kUnit, kTurn);
}

void World::splineBoundary(Unit &u) {
    // The window moves on a point: a release at the first's node (0x5f5f1f:
    // whether or not it took that node, the first box there whoever's), the
    // rest one back, the given one last (0x5f5ee6 .. 0x5f5f65).
    auto shift = [&](float x, float y, int node) {
        releaseAt(u.ctrlNodes[0], u.layer);
        for (size_t k = 0; k + 2 < u.ctrl.size(); ++k)
            u.ctrl[k] = u.ctrl[k + 2];
        u.ctrl[6] = x, u.ctrl[7] = y;
        u.ctrlNodes[0] = u.ctrlNodes[1], u.ctrlNodes[1] = u.ctrlNodes[2], u.ctrlNodes[2] = u.ctrlNodes[3];
        u.ctrlNodes[3] = node;
    };
    // A point's node taken if no other unit holds one within one of it
    // (0x4f9d50, its failure let pass where the game ignores it); the
    // point's node either way (ctrlNodes: each point's node).
    auto take = [&](float x, float y) {
        const int c = nodeAt(x, y);
        if (!reservedNear(c, u.id, u.layer))
            hold(u, c);
        return c;
    };
    // Held up: a point short of the one it heads for, 0.49 of the way
    // from the last to it, is its curve's next (0x5f5f80), so it slows
    // towards that point and waits there.
    auto creep = [&]() {
        const float x = u.ctrl[6] * 0.51f + u.path.front().first * 0.49f;
        const float y = u.ctrl[7] * 0.51f + u.path.front().second * 0.49f;
        shift(x, y, take(x, y));
    };
    // The next node taken: the point it headed for its curve's last, the
    // node its new heading (0x5f5c20 -> 0x5f54c0, 0x5f5e82).
    auto onward = [&]() {
        const auto [nx, ny] = u.path[1];
        const int to = nodeAt(nx, ny);
        if (const int by = holderNear(to, u.id, u.layer)) {
            u.blockedBy = by, u.blockedAt = to;
            return false;
        }
        hold(u, to);
        shift(u.path[0].first, u.path[0].second, u.ctrlNodes[4]);
        u.ctrlNodes[4] = to;
        if (u.routed()) {
            u.pathStates.erase(u.pathStates.begin());
            u.legLeft = std::max(0, u.legLeft - 1);
        }
        u.path.erase(u.path.begin());
        // (Its wait over, 0x5f5ed1: +0x71 cleared.)
        u.waited = 0, u.blockedBy = 0, u.replanned = 0;
        return true;
    };
    // Its leg used up: the next planned, from the node it ends on (the point
    // its curve heads for) to the route's next point (0x5f54c0); none, the
    // move ends there.
    if (u.routed() && u.legLeft == 0 && u.path.size() >= 2)
        nextLeg(u);
    if (u.path.size() < 2) {
        // Its last node: that point repeated three times over (+0x64), so
        // its curve ends on it at rest, then there (0x5f61f6: set on the
        // third point, its velocity nothing, its points let go).
        if (u.tail < 3) {
            ++u.tail;
            shift(u.path[0].first, u.path[0].second, take(u.path[0].first, u.path[0].second));
            return;
        }
        // (Then the window moves on once more, the first's node released,
        // and at the end, 0x5f61f6, releases at its new first, second and
        // fifth points: three at the last node, which its three repeats
        // took, the box it took as the point it headed for left, where it
        // stands.)
        releaseAt(u.ctrlNodes[0], u.layer);
        const std::array<int32_t, 3> rest{u.ctrlNodes[1], u.ctrlNodes[2], u.ctrlNodes[4]};
        u.x = u.ctrl[4], u.y = u.ctrl[5];
        u.path.clear();
        u.pathStates.clear();
        curveOver(u);
        for (const int c : rest)
            releaseAt(c, u.layer);
        return;
    }
    if (onward())
        return;
    // Held up (0x5f5d8c): it creeps on five spans (+0x74 from 5), then goes
    // round the others' nodes from the point it heads for (0x5f5610),
    // creeping again if it can't.
    if (++u.waited <= 5) {
        creep();
        return;
    }
    u.waited = 0;
    ++u.replanned;
    // The move ends where its curve heads (0x5f585d: no route left).
    auto end = [&]() {
        u.path.resize(1), u.replanned = 0; // (its last point the one it heads for)
        if (!u.pathStates.empty())
            u.pathStates.resize(1);
        u.legLeft = 0;
        creep();
    };
    if (!u.routed()) {
        // (A plain path, off a map's nodes: the way round planned to its goal
        // round the others' nodes; none, the move ends.)
        const auto [gx, gy] = u.path.back();
        const auto [fx, fy] = u.path.front();
        auto round = findPath(fx, fy, gx, gy, u.layer, u.slot, u.id, &u.shut, true);
        if (round.empty() ||
            (round.size() < 2 && maths::hypot(round.back().first - fx, round.back().second - fy) < kCell)) {
            end();
            return;
        }
        round.insert(round.begin(), u.path.front());
        u.path = std::move(round);
        if (!onward()) {
            u.waited = 1;
            creep();
        }
        return;
    }
    // The leg it's held up on planned again (0x5f5610): from the point its
    // curve heads for (+0xb8, the leg's first node then skipped, +0x5c = 1)
    // to that leg's route point, round the others' nodes (mode 5, the hook
    // 0x4ff280), the route's next point its hint. (The game backs up a leg
    // when it's held up at a leg's last node, +0x5c 0: here that node is
    // still its leg's, the next planned only once it's taken.)
    const bool last = size_t(u.legLeft) + 1 >= u.path.size();
    std::vector<int32_t> leg;
    if (u.legGoal >= 0 &&
        fineLeg(u.pathStates[0], u.legGoal, last ? -1 : u.pathStates[size_t(u.legLeft) + 1], last, u.slot, u.id, leg) &&
        leg.size() >= 2) {
        u.path.erase(u.path.begin() + 1, u.path.begin() + 1 + u.legLeft);
        u.pathStates.erase(u.pathStates.begin() + 1, u.pathStates.begin() + 1 + u.legLeft);
        std::vector<std::pair<float, float>> points;
        for (size_t k = 1; k < leg.size(); ++k)
            points.push_back(stateMiddle(leg[k]));
        u.path.insert(u.path.begin() + 1, points.begin(), points.end());
        u.pathStates.insert(u.pathStates.begin() + 1, leg.begin() + 1, leg.end());
        u.legLeft = int(leg.size()) - 1;
        // (The new way's first node tried at once, 0x5f5ddc; held up again,
        // its count starts over.)
        if (!onward()) {
            u.waited = 1;
            creep();
        }
        return;
    }
    // No way round the others (0x5f5710): if the point its curve heads for
    // is in the tile and layer its leg goes to already, the move ends there;
    // else that crossing (from that point's tile and layer into the leg
    // end's) is shut for the rest of this move, one way, and the route
    // planned again past it (mode 6, not round the others), from that point
    // to its goal; none, the move ends. It creeps on meanwhile, the next
    // leg planned at the next span's end.
    const int from = areaOf(u.pathStates[0]);
    const int into = u.legGoal >= 0 ? areaOf(u.legGoal) : from;
    std::vector<int32_t> route;
    if (from != into) {
        u.shut.push_back(from);
        u.shut.push_back(into);
        route = coarseRoute(u.pathStates[0], u.pathStates.back(), u.slot, &u.shut);
    }
    if (route.size() < 2) {
        end();
        return;
    }
    u.path.resize(1), u.pathStates.resize(1);
    for (size_t k = 1; k < route.size(); ++k)
        u.path.push_back(stateMiddle(route[k])), u.pathStates.push_back(route[k]);
    u.legLeft = 0, u.legGoal = -1;
    creep();
}

void World::followLayer(Unit &u, float x0, float y0) const {
    int cx = cellOf(x0);
    int cy = cellOf(y0);
    const int nx = cellOf(u.x);
    const int ny = cellOf(u.y);
    const int w = cellsWide();
    auto lowest = [&](int x, int y) {
        const int o = layersAt(x, y);
        return o == 0 ? -1 : (o & 1) ? 0 : (o & 2) ? 1 : 2;
    };
    if (u.layer < 0 || !(layersAt(cx, cy) >> u.layer & 1))
        u.layer = int8_t(lowest(cx, cy));
    for (int guard = 0; (cx != nx || cy != ny) && guard < 64; ++guard) {
        const int dx = nx > cx ? 1 : nx < cx ? -1 : 0;
        const int dy = ny > cy ? 1 : ny < cy ? -1 : 0;
        const int to = u.layer >= 0 && cx >= 0 && cy >= 0 && cx < w && cy < cellsHigh()
                           ? stepFrom((cy * w + cx) * kLayers + u.layer, dx, dy)
                           : -1;
        cx += dx, cy += dy;
        // (Off the steps - driven where it shouldn't be - the lowest layer open.)
        u.layer = int8_t(to >= 0 ? to % kLayers : lowest(cx, cy));
    }
    if (cx != nx || cy != ny)
        u.layer = int8_t(lowest(nx, ny));
}

std::vector<WorldEvent> World::takeEvents() {
    std::vector<WorldEvent> out;
    out.swap(_events);
    return out;
}

// A tick of combat (docs/engines/newworlds/systems/combat.md#sides-and-combat): each armed object keeps or finds a
// target and fires at it when it's in range and loaded. A burst weapon
// fires its magazine a few ticks apart, then reloads; others fire one
// shot and reload. What's out of hit points is destroyed.
void World::combatTick() {
    ++_tick;
    // A line of fire, kept 8-11 ticks (artillery lobs over anything).
    auto clear = [&](Unit &u, const Unit &t) {
        if (u.weapon.kind == WeaponKind::kArtillery)
            return true;
        if (u.sightTarget != t.id || _tick - u.sightTick >= kRescan + (u.id & 3)) {
            u.sightTarget = t.id, u.sightTick = _tick;
            u.sightClear = lineClear(u, t);
        }
        return u.sightClear;
    };
    // (Nor props, class 0x800000: the Explorer's wreck, the Metar SAD.)
    auto pickable = [&](const Unit &v) { return (classOf(v) & (kNotHit | 0x800000)) == 0; };
    auto distance = [](const Unit &a, const Unit &b) { return maths::hypot(b.x - a.x, b.y - a.y); };
    // Within the turret's arc (docs/engines/newworlds/systems/combat.md#sides-and-combat: some turn only so
    // far each way from straight ahead).
    auto inArc = [&](const Unit &u, const Unit &t) {
        if (!gunArcs(u.type).empty())
            return gunsOn(u, t) > 0; // (each gun its own turn and lift)
        if (u.weapon.arc >= 3.14f)
            return true;
        float rel = 0;
        float pitch = 0;
        gunAngles(u, -1, t, rel, pitch);
        return std::abs(rel) <= u.weapon.arc + 0.01f;
    };
    // Within its gun's pitch: the pitch its gun would want, up the line
    // between their origins, a flier's height in it (the game's arc test
    // measures the target's origin in the turret's frame, 0x5c3240; a
    // lobbed shell isn't held by it).
    auto inPitch = [&](const Unit &u, const Unit &t) {
        if (u.weapon.kind == WeaponKind::kArtillery || !gunArcs(u.type).empty())
            return true; // (several guns: inArc tests each one's lift)
        float rel = 0;
        float pitch = 0;
        gunAngles(u, -1, t, rel, pitch);
        return pitch <= u.weapon.up + 0.01f && pitch >= -u.weapon.down - 0.01f;
    };
    // To its edge; a shell, besides, only where a shell 5% slower than
    // its own could land, in three dimensions (STNW.exe's reach test,
    // 0x5c35e0: on level ground about 36850 out, less uphill), so a target
    // its solve can't reach (0x516ec0) isn't taken.
    // (Within the square the game's scan queries, 0x600150 -> 0x5d1720 ->
    // 0x5c8ae0: the weapon's range plus the object's radius each way
    // across, heights aside.)
    auto inBox = [&](const Unit &u, const Unit &t) {
        const float reach = u.weapon.range + radiusOf(t);
        return std::abs(t.x - u.x) <= reach && std::abs(t.y - u.y) <= reach;
    };
    auto inRange = [&](const Unit &u, const Unit &t) {
        if (u.weapon.kind != WeaponKind::kArtillery) {
            // A gun's reach (0x5c3560 -> 0x5c3580): its range plus the
            // target's radius over the 3-D distance between their origins
            // (each model's bottom on the ground), strictly.
            const float reach = u.weapon.range + radiusOf(t);
            const float dx = t.x - u.x;
            const float dy = t.y - u.y;
            const float dz = groundAt(t.x, t.y) + liftOf(t) - groundAt(u.x, u.y) - liftOf(u);
            return dx * dx + dy * dy + dz * dz < reach * reach;
        }
        if (!inBox(u, t))
            return false;
        // Nor, for a shell, one in the air (0x5c3602): an unarmed APC, a
        // bee or a starship more than 1000 above the ground under it (its
        // hover aside): a transport flying its leg past 1000 up; a flier
        // (a bird of prey) always.
        if ((classOf(t) & 0x20e80) && (t.alt > 1000 || (t.flies && !(classOf(t) & 0x80))))
            return false;
        const float dx = t.x - u.x;
        const float dy = t.y - u.y;
        const float dz = groundAt(t.x, t.y) - groundAt(u.x, u.y);
        const float v2 = 0.9025f * kShellSpeed * kShellSpeed;
        const float a = kGravity * dz - v2;
        return a * a - kGravity * kGravity * (dx * dx + dy * dy + dz * dz) >= 0;
    };
    // Its turret and gun turned a tick onto a target (the fire task's aim,
    // vt+0x4c, 0x5c3320: the target's origin in the turret's and the gun's
    // frames, 0x5c2890, as the arc test measures it; a lone turret's from
    // its pivots, gunAngles), both on it. (Not followed: the aim's lead,
    // the target's way a tick times its distance over the shot's speed.)
    auto aimAt = [&](Unit &u, const Unit &t) {
        float yaw = maths::atan2(t.y - u.y, t.x - u.x) - (u.building ? 0 : u.heading);
        float pitch = gunWant(u, t);
        if (gunArcs(u.type).empty())
            gunAngles(u, -1, t, yaw, pitch);
        const bool yawOn = turnTurret(u, yaw);
        const bool pitchOn = u.weapon.kind == WeaponKind::kArtillery || turnGun(u, pitch);
        return yawOn && pitchOn;
    };
    // One object's update (STNW.exe's 0x5cabc0): where it was kept, its
    // tasks (a move, then its firing), its components.
    auto fireOne = [&](Unit &u) {
        do {
            if (u.cloaks && u.hp > 0) {
                if (u.fading > 0) {
                    if (--u.fading == 0) {
                        u.cloaked = u.cloaking;
                        u.cloakClock = 0;
                    }
                } else if (!u.cloaked && ++u.cloakClock >= kCloakAfter) {
                    u.fading = kCloakFade, u.cloaking = true;
                }
            }
            if ((u.order == UnitOrder::kProtect || u.order == UnitOrder::kProtectArea) && u.hp > 0 &&
                (_tick + u.id) % kProtectEvery == 0)
                protectTick(u);
            if (u.weapon.kind == WeaponKind::kNone || u.hp <= 0 || u.holdFire || u.built < 1)
                continue;
            // Settling after its move: fire held (the cease-fire beside it).
            if (u.settle > 0) {
                u.firing = false;
                continue;
            }
            if (u.cooldown > 0)
                --u.cooldown;
            Unit *t = u.target ? unit(u.target) : nullptr;
            if (t && (t->hp <= 0 ||
                      (!u.ordered && !(u.ai ? prey(u.slot, t->slot) : hostile(u, *t)) && t->id != u.lastAttacker)))
                t = nullptr;
            // A cloaked unit is no one's pick (only the player's own order keeps it).
            if (t && t->cloaked && (u.ai || !u.ordered))
                t = nullptr;
            if (t && !u.ordered && !inRange(u, *t))
                t = nullptr;
            // Finding one: the nearest enemy in range (a unit driving on its
            // player's orders doesn't stop to look; an AI's goes for its prey);
            // or whoever fired at it.
            // (A cloaking unit doesn't look on the move, so it stays cloaked,
            // unless it's attacking en route.)
            const bool onTheMove = firesOnTheMove(u);
            const bool looks = (u.ai || u.building || !u.moving() || onTheMove) &&
                               !(u.cloaks && u.moving() && !(onTheMove && u.order == UnitOrder::kEnRoute));
            // It looks round every few ticks: for the nearest, unless told whom.
            const bool rescan = (_tick + u.id) % (kRescan + (u.id & 3)) == 0;
            if (rescan && t && !u.ordered)
                t = nullptr;
            if (!t && looks && (rescan || u.target)) {
                // The nearest with a clear line (the first so in units_'
                // order among the nearest): those passing the cheaper tests,
                // nearest first, their lines checked until one is clear.
                // (STNW.exe's scan, 0x600150: the enemies in its square, built,
                // alive, not cloaked (0x5d18c0); the first of them a unit, a
                // vehicle that isn't a starship leaves the buildings out of
                // this look; nearest first by the 3-D distance, 0x5d07c0.)
                _candidates.clear();
                bool firstSeen = false;
                bool unitsOnly = false;
                const bool starship = (classOf(u) & 0x20000) != 0;
                for (Unit &v : _units) {
                    if (v.hp <= 0 || v.id == u.id || v.cloaked || v.built < 1 || !pickable(v) || v.capturePending ||
                        !(u.ai ? prey(u.slot, v.slot) : hostile(u, v)) || !inBox(u, v))
                        continue;
                    if (!firstSeen) {
                        firstSeen = true;
                        unitsOnly = !starship && (classOf(v) & 0x4560110) != 0;
                    }
                    if (unitsOnly && (classOf(v) & (0x2 | 0x4 | 0x8 | 0x200000)))
                        continue;
                    if (inRange(u, v) && inArc(u, v) && inPitch(u, v)) {
                        const float dz = groundAt(v.x, v.y) + liftOf(v) - groundAt(u.x, u.y) - liftOf(u);
                        _candidates.push_back({std::sqrt(distance(u, v) * distance(u, v) + dz * dz), &v});
                    }
                }
                std::stable_sort(_candidates.begin(), _candidates.end(),
                                 [](const auto &a, const auto &b) { return a.first < b.first; });
                for (const auto &[d, v] : _candidates)
                    if (u.weapon.kind == WeaponKind::kArtillery || lineClear(u, *v)) {
                        t = v;
                        break;
                    }
            }
            if (!t && u.lastAttacker && looks)
                if (Unit *a = unit(u.lastAttacker); a && a->hp > 0 && !a->cloaked && !a->capturePending &&
                                                    inRange(u, *a) && inArc(u, *a) && inPitch(u, *a))
                    t = a;
            if (!t) {
                // (Its attack over, an approach to it ends too: the order's
                // plan, 0x5fe010, ends with its target.)
                if (u.approaching)
                    u.path.clear(), u.approaching = false;
                u.target = 0, u.ordered = false, u.firing = false, u.burstLeft = 0;
                u.muzzleCount = 0; // (the fire task over, 0x5c2ca2)
                // Nothing in range: the turret follows the nearest enemy in
                // its box (a square its range across each way), ready.
                if (rescan) {
                    u.tracking = 0;
                    float best = 1e30f;
                    if (looks)
                        for (const Unit &v : _units)
                            if (v.hp > 0 && v.id != u.id && !v.cloaked && v.built >= 1 &&
                                std::abs(v.x - u.x) <= u.weapon.range && std::abs(v.y - u.y) <= u.weapon.range &&
                                (u.ai ? prey(u.slot, v.slot) : hostile(u, v)) && distance(u, v) < best)
                                best = distance(u, v), u.tracking = v.id;
                }
                const Unit *k = u.tracking ? unit(u.tracking) : nullptr;
                turnTurret(u, k ? maths::atan2(k->y - u.y, k->x - u.x) - (u.building ? 0 : u.heading) : 0);
                if (u.weapon.kind != WeaponKind::kArtillery)
                    turnGun(u, k ? gunWant(u, *k) : 0);
                continue;
            }
            if (u.muzzleCount >= 0)
                --u.muzzleCount; // (each tick of the fire task, first, 0x5c2c67)
            if (u.target != t->id)
                u.standing = 6, u.idleShots = 0; // (a new target: its approach planned now)
            u.target = t->id;
            // A line blocked: one it chose (or an AI's) it gives up (it looks
            // again). One it was told to attack it goes in after, as out of
            // reach, stopping to fire once the line clears: the game's attack
            // order plans to stand and fire only when reach, arc and line all
            // pass (0x5fed30: the weapon's vt+0x18, +0x34, +0x38), else an
            // approach (as a recording of 2026-11-13 shows: two vehicles told
            // to attack a target in range behind a hill drive up it and fire
            // from its top).
            // (One told to attack is checked each tick, uncached, as the order's
            // watchdog does while it approaches, 0x5fe010, so it stops the tick
            // its line clears; the rest by the cached sight.)
            // (An AI assault's hunter likewise: its kind 9 plans an approach
            // for a target that fails reach, arc or line, 0x5ff500 -> 0x5ffc10.)
            const bool told = u.ordered && (!u.ai || u.hunting);
            const bool blocked = inRange(u, *t) && (told ? !lineClear(u, *t) : !clear(u, *t));
            if (blocked && !told) {
                u.target = 0, u.firing = false, u.burstLeft = 0;
                continue;
            }
            if (!inRange(u, *t) || blocked) {
                u.firing = false;
                u.idleShots = 0;
                // Its turret and gun turned onto it meanwhile while it's in
                // the square its scan looks in: the fire task aims (vt+0x4c)
                // before it tests reach (vt+0x18, 0x5c2e10 / 0x5c2c40), and
                // the approach's engage task (0x600150, beside the follower,
                // 0x5ff8f4 / 0x5fe6f7) gives each weapon the nearest of its
                // scan, in reach or not (0x5c2b80). So it comes into reach
                // already aimed.
                if (inBox(u, *t))
                    aimAt(u, *t);
                // (An assault fires from where it stands.)
                if (u.order == UnitOrder::kAssault) {
                    u.path.clear();
                    continue;
                }
                if (u.building)
                    continue;
                // Told to attack it: it drives to a spot in reach of it
                // (0x5ffc10, the weapon's range; for one in reach but blocked,
                // the search's nearest tries, close in on the line to the
                // unit), planned with the order and again (the order's
                // watchdog, 0x5fe010) once its move is done, or once it has
                // stood still more than 5 ticks in all since its last plan
                // (+0x1c, counted on still ticks only, a move not clearing it).
                // The game has no re-plan for a target that moves on (the
                // watchdog's third case is its group orders', kind 9).
                // (Still: the mover's way, its curve's slope, 0.0001 or less,
                // 0x5c9f80 -> 0x4ecf50; a unit held up creeping on is moving.)
                if (const auto [wx, wy] = wayOf(u); maths::hypot(wx, wy) <= 1e-4f)
                    ++u.standing;
                const bool moveDone = u.approaching && !u.moving();
                if (moveDone || u.standing > 5) {
                    u.standing = 0, u.planTick = _tick, u.approaching = false;
                    const auto [sx, sy] = approachSpot(u, *t, u.weapon.range, false);
                    if (maths::hypot(sx - u.x, sy - u.y) >= kCell / 2) {
                        setPathNow(u.id, pathFor(u, sx, sy));
                        u.approaching = true;
                    }
                }
                continue;
            }
            // Above or below what its gun reaches: it can't fire at it.
            if (!inPitch(u, *t)) {
                u.firing = false;
                continue;
            }
            // (Out of its arc it isn't firing yet: it drives round.)
            u.firing = inArc(u, *t);
            if (!onTheMove && u.firing)
                u.path.clear();
            // Outside its turret's arc (one it was told to attack): the turret
            // waits at its stop (never on target, so it doesn't fire), and the
            // order plans an approach as for one out of reach (0x5fed30 ->
            // 0x5ffc10: the spot nearest it on its line to the unit that's
            // free and in reach, no arc test), again once the move is done or
            // it has stood more than 5 still ticks (0x5fe010); the tick it
            // comes into the arc the order stands it (above). The game doesn't
            // turn on the spot.
            if (!inArc(u, *t)) {
                turnTurret(u, maths::atan2(t->y - u.y, t->x - u.x) - (u.building ? 0 : u.heading));
                if (!u.building) {
                    if (const auto [wx, wy] = wayOf(u); maths::hypot(wx, wy) <= 1e-4f)
                        ++u.standing;
                    const bool moveDone = u.approaching && !u.moving();
                    if ((!u.approaching && !u.moving()) || moveDone || u.standing > 5) {
                        u.standing = 0, u.planTick = _tick, u.approaching = false;
                        const auto [sx, sy] = approachSpot(u, *t, u.weapon.range, false);
                        if (maths::hypot(sx - u.x, sy - u.y) >= kCell / 2) {
                            setPathNow(u.id, pathFor(u, sx, sy));
                            u.approaching = true;
                        }
                    }
                }
                continue;
            }
            u.standing = 0;
            // Not firing this tick (the turret still turning, reloading, short
            // of power), standing: the fire task's count, which a shot clears;
            // past 20 it gives up and the order plans again (0x5c2c91), to the
            // same: it's in reach.
            if (!u.moving() && ++u.idleShots > 20)
                u.idleShots = 0, u.muzzleCount = 0;
            // On target, or turning onto it.
            // (Aimed only with its gun raised onto it too, 0x5c2fc0; a shell's
            // gun isn't, the lob its own.)
            if (!aimAt(u, *t))
                continue;
            // Cloaked, its shot is what decloaks it (the device's fire request,
            // 0x5dcc70, asked once the weapon's aimed and reloaded): the decloak
            // starts, seen by anyone's scan from its first tick, and no shot
            // goes while a fade runs either way.
            if (u.cloaks && (u.cloaked || u.fading > 0)) {
                if (u.cloaked && u.cooldown == 0 && u.burstLeft == 0)
                    u.cloaked = false, u.fading = kCloakFade, u.cloaking = false;
                continue;
            }
            // Its line from the muzzle (0x5c36e0, the fire task's last test
            // before a shot): from the gun's muzzle as the turret now stands to
            // the target's origin, the ground and then the objects in the way
            // as the order's test; tested again only once the count has run
            // out, then kept 8 + id mod 4 ticks, whatever the target. Blocked,
            // it doesn't fire (its still ticks counting to the give-up above).
            // A shell lobs over anything.
            if (u.weapon.kind != WeaponKind::kArtillery) {
                if (u.muzzleCount < 0) {
                    // (Each of its guns is a weapon of its own in the game, with
                    // its own muzzle and test: here the shot goes if any gun's
                    // line is clear. Without a known muzzle, from its origin.)
                    bool any = false;
                    bool clear = false;
                    for (int gun = -1; gun < 8 && !clear; ++gun) {
                        float mx = 0;
                        float my = 0;
                        float mz = 0;
                        if (muzzleAt(u, gun, mx, my, mz))
                            any = true, clear = lineClearFrom(u, *t, mx, my, mz);
                    }
                    u.muzzleClear = any ? clear : lineClear(u, *t);
                    u.muzzleCount = 8 + u.id % 4;
                }
                if (!u.muzzleClear)
                    continue;
            }
            // A burst: a pulse a tick, its reload counted from the tick after
            // the last. A defensive turret pays its power for each (and once
            // more for the call that starts the reload); short, it doesn't
            // fire, and a burst breaks off.
            auto paid = [&](float power) { return !_shotPower || !paysForShots(u.type) || _shotPower(u, power); };
            if (u.burstLeft > 0) {
                if (paid(kShotPower * (u.burstLeft == 1 ? 2 : 1))) {
                    fire(u, *t);
                    --u.burstLeft;
                } else {
                    u.burstLeft = 0;
                }
            } else if (u.cooldown == 0 && paid(kShotPower)) {
                fire(u, *t);
                const int pulses = u.weapon.kind == WeaponKind::kBurst ? std::max(1, u.weapon.magazine) : 1;
                u.burstLeft = pulses - 1;
                u.cooldown = u.weapon.reload + (pulses > 1 ? pulses : 0);
            }
        } while (false);
    };
    auto unitStep = [&](Unit &u) {
        u.vx = u.x - u.lastX, u.vy = u.y - u.lastY;
        u.lastX = u.x, u.lastY = u.y, u.lastAlt = u.alt;
        u.lastHeading = u.heading, u.lastTurretYaw = u.turretYaw;
        if (u.hp > 0)
            moveOne(u);
        fireOne(u);
    };
    // The objects in the spatial index's order (0x5ce3f0 -> 0x5cfb40): its
    // occupied cells in the order each was first occupied, each cell's
    // objects in the order they entered it; each object updated whole and
    // refiled at once (moved on into another cell, to its end: reached
    // there again, a tick's stamp stops that cell, 0x5c8c20). A
    // projectile is an object as any.
    std::map<std::pair<int, int>, std::map<uint32_t, int>> lists; // cell -> entry -> unit id, or -(projectile + 1)
    for (const Unit &u : _units) {
        lists[{u.cellX, u.cellY}][u.cellEntry] = u.id;
        occupy({u.cellX, u.cellY});
    }
    for (size_t i = 0; i < _projectiles.size(); ++i) {
        lists[{_projectiles[i].cellX, _projectiles[i].cellY}][_projectiles[i].cellEntry] = -int(i) - 1;
        occupy({_projectiles[i].cellX, _projectiles[i].cellY});
    }
    std::vector<int> dying;
    _walk = &lists;
    for (size_t ci = 0; ci < _cellOrder.size();) {
        const std::pair<int, int> cell = _cellOrder[ci];
        uint32_t cursor = 0;
        for (;;) {
            auto &here = lists[cell];
            const auto it = here.upper_bound(cursor);
            if (it == here.end())
                break;
            cursor = it->first;
            const int ref = it->second;
            if (ref >= 0) {
                Unit *u = unit(ref);
                if (!u || u->updated == uint32_t(_tick))
                    break;
                u->updated = _tick;
                // (Out of hit points: its update is its end, and it's
                // deleted there and then, 0x5cfb40; one struck down after
                // its turn goes at its turn the tick after.)
                if (u->hp <= 0) {
                    dying.push_back(u->id);
                    lists[cell].erase(it->first);
                    continue;
                }
                unitStep(*u);
                if (const auto c = indexCell(u->x, u->y); c != std::make_pair(u->cellX, u->cellY)) {
                    lists[{u->cellX, u->cellY}].erase(u->cellEntry);
                    std::tie(u->cellX, u->cellY) = c, u->cellEntry = ++_cellClock; // (0x5cee10, 0x5cf04a)
                    lists[c][u->cellEntry] = u->id;
                    occupy(c);
                }
            } else {
                const size_t pi = size_t(-ref - 1);
                if (_projectiles[pi].updated == uint32_t(_tick))
                    break;
                _projectiles[pi].updated = _tick;
                if (!flyOne(_projectiles[pi])) {
                    _projectiles[pi].spent = true;
                    lists[cell].erase(it->first);
                    continue;
                }
                Projectile &pr = _projectiles[pi];
                if (const auto c = indexCell(pr.x, pr.y); c != std::make_pair(pr.cellX, pr.cellY)) {
                    lists[{pr.cellX, pr.cellY}].erase(pr.cellEntry);
                    std::tie(pr.cellX, pr.cellY) = c, pr.cellEntry = ++_cellClock;
                    lists[c][pr.cellEntry] = ref;
                    occupy(c);
                }
            }
        }
        // (A cell found empty leaves the list, 0x5ce3f0.)
        if (lists[cell].empty())
            _cellOrder.erase(_cellOrder.begin() + long(ci));
        else
            ++ci;
    }
    _walk = nullptr;
    _projectiles.erase(
        std::remove_if(_projectiles.begin(), _projectiles.end(), [](const Projectile &q) { return q.spent; }),
        _projectiles.end());
    // The destroyed go (those the walk found out of hit points).
    for (int id : dying) {
        WorldEvent e;
        e.kind = WorldEvent::kDestroyed;
        e.what = *unit(id);
        e.x0 = e.x1 = e.what.x, e.y0 = e.y1 = e.what.y;
        _events.push_back(std::move(e));
        remove(id);
        for (auto &g : _groups)
            g.erase(std::remove(g.begin(), g.end(), id), g.end());
    }
}

// A protecting unit, every few ticks: after the nearest attacker of its
// side (or of the buildings it guards) while one is about; back to its
// spot once none is.
void World::protectTick(Unit &u) {
    // Chasing an attacker: until it fails the game's target test (gone,
    // cloaked, unbuilt, no longer hostile); no leash.
    if (Unit *c = u.chasing ? unit(u.chasing) : nullptr;
        c && c->hp > 0 && !c->cloaked && stance(u.slot, c->slot) == 3) {
        if (u.weapon.kind == WeaponKind::kNone &&
            (u.path.empty() || maths::hypot(u.path.back().first - c->x, u.path.back().second - c->y) > kTile))
            takePath(u, findPath(u, c->x, c->y)); // a shield generator brings its field along
        return;
    }
    u.chasing = 0;
    const Unit *nearest = nullptr;
    float best = 1e30f;
    for (const Unit &v : _units) {
        if (v.slot != u.slot || v.hp <= 0)
            continue;
        if (u.order == UnitOrder::kProtectArea &&
            std::find(u.protects.begin(), u.protects.end(), v.id) == u.protects.end())
            continue;
        if (const Unit *a = liveAttacker(v))
            if (const float d = maths::hypot(a->x - u.x, a->y - u.y); d < best)
                best = d, nearest = a;
    }
    if (nearest) {
        u.chasing = nearest->id;
        if (u.weapon.kind != WeaponKind::kNone) {
            u.target = nearest->id;
            u.ordered = true;
        } else {
            setPathNow(u.id, findPath(u, nearest->x, nearest->y));
        }
        return;
    }
    if (!u.moving() && !u.firing && maths::hypot(u.x - u.holdX, u.y - u.holdY) > 256) {
        u.target = 0, u.ordered = false;
        setPathNow(u.id, findPath(u, u.holdX, u.holdY));
    }
}

// Turns a turret towards an angle (from straight ahead), speeding up and
// slowing down onto it; true once it's there.
namespace {

// A turret's or gun's turn a tick (STNW.exe 0x5c2fc0, the aim's for each,
// 0x5c3320 / 0x5c3400): angles in 65536ths of a turn, 0 straight ahead, the
// turn allowed within [0, lo] and [hi, 65536) (lo == hi: all round). The
// target is clamped into that; the way is the shorter one, unless that
// crosses the part it can't turn through (then the longer). Within its
// speed of the target it's set there, its speed nothing, and it's on
// target if that's the target unclamped; else its speed becomes
// min(trunc(sqrt(2 x rate x the angle left)), its speed + rate) (0x4ed910:
// as fast as it could still stop at the rate, rising by the rate a tick at
// most, falling at once) and it turns by that. (Rates: 128 a tick a
// turret's, 64 a gun's, every weapon's, 0x5c2115 / 0x5c213a.)
bool turnStep(uint16_t &angle, uint16_t &speed, uint16_t target, int rate, uint16_t lo, uint16_t hi) {
    uint16_t to = target;
    if (to > 0x8000 && to < hi)
        to = hi;
    if (to <= 0x8000 && to > lo)
        to = lo;
    int d = int(to) - int(angle);
    int dir = d < 0 ? -1 : 1;
    d = std::abs(d);
    if (d > 0x8000)
        d = 0x10000 - d, dir = -dir;
    if (lo != hi && ((angle <= lo && to >= hi && dir == 1) || (angle >= hi && to <= lo && dir == -1)))
        d = 0x10000 - d, dir = -dir;
    if (d <= int(speed)) {
        angle = to, speed = 0;
        return angle == target;
    }
    const int most = int(std::sqrt(float(d) * float(rate) * 2)) & 0xffff;
    speed = uint16_t(int(speed) + std::min(most - int(speed), rate));
    angle = uint16_t(int(angle) + int(speed) * dir);
    return false;
}

constexpr float kTurnUnits = 65536 / (2 * 3.14159265f);

uint16_t toUnits(float radians) {
    return uint16_t(int64_t(std::lround(std::remainder(radians, 2 * 3.14159265f) * kTurnUnits)) & 0xffff);
}

float fromUnits(uint16_t units) {
    return std::remainder(float(units) / kTurnUnits, 2 * 3.14159265f);
}

} // namespace

bool World::turnTurret(Unit &u, float want) {
    // Its stops (lo the turn left of ahead, 65536 - hi to its right): its
    // type's arc, or as far as the furthest of its guns turns each way.
    uint16_t lo = 0x8000;
    uint16_t hi = 0x8000;
    if (const std::vector<GunArc> &arcs = gunArcs(u.type); !arcs.empty()) {
        float left = 0;
        float right = 0;
        for (const GunArc &g : arcs)
            left = std::max(left, g.left), right = std::max(right, g.right);
        lo = toUnits(left), hi = toUnits(-right);
    } else if (u.weapon.arc < 3.14f)
        lo = toUnits(u.weapon.arc), hi = toUnits(-u.weapon.arc);
    uint16_t angle = toUnits(u.turretYaw);
    uint16_t speed = uint16_t(std::clamp(u.turretSpin, 0.0f, 65535.0f));
    const bool on = turnStep(angle, speed, toUnits(want), 128, lo, hi);
    u.turretYaw = fromUnits(angle), u.turretSpin = float(speed);
    return on;
}

bool World::turnGun(Unit &u, float want) {
    // (The game's pitch turns the muzzle down: lo how far it dips, 65536 -
    // hi how far it lifts; here up is +.)
    float up = u.weapon.up;
    float down = u.weapon.down;
    for (const GunArc &g : gunArcs(u.type))
        up = std::max(up, g.lift), down = std::max(down, g.dip);
    uint16_t angle = toUnits(-u.gunPitch);
    uint16_t speed = uint16_t(std::clamp(u.gunSpin, 0.0f, 65535.0f));
    const bool on = turnStep(angle, speed, toUnits(-want), 64, toUnits(down), toUnits(-up));
    u.gunPitch = -fromUnits(angle), u.gunSpin = float(speed);
    return on;
}

float World::gunWant(const Unit &u, const Unit &t) const {
    const float dz = groundAt(t.x, t.y) + liftOf(t) - groundAt(u.x, u.y) - liftOf(u);
    return maths::atan2(dz, std::max(1.0f, maths::hypot(t.x - u.x, t.y - u.y)));
}

// Each shot: its damage times the shooter's security skill + 1
// (artillery's as it is).
float World::shotDamage(const Unit &u) const {
    float damage = float(u.weapon.damage * std::max(1, u.weapon.guns));
    if (u.weapon.kind != WeaponKind::kArtillery && _marksmanship)
        damage = std::trunc(damage * (_marksmanship(u) + 1));
    return damage;
}

float World::hitDamage(const Unit &u, const Unit &t) const {
    const float damage = shotDamage(u);
    return _damage ? _damage(t, damage) : damage;
}

int World::gunsOn(const Unit &u, const Unit &t) const {
    const std::vector<GunArc> &arcs = gunArcs(u.type);
    if (arcs.empty())
        return std::max(1, u.weapon.guns);
    int n = 0;
    for (size_t i = 0; i < arcs.size(); ++i) {
        const GunArc &g = arcs[i];
        float rel = 0;
        float pitch = 0;
        gunAngles(u, int(i), t, rel, pitch);
        n += rel <= g.left + 0.01f && rel >= -g.right - 0.01f && pitch <= g.lift + 0.01f && pitch >= -g.dip - 0.01f;
    }
    return n;
}

void World::fire(Unit &u, Unit &t) {
    u.idleShots = 0;
    // (Several guns: only those bearing on it fire.)
    const float damage = shotDamage(u) * float(gunsOn(u, t)) / float(std::max(1, u.weapon.guns));
    // Aimed ahead of the target, standing or moving: where its last
    // tick's movement takes it in the time a shot at the turret's speed
    // takes to get there (one step, as the game's).
    const float speed = u.weapon.kind == WeaponKind::kArtillery ? kShellSpeed
                        : u.weapon.kind == WeaponKind::kSingle  ? kBoltSpeed
                        : u.side == 'M'                         ? kBeamLength * 1.5f
                                                                : kBeamLength;
    const float uz = groundAt(u.x, u.y);
    const float tz = groundAt(t.x, t.y);
    const float ticks = maths::hypot(maths::hypot(t.x - u.x, t.y - u.y), tz - uz) / speed;
    const float ax = t.x + t.vx * ticks;
    const float ay = t.y + t.vy * ticks;
    Projectile p;
    p.from = u.id, p.fromSlot = u.slot, p.kind = u.weapon.kind, p.damage = damage;
    p.x = p.px = p.ox = u.x, p.y = p.py = p.oy = u.y;
    const float d = std::max(1.0f, maths::hypot(ax - u.x, ay - u.y));
    p.dx = (ax - u.x) / d, p.dy = (ay - u.y) / d;
    if (u.weapon.kind == WeaponKind::kArtillery) {
        // The game's solve: the shell's speed fixed, its angle found for the
        // aimed spot (the low arc, the high one when the line is blocked),
        // then its speed scaled so that along that way it comes down at the
        // target's distance now.
        const float dz = tz - uz;
        const float v2 = kShellSpeed * kShellSpeed;
        const float g = kGravity;
        const float disc = (g * dz - v2) * (g * dz - v2) - g * g * (d * d + dz * dz);
        if (disc < 0)
            return; // out of its reach
        const bool high = !lineClear(u, t);
        const float t2 = 2 * (v2 - g * dz + (high ? 1 : -1) * std::sqrt(disc)) / (g * g);
        const float flight = std::sqrt(std::max(t2, 1.0f));
        float vh = d / flight;
        float vz = dz / flight + g * flight / 2;
        const float t0 = maths::hypot(t.x - u.x, t.y - u.y) / vh;
        if (t0 * vz - dz > 0) {
            const float k = t0 / std::sqrt(2 * (t0 * vz - dz) / g);
            vh *= k, vz *= k;
        }
        p.z = p.pz = uz;
        p.vx = p.dx * vh, p.vy = p.dy * vh, p.vz = vz;
    } else {
        p.speed = u.weapon.kind == WeaponKind::kSingle ? kBoltFlight : speed;
        // From its muzzle's height towards the target's (the game tests
        // every kind of shot in three dimensions).
        p.z = p.pz = uz;
        p.vz = (tz - uz) / d;
        p.range = u.weapon.range + radiusOf(t);
    }
    // (A new object in the index: at its cell's end, 0x5ce980.)
    std::tie(p.cellX, p.cellY) = indexCell(p.x, p.y);
    p.cellEntry = ++_cellClock;
    occupy({p.cellX, p.cellY});
    if (_walk)
        (*_walk)[{p.cellX, p.cellY}][p.cellEntry] = -int(_projectiles.size()) - 1;
    _projectiles.push_back(p);
    // The target's turrets learn who fired at them.
    // The target records its attacker: a new one replaces the one it has
    // only if nearer (or that one is no longer live).
    if (const Unit *now = liveAttacker(t);
        !now || maths::hypot(u.x - t.x, u.y - t.y) < maths::hypot(now->x - t.x, now->y - t.y))
        t.lastAttacker = u.id;
    WorldEvent e;
    e.kind = WorldEvent::kShot;
    e.from = u.id, e.to = t.id;
    e.fromSlot = u.slot, e.toSlot = t.slot;
    e.x0 = u.x, e.y0 = u.y, e.x1 = ax, e.y1 = ay;
    e.weapon = u.weapon.kind;
    _events.push_back(std::move(e));
}

float World::groundAt(float x, float y) const {
    return _terrain.heightAt ? _terrain.heightAt(x, y) : 0;
}

const Unit *World::liveAttacker(const Unit &v) const {
    const Unit *a = v.lastAttacker ? unit(v.lastAttacker) : nullptr;
    if (!a || a->hp <= 0 || a->built < 1 || a->cloaked || stance(v.slot, a->slot) != 3)
        return nullptr;
    return a;
}

std::pair<float, float> World::approachSpot(const Unit &u, const Unit &t, float range, bool reachable) const {
    const int w = cellsWide();
    const int h = cellsHigh();
    if (w <= 0 || h <= 0)
        return {u.x, u.y};
    refreshBuildingCells();
    const float reach = range + radiusOf(t);
    const float tz = groundAt(t.x, t.y);
    float start = 0;
    if (t.building) {
        const Footprint f = footprintOf(t.type);
        start = f == Footprint::kBlock ? 16384.0f : 8192.0f;
    } else {
        start = radiusOf(t);
        if (start <= 500)
            start = 500;
    }
    // (Out along the 3-D line to the unit, so a height between them
    // shortens it across the ground.)
    float vx = u.x - t.x;
    float vy = u.y - t.y;
    float vz = groundAt(u.x, u.y) - tz;
    const float len = std::sqrt(vx * vx + vy * vy + vz * vz);
    if (len < 1)
        vx = 1, vy = 0, vz = 0;
    else
        vx /= len, vy /= len, vz /= len;
    vx *= start, vy *= start, vz *= start;
    const float turn = 1820.0f / 65536.0f * 2 * 3.14159265f;
    const float c = maths::cos(turn);
    const float sn = maths::sin(turn);
    for (;;) {
        for (int i = 0; i < 37; ++i) {
            const float px = t.x + vx;
            const float py = t.y + vy;
            // (Turned before the tests: the first try is the line itself.)
            const float nx = vx * c - vy * sn;
            const float ny = vx * sn + vy * c;
            vx = nx, vy = ny;
            const int cx = cellOf(px);
            const int cy = cellOf(py);
            if (cx < 0 || cy < 0 || cx >= w || cy >= h || !passable(cx, cy))
                continue;
            const int cell = cy * w + cx;
            if (reservedNear(cell, u.id, u.layer) ||
                (size_t(cell) < _buildingCells.size() && (_buildingCells[size_t(cell)] & 0xffff)))
                continue;
            // (In range by the 3-D distance, strictly, the heights the
            // ground's, as the scans' and weapons' test, 0x5c3580.)
            const float dz = groundAt(px, py) - tz;
            if ((px - t.x) * (px - t.x) + (py - t.y) * (py - t.y) + dz * dz >= reach * reach)
                continue;
            if (reachable) {
                const auto path = plainPath(u, px, py);
                if (path.empty() || maths::hypot(path.back().first - px, path.back().second - py) > kCell)
                    continue;
            }
            return {px, py};
        }
        vx *= 1.25f, vy *= 1.25f, vz *= 1.25f;
        if (std::sqrt(vx * vx + vy * vy + vz * vz) > range)
            break;
    }
    return {u.x, u.y};
}

float World::radiusOf(const Unit &u) const {
    if (u.radius <= 0)
        u.radius = _radius ? _radius(u) : 0;
    if (u.radius <= 0)
        u.radius = u.building ? kBuildingRadius : kVehicleRadius;
    return u.radius;
}

float World::liftOf(const Unit &u) const {
    if (u.lift < 0)
        u.lift = _lift ? std::max(0.0f, _lift(u)) : 0;
    return u.lift + u.alt; // (a transport aloft: its height over the ground besides)
}

bool World::lineClear(const Unit &u, const Unit &t) {
    return lineClearFrom(u, t, u.x, u.y, groundAt(u.x, u.y) + liftOf(u));
}

bool World::muzzleAt(const Unit &u, int gun, float &x, float &y, float &z) const {
    float mx = 0;
    float my = 0;
    float mz = 0;
    if (!_muzzle || !_muzzle(u, gun, u.turretYaw, u.gunPitch, mx, my, mz))
        return false;
    // (Its model drawn turned to its heading, the gun's -y along it, at its
    // type's scale, its origin raised its bottom's depth: the object's
    // world matrix, 0x5d7030. The game's has the vehicle's tilt too.)
    const CombatType *type = combatType(u.type);
    const float scale = type && type->scale > 0 ? type->scale : 1.0f;
    float f[3];
    float l[3];
    float up[3];
    bodyFrame(u, f, l, up);
    const float fwd = -my;
    const float left = mx;
    x = u.x + scale * (fwd * f[0] + left * l[0] + mz * up[0]);
    y = u.y + scale * (fwd * f[1] + left * l[1] + mz * up[1]);
    z = groundAt(u.x, u.y) + liftOf(u) + scale * (fwd * f[2] + left * l[2] + mz * up[2]);
    return true;
}

void World::bodyFrame(const Unit &u, float f[3], float l[3], float up[3]) const {
    // (The model's -y its forward, +x its left. A ground vehicle stands
    // tilted to the ground's slope, its up the ground's normal, as its
    // settling leaves it, 0x5f6880: its forward and left along the slope.)
    const float heading = u.building ? 0.0f : u.heading;
    const float ch = maths::cos(heading);
    const float sh = maths::sin(heading);
    float fx = ch;
    float fy = sh;
    float fz = 0;
    float lx = -sh;
    float ly = ch;
    float lz = 0;
    if (!u.building && !u.flies) {
        constexpr float kD = 256;
        const float gx = (groundAt(u.x + kD, u.y) - groundAt(u.x - kD, u.y)) / (2 * kD);
        const float gy = (groundAt(u.x, u.y + kD) - groundAt(u.x, u.y - kD)) / (2 * kD);
        fz = gx * ch + gy * sh, lz = -gx * sh + gy * ch;
        const float fl = std::sqrt(1 + fz * fz);
        const float ll = std::sqrt(1 + lz * lz);
        fx /= fl, fy /= fl, fz /= fl, lx /= ll, ly /= ll, lz /= ll;
    }
    f[0] = fx, f[1] = fy, f[2] = fz, l[0] = lx, l[1] = ly, l[2] = lz;
    up[0] = fy * lz - fz * ly, up[1] = fz * lx - fx * lz, up[2] = fx * ly - fy * lx; // forward x left
}

void World::gunAngles(const Unit &u, int gun, const Unit &t, float &yaw, float &pitch) const {
    // STNW.exe's arc test (0x5c3240 -> 0x5c2890): the target's origin in
    // the frame of the turret's point, posed in the object's whole world
    // matrix, its turn against the yaw bounds; then in the gun's point's
    // frame, turned with the turret, its lift against the pitch bounds.
    // (The gun's point turned with the turret as it stands this tick,
    // as the game's.)
    std::array<float, 6> p{};
    bool have = false;
    if (gun < 0) {
        if (u.pivotsKnown < 0)
            u.pivotsKnown = _pivots && _pivots(u, -1, u.pivots) ? 1 : 0;
        have = u.pivotsKnown > 0, p = u.pivots;
    } else
        have = _pivots && _pivots(u, gun, p);
    const CombatType *type = combatType(u.type);
    const float scale = type && type->scale > 0 ? type->scale : 1.0f;
    float f[3];
    float l[3];
    float up[3];
    bodyFrame(u, f, l, up);
    const float oz = groundAt(u.x, u.y) + liftOf(u);
    auto world = [&](float mx, float my, float mz, float out[3]) {
        const float fwd = -my;
        const float left = mx;
        out[0] = u.x + scale * (fwd * f[0] + left * l[0] + mz * up[0]);
        out[1] = u.y + scale * (fwd * f[1] + left * l[1] + mz * up[1]);
        out[2] = oz + scale * (fwd * f[2] + left * l[2] + mz * up[2]);
    };
    const float target[3] = {t.x, t.y, groundAt(t.x, t.y) + liftOf(t)};
    float a[3];
    world(have ? p[0] : 0, have ? p[1] : 0, have ? p[2] : 0, a);
    float d[3] = {target[0] - a[0], target[1] - a[1], target[2] - a[2]};
    yaw = maths::atan2(d[0] * l[0] + d[1] * l[1] + d[2] * l[2], d[0] * f[0] + d[1] * f[1] + d[2] * f[2]);
    // The elevation point, turned about the turret's axis by that yaw (a
    // turn left: the model's -y towards +x).
    float ex = have ? p[3] : 0;
    float ey = have ? p[4] : 0;
    const float ez = have ? p[5] : 0;
    if (have) {
        const float c = maths::cos(u.turretYaw);
        const float s = maths::sin(u.turretYaw);
        const float dx = ex - p[0];
        const float dy = ey - p[1];
        ex = p[0] + c * dx - s * dy, ey = p[1] + s * dx + c * dy;
    }
    float e[3];
    world(ex, ey, ez, e);
    for (int i = 0; i < 3; ++i)
        d[i] = target[i] - e[i];
    const float along = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
    const float side = d[0] * l[0] + d[1] * l[1] + d[2] * l[2];
    pitch = maths::atan2(d[0] * up[0] + d[1] * up[1] + d[2] * up[2], std::max(1.0f, maths::hypot(along, side)));
}

bool World::lineClearFrom(const Unit &u, const Unit &t, float x0, float y0, float zStart) {
    const float sx = t.x - x0;
    const float sy = t.y - y0;
    const float len = maths::hypot(sx, sy);
    if (len <= 0)
        return true;
    // The ground: from the shooter's origin to the target's (STNW.exe's
    // line test, 0x5c3810, as its attack order and the order's watchdog
    // ask it: each object's origin, its model's bottom on the ground). The
    // game meets the segment with the ground's faces exactly, cell by cell
    // (0x4f7600, 0x4f7640), the end cells too. (The game's fire task's own test
    // starts at the muzzle, 0x5c36e0; Reluva's shots don't know their
    // muzzle's place here.)
    const float z0 = zStart;
    const float z1 = groundAt(t.x, t.y) + liftOf(t);
    // (Every 128 along it, and 32 in from each end, so a lip near either
    // end isn't passed over: the game meets the ground's faces exactly.)
    const int steps = std::max(2, int(len / 128));
    auto above = [&](float f) { return groundAt(x0 + sx * f, y0 + sy * f) > z0 + (z1 - z0) * f; };
    for (int i = 1; i < steps; ++i)
        if (above(float(i) / float(steps)))
            return false;
    if (len > 64 && (above(32 / len) || above(1 - 32 / len)))
        return false;
    for (Unit &v : _units) {
        if (v.id == u.id || v.id == t.id || v.hp <= 0 || (classOf(v) & 0x4000))
            continue; // (nor class bit 14's objects, 0x5ce6de)
        const bool enemy = stance(u.slot, v.slot) == 3;
        if (enemy && !(u.slot <= 2 && (classOf(v) & kUnitClasses) == 0))
            continue; // an enemy's unit never blocks; an enemy's building only a colony's line
        const float r = radiusOf(v);
        if (v.x < std::min(x0, t.x) - r || v.x > std::max(x0, t.x) + r || v.y < std::min(y0, t.y) - r ||
            v.y > std::max(y0, t.y) + r)
            continue;
        if (std::abs((v.x - x0) * sy - (v.y - y0) * sx) / len <= r)
            return false;
    }
    return true;
}

std::vector<std::pair<float, float>> World::plainPath(const Unit &u, float x1, float y1) const {
    // (One held up by another, waiting or gone round already, goes round
    // the others' nodes whatever plans its way: a chase, an order.)
    const bool driving = !u.flies && u.spline;
    return findPath(driving ? aheadOf(u).first : u.x, driving ? aheadOf(u).second : u.y, x1, y1, u.layer,
                    u.flies ? -1 : u.slot, !u.flies && (u.waited > 0 || u.replanned > 0) ? u.id : 0, &u.shut, !u.flies);
}

std::vector<std::pair<float, float>> World::findPath(const Unit &u, float x1, float y1) const {
    _planned = {};
    if (!u.flies && !_terrain.nodes.empty() && cellsWide() > 0 && cellsHigh() > 0) {
        // (Reluva's: a route not found is remembered with what it was found
        // from - where it starts, the goal, its layer, side and shut
        // crossings, the ground and the buildings - and the same ask answered
        // from that, the search, whole-map fallback and all, not run again.)
        const bool driving = u.spline;
        const float x0 = driving ? aheadOf(u).first : u.x;
        const float y0 = driving ? aheadOf(u).second : u.y;
        const std::vector<float> ask{
            x0, y0, x1, y1, float(u.layer), float(u.slot), float(driving && u.routed() ? u.pathStates[0] : -1)};
        refreshBuildingCells();
        if (const auto it = _noRoute.find(u.id); it != _noRoute.end() && it->second.ask == ask &&
                                                 it->second.shut == u.shut && it->second.buildings == _buildingsSeen &&
                                                 it->second.generation == _pathGeneration)
            return {};
        auto path = routePath(u, x1, y1);
        if (path.empty())
            _noRoute[u.id] = {ask, u.shut, _buildingsSeen, _pathGeneration};
        else
            _noRoute.erase(u.id);
        return path;
    }
    return plainPath(u, x1, y1);
}

std::vector<std::pair<float, float>> World::routePath(const Unit &u, float x1, float y1) const {
    // STNW.exe's follower (0x5f5410): the coarse route from where the unit
    // stands (driving, the point its curve heads for) to the goal, then its
    // first leg (0x5f54c0, planned for its first node); the rest planned as
    // it reaches them (nextLeg).
    const int w = cellsWide();
    const int h = cellsHigh();
    const bool driving = u.spline;
    const float x0 = driving ? aheadOf(u).first : u.x;
    const float y0 = driving ? aheadOf(u).second : u.y;
    auto layerAt = [&](int cell, int want) {
        const int open = layersAt(cell % w, cell / w);
        return want >= 0 && (open >> want & 1) ? want : open & 1 ? 0 : open & 2 ? 1 : open & 4 ? 2 : 0;
    };
    int start = -1;
    if (driving && u.routed())
        start = u.pathStates[0];
    else
        start = nodeAt(x0, y0) * kLayers + layerAt(nodeAt(x0, y0), u.layer);
    // The goal: the point's node, on the start's layer if that's open there
    // (else the lowest open, else the start's), moved onto the nearest open
    // node of its tile's layer if closed (0x4fce90, the planner's start).
    const int gc = std::clamp(cellOf(y1), 0, h - 1) * w + std::clamp(cellOf(x1), 0, w - 1);
    int goal = gc * kLayers + (layersAt(gc % w, gc / w) ? layerAt(gc, start % kLayers) : start % kLayers);
    goal = spiral(goal);
    auto route = coarseRoute(start, goal, u.slot, &u.shut);
    if (route.size() < 2) {
        // No route (out of reach, or its budget spent): standing, the move
        // fails (0x5f597a: the follower's start gives up, a player's unit
        // sounding so, 0x5c9950); driving, its goal becomes the point its
        // curve heads for, which it runs on to (0x5f5953).
        if (!driving)
            return {};
        Planned plan;
        plan.id = u.id;
        plan.states = {start, start};
        plan.legLeft = 1;
        plan.legGoal = start;
        plan.path = {stateMiddle(start)};
        _planned = plan;
        return plan.path;
    }
    std::vector<int32_t> leg;
    if (!fineLeg(route[0], route[1], route.size() > 2 ? route[2] : -1, route.size() == 2, u.slot, 0, leg) ||
        leg.empty())
        return {};
    // The first leg's first node (the start's own, or where its lead-in
    // begins, 0x4fe720) is the first the follower is given (0x5f5410 ->
    // 0x5f54c0: only a later leg's first is skipped). Driving, it's the
    // point its curve heads for, which it keeps (0x5f58e0's +0xb8, the node
    // given next, 0x5f5c20). Standing, the follower's start compares it, at
    // its middle, with where the unit is (0x5f5a4d -> 0x4ed7f0, within
    // 0.0001 each way): there (where its last move ended, 0x5f61f6), the
    // node after is what it heads for and it sets off at once; else it
    // heads for that node's middle first (+0x70: the node given again).
    const auto [mx, my] = stateMiddle(leg[0]);
    const bool skip = driving || (std::fabs(u.x - mx) <= 1e-4f && std::fabs(u.y - my) <= 1e-4f);
    Planned plan;
    plan.id = u.id;
    plan.states.push_back(start);
    plan.states.insert(plan.states.end(), leg.begin() + (skip ? 1 : 0), leg.end());
    plan.legLeft = int(plan.states.size()) - 1;
    plan.legGoal = route[1];
    plan.states.insert(plan.states.end(), route.begin() + 2, route.end());
    if (plan.states.size() < 2)
        return {};
    // (Each a node's middle, 0x4f6950 -> 0x4f60a0, the goal's too: the
    // planner's points are nodes, so the move ends on the goal node's
    // middle, never the point asked for.)
    for (size_t k = 1; k < plan.states.size(); ++k)
        plan.path.push_back(stateMiddle(plan.states[k]));
    _planned = plan;
    return plan.path;
}

bool World::nextLeg(Unit &u) {
    // Leg i + 1 (0x5f54c0, mode 3): from leg i's last node, the point its
    // curve heads for, to route point i + 2, point i + 3 its hint; the last
    // to the goal's node itself (mask -1), else into the point's tile and
    // layer (0xffffff). Its first node, leg i's last, skipped.
    while (u.routed() && u.legLeft == 0 && u.path.size() >= 2) {
        const bool last = u.path.size() == 2;
        std::vector<int32_t> leg;
        if (!fineLeg(u.pathStates[0], u.pathStates[1], last ? -1 : u.pathStates[2], last, u.slot, 0, leg)) {
            // (None: the move ends once its curve's window is driven out.)
            u.path.resize(1), u.pathStates.resize(1);
            return false;
        }
        u.legGoal = u.pathStates[1];
        u.path.erase(u.path.begin() + 1), u.pathStates.erase(u.pathStates.begin() + 1);
        std::vector<std::pair<float, float>> points;
        for (size_t k = 1; k < leg.size(); ++k)
            points.push_back(stateMiddle(leg[k]));
        u.path.insert(u.path.begin() + 1, points.begin(), points.end());
        u.pathStates.insert(u.pathStates.begin() + 1, leg.begin() + std::min<long>(1, long(leg.size())), leg.end());
        u.legLeft = int(points.size());
    }
    return true;
}

int World::spiral(int state) const {
    // From the node out (0x4fce90): rings round the point between it and
    // its south-west neighbours, each from its north-east corner south,
    // then west, north and east, 2r + 1 nodes a side; the first open on
    // its layer, within its tile; none, as it was.
    const int w = cellsWide();
    if (w <= 0 || _terrain.nodes.empty())
        return state;
    const int c = state / kLayers;
    const int l = state % kLayers;
    const int tx = c % w / kCellsPerTile;
    const int ty = c / w / kCellsPerTile;
    const TileNodes &n = _terrain.nodes[size_t(ty) * size_t(_terrain.width) + size_t(tx)];
    constexpr int kDdx[4] = {0, -1, 0, 1};
    constexpr int kDdy[4] = {-1, 0, 1, 0};
    for (int r = 0; r < kCellsPerTile; ++r) {
        int px = c % w % kCellsPerTile + r;
        int py = c / w % kCellsPerTile + r;
        for (int d = 0; d < 4; ++d)
            for (int k = 0; k <= 2 * r; ++k) {
                if (px >= 0 && py >= 0 && px < kCellsPerTile && py < kCellsPerTile && n.open(l, px, py))
                    return ((ty * kCellsPerTile + py) * w + tx * kCellsPerTile + px) * kLayers + l;
                px += kDdx[d], py += kDdy[d];
            }
    }
    return state;
}

std::vector<int32_t> World::coarseRoute(int start, int goal, int slot, const std::vector<int32_t> *shut) const {
    // The coarse planner (0x4f6950 mode 2, class 0x4fcfd0; mode 6 with the
    // move's shut crossings, 0x4fe1f0): an A* over (tile, layer), its
    // neighbours the layer's link slots (0x4fd3c0 -> 0x4fd4a0): an edge's
    // segment into the facing tile, onto the facing segment's layer, at the
    // slot's cost and the facing segment's; or another of the tile's layers
    // at the slot's. Its estimate 1024 x the tiles' distance (0x4fc310), an
    // open list by estimate, new or bettered ones ahead of equal ones
    // (0x4fc600, 0x4fc510), the closed never opened again.
    const int w = cellsWide();
    const int tw = _terrain.width;
    const int th = _terrain.height;
    if (w <= 0 || _terrain.nodes.empty() || start < 0 || goal < 0)
        return {};
    if (slot >= 0)
        refreshBuildingCells();
    const size_t areas = size_t(tw) * size_t(th) * kLayers;
    const size_t blocksWide = size_t(tw + 1) / 2;
    if (_coarseG.size() != areas) {
        _coarseG.assign(areas, 0), _coarseFrom.assign(areas, -1), _coarseAt.assign(areas, 0);
        _coarseStamp.assign(areas, 0), _coarseShut.assign(areas, 0), _coarseSeq.assign(areas, 0);
        _blockStamp.assign(blocksWide * size_t(th + 1) / 2, 0);
        _tileStamp.assign(size_t(tw) * size_t(th), 0), _tileRefused.assign(size_t(tw) * size_t(th), 0);
        _coarseSearch = 0;
    }
    if (++_coarseSearch == 0) {
        for (auto *v : {&_coarseStamp, &_coarseShut, &_blockStamp, &_tileStamp})
            std::fill(v->begin(), v->end(), 0);
        _coarseSearch = 1;
    }
    const uint32_t stamp = _coarseSearch;
    const int gc = goal / kLayers;
    const int gTile = (gc / w / kCellsPerTile) * tw + gc % w / kCellsPerTile;
    const int gArea = areaOf(goal);
    // A tile refused (0x4fc390): with no layers, or under another side's
    // intact building (0x4fbb30), the goal's too.
    auto refused = [&](int tile) {
        if (_tileStamp[size_t(tile)] == stamp)
            return _tileRefused[size_t(tile)] != 0;
        _tileStamp[size_t(tile)] = stamp;
        bool no = _terrain.nodes[size_t(tile)].layers == 0;
        if (!no && slot >= 0 && !_buildingCells.empty()) {
            const int x0 = tile % tw * kCellsPerTile;
            const int y0 = tile / tw * kCellsPerTile;
            for (int y = y0; y < y0 + kCellsPerTile && !no; ++y)
                for (int x = x0; x < x0 + kCellsPerTile && !no; ++x) {
                    const uint32_t m = _buildingCells[size_t(y) * size_t(w) + size_t(x)] & 0xffff;
                    if (m) {
                        const BuildingMark &b = _buildingMarks[m - 1];
                        no = b.slot != slot && !b.breached;
                    }
                }
        }
        _tileRefused[size_t(tile)] = no;
        return no;
    };
    // Its budget (0x4fd1b0, 0x4fc9ed): (blocks wide x high) / 8 blocks
    // touched (a node made in one), after which the open nodes are still
    // looked at but none opened any more.
    const int budget = (tw / 2) * (th / 2) / 8;
    int touched = 0;
    auto touch = [&](int tile) {
        const size_t b = size_t(tile / tw / 2) * blocksWide + size_t(tile % tw / 2);
        if (_blockStamp[b] != stamp)
            _blockStamp[b] = stamp, ++touched;
    };
    auto estimate = [&](int tile) {
        const double dx = tile % tw - gTile % tw;
        const double dy = tile / tw - gTile / tw;
        return int(1024.0 * std::sqrt(dx * dx + dy * dy));
    };
    auto isShut = [&](int a, int b) {
        if (!shut)
            return false;
        for (size_t k = 0; k + 1 < shut->size(); k += 2)
            if ((*shut)[k] == a && (*shut)[k + 1] == b)
                return true;
        return false;
    };
    using Entry = std::tuple<int, int64_t, int>; // estimate, -(when queued), area
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    uint32_t seq = 0;
    const int sa = areaOf(start);
    const int sc = start / kLayers;
    _coarseStamp[size_t(sa)] = stamp, _coarseG[size_t(sa)] = 0, _coarseFrom[size_t(sa)] = -1;
    _coarseAt[size_t(sa)] = uint8_t(sc / w % kCellsPerTile * kCellsPerTile + sc % w % kCellsPerTile);
    _coarseSeq[size_t(sa)] = ++seq;
    touch(sa / kLayers);
    open.push({estimate(sa / kLayers), -int64_t(seq), sa});
    int reached = -1;
    while (!open.empty()) {
        const auto [f, when, a] = open.top();
        open.pop();
        if (_coarseShut[size_t(a)] == stamp || _coarseSeq[size_t(a)] != uint32_t(-when))
            continue;
        _coarseShut[size_t(a)] = stamp;
        // (Its goal: the goal's tile and layer, the mask 0xffffff.)
        if (a == gArea) {
            reached = a;
            break;
        }
        if (touched >= budget)
            continue;
        const int tile = a / kLayers;
        const int l = a % kLayers;
        const int tx = tile % tw;
        const int ty = tile / tw;
        const TileNodes &here = _terrain.nodes[size_t(tile)];
        // (A tile with no link costs at all - made up, not a map's - links
        // by its segments' layers.)
        bool costs = false;
        for (const auto &e : here.edgeCost[size_t(l)])
            costs = costs || e[0] != 0 || e[1] != 0;
        for (int m = 0; m < kLayers; ++m)
            costs = costs || here.layerCost[size_t(l * kLayers + m)] != 0;
        auto relax = [&](int b, int cost, uint8_t at) {
            if (isShut(a, b))
                return;
            touch(b / kLayers);
            const int g = _coarseG[size_t(a)] + cost;
            if (_coarseStamp[size_t(b)] == stamp) {
                if (_coarseShut[size_t(b)] == stamp || g >= _coarseG[size_t(b)])
                    return;
            } else {
                _coarseStamp[size_t(b)] = stamp;
                _coarseAt[size_t(b)] = at;
            }
            _coarseG[size_t(b)] = g, _coarseFrom[size_t(b)] = a, _coarseSeq[size_t(b)] = ++seq;
            open.push({g + estimate(b / kLayers), -int64_t(seq), b});
        };
        constexpr int kDdx[4] = {0, 1, 0, -1};
        constexpr int kDdy[4] = {-1, 0, 1, 0}; // S, E, N, W
        for (int e = 0; e < 4; ++e)
            for (int sg = 0; sg < 2; ++sg) {
                const int cost = here.edgeCost[size_t(l)][size_t(e)][size_t(sg)];
                if (cost == 0 && (costs || here.edgeLayer[size_t(e)][size_t(sg)] != l))
                    continue;
                const int nx = tx + kDdx[e];
                const int ny = ty + kDdy[e];
                if (nx < 0 || ny < 0 || nx >= tw || ny >= th || refused(ny * tw + nx))
                    continue;
                const TileNodes &there = _terrain.nodes[size_t(ny * tw + nx)];
                const int facing = (e + 2) % 4;
                const int lands = there.edgeLayer[size_t(facing)][size_t(sg)];
                if (lands < 0 || lands >= kLayers)
                    continue;
                // (Its point the tile's middle node, (4, 4).)
                relax((ny * tw + nx) * kLayers + lands, cost + there.segmentCost[size_t(facing)][size_t(sg)],
                      uint8_t(4 * kCellsPerTile + 4));
            }
        for (int m = 0; m < kLayers; ++m) {
            const int cost = here.layerCost[size_t(l * kLayers + m)];
            if (m == l || (cost == 0 && (costs || !(here.links >> (l * kLayers + m) & 1))))
                continue;
            relax(tile * kLayers + m, cost, _coarseAt[size_t(a)]); // (its point where it was)
        }
    }
    if (reached < 0)
        return {};
    // Its points (0x4fd050): each node's, moved onto an open node of its
    // layer (0x4fce90), the start first; then the goal, unless the last is
    // it already.
    std::vector<int32_t> route;
    for (int a = reached; a >= 0; a = _coarseFrom[size_t(a)]) {
        const int tile = a / kLayers;
        const int at = _coarseAt[size_t(a)];
        const int cell =
            (tile / tw * kCellsPerTile + at / kCellsPerTile) * w + tile % tw * kCellsPerTile + at % kCellsPerTile;
        route.push_back(cell * kLayers + a % kLayers);
    }
    std::reverse(route.begin(), route.end());
    const int last = route.back();
    const int exact = goal;
    for (int32_t &p : route)
        p = spiral(p);
    if (last != exact || route.size() < 2)
        route.push_back(exact);
    return route;
}

bool World::fineLeg(int start, int goal, int hint, bool exact, int slot, int avoiding,
                    std::vector<int32_t> &out) const {
    // The fine planner (0x4f6950 mode 3, class 0x4fe3c0; mode 5 with the
    // reservation hook, 0x4ff300): a window of the start's tile on the
    // start's layer and the goal's tile on the goal's (0x4fecf0 ->
    // 0x4ff1d0, two neighbouring tiles' node masks); steps to the eight
    // neighbours (0x4fea20), a node in the start's mask on its layer, else
    // in the goal's on that, straight 0x400 and diagonal 0x5a8, no more;
    // its estimate the straight distance in 1024ths of a node to the hint,
    // else the goal (the table 0x4fc100 read by 0x4fec50); the open list by
    // estimate, new ones ahead of equal ones (0x4fc600); a node, once
    // reached, never reached again (the window's bits, 0x4fea07); done on
    // taking from the list one in the goal's tile and layer, or with exact
    // on the goal's node (the mask, 0x4fc9cb).
    out.clear();
    const int w = cellsWide();
    const int h = cellsHigh();
    if (w <= 0 || h <= 0 || _terrain.nodes.empty() || start < 0 || goal < 0)
        return false;
    // Start and goal each moved onto an open node of its tile's layer first
    // (0x4fce90, as 0x4fe600 and 0x4fe530 both begin).
    start = spiral(start), goal = spiral(goal);
    const int sl = start % kLayers;
    const int gl = goal % kLayers;
    int sc = start / kLayers;
    int gc = goal / kLayers;
    const int stx = sc % w / kCellsPerTile;
    const int sty = sc / w / kCellsPerTile;
    const int gtx = gc % w / kCellsPerTile;
    const int gty = gc / w / kCellsPerTile;
    if (std::abs(gtx - stx) > 1 || std::abs(gty - sty) > 1)
        return false; // (the window holds the start's tile and a neighbour)
    // The masks (0x4ff1d0): a tile's node rows on the layer. Another side's
    // intact building closes nothing here (its block's record isn't its
    // side's: the plain rows; the coarse route keeps out of its tiles).
    // One's own or a breached one: the game's mask for a tile it stands on is
    // a fixed pattern (0x65e378), its block's outer ring open, the rest
    // closed whatever the ground; Reluva's closes its footprint but that
    // ring, not entered but from a node so closed (so a unit inside one gets
    // out). (The game's pattern as it is holds J4's Metar patrols up for
    // good: two of them meet head on inside a pattern-closed patch (a patrol
    // waypoint in the security centre's footprint, 410,468; one in a Metar
    // turret's tile, 314,276), reached by a lead-out; each one's start there
    // is closed, so its leg's lead-in turns the reservation hook off (0x4ff280
    // with +0x194 set), its re-plan "succeeds" through the other and the
    // step's own test (0x4f9d50) refuses it again, never reaching 0x5f5710.
    // The game's rules give the same unless its blocks' building records
    // cover less than Reluva's marks; not followed till that's settled.)
    if (slot >= 0)
        refreshBuildingCells();
    auto openIn = [&](int tx, int ty, int l, int cx, int cy) {
        if (cx < 0 || cy < 0 || cx >= w || cy >= h || cx / kCellsPerTile != tx || cy / kCellsPerTile != ty)
            return false;
        return _terrain.nodes[size_t(ty) * size_t(_terrain.width) + size_t(tx)].open(l, cx % kCellsPerTile,
                                                                                     cy % kCellsPerTile);
    };
    auto ownClosed = [&](int cell) {
        if (slot < 0 || _buildingCells.empty())
            return false;
        const uint32_t c = _buildingCells[size_t(cell)];
        if ((c & 0xffff) == 0 || !(c >> 16 & 1) || (c >> 17 & 1))
            return false;
        const BuildingMark &b = _buildingMarks[(c & 0xffff) - 1];
        return b.slot == slot || b.breached;
    };
    auto inStart = [&](int cx, int cy) { return openIn(stx, sty, sl, cx, cy); };
    auto inGoal = [&](int cx, int cy) { return openIn(gtx, gty, gl, cx, cy); };
    // A start (0x4fee10), or with no hint a goal (0x4fefe0), not open in its
    // mask: the nearest open node straight east, west, north or south within
    // its tile, seven at most (the nearer first; east, then west, north,
    // south at one distance).
    auto nearestOpen = [&](int x, int y, const auto &in, int &bx, int &by) {
        int best = 0;
        bx = by = 0;
        for (int d = kCellsPerTile - 1; d >= 1; --d)
            for (const auto &[dx, dy] : {std::pair{0, -1}, {0, 1}, {-1, 0}, {1, 0}})
                if (in(x + dx * d, y + dy * d))
                    best = d, bx = dx, by = dy;
        return best;
    };
    // The start's: the nodes from it to there first (the lead-in).
    int sx = sc % w;
    int sy = sc / w;
    bool led = false;
    if (!inStart(sx, sy)) {
        int bx = 0;
        int by = 0;
        const int best = nearestOpen(sx, sy, inStart, bx, by);
        for (int k = 0; k < best; ++k)
            out.push_back(((sy + by * k) * w + sx + bx * k) * kLayers + sl);
        if (best > 0)
            sx += bx * best, sy += by * best, sc = sy * w + sx, led = true;
    }
    // The goal's (no hint: the plain planner, 0x4fe600): the search goes to
    // there, and the path then walks back into the goal (the lead-out,
    // 0x4fe720).
    std::vector<int32_t> leadOut;
    if (hint < 0 && !inGoal(gc % w, gc / w)) {
        int bx = 0;
        int by = 0;
        const int gx0 = gc % w;
        const int gy0 = gc / w;
        if (const int best = nearestOpen(gx0, gy0, inGoal, bx, by); best > 0) {
            for (int k = best - 1; k >= 0; --k)
                leadOut.push_back(((gy0 + by * k) * w + gx0 + bx * k) * kLayers + gl);
            gc = (gy0 + by * best) * w + gx0 + bx * best;
        }
    }
    // (Going round others, mode 5: each node it would take tested against
    // the others' reservations, 0x4ff280 -> 0x4fa0f0, its start too (the
    // start node's making, 0x4fe870); none of it if the start had to be
    // moved onto an open node first.)
    auto free = [&](int cell, int l) { return !avoiding || led || !reservedNear(cell, avoiding, l); };
    if (sc == gc && (inStart(sx, sy) ? sl : gl) == gl && (inStart(sx, sy) || inGoal(sx, sy))) {
        // (Its node the goal's: the start and the goal, 0x4fca00.)
        if (!free(sc, gl))
            return out.clear(), false;
        out.push_back(sc * kLayers + gl), out.push_back(sc * kLayers + gl);
        out.insert(out.end(), leadOut.begin(), leadOut.end());
        return true;
    }
    const int toward = hint >= 0 ? hint / kLayers : gc;
    const int hx = toward % w;
    const int hy = toward / w;
    auto estimate = [&](int cx, int cy) {
        const double dx = cx - hx;
        const double dy = cy - hy;
        return int(1024.0 * std::sqrt(dx * dx + dy * dy));
    };
    // The window: the start's tile and its eight neighbours.
    constexpr int kSpan = 3 * kCellsPerTile;
    const int ox = (stx - 1) * kCellsPerTile;
    const int oy = (sty - 1) * kCellsPerTile;
    std::array<int16_t, kSpan * kSpan> seen;
    seen.fill(-1);
    struct Node {
        int cell;
        int layer;
        int g;
        int from;
    };
    std::vector<Node> nodes;
    using Entry = std::tuple<int, int, int>; // estimate, -(when queued), node
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    const int startLayer = inStart(sx, sy) ? sl : inGoal(sx, sy) ? gl : -1;
    if (startLayer < 0 || !free(sc, startLayer))
        return out.clear(), false;
    nodes.push_back({sc, startLayer, 0, -1});
    seen[size_t((sy - oy) * kSpan + sx - ox)] = 0;
    open.push({estimate(sx, sy), 0, 0});
    const int gTile = gty * _terrain.width + gtx;
    int reached = -1;
    while (!open.empty()) {
        const int i = std::get<2>(open.top());
        open.pop();
        const Node n = nodes[size_t(i)];
        const int cx = n.cell % w;
        const int cy = n.cell / w;
        if (n.layer == gl &&
            (exact ? n.cell == gc : (cy / kCellsPerTile) * _terrain.width + cx / kCellsPerTile == gTile)) {
            reached = i;
            break;
        }
        // (Its neighbours east to west, each south to north.)
        for (int dx = 1; dx >= -1; --dx)
            for (int dy = -1; dy <= 1; ++dy) {
                if (dx == 0 && dy == 0)
                    continue;
                const int nx = cx + dx;
                const int ny = cy + dy;
                if (nx < ox || ny < oy || nx >= ox + kSpan || ny >= oy + kSpan)
                    continue;
                int16_t &at = seen[size_t((ny - oy) * kSpan + nx - ox)];
                if (at >= 0)
                    continue;
                const int layer = inStart(nx, ny) ? sl : inGoal(nx, ny) ? gl : -1;
                const int cell = ny * w + nx;
                if (layer < 0 || (ownClosed(cell) && !ownClosed(n.cell)) || !free(cell, layer))
                    continue;
                at = int16_t(nodes.size());
                const int g = n.g + (dx != 0 && dy != 0 ? 0x5a8 : 0x400);
                nodes.push_back({cell, layer, g, i});
                open.push({g + estimate(nx, ny), -int(nodes.size()), int(nodes.size()) - 1});
            }
    }
    if (reached < 0)
        return out.clear(), false;
    std::vector<int32_t> way;
    for (int i = reached; i >= 0; i = nodes[size_t(i)].from)
        way.push_back(nodes[size_t(i)].cell * kLayers + nodes[size_t(i)].layer);
    out.insert(out.end(), way.rbegin(), way.rend());
    out.insert(out.end(), leadOut.begin(), leadOut.end());
    return true;
}

// A tick of the projectiles in flight: each moves on (a pulse from its
// shooter's muzzle as the turret now stands, a bolt straight on, a shell
// along its arc) and strikes the first object its path crossed this tick
// that isn't its shooter's side (nor a bee, unarmed APC or effect), or
// the ground (nothing), or runs out.
int World::areaOf(int state) const {
    const int w = cellsWide();
    if (w <= 0)
        return 0;
    const int cell = state / kLayers;
    const int tx = cell % w / kCellsPerTile;
    const int ty = cell / w / kCellsPerTile;
    return (ty * _terrain.width + tx) * kLayers + state % kLayers;
}

void World::occupy(std::pair<int, int> cell) {
    // (A cell first occupied joins the end of the index's list of cells,
    // 0x5f3ad0.)
    if (std::find(_cellOrder.begin(), _cellOrder.end(), cell) == _cellOrder.end())
        _cellOrder.push_back(cell);
}

bool World::flyOne(Projectile &p) {
    ++p.age;
    p.px = p.x, p.py = p.y, p.pz = p.z;
    bool done = false;
    if (p.kind == WeaponKind::kArtillery) {
        p.x += p.vx, p.y += p.vy, p.z += p.vz - kGravity / 2; // an exact parabola
        p.vz -= kGravity;
        done = p.age >= kShellLife;
    } else if (p.kind == WeaponKind::kSingle) {
        p.x += p.dx * p.speed, p.y += p.dy * p.speed, p.z += p.vz * p.speed;
        done = float(p.age) * p.speed >= p.range;
    } else {
        if (const Unit *s = unit(p.from))
            p.ox = s->x, p.oy = s->y;
        const float run = std::min(float(p.age) * p.speed, p.range);
        const float oz = groundAt(p.ox, p.oy);
        p.px = p.ox + p.dx * (run - p.speed), p.py = p.oy + p.dy * (run - p.speed);
        p.pz = oz + p.vz * (run - p.speed);
        p.x = p.ox + p.dx * run, p.y = p.oy + p.dy * run, p.z = oz + p.vz * run;
        done = run >= p.range;
    }
    // What this tick's path hits (STNW.exe's query, 0x5ca730): of the
    // objects in the spatial index's cells the path's box covers, those
    // not its shooter's side's, but bees, unarmed APCs and effects,
    // whose middle is within its radius of that box, and whose sphere
    // (its radius round where it stands) the path crosses in three
    // dimensions, its ends stretched a quarter each way (0x5ca870): the
    // first in the index's order (0x5ca847): its cells row by row (y,
    // then x), each cell's oldest entry first.
    const float sx = p.x - p.px;
    const float sy = p.y - p.py;
    const float len2 = sx * sx + sy * sy;
    Unit *hit = nullptr;
    float best = 2;
    const auto [cx0, cy0] = indexCell(std::min(p.px, p.x), std::min(p.py, p.y));
    const auto [cx1, cy1] = indexCell(std::max(p.px, p.x), std::max(p.py, p.y));
    auto before = [](const Unit &a, const Unit &b) {
        return std::tie(a.cellY, a.cellX, a.cellEntry) < std::tie(b.cellY, b.cellX, b.cellEntry);
    };
    for (Unit &v : _units) {
        if (v.hp <= 0 || v.id == p.from || v.slot == p.fromSlot || (classOf(v) & kNotHit))
            continue;
        if (v.cellX < cx0 || v.cellX > cx1 || v.cellY < cy0 || v.cellY > cy1 || (hit && !before(v, *hit)))
            continue;
        const float r = radiusOf(v);
        if (v.x < std::min(p.px, p.x) - r || v.x > std::max(p.px, p.x) + r || v.y < std::min(p.py, p.y) - r ||
            v.y > std::max(p.py, p.y) + r)
            continue;
        const float sz = p.z - p.pz;
        const float vz = groundAt(v.x, v.y) - p.pz;
        const float l2 = len2 + sz * sz;
        const float f = l2 > 0 ? std::clamp(((v.x - p.px) * sx + (v.y - p.py) * sy + vz * sz) / l2, -0.25f, 1.25f) : 0;
        const float ex = p.px + sx * f - v.x;
        const float ey = p.py + sy * f - v.y;
        const float ez = sz * f - vz;
        if (ex * ex + ey * ey + ez * ez > r * r)
            continue;
        hit = &v, best = f; // (where along the path it's struck: the hit's place)
    }
    if (hit) {
        // (A building still going up takes no harm.)
        if (hit->built >= 1)
            hit->hp -= _damage ? _damage(*hit, p.damage) : p.damage;
        hit->attackedTick = _tick;
        WorldEvent e;
        e.kind = WorldEvent::kHit;
        e.from = p.from, e.to = hit->id;
        e.fromSlot = p.fromSlot, e.toSlot = hit->slot;
        e.x0 = e.x1 = p.px + sx * std::clamp(best, 0.0f, 1.0f), e.y0 = e.y1 = p.py + sy * std::clamp(best, 0.0f, 1.0f);
        e.weapon = p.kind;
        _events.push_back(std::move(e));
        return false;
    }
    if (p.kind == WeaponKind::kArtillery && p.z < groundAt(p.x, p.y)) {
        // Into the ground: it bursts where its last tick's way met it
        // (STNW.exe's shell, 0x5fda30: its z at or under the ground,
        // 0x5cab30, the meeting point found along that way, 0x4f7a90,
        // a ground burst there, 0x84), harming nothing: a shell harms
        // only what it strikes. On a hillside before its target it
        // bursts there, as the game's do (J9's Metar artillery under
        // the plateau, its high arc short of the top).
        float lo = 0;
        float hi = 1;
        for (int k = 0; k < 12; ++k) {
            const float m = (lo + hi) / 2;
            if (p.pz + (p.z - p.pz) * m < groundAt(p.px + (p.x - p.px) * m, p.py + (p.y - p.py) * m))
                hi = m;
            else
                lo = m;
        }
        WorldEvent e;
        e.kind = WorldEvent::kBurst;
        e.from = p.from, e.fromSlot = p.fromSlot;
        e.x0 = e.x1 = p.px + (p.x - p.px) * hi, e.y0 = e.y1 = p.py + (p.y - p.py) * hi;
        e.weapon = p.kind;
        _events.push_back(std::move(e));
        return false;
    }
    if (done && p.kind != WeaponKind::kArtillery) {
        // A pulse or bolt at the end of its flight, having struck nothing,
        // ends there in a flash (a recording: a phaser's miss flies on past
        // its target and flashes where it ends).
        WorldEvent e;
        e.kind = WorldEvent::kBurst;
        e.from = p.from, e.fromSlot = p.fromSlot;
        e.x0 = e.x1 = p.x, e.y0 = e.y1 = p.y;
        e.weapon = p.kind;
        _events.push_back(std::move(e));
    }
    return !done;
}

void World::syncState(save::Serializer &s) {
    s(_stances)(_events)(
        _projectiles)(_tickClock)(_tick)(_units)(_groups)(_nextId)(_knockedDown)(_laagers)(_cellClock)(_cellOrder)(_held)(_holdClock);
    // (Its paths' generation, which what remembers a failed path checks
    // against: AiSides::noWay_.)
    uint32_t generation = _pathGeneration;
    s(generation);
    if (s.loading()) {
        _heldBy.clear();
        for (const Unit &u : _units)
            for (const int c : u.holds)
                _heldBy.emplace(c, u.id);
    }
    if (s.loading()) {
        // The decor knocked down so far, on the nodes as the map has them.
        if (_knockedDown.size() > size_t(std::max(0, _terrain.width * _terrain.height)))
            s.fail("too many blocks knocked down"), _knockedDown.clear();
        _terrain.nodes = _nodesAtStart;
        for (const auto &[bx, by] : _knockedDown)
            openDecor(bx, by);
        pathInputsChanged();
        _pathGeneration = generation; // (the caches are new; the count goes on as saved)
        // Every id one handed out before (the index has a place for each
        // up to the next; a damaged save's mustn't make it huge).
        if (_nextId < 1 || _nextId > kMaxIds)
            s.fail("a unit count out of range");
        for (const Unit &u : _units)
            if (u.id < 1 || u.id >= _nextId)
                s.fail("a unit id out of range");
        if (!s.ok())
            _units.clear(), _nextId = 1;
        for (Unit &u : _units)
            u.lastHeading = u.heading, u.lastTurretYaw = u.turretYaw;
    }
    reindex();
}

} // namespace reluva::newworlds

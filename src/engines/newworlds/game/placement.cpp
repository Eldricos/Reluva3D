// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/placement.h"

#include "common/maths.h"

#include <cmath>
#include <map>

namespace reluva::newworlds {

namespace {

constexpr float kBlockSize = 16384;
constexpr float kQuarter = 4096;
// A unit's reserved box reaches this far past its middle.
constexpr float kUnitBox = 512;

// A block's occupancy: four bits a tile (its quarters), and the side
// whose building first stands in it (-1 none).
struct Cells {
    uint16_t bits = 0;
    int owner = -1;
};

// The bits a footprint at a snapped spot takes in its block.
uint16_t bitsOf(Footprint f, float x, float y) {
    const int tx = int(std::floor(x / kTile)) & 1;
    const int ty = int(std::floor(y / kTile)) & 1;
    const int tile = tx + 2 * ty;
    switch (f) {
    case Footprint::kBlock:
    case Footprint::kMine:
    case Footprint::kDevice:
        return 0xffff;
    case Footprint::kTile:
        return uint16_t(0xf << (4 * tile));
    case Footprint::kQuarter: {
        const int qx = std::fmod(x, kTile) >= kQuarter ? 1 : 0;
        const int qy = std::fmod(y, kTile) >= kQuarter ? 1 : 0;
        return uint16_t(1 << (4 * tile + qx + 2 * qy));
    }
    }
    return 0;
}

std::pair<int, int> blockOf(float x, float y) {
    return {int(std::floor(x / kBlockSize)), int(std::floor(y / kBlockSize))};
}

} // namespace

Footprint footprintOf(int type) {
    static const std::map<int, Footprint> kTypes = [] {
        std::map<int, Footprint> m;
        for (int t : {53, 26, 122, 51, 32, 66, 217, 27, 49, 73, 72, 126, 127, 158, 172, 178, 50, 182, 222, 74})
            m[t] = Footprint::kTile;
        for (int t : {80, 83, 54, 82, 81, 84, 316, 317, 21, 29, 69, 22, 30, 70, 198, 219, 220})
            m[t] = Footprint::kQuarter;
        for (int t = 276; t <= 288; ++t)
            m[t] = Footprint::kQuarter;
        for (int t : {45, 163, 52, 189, 65, 173})
            m[t] = Footprint::kMine;
        for (int t : {118, 207, 208}) // (class 0x200000: interface mode 7, 0x543450)
            m[t] = Footprint::kDevice;
        return m;
    }();
    const auto it = kTypes.find(type);
    return it == kTypes.end() ? Footprint::kBlock : it->second;
}

std::pair<float, float> snapped(Footprint f, float x, float y) {
    auto centre = [](float v, float size) { return (std::floor(v / size) + 0.5f) * size; };
    switch (f) {
    case Footprint::kBlock:
    case Footprint::kMine:
    case Footprint::kDevice:
        return {centre(x, kBlockSize), centre(y, kBlockSize)};
    case Footprint::kTile:
        return {centre(x, kTile), centre(y, kTile)};
    case Footprint::kQuarter:
        return {centre(x, kQuarter), centre(y, kQuarter)};
    }
    return {x, y};
}

std::pair<int, int> laagerBlock(const World &world, float x, float y, int slot) {
    const Terrain &t = world.terrain();
    const auto [hx, hy] = blockOf(x, y);
    const int blocksWide = t.width / 2;
    const int blocksHigh = t.height / 2;
    auto ownBuilding = [&](int bx, int by) {
        for (const Unit &u : world.units())
            if (u.building && u.hp > 0 && u.slot == slot && blockOf(u.x, u.y) == std::make_pair(bx, by))
                return true;
        return false;
    };
    auto fits = [&](int bx, int by) {
        if (bx <= 0 || by <= 0 || bx >= blocksWide - 1 || by >= blocksHigh - 1 || t.ground.empty())
            return false;
        // (Within 440000 of the map's middle, 0x61cf70, 0x61cf74.)
        const float mx = (float(bx) + 0.5f) * kBlockSize;
        const float my = (float(by) + 0.5f) * kBlockSize;
        if (std::abs(mx - float(blocksWide) * kBlockSize / 2) >= 440000 ||
            std::abs(my - float(blocksHigh) * kBlockSize / 2) >= 440000)
            return false;
        for (int i = 0; i < 4; ++i) {
            const uint8_t g = t.ground[size_t(2 * by + (i >> 1)) * size_t(t.width) + size_t(2 * bx + (i & 1))];
            if ((g & (kPadGround | kBuildGround)) != 0 || (g & kOpenGround) == 0)
                return false;
        }
        for (const Laager &l : world.laagers())
            if (l.bx == bx && l.by == by)
                return false;
        if (ownBuilding(bx, by) || ownBuilding(bx - 1, by) || ownBuilding(bx + 1, by) || ownBuilding(bx, by - 1) ||
            ownBuilding(bx, by + 1))
            return false;
        for (const Unit &u : world.units())
            if (u.hp > 0 && blockOf(u.x, u.y) == std::make_pair(bx, by) &&
                (u.building || std::none_of(world.laagers().begin(), world.laagers().end(), [&](const Laager &l) {
                     return std::find(l.place.begin(), l.place.end(), u.id) != l.place.end();
                 })))
                return false;
        // A way from it to the hub of under 40 nodes (0x4f6950, the tile
        // planner's mode 2, from the block's middle to the hub as the slot:
        // its count the tiles crossed + 2, about; none found, or too long,
        // the block is passed over).
        const auto path = world.findPathFor(slot, mx, my, x, y);
        if (path.empty() || maths::hypot(path.back().first - x, path.back().second - y) > 2 * kTile)
            return false;
        int crossed = 0;
        int tx = int(std::floor(mx / kTile));
        int ty = int(std::floor(my / kTile));
        for (const auto &[px, py] : path) {
            const int nx = int(std::floor(px / kTile));
            const int ny = int(std::floor(py / kTile));
            crossed += std::abs(nx - tx) + std::abs(ny - ty) > 0 ? 1 : 0;
            tx = nx, ty = ny;
        }
        return crossed + 2 < 40;
    };
    static constexpr int kStepX[] = {0, -1, 0, 1};
    static constexpr int kStepY[] = {-1, 0, 1, 0};
    for (int r = 0; r < 20; ++r) {
        int bx = hx + r;
        int by = hy + r;
        for (int side = 0; side < 4; ++side)
            for (int i = 0; i < 2 * r + 1; ++i) {
                bx += kStepX[side], by += kStepY[side];
                if (fits(bx, by))
                    return {bx, by};
            }
    }
    return {-1, -1};
}

LaagerPlace joinLaager(World &world, int slot, int id, float x, float y) {
    std::vector<Laager> &all = world.laagers();
    if (id > 0) // (one already in a group leaves its place)
        for (Laager &l : all)
            for (int &m : l.place)
                if (m == id)
                    m = 0;
    auto freeAt = [&](const Laager &l) {
        for (int i = 0; i < 16; ++i) {
            const int m = l.place[size_t(i)];
            if (m == 0)
                return i;
            if (m > 0)
                if (const Unit *u = world.unit(m); !u || u->hp <= 0)
                    return i;
        }
        return -1;
    };
    LaagerPlace at;
    for (size_t k = 0; k < all.size() && at.laager < 0; ++k)
        if (all[k].slot == slot)
            if (const int i = freeAt(all[k]); i >= 0)
                at.laager = int(k), at.place = i;
    if (at.laager < 0) {
        const auto [bx, by] = laagerBlock(world, x, y, slot);
        if (bx < 0) {
            at.x = x, at.y = y;
            return at;
        }
        all.push_back({slot, bx, by, {}});
        world.knockDown((float(bx) + 0.5f) * kBlockSize, (float(by) + 0.5f) * kBlockSize);
        at.laager = int(all.size()) - 1, at.place = 0;
    }
    Laager &l = all[size_t(at.laager)];
    l.place[size_t(at.place)] = id > 0 ? id : -1;
    std::tie(at.x, at.y) = l.spot(at.place);
    return at;
}

void setLaagerMember(World &world, const LaagerPlace &at, int id) {
    if (at.laager >= 0 && size_t(at.laager) < world.laagers().size() && at.place >= 0 && at.place < 16)
        world.laagers()[size_t(at.laager)].place[size_t(at.place)] = id;
}

PlaceFail placementTest(const World &world, int type, float x, float y, int slot,
                        const std::function<bool(int bx, int by)> &seen,
                        const std::function<bool(int bx, int by)> &deposit) {
    const Footprint f = footprintOf(type);
    const auto [sx, sy] = snapped(f, x, y);
    const auto [bx, by] = blockOf(sx, sy);
    const Terrain &t = world.terrain();
    const int blocksWide = t.width / 2;
    const int blocksHigh = t.height / 2;
    if (bx <= 0 || by <= 0 || bx >= blocksWide - 1 || by >= blocksHigh - 1)
        return PlaceFail::kEdge;
    // Within 440000 of the map's middle, both ways (0x61cf70, 0x61cf74: on a
    // 64-block map, blocks 5-58).
    if (std::abs(sx - float(blocksWide) * kBlockSize / 2) >= 440000 ||
        std::abs(sy - float(blocksHigh) * kBlockSize / 2) >= 440000)
        return PlaceFail::kEdge;
    auto colonyGround = [&](int gx, int gy) { // all four tiles pad or building ground (0x4fbfa0)
        if (t.ground.empty() || gx < 0 || gy < 0 || gx >= blocksWide || gy >= blocksHigh)
            return false;
        for (int i = 0; i < 4; ++i) {
            const uint8_t g = t.ground[size_t(2 * gy + (i >> 1)) * size_t(t.width) + size_t(2 * gx + (i & 1))];
            if ((g & (kPadGround | kBuildGround)) == 0)
                return false;
        }
        return true;
    };
    // A containment device: on any ground, but none of the eight blocks
    // round it a colony's (0x4f9100).
    if (f == Footprint::kDevice)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if ((dx || dy) && colonyGround(bx + dx, by + dy))
                    return PlaceFail::kGround;
    // The ground: a block's four tiles all building ground (a mine's all
    // open ground, none of it building ground); a quarter anywhere.
    // (A map without its tiles' flags takes anything.)
    if (f != Footprint::kQuarter && f != Footprint::kDevice && !t.ground.empty()) {
        for (int i = 0; i < 4; ++i) {
            const int tx = 2 * bx + (i & 1);
            const int ty = 2 * by + (i >> 1);
            const uint8_t g = t.ground[size_t(ty) * size_t(t.width) + size_t(tx)];
            const bool build = (g & (kPadGround | kBuildGround)) != 0;
            const bool open = (g & kOpenGround) != 0;
            if (f == Footprint::kMine ? build || !open : !build)
                return PlaceFail::kGround;
        }
    }
    if (seen && !seen(bx, by) && f != Footprint::kDevice)
        return PlaceFail::kUnseen;
    // What already stands in the block (sites too).
    Cells cells;
    for (const Unit &u : world.units()) {
        if (!u.building || u.hp <= 0 || blockOf(u.x, u.y) != std::make_pair(bx, by))
            continue;
        const Footprint uf = footprintOf(u.type);
        const auto [ux, uy] = snapped(uf, u.x, u.y);
        cells.bits |= bitsOf(uf, ux, uy);
        if (cells.owner < 0)
            cells.owner = u.slot;
    }
    const uint16_t want = bitsOf(f, sx, sy);
    if ((cells.bits & want) != 0 || (f != Footprint::kBlock && f != Footprint::kMine && f != Footprint::kDevice &&
                                     cells.owner >= 0 && cells.owner != slot))
        return PlaceFail::kTaken;
    // No unit in the way (0x4fa0f0, 0x4fba00): a ground vehicle's box (its
    // radius) overlapping the footprint's (its half-width), among those in
    // the spot's block and one block beside it each way, the side the
    // footprint reaches nearest (a block's: the -x and -y ones). Only
    // what the game keeps in its blocks' lists (class 0x4540100): not
    // buildings, bees, the unarmed APC or craft.
    const float probe = f == Footprint::kBlock ? 8192.0f : f == Footprint::kQuarter ? 2048.0f : 4096.0f;
    const float px = f == Footprint::kQuarter ? sx - kUnitBox : sx;
    const float py = f == Footprint::kQuarter ? sy - kUnitBox : sy;
    const float cx = (float(bx) + 0.5f) * kBlockSize;
    const float cy = (float(by) + 0.5f) * kBlockSize;
    const int nx = px - probe - kUnitBox < cx - kBlockSize / 2   ? bx - 1
                   : px + probe + kUnitBox > cx + kBlockSize / 2 ? bx + 1
                                                                 : bx;
    const int ny = py - probe - kUnitBox < cy - kBlockSize / 2   ? by - 1
                   : py + probe + kUnitBox > cy + kBlockSize / 2 ? by + 1
                                                                 : by;
    for (const Unit &u : world.units()) {
        if (u.building || u.flies || u.hp <= 0 || u.name == "unarmed-apc" || u.name.find("bee") != std::string::npos)
            continue;
        const auto [ux, uy] = blockOf(u.x, u.y);
        if (!((ux == bx && uy == by) || (ux == nx && uy == by) || (ux == bx && uy == ny)))
            continue;
        const float reach = probe + world.radiusOf(u);
        if (std::abs(u.x - px) < reach && std::abs(u.y - py) < reach)
            return PlaceFail::kUnits;
    }
    // A mine (and a containment device) refuses a block reserved for a
    // colony's parking group (0x4fbe30, 0x4fbf70: the block's byte 8).
    if (f == Footprint::kMine || f == Footprint::kDevice)
        for (const Laager &l : world.laagers())
            if (l.bx == bx && l.by == by)
                return PlaceFail::kTaken;
    if (f == Footprint::kMine && deposit && !deposit(bx, by))
        return PlaceFail::kDeposit;
    return PlaceFail::kNone;
}

int placementBlocker(const World &world, int type, float x, float y) {
    const Footprint f = footprintOf(type);
    const auto [sx, sy] = snapped(f, x, y);
    const uint16_t want = bitsOf(f, sx, sy);
    for (const Unit &u : world.units()) {
        if (!u.building || u.hp <= 0 || blockOf(u.x, u.y) != blockOf(sx, sy))
            continue;
        const Footprint uf = footprintOf(u.type);
        const auto [ux, uy] = snapped(uf, u.x, u.y);
        if (bitsOf(uf, ux, uy) & want)
            return u.id;
    }
    return 0;
}

} // namespace reluva::newworlds

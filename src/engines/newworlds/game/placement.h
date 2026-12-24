// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/world.h"

#include <functional>
#include <utility>

namespace reluva::newworlds {

// Where a building may go (docs/engines/newworlds/systems/construction.md#building-placement): the game's one test,
// for the player's hologram and the AI's build orders alike. Each type has
// a footprint: a whole block, one of its four tiles, or a quarter of a
// tile (turrets, shield and power generators); mines take a block of open
// ground. The spot snaps to its footprint's middle.
// (Device: a containment device, STNW.exe's third kind, 0x4f9100: a block
// of its own, wholly empty, on any ground but not beside a colony's.)
enum class Footprint { kBlock, kTile, kQuarter, kMine, kDevice };
Footprint footprintOf(int type);
std::pair<float, float> snapped(Footprint f, float x, float y);

enum class PlaceFail { kNone, kEdge, kGround, kUnseen, kTaken, kUnits, kDeposit };

// Whether a building of the type can go at (x, y) for a side (slot):
// inside the map, not in its outermost ring of blocks; a block or tile on
// building ground (all four of its block's tiles), a mine's on open
// ground; its block seen by the side now; its part of the block free (and
// the block no other side's); no unit standing in the way. seen(bx, by):
// the side sees the block; deposit(bx, by), for the player's mines: the
// block has ore (null: not asked).
PlaceFail placementTest(const World &world, int type, float x, float y, int slot,
                        const std::function<bool(int bx, int by)> &seen,
                        const std::function<bool(int bx, int by)> &deposit = {});

// The block a new parking group of the slot's takes (STNW.exe's ring
// search, 0x4f8800): from the block of (x, y), its hub's, rings 0-19 of a
// square half a block off it, each walked from (+r, +r) down, left, up and
// right; the first block within 440000 of the map's middle, not in its
// outer ring, its four tiles open ground with no pad or building ground,
// nothing built on it nor a building of the slot's beside it (four ways),
// no unit standing on it, no other group's, and a way from it to the hub
// of under 40 nodes (0x4f6950, the tile planner: about the tiles crossed
// + 2; Reluva counts its own path's). Its block, or (-1,
// -1).
std::pair<int, int> laagerBlock(const World &world, float x, float y, int slot);

// A vehicle given to its colony's Field Marshal (0x5e5040): the first of
// the slot's groups with a free place takes it, in its first free place
// (0x5e7080); none, a new group on laagerBlock round (x, y), its decor
// knocked down. The place (world units), or (x, y) itself when there's no
// block. id: the vehicle (one already in a group leaves its place first),
// or -1 to keep the place for one about to be placed there (then
// setLaagerMember).
struct LaagerPlace {
    int laager = -1;
    int place = -1;
    float x = 0;
    float y = 0;
};
LaagerPlace joinLaager(World &world, int slot, int id, float x, float y);
void setLaagerMember(World &world, const LaagerPlace &at, int id);

// The building standing (or going up) in the way of one at (x, y), or 0.
int placementBlocker(const World &world, int type, float x, float y);

} // namespace reluva::newworlds

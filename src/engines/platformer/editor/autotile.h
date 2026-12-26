// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/tileset.h"

#include <cstdint>
#include <vector>

namespace reluva::platformer {

/** A tile at a place of a plane. */
struct PlacedTile {
    int x = 0;
    int y = 0;
    uint16_t tile = 0;

    /** Equal when every field is. */
    bool operator==(const PlacedTile &) const = default;
};

/**
 * Which of a place's neighbours on the plane are the group's (TileGroup::has):
 * neighbour:: bits. Past the level's edges is the group's unless its edge
 * is open.
 */
uint8_t groupNeighbours(const Level &level, Plane plane, const TileGroup &group, int x, int y);

/** The group a tile is a piece of: `prefer` if it's one of its, else the first; null for none. */
const TileGroup *groupOf(const std::vector<TileGroup> &groups, uint16_t tile, const TileGroup *prefer = nullptr);

/**
 * The tiles round a place on a plane, for the letters of a group's rules:
 * past the level's edge, the tile at the nearest place inside it; `tiles`
 * gives what's solid and the groups.
 */
TileAround tilesAround(const Level &level, Plane plane, const TileSet &tiles, int x, int y);

/**
 * What painting with the groups does: the tiles put down, then each of them
 * and each place around them that's a group's piece given the tile its
 * group picks by its neighbours (docs/engines/platformer/systems/editor.md#tile-groups).
 * A place whose group has no rule for it keeps the tile it has.
 * @param tiles The game's tiles: their groups, and what's solid, for the rules' letters.
 * @param painted What's put down, in order, a later one at a place over an earlier; a tile of 0 erases.
 * @return The tiles that are to change, each place once, top row first; the level isn't changed.
 */
std::vector<PlacedTile> autotile(const Level &level, Plane plane, const TileSet &tiles, const TileGroup *prefer,
                                 const std::vector<PlacedTile> &painted);

/**
 * The tile a group's painted with, before its neighbours pick it: the first
 * tile of its first rule without letters, else of its first; 0 for a group of none.
 */
uint16_t groupTile(const TileGroup &group);

} // namespace reluva::platformer

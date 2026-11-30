// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::tpw {

/**
 * Which way a path cell's neighbours lie, as bits: its four sides, then
 * its four corners. On the park's grid north is y − 1, east x + 1.
 */
enum PathNeighbour : uint8_t {
    kPathN = 1,
    kPathE = 2,
    kPathS = 4,
    kPathW = 8,
    kPathNE = 16,
    kPathSE = 32,
    kPathSW = 64,
    kPathNW = 128,
};

/**
 * A path cell's texture, by its number in the world's texture table
 * (`terrain/<world>.tct`'s `PathTex`, as the game's saves number them),
 * and how many quarter turns clockwise it's laid.
 */
struct PathTile {
    size_t texture = 0;
    int turns = 0;
};

/**
 * The path textures' names by number from a world's texture table
 * (`PathTex`, "0 ns_squ1.tga"...), without their endings; empty where
 * the table has none. See docs/engines/tpw/games/simcoaster/systems/paths.md.
 */
std::vector<std::string> readPathTextures(const std::string &table);

/** Whether a texture number is one a path cell is drawn with. */
bool isPathTile(size_t texture);

/**
 * The texture a path cell is drawn with, by its neighbours: `neighbours`
 * has a side's bit where the path runs out that way, and a corner's
 * where that corner is filled with path. A corner between two sides
 * without its bit is notched with grass. Where several textures fit (the
 * straights, the edges), `roll` picks one.
 */
PathTile pathTileFor(uint8_t neighbours, uint32_t roll);

/** Whether a texture, so turned, fits those neighbours: one of those pathTileFor picks between. */
bool pathTileFits(uint8_t neighbours, const PathTile &tile);

} // namespace reluva::tpw

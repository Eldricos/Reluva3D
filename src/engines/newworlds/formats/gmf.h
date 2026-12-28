// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::newworlds {

// A .gmf map (chunk tag 0x11). See docs/engines/newworlds/formats/gmf.md; much of the
// format is still unknown and is skipped.
//
// A map is a grid of blocks; a block is 2 x 2 tiles; a tile is a ground model
// from the planet's archive (8192 x 8192 units).
struct GmfMap {
    static constexpr int kLayers = 5;
    struct Tile {
        uint32_t model = 0; // index of its ground model among the archive's .geo files
        // Bytes 12-15 of the record (STNW.exe's tile reader, 0x4f3440):
        // a u16 angle (65536 a turn; only quarter turns occur, so bits
        // 14-15 are the quarter), byte 14 the count of node layers (bits
        // 16-17 here) and byte 15 the pad flag (bit 24). Bytes 4-7 are
        // read and unused (0 throughout).
        uint32_t flags = 0;
        int rotation = 0; // quarter turns anticlockwise (bits 14-15 of flags)
        // What may stand on it (docs/engines/newworlds/systems/construction.md#building-placement; bytes 15-17):
        // the colonies' pad ground, natural building ground, open ground
        // (mines, and vehicles' rally places).
        bool padGround = false;
        bool buildGround = false;
        bool openGround = false;
        // Layers of terrain codes: 8 x 8 cells each, row by row from the
        // south, columns from the west (after the tile's rotation); 0 for
        // none, otherwise an index into the map's colour table. The first row
        // and column use other codes than the rest. They are the Tricorder's
        // terrain codes, one per scanner sheet (sheet k shows layer k, offset
        // by the fill's band: STNW.exe's bitmap builder 0x531a50), and used
        // nowhere else.
        std::array<uint8_t, kLayers * 64> layers{};
        // Its movement nodes (docs/engines/newworlds/systems/movement.md#movement-nodes): an 8 x 8 grid
        // of 1024-unit nodes on each of up to three walkable layers (flags
        // bits 16-17 give how many; two where a cliff divides the tile, three
        // on a bridge). walk[layer][row]: bit 7 - column the node open, rows
        // from the south, columns from the west, in map orientation.
        int walkLayers = 0;
        std::array<std::array<uint8_t, 8>, 3> walk{};
        // From its link record (type 21): which of its layers join each
        // other within the tile (bit layer * 3 + other; a bridge's deck and
        // the ground at its ends), and each edge's segments (edges 0 south,
        // 1 east, 2 north, 3 west; up to two, in order along the edge): the
        // layer reaching it (-1 no segment, -2 one no layer reaches) and
        // the cost of crossing there (0x80, 0x100 or 0x200). STNW.exe's
        // pathfinder crosses an edge from a tile's segment to the facing
        // edge's segment of the same number (0x4fd4e0).
        struct EdgeSegment {
            int8_t layer = -1;
            uint16_t cost = 0;
        };
        uint16_t layerLinks = 0;
        std::array<std::array<EdgeSegment, 2>, 4> edgeSegments{};
        // The links' own costs (0 none): each layer's to each edge's
        // segment, and each layer's to another (layer * 3 + other).
        // STNW.exe's planner sums a crossing's link cost and the facing
        // segment's (0x4fd4e0).
        std::array<std::array<std::array<uint16_t, 2>, 4>, 3> edgeLinkCost{};
        std::array<uint16_t, 9> layerLinkCost{};
    };
    struct Cell {
        uint16_t block = 0; // which block
        // Bits 12-15: a resource deposit's kind (1-6; 0 none; the third u16's
        // bits 12-15 always repeat it). Bits 0-11: 50-300 in steps of 12.5,
        // spread inside deposits (an amount?) and following the terrain
        // elsewhere (unknown).
        uint16_t value = 0;
        int deposit() const { return value >> 12; }
    };

    // An object placed on the map, from a grid cell's list: a u32 whose bits
    // 0-3 and 4-7 are its position (bits 3 and 7 the tile, 0-2 and 4-6 the
    // node), 8-11 a matrix index (into 16 the game sets to identity and
    // never changes: no effect), 12-16 its slot, 14-15 within that ("variant",
    // never read on its own), 17-18 its node layer, 19-22 its size
    // (decorScale), 23 present (clear: neither drawn nor solid; always set).
    struct Scenery {
        // its grid cell (block)
        uint16_t bx = 0;
        uint16_t by = 0;
        // within the block, on a 16 x 16 grid in map orientation
        uint8_t x = 0;
        uint8_t y = 0;
        uint8_t type = 0;    // icewrld: 1 trees, 0 rocks?, 2 bushes?, 4 frn_spec? (guesses)
        uint8_t size = 0;    // bits 19-22: its size, an index into decorScale
        uint8_t variant = 0; // bits 14-15 (part of the slot)
        uint8_t extra = 0;   // bits 8-11: the unused matrix index
        // Bits 12-16: its slot in the planet's decor set (STNW.exe's decor
        // tables, 0x65c404: 32 slots, the same model in each group of
        // four; decorModel() names it).
        uint8_t slot = 0;
    };

    // in blocks
    int width = 0;
    int height = 0;
    std::vector<Tile> tiles;
    std::vector<std::array<uint32_t, 4>> blocks; // four tile numbers each
    std::vector<Cell> cells;                     // width x height, row by row
    std::vector<Scenery> scenery;                // cell by cell, row by row
    // The colour table at the end of the file (the same in every icewrld
    // map), one RGB colour per terrain code; code 0 is magenta.
    std::vector<std::array<uint8_t, 3>> palette;
};

Error parseGmf(const std::vector<uint8_t> &data, GmfMap &out);

// The tile record at a tile position (x east, y north, from the map's
// south-west corner, 2 tiles per block), or -1 outside the map.
int tileAt(const GmfMap &map, int tx, int ty);

// A decor slot's model on a terrain (1 ice, 2 desert, 3 volcanic, 4 alpine,
// 5 red, 6 alien: the planets' order), as STNW.exe's decor tables give it:
// "bush", "rock", "frn_spec" or "tree" (the planet archive's .geo stem);
// "" for an unknown terrain.
const char *decorModel(int terrain, int slot);
// Its shadow's model, drawn under it ("tree_s", "rock_s"), from the decor
// shadow tables (0x65c6a0); "" for none (the desert has none at all).
const char *decorShadow(int terrain, int slot);

// A decor object's size (its scenery word's bits 19-22) as the scale
// STNW.exe draws its model at (the table at 0x65e130: 0.65 to 1.4, in
// steps of 0.05).
float decorScale(int size);
// A decor slot's far sprite: the texture set (lbp/txr/map/<terrain>/
// bush_l, rock_l, spec_l or tree_l) the game draws it as from 40960 units
// out (the low-detail table, 0x65c9bc); 0 for an unknown terrain.
uint32_t decorBillboard(int terrain, int slot);

// How a map's model numbers count its archive's .geo files (full names, in
// archive order): returns, per model number, an index into geoNames, or
// kNoModel for a number with no model. Not archive order (which differs per
// planet) but STNW.exe's tile tables (docs/engines/newworlds/formats/exe-tables.md#global-tables), the
// same for all six planets: base_01-16, hole_01, base_21, base_22, base_07,
// base_07, crack_03-06, base_07, crack_08, brid_01-02, ramp, hole_02,
// hole_03, concrete, base_17-20, base_23-26 (the alien world's 19, 20 and
// 25 alien_29, 27 and 28), then the planets' own models at 41-54 (balls,
// water, mountains, arch and needle, caves or lava fall, finger). A missing
// model leaves its place empty; one model may fill several places. Then
// the lod/ models, then any other main models (tree, rock, ...), both in
// archive order. "base" is the family numbered 01-26 (ice, alpin, des, vol,
// red, alien).
constexpr size_t kNoModel = size_t(-1);
std::vector<size_t> tileModelOrder(const std::vector<std::string> &geoNames);

} // namespace reluva::newworlds

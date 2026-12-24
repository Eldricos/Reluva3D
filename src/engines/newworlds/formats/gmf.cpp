// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/formats/bytes.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace reluva::newworlds {

namespace {

constexpr uint16_t kTileLinks = 21; // record types, in the order they're stored
constexpr uint16_t kTile = 20;
constexpr uint16_t kBlock = 19;
constexpr size_t kGridOffset = 18; // in a type-20 body, after its header values
constexpr size_t kCellEntrySize = 10;
constexpr size_t kPaletteSize = 1024;

using bytes::hex;
using bytes::Reader;

// A tile's link record (type 21; docs/engines/newworlds/systems/movement.md#movement-nodes): for each of
// three layers, six slots, each empty (02 and five ff), a link to an edge
// (00, the edge, the segment, a u32 cost) or to another of the tile's
// layers (01, the layer, a u32 cost); then for each edge two segments of
// five bytes, the layer (0x80 none) and a u32 cost, or five ff for none.
struct Links {
    uint16_t layerLinks = 0;
    std::array<std::array<std::array<uint16_t, 2>, 4>, 3> edgeLinkCost{};
    std::array<uint16_t, 9> layerLinkCost{};
    std::array<std::array<GmfMap::Tile::EdgeSegment, 2>, 4> edgeSegments{};
};
Error parseLinks(const std::vector<uint8_t> &data, size_t p, size_t length, Links &out) {
    const size_t end = p + length;
    auto has = [&](size_t n) { return p + n <= end; };
    for (int layer = 0; layer < 3; ++layer)
        for (int slot = 0; slot < 6; ++slot) {
            if (!has(6))
                return Error::fail("ends in its slots");
            if (data[p] == 2) {
                p += 6;
            } else if (data[p] == 0) {
                if (!has(7))
                    return Error::fail("ends in an edge link");
                const int edge = data[p + 1];
                const int seg = data[p + 2];
                if (edge < 4 && seg < 2)
                    out.edgeLinkCost[size_t(layer)][size_t(edge)][size_t(seg)] =
                        uint16_t(data[p + 3] | data[p + 4] << 8);
                p += 7;
            } else if (data[p] == 1) {
                const int other = data[p + 1];
                if (other < 3) {
                    out.layerLinks = uint16_t(out.layerLinks | 1 << (layer * 3 + other) | 1 << (other * 3 + layer));
                    out.layerLinkCost[size_t(layer * 3 + other)] = uint16_t(data[p + 2] | data[p + 3] << 8);
                }
                p += 6;
            } else {
                return Error::fail("slot of kind " + std::to_string(data[p]));
            }
        }
    for (int edge = 0; edge < 4; ++edge)
        for (int seg = 0; seg < 2; ++seg, p += 5) {
            if (!has(5))
                return Error::fail("ends in its edges");
            if (data[p] == 0xff)
                continue;
            GmfMap::Tile::EdgeSegment &s = out.edgeSegments[size_t(edge)][size_t(seg)];
            s.layer = int8_t(data[p] < 3 ? data[p] : -2);
            s.cost = uint16_t(data[p + 1] | data[p + 2] << 8);
        }
    if (p != end)
        return Error::fail(std::to_string(end - p) + " bytes left over");
    return Error::success();
}

} // namespace

// Layout: u16 counts of type-21, type-20 and type-19 records, u16 width and
// height in blocks; the records (u16 type, u16 length, u16 0, body), all
// type 21, then 20, then 19; u32 N and N u32 list entries (placed objects,
// each cell's list ended by ffffffff); one 10-byte entry per grid cell (u16
// block, u16 ?, u16 ?, u32 where its list starts); a 1024-byte colour table (u32 B, G, R, 0
// per terrain code, ending with a zero entry).
Error parseGmf(const std::vector<uint8_t> &data, GmfMap &out) {
    out = GmfMap{};
    const Reader r{data};
    if (!r.has(0, 10))
        return Error::fail("map too small");
    const uint16_t counts[3] = {r.u16(0), r.u16(2), r.u16(4)};
    out.width = r.u16(6);
    out.height = r.u16(8);
    if (counts[0] != counts[1])
        return Error::fail("map has " + std::to_string(counts[0]) + " type-21 but " + std::to_string(counts[1]) +
                           " type-20 records");
    const uint16_t types[3] = {kTileLinks, kTile, kBlock};
    std::vector<Links> links; // each tile's, by record number
    size_t p = 10;
    for (int k = 0; k < 3; ++k) {
        for (unsigned i = 0; i < counts[k]; ++i) {
            if (!r.has(p, 6) || r.u16(p) != types[k] || !r.has(p + 6, r.u16(p + 2)))
                return Error::fail("type-" + std::to_string(types[k]) + " record " + std::to_string(i) + " at " +
                                   hex(p) + " doesn't fit");
            const size_t body = p + 6;
            const size_t length = r.u16(p + 2);
            if (types[k] == kTileLinks) {
                if (Error err = parseLinks(data, body, length, links.emplace_back()))
                    return Error::fail("link record " + std::to_string(i) + " at " + hex(p) + ": " + err.message);
            } else if (types[k] == kTile) {
                if (length < kGridOffset + 64 || r.u32(body) != i)
                    return Error::fail("tile record " + std::to_string(i) + " at " + hex(p) + " is malformed");
                GmfMap::Tile t;
                t.model = r.u32(body + 8);
                t.flags = r.u32(body + 12);
                t.rotation = int(t.flags >> 14 & 3);
                t.padGround = data[body + 15] != 0;
                t.buildGround = data[body + 16] != 0;
                t.openGround = data[body + 17] != 0;
                const size_t layerBytes = std::min<size_t>(t.layers.size(), length - kGridOffset) / 64 * 64;
                std::memcpy(t.layers.data(), &data[body + kGridOffset], layerBytes);
                // Then 8 bytes of node rows for each walkable layer.
                t.walkLayers = int(t.flags >> 16 & 3);
                if (t.walkLayers > 3 || kGridOffset + t.layers.size() + 8 * size_t(t.walkLayers) > length)
                    return Error::fail("tile record " + std::to_string(i) + " at " + hex(p) + " has no room for its " +
                                       std::to_string(t.walkLayers) + " node layers");
                for (int l = 0; l < t.walkLayers; ++l)
                    for (int row = 0; row < 8; ++row)
                        t.walk[size_t(l)][size_t(row)] =
                            data[body + kGridOffset + t.layers.size() + 8 * size_t(l) + size_t(row)];
                if (i < links.size()) {
                    t.layerLinks = links[i].layerLinks;
                    t.edgeSegments = links[i].edgeSegments;
                    t.edgeLinkCost = links[i].edgeLinkCost;
                    t.layerLinkCost = links[i].layerLinkCost;
                }
                out.tiles.push_back(t);
            } else if (types[k] == kBlock) {
                if (length < 22)
                    return Error::fail("block record " + std::to_string(i) + " at " + hex(p) + " is too short");
                std::array<uint32_t, 4> b{};
                for (int c = 0; c < 4; ++c) {
                    b[size_t(c)] = r.u32(body + 6 + 4 * size_t(c));
                    if (b[size_t(c)] >= counts[1])
                        return Error::fail("block " + std::to_string(i) + " uses tile " + std::to_string(b[size_t(c)]) +
                                           " of " + std::to_string(counts[1]));
                }
                out.blocks.push_back(b);
            }
            p = body + length;
        }
    }

    // The lists of placed objects, then the grid.
    if (!r.has(p, 4))
        return Error::fail("map ends before its lists");
    const size_t lists = r.u32(p);
    p += 4;
    if (lists > data.size() / 4 || !r.has(p, lists * 4))
        return Error::fail("map's lists run past its end");
    const size_t listStart = p;
    p += lists * 4;
    const size_t cellCount = size_t(out.width) * size_t(out.height);
    if (!r.has(p, cellCount * kCellEntrySize))
        return Error::fail("map ends inside its grid at " + hex(p));
    for (size_t i = 0; i < cellCount; ++i, p += kCellEntrySize) {
        GmfMap::Cell c{r.u16(p), r.u16(p + 2)};
        if (c.block >= out.blocks.size())
            return Error::fail("grid cell " + std::to_string(i) + " uses block " + std::to_string(c.block) + " of " +
                               std::to_string(out.blocks.size()));
        out.cells.push_back(c);
        // The cell's list of objects, ended by ffffffff inside the table.
        // The lists don't share objects, so there are no more of them than
        // the table has entries (cells all pointing into one long list
        // would otherwise make cells x entries).
        size_t at = r.u32(p + 6);
        if (at >= lists)
            return Error::fail("grid cell " + std::to_string(i) + "'s list starts at " + std::to_string(at) + " of " +
                               std::to_string(lists));
        for (uint32_t e; (e = r.u32(listStart + 4 * at)) != 0xffffffff; ++at) {
            if (at + 1 >= lists)
                return Error::fail("grid cell " + std::to_string(i) + "'s list runs past the table's end");
            if (out.scenery.size() >= lists)
                return Error::fail("grid cell " + std::to_string(i) + "'s list makes more objects than the table has");
            GmfMap::Scenery o;
            o.bx = uint16_t(i % size_t(out.width));
            o.by = uint16_t(i / size_t(out.width));
            o.x = uint8_t(e & 15);
            o.y = uint8_t(e >> 4 & 15);
            o.extra = uint8_t(e >> 8 & 15);
            o.variant = uint8_t(e >> 14 & 3);
            o.type = uint8_t(e >> 16 & 7);
            o.size = uint8_t(e >> 19 & 15);
            o.slot = uint8_t(e >> 12 & 31);
            out.scenery.push_back(o);
        }
    }
    for (size_t i = 0; i < kPaletteSize / 4 && r.has(p, 4); ++i, p += 4) {
        if (i > 0 && r.u32(p) == 0)
            break;
        out.palette.push_back({data[p + 2], data[p + 1], data[p]});
    }
    return Error::success();
}

const char *decorModel(int terrain, int slot) {
    // Per terrain, the model of each group of four slots.
    static constexpr const char *kGroups[6][8] = {
        {"bush", "bush", "bush", "frn_spec", "tree", "bush", "bush", "tree"}, // ice
        {"bush", "bush", "bush", "frn_spec", "tree", "bush", "bush", "rock"}, // desert
        {"bush", "rock", "bush", "rock", "tree", "bush", "bush", "frn_spec"}, // volcanic
        {"bush", "rock", "bush", "rock", "tree", "bush", "bush", "tree"},     // alpine
        {"bush", "rock", "bush", "rock", "tree", "bush", "bush", "frn_spec"}, // red
        {"bush", "rock", "bush", "frn_spec", "tree", "bush", "bush", "tree"}, // alien
    };
    if (terrain < 1 || terrain > 6 || slot < 0 || slot > 31)
        return "";
    return kGroups[terrain - 1][slot / 4];
}

const char *decorShadow(int terrain, int slot) {
    static constexpr const char *kGroups[6][8] = {
        {"", "", "", "", "tree_s", "", "", "tree_s"},       // ice
        {"", "", "", "", "", "", "", ""},                   // desert
        {"", "", "", "", "tree_s", "", "", ""},             // volcanic
        {"", "", "", "", "tree_s", "", "", "tree_s"},       // alpine
        {"", "rock_s", "", "rock_s", "tree_s", "", "", ""}, // red
        {"", "", "", "", "tree_s", "", "", "tree_s"},       // alien
    };
    if (terrain < 1 || terrain > 6 || slot < 0 || slot > 31)
        return "";
    return kGroups[terrain - 1][slot / 4];
}

float decorScale(int size) {
    return 0.65f + 0.05f * float(std::clamp(size, 0, 15));
}

uint32_t decorBillboard(int terrain, int slot) {
    // Per terrain, each slot's texture set, as the table has them (the
    // volcanic world's slot 28 takes the tree's, though its model is the
    // others' in the group).
    static constexpr uint32_t kSets[6][32] = {
        {0x500011f, 0x500011f, 0x500011f, 0x500011f, 0x500011f, 0x500011f, 0x500011f, 0x500011f,
         0x500011f, 0x500011f, 0x500011f, 0x500011f, 0x500011b, 0x500011b, 0x500011b, 0x500011b,
         0x5000113, 0x5000113, 0x5000113, 0x5000113, 0x500011f, 0x500011f, 0x500011f, 0x500011f,
         0x500011f, 0x500011f, 0x500011f, 0x500011f, 0x5000113, 0x5000113, 0x5000113, 0x5000113}, // ice
        {0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4,
         0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000f0, 0x70000f0, 0x70000f0, 0x70000f0,
         0x70000e8, 0x70000e8, 0x70000e8, 0x70000e8, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4,
         0x70000f4, 0x70000f4, 0x70000f4, 0x70000f4, 0x70000ec, 0x70000ec, 0x70000ec, 0x70000ec}, // desert
        {0x60000e4, 0x60000e4, 0x60000e4, 0x60000e4, 0x60000dc, 0x60000dc, 0x60000dc, 0x60000dc,
         0x60000e4, 0x60000e4, 0x60000e4, 0x60000e4, 0x60000dc, 0x60000dc, 0x60000dc, 0x60000dc,
         0x60000d8, 0x60000d8, 0x60000d8, 0x60000d8, 0x60000e4, 0x60000e4, 0x60000e4, 0x60000e4,
         0x60000e4, 0x60000e4, 0x60000e4, 0x60000e4, 0x60000d8, 0x60000e0, 0x60000e0, 0x60000e0}, // volcanic
        {0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000ee, 0xa0000ee, 0xa0000ee, 0xa0000ee,
         0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000ee, 0xa0000ee, 0xa0000ee, 0xa0000ee,
         0xa0000ea, 0xa0000ea, 0xa0000ea, 0xa0000ea, 0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000f6,
         0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000f6, 0xa0000ea, 0xa0000ea, 0xa0000ea, 0xa0000ea}, // alpine
        {0x90000ef, 0x90000ef, 0x90000ef, 0x90000ef, 0x90000e7, 0x90000e7, 0x90000e7, 0x90000e7,
         0x90000ef, 0x90000ef, 0x90000ef, 0x90000ef, 0x90000e7, 0x90000e7, 0x90000e7, 0x90000e7,
         0x90000e3, 0x90000e3, 0x90000e3, 0x90000e3, 0x90000ef, 0x90000ef, 0x90000ef, 0x90000ef,
         0x90000ef, 0x90000ef, 0x90000ef, 0x90000ef, 0x90000eb, 0x90000eb, 0x90000eb, 0x90000eb}, // red
        {0x80000f8, 0x80000f8, 0x80000f8, 0x80000f8, 0x80000f0, 0x80000f0, 0x80000f0, 0x80000f0,
         0x80000f8, 0x80000f8, 0x80000f8, 0x80000f8, 0x80000f4, 0x80000f4, 0x80000f4, 0x80000f4,
         0x80000ec, 0x80000ec, 0x80000ec, 0x80000ec, 0x80000f8, 0x80000f8, 0x80000f8, 0x80000f8,
         0x80000f8, 0x80000f8, 0x80000f8, 0x80000f8, 0x80000ec, 0x80000ec, 0x80000ec, 0x80000ec}, // alien
    };
    if (terrain < 1 || terrain > 6 || slot < 0 || slot > 31)
        return 0;
    return kSets[terrain - 1][slot];
}

int tileAt(const GmfMap &map, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= 2 * map.width || ty >= 2 * map.height)
        return -1;
    static constexpr int kSlotAt[2][2] = {{0, 3}, {1, 2}}; // [x][y] within the block
    const auto &block = map.blocks[map.cells[size_t(ty / 2) * size_t(map.width) + size_t(tx / 2)].block];
    return int(block[size_t(kSlotAt[tx % 2][ty % 2])]);
}

std::vector<size_t> tileModelOrder(const std::vector<std::string> &geoNames) {
    auto stem = [](const std::string &name) {
        const size_t slash = name.rfind('/');
        const size_t dot = name.rfind('.');
        const size_t from = slash == std::string::npos ? 0 : slash + 1;
        return name.substr(from, (dot == std::string::npos || dot < from ? name.size() : dot) - from);
    };
    auto isLod = [](const std::string &name) { return name.find("/lod/") != std::string::npos; };
    // The base family: the one with a model numbered _26 (ice_26, alpin_26,
    // vol_26; alien_ goes on to 29).
    std::string base;
    for (const auto &n : geoNames) {
        const std::string s = stem(n);
        if (!isLod(n) && s.size() > 3 && s.compare(s.size() - 3, 3, "_26") == 0)
            base = s.substr(0, s.size() - 3);
    }
    // Each tile slot's model, as STNW.exe's per-terrain tile tables give
    // them (0x65c054: a model description id per slot, the same .mdl names as the
    // archives' .geo files; docs/engines/newworlds/formats/exe-tables.md#global-tables). Each place lists
    // the names that can fill it ("" for none). Three slots, 19, 20 and 25,
    // all show base 07 (alien 29, 27 and 28 on the alien world).
    const bool alien = base == "alien";
    std::vector<std::vector<std::string>> places;
    char number[8];
    auto baseTile = [&](int i) {
        std::snprintf(number, sizeof number, "_%02d", i);
        return base + number;
    };
    for (int i = 1; i <= 16; ++i)
        places.push_back({baseTile(i)});          // 0-15
    places.push_back({"hole_01"});                // 16
    places.push_back({baseTile(21)});             // 17
    places.push_back({baseTile(22)});             // 18
    places.push_back({baseTile(alien ? 29 : 7)}); // 19
    places.push_back({baseTile(alien ? 27 : 7)}); // 20
    for (const char *n : {"crack_03", "crack_04", "crack_05", "crack_06"})
        places.push_back({n});                    // 21-24
    places.push_back({baseTile(alien ? 28 : 7)}); // 25
    for (const char *n : {"crack_08", "brid_01", "brid_02", "ramp", "hole_02", "hole_03", "concrete"})
        places.push_back({n}); // 26-32
    for (int i : {17, 18, 19, 20, 23, 24, 25, 26})
        places.push_back({baseTile(i)}); // 33-40
    for (const char *n : {"ball_01", "ball_02", "ball_03"})
        places.push_back({n}); // 41-43 (alnwrld)
    for (const char *n : {"water_01", "water_02", "water_03", "water_04", "mount_01", "mount_02"})
        places.push_back({n});                  // 44-49 (alpwrld)
    places.push_back({"arche_01"});             // 50 (deswrld)
    places.push_back({"needle_0"});             // 51
    places.push_back({"icecave1", "lavafall"}); // 52 (icewrld, vlcwrld)
    places.push_back({"icecave2"});             // 53
    places.push_back({"finger_1"});             // 54 (redwrld)

    std::vector<size_t> order;
    std::vector<bool> used(geoNames.size());
    for (const auto &names : places) {
        // (A model can fill more than one slot.)
        size_t found = kNoModel;
        for (size_t i = 0; i < geoNames.size() && found == kNoModel && !base.empty(); ++i)
            for (const auto &n : names)
                if (!isLod(geoNames[i]) && stem(geoNames[i]) == n)
                    found = i;
        if (found != kNoModel)
            used[found] = true;
        order.push_back(found);
    }
    // Then the lod/ models, and last the rest (placed objects' models: tree,
    // rock, ...), which no map's tiles use.
    for (int lod = 1; lod >= 0; --lod)
        for (size_t i = 0; i < geoNames.size(); ++i)
            if (!used[i] && isLod(geoNames[i]) == bool(lod))
                order.push_back(i);
    return order;
}

} // namespace reluva::newworlds

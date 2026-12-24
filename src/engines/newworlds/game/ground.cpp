// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/render/model_textures.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace reluva::newworlds {

namespace {

// The highest face over a point (of those the filter takes): its height
// there and its upward normal; found whether any was.
float highestFace(const GeoModel &geo, float lx, float ly, GeoModel::Vec3 *normal,
                  const std::function<bool(const GeoModel::Face &)> &takes = {}, bool *any = nullptr) {
    bool found = false;
    float best = 0;
    for (const auto &face : geo.faces) {
        if (takes && !takes(face))
            continue;
        const auto &verts = geo.parts[face.part].vertices;
        const auto &a = verts[face.corners[0].vertex];
        for (size_t i = 1; i + 1 < face.corners.size(); ++i) {
            const auto &b = verts[face.corners[i].vertex];
            const auto &c = verts[face.corners[i + 1].vertex];
            const float d = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
            if (std::fabs(d) < 1e-3f)
                continue;
            const float u = ((lx - a.x) * (c.y - a.y) - (c.x - a.x) * (ly - a.y)) / d;
            const float v = ((b.x - a.x) * (ly - a.y) - (lx - a.x) * (b.y - a.y)) / d;
            if (u < -1e-4f || v < -1e-4f || u + v > 1 + 1e-4f)
                continue;
            const float z = a.z + u * (b.z - a.z) + v * (c.z - a.z);
            if (!found || z > best) {
                best = z, found = true;
                if (normal) {
                    const float ux = b.x - a.x;
                    const float uy = b.y - a.y;
                    const float uz = b.z - a.z;
                    const float vx = c.x - a.x;
                    const float vy = c.y - a.y;
                    const float vz = c.z - a.z;
                    float nx = uy * vz - uz * vy;
                    float ny = uz * vx - ux * vz;
                    float nz = ux * vy - uy * vx;
                    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
                    if (len > 0) {
                        const float k = (nz < 0 ? -1 : 1) / len;
                        *normal = {nx * k, ny * k, nz * k};
                    }
                }
            }
        }
    }
    if (any)
        *any = found;
    return best;
}

} // namespace

float geoGroundHeight(const GeoModel &geo, float lx, float ly) {
    return highestFace(geo, lx, ly, nullptr);
}

bool geoLayerHeight(const GeoModel &geo, const std::vector<int> &slotLayers, int mask, float lx, float ly, float &z) {
    bool found = false;
    const float h = highestFace(
        geo, lx, ly, nullptr,
        [&](const GeoModel::Face &f) {
            const uint32_t slot = f.corners.empty() ? 0 : f.corners.back().extra[4];
            const int layer = slot < slotLayers.size() ? slotLayers[slot] : -1;
            return (mask & (1 << (layer + 1))) != 0;
        },
        &found);
    if (found)
        z = h;
    return found;
}

GeoModel::Vec3 geoGroundNormal(const GeoModel &geo, float lx, float ly) {
    GeoModel::Vec3 n{0, 0, 1};
    highestFace(geo, lx, ly, &n);
    return n;
}

std::string groundMdlName(const std::string &folder, const std::string &stem) {
    std::string name = stem;
    if (stem == "needle_0")
        name = "needle";
    else if (stem == "arche_01")
        name = "arche";
    else if (stem == "finger_1")
        name = "finger01";
    else if (const size_t u = stem.find('_');
             u != std::string::npos && u + 1 < stem.size() &&
             std::all_of(stem.begin() + long(u) + 1, stem.end(),
                         [](unsigned char c) { return std::isdigit(c) != 0; }) &&
             std::all_of(stem.begin(), stem.begin() + long(u), [](unsigned char c) { return std::isalpha(c) != 0; }))
        name = (stem.compare(0, u, "vol") == 0 ? std::string("volc") : stem.substr(0, u)) + stem.substr(u + 1);
    const std::string planet = folder.substr(folder.rfind('/') + 1);
    return "mdl/" + planet + "/" + name + ".mdl";
}

Terrain terrainOf(const GmfMap &map, std::function<float(float x, float y)> heightAt,
                  std::function<float(float x, float y, int layer)> layerHeightAt) {
    Terrain t;
    if (map.width <= 0)
        return t;
    t.width = map.width * 2;
    t.height = map.height * 2;
    t.moveClass.resize(size_t(t.width) * size_t(t.height));
    t.ground.resize(t.moveClass.size());
    for (int ty = 0; ty < t.height; ++ty)
        for (int tx = 0; tx < t.width; ++tx) {
            const int r = tileAt(map, tx, ty);
            const size_t i = size_t(ty) * size_t(t.width) + size_t(tx);
            t.moveClass[i] = r < 0 ? 0 : int((map.tiles[size_t(r)].flags >> 16) & 3);
            if (r >= 0) {
                const GmfMap::Tile &tile = map.tiles[size_t(r)];
                t.ground[i] = uint8_t((tile.padGround ? kPadGround : 0) | (tile.buildGround ? kBuildGround : 0) |
                                      (tile.openGround ? kOpenGround : 0));
            }
        }
    // The nodes units move on (TileNodes): each tile's node rows and
    // links, and its solid decor's nodes closed. STNW.exe's pathfinder asks
    // 0x4fa430, which rules out a node a decor object stands on if its slot
    // is 16-31 (groups 4-7: the trees, and the red planet's rocks) and its
    // layer (bits 17-18; 3 for none) is the node's (0x4fa2d0).
    t.nodes.resize(t.moveClass.size());
    for (int ty = 0; ty < t.height; ++ty)
        for (int tx = 0; tx < t.width; ++tx) {
            const int r = tileAt(map, tx, ty);
            if (r < 0)
                continue;
            const GmfMap::Tile &tile = map.tiles[size_t(r)];
            TileNodes &n = t.nodes[size_t(ty) * size_t(t.width) + size_t(tx)];
            n.layers = uint8_t(std::clamp(tile.walkLayers, 0, 3));
            n.rows = tile.walk;
            n.links = tile.layerLinks;
            for (size_t e = 0; e < 4; ++e)
                for (size_t s = 0; s < 2; ++s)
                    n.edgeLayer[e][s] = tile.edgeSegments[e][s].layer,
                    n.segmentCost[e][s] = tile.edgeSegments[e][s].cost;
            n.edgeCost = tile.edgeLinkCost;
            n.layerCost = tile.layerLinkCost;
        }
    for (const GmfMap::Scenery &o : map.scenery) {
        const int layer = o.type >> 1;
        if (o.slot < 16 || layer > 2)
            continue;
        const int tx = o.bx * 2 + (o.x >> 3);
        const int ty = o.by * 2 + (o.y >> 3);
        if (tx >= t.width || ty >= t.height)
            continue;
        TileNodes &n = t.nodes[size_t(ty) * size_t(t.width) + size_t(tx)];
        uint8_t &row = n.rows[size_t(layer)][size_t(o.y & 7)];
        const uint8_t bit = uint8_t(0x80 >> (o.x & 7));
        if (row & bit)
            n.decor[size_t(layer)][size_t(o.y & 7)] = uint8_t(n.decor[size_t(layer)][size_t(o.y & 7)] | bit);
        row = uint8_t(row & ~bit);
    }
    t.heightAt = std::move(heightAt);
    t.layerHeightAt = std::move(layerHeightAt);
    return t;
}

Error Ground::load(const std::vector<std::unique_ptr<CatArchive>> &archives, std::string_view mapName) {
    const std::string wanted = CatArchive::normalizeName(mapName);
    for (const auto &cat : archives)
        for (const auto &entry : cat->entries()) {
            if (entry.tag != cattag::kGmf || CatArchive::normalizeName(entry.name) != wanted)
                continue;
            std::vector<uint8_t> data;
            if (Error err = cat->read(entry, data))
                return err;
            if (Error err = parseGmf(data, _map))
                return err;
            // A tile's model number counts the archive's .geo files in the
            // order tileModelOrder gives.
            std::vector<size_t> geoEntries;
            std::vector<std::string> geoNames;
            for (size_t i = 0; i < cat->entries().size(); ++i)
                if (cat->entries()[i].tag == cattag::kGeometry) {
                    geoEntries.push_back(i);
                    geoNames.push_back(cat->entries()[i].name);
                }
            const std::vector<size_t> order = tileModelOrder(geoNames);
            _models.assign(order.size(), GeoModel{});
            _loaded.assign(order.size(), false);
            for (size_t n = 0; n < order.size(); ++n) {
                if (order[n] == kNoModel)
                    continue;
                if (!cat->read(cat->entries()[geoEntries[order[n]]], data) && !parseGeo(data, _models[n]))
                    _loaded[n] = true;
            }
            // Each model's slots' node layers, from its model description (misc.cat,
            // archive 0), as the drawn ground has them.
            _slotLayers.assign(order.size(), {});
            CatArchive *misc = nullptr;
            for (const auto &a : archives)
                if (a->number() == 0)
                    misc = a.get();
            for (size_t n = 0; misc && n < order.size(); ++n) {
                if (!_loaded[n])
                    continue;
                size_t slots = 0;
                for (const auto &face : _models[n].faces)
                    if (!face.corners.empty())
                        slots = std::max<size_t>(slots, face.corners.back().extra[4] + 1);
                std::string folder;
                std::string stem;
                std::string ext;
                splitName(cat->entries()[geoEntries[order[n]]].name, folder, stem, ext);
                std::vector<uint8_t> mdl;
                if (const CatEntry *e = misc->find(groundMdlName(folder, stem)); e && !misc->read(*e, mdl))
                    _slotLayers[n] = mdlSlotLayers(mdl, slots);
            }
            return {};
        }
    return Error::fail("no map " + std::string(mapName));
}

float Ground::height(float x, float y) const {
    constexpr float kTileSize = 8192;
    const int tx = int(std::floor(x / kTileSize));
    const int ty = int(std::floor(y / kTileSize));
    const int t = tileAt(_map, tx, ty);
    if (t < 0)
        return 0;
    const GmfMap::Tile &tile = _map.tiles[size_t(t)];
    if (tile.model >= _loaded.size() || !_loaded[tile.model])
        return 0;
    // Into the model's own frame: undo the tile's turn.
    float lx = x - (float(tx) + 0.5f) * kTileSize;
    float ly = y - (float(ty) + 0.5f) * kTileSize;
    for (int k = 0; k < tile.rotation; ++k) {
        const float t0 = lx;
        lx = ly;
        ly = -t0;
    }
    return geoGroundHeight(_models[tile.model], lx, ly);
}

float Ground::height(float x, float y, int mask) const {
    constexpr float kTileSize = 8192;
    const int tx = int(std::floor(x / kTileSize));
    const int ty = int(std::floor(y / kTileSize));
    const int t = tileAt(_map, tx, ty);
    if (t < 0)
        return 0;
    const GmfMap::Tile &tile = _map.tiles[size_t(t)];
    if (tile.model >= _loaded.size() || !_loaded[tile.model])
        return 0;
    float lx = x - (float(tx) + 0.5f) * kTileSize;
    float ly = y - (float(ty) + 0.5f) * kTileSize;
    for (int k = 0; k < tile.rotation; ++k) {
        const float t0 = lx;
        lx = ly;
        ly = -t0;
    }
    float z = 0;
    return geoLayerHeight(_models[tile.model], _slotLayers[tile.model], mask, lx, ly, z)
               ? z
               : geoGroundHeight(_models[tile.model], lx, ly);
}

int Ground::depositAt(int bx, int by) const {
    if (bx < 0 || by < 0 || bx >= _map.width || by >= _map.height)
        return 0;
    return _map.cells[size_t(by) * size_t(_map.width) + size_t(bx)].deposit();
}

int Ground::depositAmount(int bx, int by) const {
    if (bx < 0 || by < 0 || bx >= _map.width || by >= _map.height)
        return 0;
    return _map.cells[size_t(by) * size_t(_map.width) + size_t(bx)].value & 0xfff;
}

Terrain Ground::terrain() const {
    return terrainOf(
        _map, [this](float x, float y) { return height(x, y); },
        [this](float x, float y, int layer) { return layer >= 0 ? height(x, y, 1 << (layer + 1)) : height(x, y); });
}

} // namespace reluva::newworlds

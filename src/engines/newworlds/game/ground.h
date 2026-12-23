// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/world.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// The height of a ground tile's model at a point in the tile's own frame
// (its middle at 0, 0, before its turn): the highest face over it; 0 if
// none.
float geoGroundHeight(const GeoModel &geo, float lx, float ly);
// The upward normal of that highest face (STNW.exe's per-node gradient,
// 0x4f4060); (0, 0, 1) if none.
GeoModel::Vec3 geoGroundNormal(const GeoModel &geo, float lx, float ly);
// The highest of the faces over a point whose node layer is in mask (bit
// layer + 1; bit 0 for faces of none: STNW.exe's masks 1, 2, 4, 8), by
// each texture slot's layer (mdlSlotLayers); false if none is.
bool geoLayerHeight(const GeoModel &geo, const std::vector<int> &slotLayers, int mask, float lx, float ly, float &z);

// A ground tile's model description (misc.cat) for its .geo's folder and stem:
// mdl/<planet>/<name>.mdl, the stem without its underscore (ice_01 ice01,
// vol_01 volc01, a few by name).
std::string groundMdlName(const std::string &folder, const std::string &stem);

// The terrain units move on, from a map's tiles (their movement class,
// bits 16-17 of the flags) and the ground's height.
Terrain terrainOf(const GmfMap &map, std::function<float(float x, float y)> heightAt,
                  std::function<float(float x, float y, int layer)> layerHeightAt = {});

// A mission map's ground without drawing it: the map and its tiles'
// models, for heights, deposits and the terrain (headless runs).
class Ground {
public:
    // The map named ("map/f1.gmf") from whichever archive holds it.
    Error load(const std::vector<std::unique_ptr<CatArchive>> &archives, std::string_view mapName);

    const GmfMap &map() const { return _map; }
    int blocksWide() const { return _map.width; }
    int blocksHigh() const { return _map.height; }
    float height(float x, float y) const;
    // The highest face over a point whose node layer is in mask (as
    // geoLayerHeight), else the ground's height.
    float height(float x, float y, int mask) const;
    int depositAt(int bx, int by) const;
    int depositAmount(int bx, int by) const;
    // Holds on to this ground: it must outlive the terrain.
    Terrain terrain() const;

private:
    GmfMap _map;
    std::vector<GeoModel> _models; // by the tiles' model numbers
    std::vector<bool> _loaded;
    std::vector<std::vector<int>> _slotLayers; // each model's texture slots' node layers
};

} // namespace reluva::newworlds

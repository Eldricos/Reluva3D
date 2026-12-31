// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/landscape.h"

#include "common/bytes.h"
#include "engines/factor5/formats/picture.h"
#include "engines/factor5/formats/read.h"

#include <algorithm>

namespace reluva::factor5 {

namespace {

constexpr size_t kLightsHeader = 12;
constexpr uint32_t kListEnd = 0xffff;

} // namespace

int Landscape::heightAt(int x, int y) const {
    const int tx = std::min(x / (kTilePoints - 1), w - 1);
    const int ty = std::min(y / (kTilePoints - 1), h - 1);
    const Tile &tile = tiles[map[size_t(ty) * size_t(w) + size_t(tx)]];
    return tile.heights[size_t(y - ty * (kTilePoints - 1)) * kTilePoints + size_t(x - tx * (kTilePoints - 1))];
}

Error parseLandscape(std::span<const uint8_t> data, Landscape &out) {
    out = {};
    const Error damaged = Error::fail("The landscape is damaged");
    if (data.size() < kLandscapeHeader)
        return damaged;
    for (size_t i = 0; i < 3; ++i)
        out.scale[i] = readFloat(&data[12 + i * 4]);
    const size_t tiles = readLE16(&data[24]);
    out.textures = readLE16(&data[26]);
    const uint64_t tilesAt = readLE32(&data[28]);
    const uint64_t lightsAt = readLE32(&data[32]);
    out.w = readLE16(&data[36]);
    out.h = readLE16(&data[38]);
    const size_t places = size_t(out.w) * size_t(out.h);
    if (places == 0 || !inside(data, kLandscapeHeader, places * 2) ||
        !inside(data, tilesAt, tiles * kLandscapeTileSize) || !inside(data, lightsAt, kLightsHeader))
        return damaged;
    for (size_t i = 0; i < places; ++i) {
        out.map.push_back(readLE16(&data[kLandscapeHeader + i * 2]));
        if (out.map.back() >= tiles)
            return damaged;
    }
    for (size_t i = 0; i < tiles; ++i) {
        const uint8_t *p = &data[size_t(tilesAt) + i * kLandscapeTileSize];
        Landscape::Tile tile;
        tile.texture = readLE16(p);
        tile.low = int8_t(p[3]);
        tile.high = int8_t(p[4]);
        for (size_t j = 0; j < tile.heights.size(); ++j)
            tile.heights[j] = int8_t(p[5 + j]);
        out.tiles.push_back(tile);
    }
    const uint64_t lights = readLE32(&data[size_t(lightsAt)]);
    if (!inside(data, lightsAt + kLightsHeader, lights * kLandscapeLightSize))
        return damaged;
    for (size_t i = 0; i < lights; ++i) {
        const uint8_t *p = &data[size_t(lightsAt) + kLightsHeader + i * kLandscapeLightSize];
        Landscape::Light light;
        for (size_t j = 0; j < 3; ++j)
            light.color[j] = readFloat(p + j * 4);
        for (size_t j = 0; j < 4; ++j)
            light.place[j] = readFloat(p + 16 + j * 4);
        out.lights.push_back(light);
    }
    return Error::success();
}

Error parseTextureList(std::span<const uint8_t> data, std::vector<uint32_t> &out) {
    out.clear();
    for (size_t at = 0; inside(data, at, 4); at += 4) {
        const uint32_t texture = readLE32(&data[at]);
        if (texture == kListEnd)
            return Error::success();
        out.push_back(texture);
    }
    return Error::fail("The list of textures has no end");
}

Error parseLandscapeTextures(std::span<const uint8_t> data, std::vector<image::Image> &out) {
    out.clear();
    if (data.empty() || data.size() % kLandscapeTextureSize != 0)
        return Error::fail("The landscape's textures are damaged");
    constexpr PixelLayout kLayout = {kLandscapeTextureSide, kLandscapeTextureSide, PixelCode::kIndexed4, 0, 0};
    const size_t pixels = pixelBytes(kLayout);
    for (size_t at = 0; at < data.size(); at += kLandscapeTextureSize)
        out.push_back(
            decodePixels(kLayout, data.subspan(at, pixels), data.subspan(at + pixels, kLandscapeTextureSize - pixels)));
    return Error::success();
}

} // namespace reluva::factor5

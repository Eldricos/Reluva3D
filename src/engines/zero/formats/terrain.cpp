// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/terrain.h"

#include "engines/zero/formats/models.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

// The two vertex buffers of a patch: the plain one, with places, normals and
// light, and the packed one, which alone has the textures' weights.
constexpr uint32_t kPlain = 0x122;
constexpr uint32_t kPacked = 0x5122;
constexpr size_t kPlainSize = 28;
constexpr size_t kPackedSize = 16;
// The coarse ground's buffer of nothing but places.
constexpr uint32_t kPlaces = 0x2;

struct Grid {
    float cell = 0;
    int cells = 0; // either way
    int patch = 0; // cells to a patch
};

Error readPatch(const UcfbChunk &chunk, const Grid &grid, size_t index, const UcfbChunk &commonStrip,
                TerrainPatch &out) {
    UcfbChunk info;
    if (!findChunk(chunk, tag("INFO"), info) || info.size < 1 || info.data[0] == 0 ||
        info.data[0] > kMostPatchTextures || info.size < size_t(info.data[0]) + 1)
        return Error::fail("a patch without its textures");
    out.textures.assign(info.data + 1, info.data + 1 + info.data[0]);
    UcfbChunk plain;
    UcfbChunk packed;
    UcfbChunk strip = commonStrip;
    UcfbReader reader(chunk);
    UcfbChunk c;
    uint32_t last = 0;
    while (reader.next(c)) {
        // One with holes has its own strip, after its vertices; the strip
        // after a third buffer is that one's.
        if (c.tag == tag("IBUF") && last == kPlain)
            strip = c;
        if (c.tag != tag("VBUF"))
            continue;
        last = c.u32(8);
        if (last == kPlain)
            plain = c;
        else if (last == kPacked)
            packed = c;
    }
    const size_t count = plain.u32(0);
    if (reader.err() || packed.u32(0) != count || plain.size < 12 + count * kPlainSize ||
        packed.size < 12 + count * kPackedSize)
        return Error::fail("a patch without its vertices");
    const int across = grid.cells / grid.patch;
    const float half = float(grid.cells) * grid.cell / 2;
    const float step = float(grid.patch) * grid.cell;
    const float left = float(int(index) % across) * step - half;
    // The grid is a cell further along z than its middle: so the holes in it
    // lie under what they were cut for.
    const float near = float(int(index) / across) * step - half + grid.cell;
    for (size_t i = 0; i < count; ++i) {
        const size_t at = 12 + i * kPlainSize;
        TerrainVertex v;
        v.position = {plain.f32(at) + left, plain.f32(at + 4), plain.f32(at + 8) + near};
        v.normal = {plain.f32(at + 12), plain.f32(at + 16), plain.f32(at + 20)};
        v.color = {plain.data[at + 26], plain.data[at + 25], plain.data[at + 24]};
        const uint8_t *p = packed.data + 12 + i * kPackedSize;
        const float first = out.textures.size() == 1 ? 1 : float(p[15]) / 255;
        const float second = out.textures.size() == 1 ? 0 : float(p[11]) / 255;
        v.weights = {first, second, std::max(0.0f, 1 - first - second)};
        out.vertices.push_back(v);
    }
    if (strip.size < 4 || (strip.size - 4) / 2 < strip.u32(0) ||
        !unpackStrip(strip.data + 4, strip.u32(0), count, out.indices))
        return Error::fail("a patch whose triangles aren't whole");
    return Error::success();
}

bool readWater(const UcfbChunk &chunk, std::vector<Water> &out) {
    UcfbChunk info;
    UcfbChunk layers;
    UcfbChunk map;
    if (!findChunk(chunk, tag("INFO"), info) || !findChunk(chunk, tag("LAYR"), layers) ||
        !findChunk(chunk, tag("WMAP"), map) || info.size < 24)
        return false;
    const size_t across = info.u32(0);
    constexpr size_t kMostAcross = 4096;
    if (across == 0 || across > kMostAcross || map.size < across * across / 2)
        return false;
    Water water;
    // A texture, a number, the height, and how the texture lies, moves and is
    // coloured; the program passes over all but the height (0x622eea).
    const size_t height = layers.text().size() + 5;
    if (layers.size < height + 4)
        return false;
    water.height = layers.f32(height);
    constexpr uint32_t kMostUnits = 1024;
    water.units = int(std::clamp(info.u32(20), 1u, kMostUnits));
    water.across = int(across);
    water.cell = info.f32(8);
    for (size_t i = 0; i < across * across; ++i)
        water.cells.push_back((map.data[i / 2] >> (i % 2 * 4) & 15) != 0);
    out.push_back(std::move(water));
    return true;
}

// "LOWR": patches of places in the world, most with the strip they share.
Error readFar(const UcfbChunk &chunk, FarTerrain &out) {
    UcfbChunk patches;
    UcfbChunk common;
    UcfbChunk commonStrip;
    if (!findChunk(chunk, tag("PCHS"), patches))
        return Error::fail("no patches");
    if (findChunk(patches, tag("COMN"), common))
        findChunk(common, tag("IBUF"), commonStrip);
    UcfbReader reader(patches);
    UcfbChunk patch;
    while (reader.next(patch)) {
        if (patch.tag == tag("COMN"))
            continue;
        UcfbChunk strip;
        if (!findChunk(patch, tag("IBUF"), strip))
            strip = commonStrip;
        UcfbChunk places;
        UcfbReader parts(patch);
        while (parts.next(places))
            if (places.tag == tag("VBUF") && places.u32(8) == kPlaces)
                break;
        const size_t count = places.u32(0);
        constexpr size_t kPlaceSize = 12;
        std::vector<uint32_t> indices;
        if (parts.err() || places.u32(8) != kPlaces || places.size < 12 + count * kPlaceSize || strip.size < 4 ||
            (strip.size - 4) / 2 < strip.u32(0) || !unpackStrip(strip.data + 4, strip.u32(0), count, indices))
            return Error::fail("a patch that isn't whole");
        const uint32_t first = uint32_t(out.positions.size());
        for (size_t i = 0; i < count; ++i) {
            const size_t at = 12 + i * kPlaceSize;
            out.positions.push_back({places.f32(at), places.f32(at + 4), places.f32(at + 8)});
        }
        for (const uint32_t i : indices)
            out.indices.push_back(first + i);
    }
    return reader.err() ? Error::fail("cut short") : Error::success();
}

void readFoliage(const UcfbChunk &chunk, std::vector<uint8_t> &out) {
    constexpr size_t kCells = size_t(kFoliageAcross) * kFoliageAcross;
    if (chunk.size < 4 + kCells / 2)
        return;
    for (size_t i = 0; i < kCells; ++i)
        out.push_back(uint8_t(chunk.data[4 + i / 2] >> (i % 2 * 4) & 15));
}

} // namespace

GroundGrid::GroundGrid(const Terrain &terrain) {
    if (terrain.cell <= 0)
        return;
    _cell = terrain.cell;
    float most = 0;
    for (const TerrainPatch &patch : terrain.patches)
        for (const TerrainVertex &v : patch.vertices)
            most = std::max({most, std::abs(v.position[0]), std::abs(v.position[2])});
    const int half = int(std::lround(most / _cell));
    _across = half * 2 + 1;
    _heights.resize(size_t(_across) * size_t(_across));
    _lights.resize(_heights.size());
    for (const TerrainPatch &patch : terrain.patches)
        for (const TerrainVertex &v : patch.vertices) {
            const int x = int(std::lround(v.position[0] / _cell)) + half;
            const int z = int(std::lround(v.position[2] / _cell)) + half;
            const size_t point = size_t(z * _across + x);
            _heights[point] = v.position[1];
            _lights[point] = float(v.color[0] + v.color[1] + v.color[2]) / (3 * 255);
        }
}

float GroundGrid::at(const std::vector<float> &points, float x, float z) const {
    const float u = x / _cell + float(_across / 2);
    const float v = z / _cell + float(_across / 2);
    if (!(u >= 0 && v >= 0 && u < float(_across - 1) && v < float(_across - 1)))
        return 0;
    const int col = int(u);
    const int row = int(v);
    const auto point = [&](int c, int r) { return points[size_t(r * _across + c)]; };
    const float s = u - float(col);
    const float t = v - float(row);
    const float near = point(col, row) * (1 - s) + point(col + 1, row) * s;
    const float far = point(col, row + 1) * (1 - s) + point(col + 1, row + 1) * s;
    return near * (1 - t) + far * t;
}

Error readTerrain(const UcfbChunk &chunk, Terrain &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    Grid grid;
    while (reader.next(c)) {
        if (c.tag == tag("NAME")) {
            out.name = c.text();
        } else if (c.tag == tag("INFO") && c.size >= 24) {
            grid = {c.f32(0), readLE16(c.data + 16), readLE16(c.data + 18)};
            out.cell = grid.cell;
        } else if (c.tag == tag("LTEX")) {
            for (size_t at = 0; at < c.size; at += out.textures.back().size() + 1)
                out.textures.push_back(c.text(at));
        } else if (c.tag == tag("DTLX")) {
            out.detail = c.text();
        } else if (c.tag == tag("SCAL")) {
            for (size_t at = 0; at + 4 <= c.size; at += 4)
                out.tileSizes.push_back(c.f32(at));
        } else if (c.tag == tag("WATR")) {
            if (!readWater(c, out.water))
                return Error::fail(out.name + ": its water can't be read");
        } else if (c.tag == tag("FOLG")) {
            readFoliage(c, out.foliage);
        } else if (c.tag == tag("PCHS")) {
            if (grid.cells <= 0 || grid.patch <= 0 || grid.cells % grid.patch)
                return Error::fail(out.name + ": a size it can't have");
            UcfbChunk common;
            UcfbChunk strip;
            if (findChunk(c, tag("COMN"), common))
                findChunk(common, tag("IBUF"), strip);
            UcfbReader patches(c);
            UcfbChunk patch;
            while (patches.find(tag("PTCH"), patch)) {
                TerrainPatch read;
                if (Error err = readPatch(patch, grid, out.patches.size(), strip, read))
                    return Error::fail(out.name + ": " + err.message);
                out.patches.push_back(std::move(read));
            }
            if (UcfbChunk far; findChunk(c, tag("LOWR"), far))
                if (Error err = readFar(far, out.far))
                    return Error::fail(out.name + ", far off: " + err.message);
            const size_t across = size_t(grid.cells / grid.patch);
            if (patches.err() || out.patches.size() != across * across)
                return Error::fail(out.name + ": it hasn't all its patches");
        }
    }
    return reader.err() || out.patches.empty() ? Error::fail(out.name + ": it's cut short") : Error::success();
}

} // namespace reluva::zero

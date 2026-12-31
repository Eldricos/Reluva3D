// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/pages/hole_scene.h"

#include "common/maths.h"

#include <algorithm>
#include <map>
#include <tuple>

namespace reluva::lithtech {

namespace {

constexpr float kLightmapUnits = 20; // a lightmap pixel's size in the world
constexpr int kAtlasWidth = 1024;
// Where the page starts, about as the game's own camera stands: units, and radians.
constexpr float kStartBack = 320;
constexpr float kStartUp = 230;
constexpr float kStartPitch = -0.45f;
constexpr int kUnlitTexture = 64; // the size taken for a texture that isn't there

float dot(const Vec3 &a, const Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vec3 minus(const Vec3 &a, const Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

// The object a part is; nullptr for the world itself.
const WorldObject *objectOf(const World &world, const WorldPart &part) {
    if (part.name.empty())
        return nullptr;
    const auto found = std::find_if(world.objects.begin(), world.objects.end(),
                                    [&](const WorldObject &object) { return object.text("Name") == part.name; });
    return found == world.objects.end() ? nullptr : &*found;
}

HoleLayer layerOf(const World &world, const WorldPart &part, uint32_t flags) {
    if (flags & (kSurfaceUnseen | kSurfaceSky))
        return HoleLayer::kUnseen;
    if (const WorldObject *object = objectOf(world, part)) {
        for (const WorldObject &pointer : world.objects)
            if (pointer.type == "SkyPointer" && pointer.text("SkyObjectName") == part.name)
                return flags & kSurfaceClear ? HoleLayer::kSkyClear : HoleLayer::kSky;
        for (const char *type : {"inHole_t", "invalidArea_t", "ballTeleport_t", "OutsideDef"})
            if (object->type == type)
                return HoleLayer::kUnseen;
    }
    return flags & kSurfaceClear ? HoleLayer::kClear : HoleLayer::kSolid;
}

// Puts the lightmaps beside each other in rows, each with its edge
// repeated round it so none runs into its neighbour.
class Atlas {
public:
    // Where the lightmap's first pixel comes to be.
    std::array<int, 2> place(const WorldPolygon &polygon) {
        const int w = polygon.lightWidth + 2;
        const int h = polygon.lightHeight + 2;
        if (_x + w > kAtlasWidth) {
            _x = 0;
            _y += _rowHeight;
            _rowHeight = 0;
        }
        _rowHeight = std::max(_rowHeight, h);
        _rows.resize(size_t(_y + _rowHeight) * kAtlasWidth * 4, 255);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const int fromX = std::clamp(x - 1, 0, polygon.lightWidth - 1);
                const int fromY = std::clamp(y - 1, 0, polygon.lightHeight - 1);
                const Color colour = lightColour(polygon.light[size_t(fromY) * polygon.lightWidth + size_t(fromX)]);
                uint8_t *p = _rows.data() + (size_t(_y + y) * kAtlasWidth + size_t(_x + x)) * 4;
                p[0] = colour.r, p[1] = colour.g, p[2] = colour.b;
            }
        const std::array<int, 2> at = {_x + 1, _y + 1};
        _x += w;
        return at;
    }

    image::Image take() {
        image::Image out;
        out.w = kAtlasWidth;
        out.h = std::max(1, int(_rows.size() / (kAtlasWidth * 4)));
        _rows.resize(size_t(out.w) * size_t(out.h) * 4, 255);
        out.rgba = std::move(_rows);
        return out;
    }

private:
    std::vector<uint8_t> _rows;
    int _x = 0;
    int _y = 0;
    int _rowHeight = 0;
};

// The turn about y, then x, then z that a "Rotation" of angles is, and a size.
gfx::Mat4 placeOf(const Vec3 &at, const std::array<float, 4> &angles, float scale) {
    const float cx = maths::cos(angles[0]);
    const float sx = maths::sin(angles[0]);
    const float cy = maths::cos(angles[1]);
    const float sy = maths::sin(angles[1]);
    const float cz = maths::cos(angles[2]);
    const float sz = maths::sin(angles[2]);
    // With z negated, turns about x and y go the other way round.
    const gfx::Mat4 aboutY = {cy, 0, sy, 0, 0, 1, 0, 0, -sy, 0, cy, 0, 0, 0, 0, 1};
    const gfx::Mat4 aboutX = {1, 0, 0, 0, 0, cx, -sx, 0, 0, sx, cx, 0, 0, 0, 0, 1};
    const gfx::Mat4 aboutZ = {cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    gfx::Mat4 out = gfx::multiply(aboutY, gfx::multiply(aboutX, aboutZ));
    for (size_t i = 0; i < 12; ++i)
        out[i] *= scale;
    out[12] = at[0], out[13] = at[1], out[14] = -at[2];
    return out;
}

} // namespace

std::string archivePath(const std::string &path) {
    std::string out = path;
    for (char &c : out)
        c = c == '\\' ? '/' : c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    return out;
}

HoleScene makeHole(const World &world, const SizeOfTexture &sizeOf) {
    HoleScene out;
    Atlas atlas;
    std::map<std::string, TextureSize> sizes; // by path
    std::map<std::tuple<HoleLayer, std::string, bool>, std::vector<uint32_t>> triangles;
    for (const WorldPart &part : world.parts)
        for (const WorldPolygon &polygon : part.polygons) {
            const WorldSurface &surface = part.surfaces[polygon.surface];
            const std::string texture = archivePath(part.textures[surface.texture]);
            const auto [size, isNew] = sizes.try_emplace(texture);
            if (isNew) {
                size->second = sizeOf(texture);
                if (size->second.w <= 0 || size->second.h <= 0)
                    size->second = {kUnlitTexture, kUnlitTexture};
            }
            const bool hasLight = !polygon.light.empty() && (surface.flags & kSurfaceBright) == 0;
            const std::array<int, 2> at = hasLight ? atlas.place(polygon) : std::array<int, 2>{};
            const uint32_t first = uint32_t(out.vertices.size());
            const Vec3 &normal = part.planes[surface.plane].normal;
            for (const WorldPolygon::Corner &corner : polygon.joined) {
                const Vec3 &p = part.points[corner.point];
                const Vec3 across = minus(p, surface.origin);
                const Vec3 fromLight = minus(p, polygon.lightOrigin);
                gfx::Vertex v{};
                v.pos[0] = p[0], v.pos[1] = p[1], v.pos[2] = -p[2];
                v.uv[0] = dot(across, surface.axes[0]) / float(size->second.w);
                v.uv[1] = dot(across, surface.axes[1]) / float(size->second.h);
                // Pixels' middles, not their edges, are 20 units apart.
                v.uv2[0] =
                    (float(at[0]) + dot(fromLight, surface.lightAxes[0]) / kLightmapUnits + 0.5f) / float(kAtlasWidth);
                v.uv2[1] = float(at[1]) + dot(fromLight, surface.lightAxes[1]) / kLightmapUnits + 0.5f;
                v.normal[0] = normal[0], v.normal[1] = normal[1], v.normal[2] = -normal[2];
                v.color[0] = corner.light.r, v.color[1] = corner.light.g, v.color[2] = corner.light.b;
                v.color[3] = 255;
                out.vertices.push_back(v);
            }
            std::vector<uint32_t> &to = triangles[{layerOf(world, part, surface.flags), texture, hasLight}];
            // The other way round, as negating z turned it over.
            for (uint32_t i = 2; i < polygon.joined.size(); ++i)
                to.insert(to.end(), {first, first + i, first + i - 1});
        }
    out.lightmaps = atlas.take();
    for (gfx::Vertex &v : out.vertices)
        v.uv2[1] /= float(out.lightmaps.h);
    for (const auto &[key, indices] : triangles) {
        const auto &[layer, texture, hasLight] = key;
        out.batches.push_back({layer, texture, hasLight, uint32_t(out.indices.size()), uint32_t(indices.size())});
        out.indices.insert(out.indices.end(), indices.begin(), indices.end());
    }
    Vec3 tee{};
    Vec3 cup{};
    bool marked = false;
    for (const WorldObject &object : world.objects) {
        const Vec3 at = object.vector("Pos");
        if (object.type == "CModelDeco") {
            const WorldProperty *turn = object.find("Rotation");
            out.models.push_back(
                {archivePath(object.text("model_name")), archivePath(object.text("skin_name")),
                 placeOf(at, turn ? turn->numbers : std::array<float, 4>{}, object.number("scale", 1))});
        } else if (object.type == "SkyPointer" && object.number("Index") == 0) {
            // The clouds', numbered 1, is outside the sky in a few worlds.
            out.skyEye = {at[0], at[1], -at[2]};
        } else if (object.type == "ballStart_t") {
            // The marked one of the mat's five, or the last.
            if (!marked)
                tee = at;
            marked = marked || object.number("Default Position") != 0;
        } else if (object.type == "inHole_t") {
            cup = at;
        }
    }
    const float acrossX = cup[0] - tee[0];
    const float acrossZ = cup[2] - tee[2];
    out.startYaw = maths::atan2(acrossX, acrossZ);
    out.startPitch = kStartPitch;
    out.start = {tee[0] - kStartBack * maths::sin(out.startYaw), tee[1] + kStartUp,
                 -(tee[2] - kStartBack * maths::cos(out.startYaw))};
    return out;
}

std::vector<gfx::Vertex> modelVertices(const Model &model, const std::vector<PosedVertex> &posed) {
    std::vector<gfx::Vertex> out;
    out.reserve(model.triangles.size() * 3);
    for (const ModelTriangle &triangle : model.triangles)
        for (size_t i = 0; i < 3; ++i) {
            const PosedVertex &p = posed[triangle.corners[i]];
            gfx::Vertex v{};
            v.pos[0] = p.at[0], v.pos[1] = p.at[1], v.pos[2] = -p.at[2];
            v.uv[0] = triangle.uv[i][0], v.uv[1] = triangle.uv[i][1];
            v.normal[0] = p.normal[0], v.normal[1] = p.normal[1], v.normal[2] = -p.normal[2];
            std::fill(std::begin(v.color), std::end(v.color), uint8_t(255));
            out.push_back(v);
        }
    return out;
}

} // namespace reluva::lithtech

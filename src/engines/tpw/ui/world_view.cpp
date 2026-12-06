// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tpw/ui/world_view.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::tpw {

namespace {

constexpr int kRingDots = 48; // dots around a placed object's radius
constexpr int kQuadCells = 8; // the ground drawn in squares of this many cells a side
// The game lays its largest textures about 16 texels to a cell's side:
// the Polar Zone's cobbles repeat every 90 pixels in the second
// recording, where a path square of 4 cells is 46. Reluva paints at the
// file's second size, half as fine, to keep the picture to 34 MB.
constexpr size_t kGroundLevel = 1;
constexpr int kGroundPixels = 8;
// The layers' textures, two each: base, middle, top, as the Polar Zone's
// source pictures name them (base1, base2, mid1...).
constexpr size_t kLayers = 3;
// The masks: each layer's blend mask, which mixes its two textures, then
// a cover mask for each of the middle's and the top's textures, the same
// size as its texture (from the sizes in the Polar Zone's settings.dat).
constexpr size_t kCoverMasks = 3;
constexpr size_t kMasks = kLayers + 4;

// A picture's pixel, repeating: the land's pictures carry a border of
// half the level's scale on each side for wrapping, left out here.
const uint8_t *wrapped(const image::Image &img, int border, int x, int y) {
    return img.pixel(border + x % (img.w - 2 * border), border + y % (img.h - 2 * border));
}
float wrapped(const Land::Mask &mask, int border, int x, int y) {
    const int mx = border + x % (mask.width - 2 * border);
    const int my = border + y % (mask.height - 2 * border);
    return float(mask.pixels[size_t(my) * size_t(mask.width) + size_t(mx)]) / 255;
}

// A cell's byte, smoothed between the cells' middles as the game's
// ground shows no steps at the cells' edges.
float smoothCell(const Land &land, int byte, float x, float z) {
    const float fx = x - 0.5f;
    const float fz = z - 0.5f;
    const int x0 = std::clamp(int(std::floor(fx)), 0, land.width() - 1);
    const int z0 = std::clamp(int(std::floor(fz)), 0, land.depth() - 1);
    const int x1 = std::min(x0 + 1, land.width() - 1);
    const int z1 = std::min(z0 + 1, land.depth() - 1);
    const float tx = std::clamp(fx - float(x0), 0.0f, 1.0f);
    const float tz = std::clamp(fz - float(z0), 0.0f, 1.0f);
    const float top = float(land.cell(x0, z0)[byte]) * (1 - tx) + float(land.cell(x1, z0)[byte]) * tx;
    const float bottom = float(land.cell(x0, z1)[byte]) * (1 - tx) + float(land.cell(x1, z1)[byte]) * tx;
    return (top * (1 - tz) + bottom * tz) / 255;
}

} // namespace

// The guess, from the Polar Zone's source pictures and the second
// recording: each layer its two textures mixed by its blend mask, the
// cover masks mixed so too; the middle laid over the base where a cell's
// byte 2 and the cover are high enough, the top over both by byte 3,
// so a layer's edges follow its cover's shapes, the snow's in wisps and
// the ice's in crystals. The settings bytes, a pair for each cover
// perhaps, and byte 1 aren't used.
image::Image paintGround(const Land &land) {
    image::Image out;
    if (land.levels().size() <= kGroundLevel)
        return out;
    const Land::Level &level = land.levels()[kGroundLevel];
    const int border = int(level.scale / 2);
    if (level.textures.size() < 2 * kLayers || level.masks.size() < kMasks)
        return out;
    for (const image::Image &t : level.textures)
        if (t.w <= 2 * border || t.h <= 2 * border)
            return out;
    for (const Land::Mask &m : level.masks)
        if (m.width <= 2 * border || m.height <= 2 * border)
            return out;
    out.w = land.width() * kGroundPixels;
    out.h = land.depth() * kGroundPixels;
    out.rgba.assign(size_t(out.w) * size_t(out.h) * 4, 0);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            if (land.cell(x / kGroundPixels, y / kGroundPixels)[0] < 128)
                continue;
            float colour[3];
            for (size_t l = 0; l < kLayers; ++l) {
                const uint8_t *a = wrapped(level.textures[2 * l], border, x, y);
                const uint8_t *b = wrapped(level.textures[2 * l + 1], border, x, y);
                const float t = wrapped(level.masks[l], border, x, y);
                float cover = 1;
                if (l > 0) {
                    const size_t first = kCoverMasks + 2 * (l - 1);
                    const float c0 = wrapped(level.masks[first], border, x, y);
                    const float c1 = wrapped(level.masks[first + 1], border, x, y);
                    const float weight = smoothCell(land, int(l + 1), (float(x) + 0.5f) / kGroundPixels,
                                                    (float(y) + 0.5f) / kGroundPixels);
                    cover = std::clamp(2 * weight + c0 + (c1 - c0) * t - 1, 0.0f, 1.0f);
                }
                for (int i = 0; i < 3; ++i) {
                    const float texel = float(a[i]) + (float(b[i]) - float(a[i])) * t;
                    colour[i] = l == 0 ? texel : colour[i] + (texel - colour[i]) * cover;
                }
            }
            uint8_t *p = out.pixel(x, y);
            for (int i = 0; i < 3; ++i)
                p[i] = uint8_t(std::min(255.0f, colour[i]));
            p[3] = 255;
        }
    return out;
}

namespace {

// The ground lies flat at y = 0 over x from 0 and z from 0, the file's
// first row of cells at the far side, z largest (inferred). Its picture's
// first row is that row, and v runs up a picture, so v is 1 there.
void drawGround(soft3d::Rasterizer &rasterizer, const soft3d::OrbitCamera &camera, const LoadedWorld &world,
                const soft3d::Vec &light) {
    const Land &land = world.land;
    const float size = Land::kCellSize;
    for (int z = 0; z < land.depth(); z += kQuadCells)
        for (int x = 0; x < land.width(); x += kQuadCells) {
            const int x1 = std::min(land.width(), x + kQuadCells);
            const int z1 = std::min(land.depth(), z + kQuadCells);
            const float u0 = float(x) / float(land.width());
            const float u1 = float(x1) / float(land.width());
            const float v0 = 1 - float(z) / float(land.depth());
            const float v1 = 1 - float(z1) / float(land.depth());
            auto at = [&](int cx, int cz) {
                return toViewerWorld({float(cx) * size, 0, float(land.depth() - cz) * size});
            };
            drawTexturedTriangle(rasterizer, camera, {at(x, z), at(x1, z), at(x1, z1)},
                                 {{{u0, v0}, {u1, v0}, {u1, v1}}}, &world.ground, light);
            drawTexturedTriangle(rasterizer, camera, {at(x, z), at(x1, z1), at(x, z1)},
                                 {{{u0, v0}, {u1, v1}, {u0, v1}}}, &world.ground, light);
        }
}

// A square of the colour around (x, y) on the screen, clipped.
void plot(Surface &screen, int x, int y, int size, Color c) {
    for (int dy = 0; dy < size; ++dy)
        for (int dx = 0; dx < size; ++dx) {
            const int sx = x + dx - size / 2;
            const int sy = y + dy - size / 2;
            if (sx < 0 || sy < 0 || sx >= screen.w || sy >= screen.h)
                continue;
            uint8_t *p = screen.row(sy) + sx * 4;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
        }
}

// The placed objects over the drawing: kind 1 cyan, 2 magenta, 3 yellow,
// others white.
void drawObjects(Surface &screen, const soft3d::OrbitCamera &camera, const ObjectMap &objects) {
    for (const ObjectMap::Object &o : objects.objects()) {
        const Color colour = o.kind == 1   ? Color{80, 230, 255}
                             : o.kind == 2 ? Color{255, 80, 230}
                             : o.kind == 3 ? Color{255, 230, 60}
                                           : Color{255, 255, 255};
        auto at = [&](const gfx::Vec3 &p, int size) {
            const soft3d::ViewVertex v = camera.toView(toViewerWorld(p));
            if (v.z < camera.nearZ)
                return;
            const soft3d::ScreenVertex s = camera.project(v);
            plot(screen, int(s.x), int(s.y), size, colour);
        };
        for (int i = 0; i < kRingDots; ++i) {
            const float a = float(i) * 2 * std::numbers::pi_v<float> / kRingDots;
            at({o.position[0] + o.radius * std::cos(a), o.position[1], o.position[2] + o.radius * std::sin(a)}, 2);
        }
        at(o.position, 6);
    }
}

} // namespace

namespace {

// A mesh's box as its node's matrix places it.
std::array<float, 6> placedBox(const Model::Mesh &mesh) {
    std::array<float, 6> box{1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
    for (int corner = 0; corner < 8; ++corner) {
        const gfx::Vec3 p =
            gfx::transformPoint(mesh.transform, {mesh.bounds[corner & 1 ? 3 : 0], mesh.bounds[corner & 2 ? 4 : 1],
                                                 mesh.bounds[corner & 4 ? 5 : 2]});
        for (size_t axis = 0; axis < 3; ++axis) {
            box[axis] = std::min(box[axis], p[axis]);
            box[axis + 3] = std::max(box[axis + 3], p[axis]);
        }
    }
    return box;
}

} // namespace

Error LoadedWorld::load(const SearchSet &files, const std::string &folder) {
    *this = {};
    if (Error err = surroundings.load(files, folder + "/terrain/base.MD2"))
        return err;
    const std::vector<Model::Mesh> &meshes = surroundings.model.meshes();
    for (size_t i = 0; i < meshes.size(); ++i)
        if (meshes[i].name.rfind("basic hoard", 0) == 0)
            fenceMeshes.push_back(i);
        else if (meshes[i].name == "signpost")
            billboard = placedBox(meshes[i]);

    std::vector<uint8_t> data;
    if (!files.read(folder + "/terrain/base.lnd", data) && !land.parse(data)) {
        hasLand = true;
        ground = paintGround(land);
    }
    if (!files.read(folder + "/terrain/base.map", data) && !attributes.parse(data))
        hasAttributes = true;
    if (!files.read(folder + "/scape.omp", data) && !objects.parse(data))
        hasObjects = true;
    hasSky = !sky.load(files, folder);
    return Error::success();
}

soft3d::OrbitCamera worldCamera(const LoadedWorld &world, const WorldView &view, int w, int h) {
    const Land &land = world.land;
    const soft3d::Vec middle =
        toViewerWorld({float(land.width()) * Land::kCellSize / 2, 0, float(land.depth()) * Land::kCellSize / 2});
    const soft3d::Vec target = view.aimed      ? toViewerWorld(view.target)
                               : world.hasLand ? middle
                                               : world.surroundings.centre;
    return soft3d::OrbitCamera(target, view.yaw, view.pitch, view.distance, w, h);
}

void drawWorld(Surface &screen, soft3d::Rasterizer &rasterizer, const LoadedWorld &world, const WorldView &view) {
    drawWorld(screen, rasterizer, world, view, worldCamera(world, view, screen.w, screen.h));
}

void drawWorld(Surface &screen, soft3d::Rasterizer &rasterizer, const LoadedWorld &world, const WorldView &view,
               const soft3d::OrbitCamera &camera) {
    soft3d::Vec light = defaultLight();
    if (view.sky && world.hasSky) {
        if (view.skyShown)
            drawSky(screen, camera, world.sky);
        light = soft3d::normalize(toViewerWorld(world.sky.light));
    }
    rasterizer.begin(screen);
    if (view.fence || world.fenceMeshes.empty()) {
        drawMeshes(rasterizer, camera, world.surroundings, view.textured, light);
    } else {
        // The fence's meshes folded to nothing.
        std::vector<gfx::Mat4> transforms = meshTransforms(world.surroundings, -1, 0);
        for (size_t i : world.fenceMeshes)
            if (i < transforms.size())
                transforms[i] = gfx::Mat4{};
        drawMeshes(rasterizer, camera, world.surroundings, view.textured, light, &transforms);
    }
    if (view.ground && world.hasLand && world.ground.w > 0)
        drawGround(rasterizer, camera, world, light);
    if (view.objects && world.hasObjects)
        drawObjects(screen, camera, world.objects);
}

} // namespace reluva::tpw

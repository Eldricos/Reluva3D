// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How the original lays out its sky box and cloud texture coordinates, and
// how it treats surfaces' lightmaps, was read from the GPL Quake III Arena
// renderer (tr_sky.c, tr_bsp.c); docs/engines/idtech3/formats/shader.md describes
// it. This is new code written from that description.

#include "engines/idtech3/render/world_renderer.h"
#include "engines/idtech3/render/patch.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <tuple>

namespace reluva::idtech3 {

namespace {

// Shaders sorting up to "see through" (5) are opaque: the surfaces
// dynamic lights reach.
constexpr float kLastOpaqueSort = 5;
constexpr float kSkySort = -1; // the sky surfaces' batches: never drawn as surfaces

// A vertex as drawn. Its colour adds up its surface's light styles: until
// a game's code sets them, each is full, as Raven's engines start them
// (rbsp.md). A Quake III map's surfaces have only style 0.
gfx::Vertex toGfx(const BspVertex &v, const BspSurface &s, bool raven, bool overbright) {
    gfx::Vertex g;
    for (int i = 0; i < 3; ++i) {
        g.pos[i] = v.pos[size_t(i)];
        g.normal[i] = v.normal[size_t(i)];
    }
    for (int i = 0; i < 2; ++i) {
        g.uv[i] = v.st[size_t(i)];
        g.uv2[i] = v.lightmap[0][size_t(i)];
    }
    // Each style's light added up: Raven's scaled by the style's colour
    // (full, as a level starts) over 256, as its renderer does.
    int rgb[3] = {};
    for (size_t k = 0; k < kLightStyles; ++k) {
        if (s.vertexStyles[k] == kNoStyle)
            break;
        uint8_t c[3] = {v.color[k][0], v.color[k][1], v.color[k][2]};
        if (overbright)
            brightenLight(c);
        for (int i = 0; i < 3; ++i)
            rgb[i] += raven ? c[i] * 255 : c[i];
    }
    for (int i = 0; i < 3; ++i)
        g.color[i] = static_cast<uint8_t>(std::min(raven ? rgb[i] >> 8 : rgb[i], 255));
    g.color[3] = v.color[0][3];
    return g;
}

// A curve's triangles as the original's renderer lists them, for its
// surface sprites (whose places hang on each triangle's corners and their
// order): each square's top left, below it, right of it; then right of
// it, below it, diagonally (RB_SurfaceGrid).
std::vector<uint32_t> originalGridTriangles(const PatchGrid &grid, uint32_t base,
                                            float lodError = std::numeric_limits<float>::infinity()) {
    const GridDetail g = gridDetail(grid, lodError);
    std::vector<uint32_t> out;
    const int w = grid.width;
    const int h = grid.height;
    auto at = [&](int r, int c) { return base + uint32_t(g.flipped ? (h - 1 - c) * w + r : r * w + c); };
    for (size_t i = 0; i + 1 < g.rows.size(); ++i)
        for (size_t j = 0; j + 1 < g.cols.size(); ++j) {
            const uint32_t v1 = at(g.rows[i], g.cols[j + 1]);
            const uint32_t v2 = at(g.rows[i], g.cols[j]);
            const uint32_t v3 = at(g.rows[i + 1], g.cols[j]);
            const uint32_t v4 = at(g.rows[i + 1], g.cols[j + 1]);
            out.insert(out.end(), {v2, v3, v1, v1, v3, v4});
        }
    return out;
}

} // namespace

void brightenLight(uint8_t *rgb) {
    int c[3] = {rgb[0] * 2, rgb[1] * 2, rgb[2] * 2};
    const int top = std::max({c[0], c[1], c[2]});
    for (int i = 0; i < 3; ++i)
        rgb[i] = static_cast<uint8_t>(top > 255 ? c[i] * 255 / top : c[i]);
}

void WorldRenderer::clear() {
    // The views' meshes first: they use the level's vertices.
    for (ViewSlot &v : _slots) {
        if (v.mesh)
            _r.destroyMesh(v.mesh);
        v = ViewSlot{};
    }
    _activeSlot = 0;
    _portals.clear();
    _sprites.clear();
    _surfaceSprites.clear();
    _spriteShaders.clear();
    _spriteCurves.clear();
    for (gfx::MeshId m : {_mesh, _skyMesh})
        if (m)
            _r.destroyMesh(m);
    _mesh = _skyMesh = 0;
    _surfaceRanges.clear();
    _allIndices.clear();
    _curveOf.clear();
    _curves.clear();
    for (gfx::TextureId t : _lightmaps)
        _r.destroyTexture(t);
    _lightmaps.clear();
    for (const auto &slots : _styleLightmaps)
        for (gfx::TextureId t : slots)
            if (t)
                _r.destroyTexture(t);
    _styleLightmaps.clear();
    _styles = fullLightStyles();
    _raven = false;
    _vertices.clear();
    _styledVertices.clear();
    _fogs.clear();
    _eyeFog = -1;
    _clearColor = {};
    _batches.clear();
    _sorts.clear();
    _litSurfaces.clear();
    _skySides = {};
    _skyMaterial = -1;
    _triangles = 0;
}

void WorldRenderer::drawFog(int material, const gfx::DrawCall &base, int fog, float time) const {
    // With the goggles on, every surface is in their fog (jk2sp.exe
    // 0x472d35).
    if (_goggles)
        _shaders.drawFog(material, base, *_goggles, time);
    else if (fog >= 0)
        _shaders.drawFog(material, base, _fogs[size_t(fog)], time);
}

Color WorldRenderer::clearColor() const {
    // The goggles' fog's colour instead (0x45d076).
    if (_goggles) {
        auto byte = [](float c) { return uint8_t(std::clamp(c, 0.0f, 1.0f) * 255); };
        return {byte(_goggles->color[0]), byte(_goggles->color[1]), byte(_goggles->color[2])};
    }
    return _clearColor;
}

gfx::TextureId WorldRenderer::lightmapTexture(int lightmap) const {
    // The goggles show the level unlit: a lightmap stage binds *white
    // (0x4781bd).
    if (lightmap < 0)
        return 0;
    return _goggles ? _shaders.white() : _lightmaps[size_t(lightmap)];
}

void WorldRenderer::setGoggles(const ShaderCache::Fog *fog) {
    _goggles = fog ? std::optional<ShaderCache::Fog>(*fog) : std::nullopt;
}

void WorldRenderer::buildSky(const ShaderDef &sky) {
    // A box around the camera. Each side maps (s, t) in -1..1 to a direction
    // the way the original lays its sky box out; the far box's images go on
    // the sides in its order (rt, bk, lf, ft, up, dn). Cloud layers get the
    // original's texture coordinates: where the direction meets a dome
    // `cloudHeight` above the camera on a world of radius 4096.
    static const int kAxes[6][3] = {{3, -1, 2}, {-3, 1, 2}, {1, 3, 2}, {-1, -3, 2}, {-2, -1, 3}, {2, -1, -3}};
    static const char *const kSuffix[6] = {"rt", "bk", "lf", "ft", "up", "dn"};
    static const int kImageForSide[6] = {0, 2, 1, 3, 4, 5};
    constexpr int kSubdiv = 8;
    constexpr float kBox = 1024;
    constexpr float kWorldRadius = 4096;
    const float h = sky.cloudHeight;

    std::vector<gfx::Vertex> verts;
    std::vector<uint32_t> indices;
    for (int side = 0; side < 6; ++side) {
        const uint32_t base = uint32_t(verts.size());
        _skySideFirst[size_t(side)] = uint32_t(indices.size());
        for (int j = 0; j <= kSubdiv; ++j)
            for (int i = 0; i <= kSubdiv; ++i) {
                const float s = float(i) / kSubdiv * 2 - 1;
                const float t = float(j) / kSubdiv * 2 - 1;
                const float b[3] = {s * kBox, t * kBox, kBox};
                gfx::Vertex v{};
                for (int k = 0; k < 3; ++k) {
                    const int axis = kAxes[side][k];
                    v.pos[k] = axis < 0 ? -b[-axis - 1] : b[axis - 1];
                }
                // Image rows run top to bottom: t = +1 is the top.
                v.uv[0] = (s + 1) / 2;
                v.uv[1] = 1 - (t + 1) / 2;
                const float x = v.pos[0];
                const float y = v.pos[1];
                const float z = v.pos[2];
                const float len2 = x * x + y * y + z * z;
                const float p = (-2 * z * kWorldRadius + 2 * std::sqrt(z * z * kWorldRadius * kWorldRadius +
                                                                       len2 * (2 * kWorldRadius * h + h * h))) /
                                (2 * len2);
                const float c[3] = {x * p, y * p, z * p + kWorldRadius};
                const float cl = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
                v.uv2[0] = std::acos(c[0] / cl);
                v.uv2[1] = std::acos(c[1] / cl);
                v.normal[2] = 1;
                v.color[0] = v.color[1] = v.color[2] = v.color[3] = 255;
                verts.push_back(v);
            }
        for (int j = 0; j < kSubdiv; ++j)
            for (int i = 0; i < kSubdiv; ++i) {
                const uint32_t a = base + uint32_t(j * (kSubdiv + 1) + i);
                indices.insert(indices.end(), {a, a + 1, a + kSubdiv + 1, a + 1, a + kSubdiv + 2, a + kSubdiv + 1});
            }
    }
    _skySideCount = uint32_t(indices.size() / 6);
    _cloudCount = _skySideCount * 5; // every side but the bottom
    if (_r.createMesh(verts, indices, _skyMesh))
        return;
    if (!sky.skyFarBox.empty())
        for (int side = 0; side < 6; ++side)
            _skySides[size_t(side)] =
                _shaders.image(sky.skyFarBox + "_" + kSuffix[kImageForSide[side]], true, !sky.noMipmaps, !sky.noPicmip);
}

Error WorldRenderer::load(const Bsp &bsp, const ShaderLibrary &library) {
    clear();
    // The lightmaps brightened. Raven's other styles each get a lightmap of
    // their own per slot, their light where the surface's first style's is
    // (each surface has its own place in each lightmap, true of every Jedi
    // Outcast map), drawn as passes added after the lightmap stage's, as
    // the original's FinishShader adds them (rbsp.md).
    _raven = bsp.raven;
    constexpr size_t kPixels = size_t(kLightmapSize) * kLightmapSize;
    std::vector<uint8_t> base(bsp.lightmapCount() * kPixels * 4, 0);
    for (size_t i = 0; i < bsp.lightmapCount() * kPixels; ++i) {
        std::copy_n(&bsp.lightmaps[i * 3], 3, &base[i * 4]);
        if (_overbright)
            brightenLight(&base[i * 4]);
        base[i * 4 + 3] = 255;
    }
    gfx::TextureParams lightmapParams;
    lightmapParams.clamp = true;
    lightmapParams.mipmaps = false;
    for (size_t l = 0; l < bsp.lightmapCount(); ++l) {
        gfx::TextureId t = 0;
        if (Error err =
                _r.createTexture(kLightmapSize, kLightmapSize, base.data() + l * kPixels * 4, lightmapParams, t))
            return err;
        _lightmaps.push_back(t);
    }
    std::vector<std::array<std::vector<uint8_t>, kLightStyles - 1>> slots(bsp.lightmapCount());
    for (const BspSurface &s : bsp.surfaces) {
        if (s.lightmap[0] < 0 || size_t(s.lightmap[0]) >= bsp.lightmapCount() || s.lightmapStyles[0] == kNoStyle)
            continue;
        for (size_t k = 1; k < kLightStyles && s.lightmapStyles[k] != kNoStyle; ++k) {
            if (s.lightmap[k] < 0 || size_t(s.lightmap[k]) >= bsp.lightmapCount())
                continue;
            std::vector<uint8_t> &to = slots[size_t(s.lightmap[0])][k - 1];
            if (to.empty())
                to.assign(kPixels * 4, 0);
            for (int y = 0; y < s.lightmapSize[1]; ++y)
                for (int x = 0; x < s.lightmapSize[0]; ++x) {
                    const int tx = s.lightmapPos[0][0] + x;
                    const int ty = s.lightmapPos[0][1] + y;
                    const int fx = s.lightmapPos[k][0] + x;
                    const int fy = s.lightmapPos[k][1] + y;
                    if (tx < 0 || ty < 0 || fx < 0 || fy < 0 || tx >= kLightmapSize || ty >= kLightmapSize ||
                        fx >= kLightmapSize || fy >= kLightmapSize)
                        continue;
                    std::copy_n(&base[(size_t(s.lightmap[k]) * kPixels + size_t(fy) * kLightmapSize + size_t(fx)) * 4],
                                4, &to[(size_t(ty) * kLightmapSize + size_t(tx)) * 4]);
                }
        }
    }
    _styleLightmaps.assign(bsp.lightmapCount(), {});
    for (size_t l = 0; l < slots.size(); ++l)
        for (size_t k = 0; k + 1 < kLightStyles; ++k)
            if (!slots[l][k].empty())
                if (Error err = _r.createTexture(kLightmapSize, kLightmapSize, slots[l][k].data(), lightmapParams,
                                                 _styleLightmaps[l][k]))
                    return err;

    const auto byte = [](float c) { return uint8_t(std::clamp(c, 0.0f, 1.0f) * 255); };
    for (const BspFog &f : bsp.fogs) {
        Fog fog;
        if (const ShaderDef *def = library.find(f.shader); def && def->fog) {
            fog.color = def->fogColor;
            fog.distance = def->fogDistance;
        }
        // A volume's box: its brush's first six sides, the axial ones (as
        // the original, 0x45f1b5); the whole level's, as far as it goes
        // (0x45f13f).
        fog.mins = {-65536, -65536, -65536};
        fog.maxs = {65536, 65536, 65536};
        if (f.brush >= 0 && size_t(f.brush) < bsp.brushes.size()) {
            const BspBrush &b = bsp.brushes[size_t(f.brush)];
            for (size_t k = 0; k < 6 && b.firstSide + k < bsp.brushSides.size(); ++k) {
                const size_t plane = size_t(bsp.brushSides[b.firstSide + k].plane);
                if (plane >= bsp.planes.size())
                    continue;
                const float dist = bsp.planes[plane].dist;
                if (k % 2)
                    fog.maxs[k / 2] = dist;
                else
                    fog.mins[k / 2] = -dist;
            }
            fog.brush = true;
        }
        // The brush side the volume is seen through is its surface.
        if (f.visibleSide >= 0 && f.brush >= 0 && size_t(f.brush) < bsp.brushes.size()) {
            const size_t side = size_t(bsp.brushes[size_t(f.brush)].firstSide + f.visibleSide);
            if (side < bsp.brushSides.size() && size_t(bsp.brushSides[side].plane) < bsp.planes.size()) {
                const BspPlane &p = bsp.planes[size_t(bsp.brushSides[side].plane)];
                fog.plane = {p.normal[0], p.normal[1], p.normal[2], p.dist};
            }
        }
        if (f.brush == -1)
            _clearColor = {byte(fog.color[0]), byte(fog.color[1]), byte(fog.color[2])};
        _fogs.push_back(fog);
    }

    // Every surface's triangles, grouped by what they're drawn with and
    // ordered by sort key.
    std::vector<gfx::Vertex> vertices;
    using GroupKey = std::tuple<float, int, int, int, int, uint32_t>;
    std::map<GroupKey, std::vector<uint32_t>> groups; // (sort, material, lightmap, fog, model, other styles)
    // Opaque surfaces, for dynamic lights: their group, where their
    // triangles start in it and how many indices, and their bounds.
    struct Pending {
        GroupKey group;
        uint32_t offset = 0;
        uint32_t count = 0;
        std::array<float, 3> mins{};
        std::array<float, 3> maxs{};
        int surface = -1;
    };
    std::vector<Pending> pending;
    // Every world surface's triangles in its group, to draw only those
    // that can be seen (setView).
    struct Placed {
        GroupKey group;
        uint32_t offset = 0;
        uint32_t count = 0;
        std::array<float, 3> mins{};
        std::array<float, 3> maxs{};
    };
    std::vector<std::optional<Placed>> placed(bsp.surfaces.size());
    std::vector<BspVertex> patchVerts;
    std::vector<uint32_t> patchIndices;
    // Curves cut as the original's: finely enough to stray from round by
    // at most r_subdivisions units, neighbours stitched.
    const std::vector<PatchGrid> grids = buildPatchGrids(bsp, _subdivisions);
    for (size_t mi = 0; mi < bsp.models.size(); ++mi) {
        const BspModel &model = bsp.models[mi];
        for (int si = model.firstSurface; si < model.firstSurface + model.numSurfaces; ++si) {
            const BspSurface &s = bsp.surfaces[size_t(si)];
            if (s.type != SurfaceType::kPlanar && s.type != SurfaceType::kTriangleSoup && s.type != SurfaceType::kPatch)
                continue;
            // Triangle soups are always lit by their vertices, as are
            // surfaces without a lightmap.
            const bool lightmapped = s.lightmap[0] >= 0 && size_t(s.lightmap[0]) < _lightmaps.size() &&
                                     s.type != SurfaceType::kTriangleSoup && !_vertexLight;
            const int materialIndex = _shaders.material(bsp.shaders[size_t(s.shader)].name,
                                                        lightmapped ? Lighting::kLightmap : Lighting::kVertex);
            const ShaderCache::Material &mat = _shaders.get(materialIndex);
            // The sky's surfaces aren't drawn, but kept for where the sky
            // shows (drawSkyShape), in batches of their own sort.
            bool sky = false;
            if (mat.skip) {
                const ShaderDef *def = library.find(bsp.shaders[size_t(s.shader)].name);
                if (!def || !def->sky || mi != 0)
                    continue;
                sky = true;
            }
            // Quads that turn to face the camera: kept aside, rebuilt as
            // they're drawn (a quad each four vertices and six indices).
            if (!sky && mat.autosprite && mi == 0 && s.type != SurfaceType::kPatch && s.numVertices >= 4 &&
                s.numVertices % 4 == 0 && s.numIndices == s.numVertices / 4 * 6) {
                Sprite sp;
                sp.surface = si;
                sp.material = materialIndex;
                sp.lightmap = lightmapped ? s.lightmap[0] : -1;
                sp.fog = s.fog;
                sp.sort = mat.sort;
                sp.kind = mat.autosprite;
                const BspVertex *sv = &bsp.vertices[size_t(s.firstVertex)];
                for (int i = 0; i < s.numVertices; ++i)
                    sp.vertices.push_back(toGfx(sv[i], s, _raven, _overbright));
                for (int i = 0; i < s.numIndices; ++i)
                    sp.indices.push_back(uint32_t(bsp.indices[size_t(s.firstIndex + i)]));
                _sprites.push_back(std::move(sp));
                continue;
            }
            // Other styles, packed a byte each (their passes differ).
            uint32_t otherStyles = 0xffffff;
            if (lightmapped)
                otherStyles = uint32_t(s.lightmapStyles[1]) | uint32_t(s.lightmapStyles[2]) << 8 |
                              uint32_t(s.lightmapStyles[3]) << 16;
            const GroupKey key{sky ? kSkySort : mat.sort,
                               materialIndex,
                               lightmapped ? s.lightmap[0] : -1,
                               s.fog,
                               int(mi),
                               otherStyles};
            std::vector<uint32_t> &out = groups[key];
            const auto offset = uint32_t(out.size());
            const uint32_t base = uint32_t(vertices.size());
            const BspVertex *v = &bsp.vertices[size_t(s.firstVertex)];
            if (s.type == SurfaceType::kPatch) {
                patchVerts.clear();
                patchIndices.clear();
                const PatchGrid &grid = grids[size_t(si)];
                triangulateGrid(grid, patchVerts, patchIndices);
                if (mi == 0 && !sky && grid.width >= 2 && grid.height >= 2) {
                    Curve curve{grid, base, false};
                    // Turned as triangulateGrid turns the whole grid: by
                    // its first triangle that isn't flat against the
                    // normal.
                    const std::vector<uint32_t> order = originalGridTriangles(grid, 0);
                    for (size_t t = 0; t + 2 < order.size(); t += 3) {
                        const BspVertex &a = grid.points[order[t]];
                        const BspVertex &b = grid.points[order[t + 1]];
                        const BspVertex &d = grid.points[order[t + 2]];
                        const float e1[3] = {b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2]};
                        const float e2[3] = {d.pos[0] - a.pos[0], d.pos[1] - a.pos[1], d.pos[2] - a.pos[2]};
                        const float side = (e1[1] * e2[2] - e1[2] * e2[1]) * a.normal[0] +
                                           (e1[2] * e2[0] - e1[0] * e2[2]) * a.normal[1] +
                                           (e1[0] * e2[1] - e1[1] * e2[0]) * a.normal[2];
                        if (std::fabs(side) > 1e-6f) {
                            curve.turned = side > 0;
                            break;
                        }
                    }
                    curve.grid.points.clear();
                    if (_curveOf.size() != bsp.surfaces.size())
                        _curveOf.assign(bsp.surfaces.size(), -1);
                    _curveOf[size_t(si)] = int(_curves.size());
                    _curves.push_back(std::move(curve));
                }
                for (const BspVertex &pv : patchVerts) {
                    noteStyledVertex(pv, s, uint32_t(vertices.size()));
                    vertices.push_back(toGfx(pv, s, _raven, _overbright));
                }
                for (uint32_t i : patchIndices)
                    out.push_back(base + i);
            } else {
                for (int i = 0; i < s.numVertices; ++i) {
                    noteStyledVertex(v[i], s, uint32_t(vertices.size()));
                    vertices.push_back(toGfx(v[i], s, _raven, _overbright));
                }
                for (int i = 0; i + 2 < s.numIndices; i += 3)
                    for (int k = 0; k < 3; ++k)
                        out.push_back(base + uint32_t(bsp.indices[size_t(s.firstIndex + i + k)]));
            }
            // Taken now: making the sprites' materials can move this one.
            const float sort = mat.sort;
            const bool deformed = mat.deforms[0].type != gfx::Deform::Type::kNone;
            if (mi == 0 && !sky && out.size() > offset)
                if (const ShaderDef *def = library.find(bsp.shaders[size_t(s.shader)].name)) {
                    std::vector<SpriteStage> stages = spriteStages(*def, sort);
                    if (!stages.empty() && s.type == SurfaceType::kPatch) {
                        SpriteCurve curve;
                        curve.surface = si;
                        curve.fog = s.fog;
                        curve.sort = sort;
                        curve.stages = std::move(stages);
                        curve.vertices.assign(vertices.begin() + base, vertices.end());
                        curve.grid = grids[size_t(si)];
                        curve.grid.points.clear();
                        _spriteCurves.push_back(std::move(curve));
                    } else if (!stages.empty()) {
                        addSurfaceSprites(si, stages, s.fog, sort, vertices, &out[offset], out.size() - offset);
                    }
                }
            // Solid, unmoving surfaces take dynamic lights (the world's:
            // brush entities move).
            if (mi == 0 && out.size() > offset) {
                Placed p{key, offset, uint32_t(out.size()) - offset, {1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
                for (size_t vi = base; vi < vertices.size(); ++vi)
                    for (size_t k = 0; k < 3; ++k) {
                        p.mins[k] = std::min(p.mins[k], vertices[vi].pos[k]);
                        p.maxs[k] = std::max(p.maxs[k], vertices[vi].pos[k]);
                    }
                placed[size_t(si)] = p;
            }
            if (mi == 0 && !sky && sort <= kLastOpaqueSort && !deformed && out.size() > offset) {
                Pending p{key, offset, uint32_t(out.size()) - offset, {1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}, si};
                for (size_t vi = base; vi < vertices.size(); ++vi)
                    for (size_t k = 0; k < 3; ++k) {
                        p.mins[k] = std::min(p.mins[k], vertices[vi].pos[k]);
                        p.maxs[k] = std::max(p.maxs[k], vertices[vi].pos[k]);
                    }
                pending.push_back(p);
            }
        }
    }

    std::vector<uint32_t> indices;
    std::map<GroupKey, uint32_t> groupStart;
    std::map<GroupKey, int> groupBatch;
    for (const auto &[key, list] : groups) {
        if (list.empty())
            continue;
        groupStart[key] = uint32_t(indices.size());
        groupBatch[key] = int(_batches.size());
        Batch b;
        b.sort = std::get<0>(key);
        b.material = std::get<1>(key);
        b.lightmap = std::get<2>(key);
        for (size_t k = 0; k < b.styles.size(); ++k)
            b.styles[k] = uint8_t(std::get<5>(key) >> (8 * k));
        b.fog = std::get<3>(key);
        b.firstIndex = uint32_t(indices.size());
        b.indexCount = uint32_t(list.size());
        b.model = std::get<4>(key);
        _batches.push_back(b);
        indices.insert(indices.end(), list.begin(), list.end());
    }
    _triangles = indices.size() / 3;
    for (const Pending &p : pending)
        _litSurfaces.push_back({groupStart[p.group] + p.offset, p.count, p.mins, p.maxs, p.surface});
    _surfaceRanges.assign(bsp.surfaces.size(), {});
    for (size_t s = 0; s < placed.size(); ++s)
        if (placed[s])
            _surfaceRanges[s] = {groupBatch[placed[s]->group], groupStart[placed[s]->group] + placed[s]->offset,
                                 placed[s]->count, placed[s]->mins, placed[s]->maxs};
    // The mirrors and portals: each surface's plane (from its first
    // triangle) and bounds, and its shader's range.
    for (size_t s = 0; s < _surfaceRanges.size(); ++s) {
        const SurfaceRange &r = _surfaceRanges[s];
        if (r.batch < 0 || r.count < 3)
            continue;
        const ShaderCache::Material &mat = _shaders.get(_batches[size_t(r.batch)].material);
        if (!mat.portal)
            continue;
        const float *p0 = vertices[indices[r.firstIndex]].pos;
        const float *p1 = vertices[indices[r.firstIndex + 1]].pos;
        const float *p2 = vertices[indices[r.firstIndex + 2]].pos;
        const std::array<float, 3> e1{p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
        const std::array<float, 3> e2{p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
        std::array<float, 3> n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                               e1[0] * e2[1] - e1[1] * e2[0]};
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f)
            continue;
        for (float &v : n)
            v /= len;
        _portals.push_back({int(s), n, n[0] * p0[0] + n[1] * p0[1] + n[2] * p0[2], r.mins, r.maxs, mat.portalRange});
    }
    // What visibility needs of the map, kept.
    _visPlanes = bsp.planes;
    _visNodes = bsp.nodes;
    _visLeafs = bsp.leafs;
    _visLeafSurfaces = bsp.leafSurfaces;
    _visClusters = bsp.visClusters;
    _visClusterBytes = bsp.visClusterBytes;
    _visData = bsp.visData;
    _allIndices = indices;

    // The sky, from the first sky shader the map uses.
    for (const BspShader &s : bsp.shaders)
        if (const ShaderDef *def = library.find(s.name); def && def->sky) {
            buildSky(*def);
            _skyMaterial = def->stages.empty() ? -1 : _shaders.material(*def, Lighting::kVertex, true);
            break;
        }

    if (indices.empty())
        return Error::fail("The map has nothing to draw");
    for (const Batch &b : _batches)
        if (b.sort != kSkySort)
            _sorts.push_back(b.sort);
    for (const Sprite &sp : _sprites)
        _sorts.push_back(sp.sort);
    for (float sort : _surfaceSprites.sorts())
        _sorts.push_back(sort);
    std::sort(_sorts.begin(), _sorts.end());
    _sorts.erase(std::unique(_sorts.begin(), _sorts.end()), _sorts.end());
    if (!_styledVertices.empty())
        _vertices = vertices;
    return _r.createMesh(vertices, indices, _mesh);
}

void WorldRenderer::noteStyledVertex(const BspVertex &v, const BspSurface &s, uint32_t index) {
    if (s.vertexStyles[0] == 0 && s.vertexStyles[1] == kNoStyle)
        return; // the level's steady light alone, which the games don't change
    StyledVertex sv;
    sv.vertex = index;
    sv.styles = s.vertexStyles;
    for (size_t k = 0; k < kLightStyles; ++k) {
        sv.rgb[k] = {v.color[k][0], v.color[k][1], v.color[k][2]};
        if (_overbright)
            brightenLight(sv.rgb[k].data());
    }
    _styledVertices.push_back(sv);
}

std::vector<ShaderCache::StyledLightmap> WorldRenderer::stylePasses(const Batch &b) const {
    std::vector<ShaderCache::StyledLightmap> out;
    if (b.lightmap < 0 || size_t(b.lightmap) >= _styleLightmaps.size())
        return out;
    for (size_t k = 0; k < b.styles.size() && b.styles[k] != kNoStyle; ++k) {
        gfx::TextureId t = _styleLightmaps[size_t(b.lightmap)][k];
        if (!t)
            continue;
        if (_goggles)
            t = _shaders.white();
        const std::array<uint8_t, 4> &c = _styles[b.styles[k] % kStyleCount];
        out.push_back({t, {float(c[0]) / 255, float(c[1]) / 255, float(c[2]) / 255, float(c[3]) / 255}});
    }
    return out;
}

void WorldRenderer::setLightStyles(const LightStyleColors &colors) {
    std::array<bool, kStyleCount> changed{};
    bool any = false;
    for (size_t i = 0; i < size_t(kStyleCount); ++i)
        if (colors[i] != _styles[i])
            any = changed[i] = true;
    if (!any)
        return;
    // Lightmaps' passes take the colours as they're drawn.
    _styles = colors;
    // The vertices lit by one, each style's colour times its light added
    // up over 256, as Raven's renderer does (ComputeFinalVertexColor).
    bool vertices = false;
    for (const StyledVertex &sv : _styledVertices) {
        bool touched = false;
        for (size_t k = 0; k < kLightStyles && sv.styles[k] != kNoStyle; ++k)
            touched = touched || changed[sv.styles[k] % kStyleCount];
        if (!touched || sv.vertex >= _vertices.size())
            continue;
        int rgb[3] = {};
        for (size_t k = 0; k < kLightStyles && sv.styles[k] != kNoStyle; ++k) {
            const std::array<uint8_t, 4> &color = _styles[sv.styles[k] % kStyleCount];
            for (size_t c = 0; c < 3; ++c)
                rgb[c] += sv.rgb[k][c] * color[c];
        }
        for (size_t c = 0; c < 3; ++c)
            _vertices[sv.vertex].color[c] = uint8_t(std::min(rgb[c] >> 8, 255));
        vertices = true;
    }
    if (vertices && _mesh)
        _r.setMeshVertices(_mesh, _vertices);
}

void WorldRenderer::drawSky(float time) const {
    // Around the camera, before the rest, which covers it.
    if (_skyMesh && !_fastSky) {
        for (size_t side = 0; side < 6; ++side) {
            if (!_skySides[side])
                continue;
            gfx::DrawCall call;
            call.mesh = _skyMesh;
            call.firstIndex = _skySideFirst[side];
            call.indexCount = _skySideCount;
            call.texture = _skySides[side];
            call.followCamera = true;
            call.state.depthTest = call.state.depthWrite = false;
            call.state.cull = gfx::Cull::kNone;
            _r.draw(call);
        }
        if (_skyMaterial >= 0) {
            gfx::DrawCall clouds;
            clouds.mesh = _skyMesh;
            clouds.indexCount = _cloudCount;
            _shaders.draw(_skyMaterial, clouds, 0, time, true);
        }
    }
}

void WorldRenderer::drawSkyShape(const gfx::DrawState &state) const {
    const ViewSlot *view = culled();
    for (size_t i = 0; i < _batches.size(); ++i) {
        const Batch &b = _batches[i];
        if (b.sort != kSkySort)
            continue;
        gfx::DrawCall call;
        call.mesh = drawMesh();
        call.firstIndex = b.firstIndex;
        call.indexCount = b.indexCount;
        if (view) {
            if (!view->batchRanges[i].second)
                continue;
            call.firstIndex = view->batchRanges[i].first;
            call.indexCount = view->batchRanges[i].second;
        }
        call.state = state;
        _r.draw(call);
    }
}

void WorldRenderer::drawDynamicLights(const std::vector<gfx::DynamicLight> &lights) const {
    if (lights.empty() || !_mesh)
        return;
    _r.setDynamicLights(lights);
    const size_t n = std::min<size_t>(lights.size(), gfx::kMaxDynamicLights);
    gfx::DrawCall call;
    call.mesh = drawMesh();
    call.dynamicLights = true;
    const ViewSlot *view = culled();
    // Over what's drawn: the result is what's there times (1 + the light).
    call.state.src = gfx::Blend::kDstColor;
    call.state.dst = gfx::Blend::kOne;
    call.state.depthEqual = true;
    call.state.depthWrite = false;
    call.state.cull = gfx::Cull::kNone;
    for (const LitSurface &s : _litSurfaces) {
        // Only those drawn this frame, from where they are in its list.
        uint32_t first = s.firstIndex;
        if (view) {
            if (s.surface < 0 || view->frameMark[size_t(s.surface)] != view->frameStamp)
                continue;
            first = view->frameFirst[size_t(s.surface)];
        }
        bool reached = false;
        for (size_t i = 0; i < n && !reached; ++i) {
            const gfx::DynamicLight &l = lights[i];
            reached = true;
            for (size_t k = 0; k < 3; ++k)
                reached = reached && l.origin[k] + l.radius >= s.mins[k] && l.origin[k] - l.radius <= s.maxs[k];
        }
        if (!reached)
            continue;
        call.firstIndex = first;
        call.indexCount = s.indexCount;
        _r.draw(call);
    }
}

void WorldRenderer::drawSurfaces(float time, float sortMin, float sortMax, bool worldOnly) const {
    const ViewSlot *view = culled();
    _shaders.setWhiteVertexLight(_goggles.has_value());
    for (size_t i = 0; i < _batches.size(); ++i) {
        const Batch &b = _batches[i];
        if (b.sort < sortMin || b.sort > sortMax || (worldOnly && b.model != 0))
            continue;
        gfx::DrawCall base;
        base.mesh = drawMesh();
        base.firstIndex = b.firstIndex;
        base.indexCount = b.indexCount;
        // Only what can be seen (setView), when that's known.
        if (view) {
            if (!view->batchRanges[i].second)
                continue;
            base.firstIndex = view->batchRanges[i].first;
            base.indexCount = view->batchRanges[i].second;
        }
        const std::vector<ShaderCache::StyledLightmap> styles = stylePasses(b);
        _shaders.draw(b.material, base, lightmapTexture(b.lightmap), time, false, nullptr,
                      styles.empty() ? nullptr : &styles);
        drawFog(b.material, base, b.fog, time);
    }
    drawSprites(time, sortMin, sortMax);
    _shaders.setWhiteVertexLight(false);
    drawSurfaceSprites(time, sortMin, sortMax);
}

int WorldRenderer::leafAt(const std::array<float, 3> &p) const {
    if (_visNodes.empty())
        return _visLeafs.empty() ? -1 : 0;
    int node = 0;
    while (node >= 0) {
        const BspNode &n = _visNodes[size_t(node)];
        const BspPlane &pl = _visPlanes[size_t(n.plane)];
        node = n.children[p[0] * pl.normal[0] + p[1] * pl.normal[1] + p[2] * pl.normal[2] - pl.dist >= 0 ? 0 : 1];
    }
    return -1 - node;
}

const ShaderCache::Fog *WorldRenderer::fogFor(const std::array<float, 3> &center, float radius) const {
    std::array<float, 3> low{};
    std::array<float, 3> high{};
    for (size_t k = 0; k < 3; ++k) {
        low[k] = center[k] - radius;
        high[k] = center[k] + radius;
    }
    return fogForBox(low, high);
}

const ShaderCache::Fog *WorldRenderer::fogForBox(const std::array<float, 3> &low, const std::array<float, 3> &high,
                                                 bool touching) const {
    if (_goggles)
        return &*_goggles; // everything in the goggles' fog (0x4749bf)
    if (!_raven) {
        // Quake III's, and Elite Force's renderers (stvoyHM.exe 0x4781d0,
        // 0x456631, 0x46b9e1; stvoy.exe the same): the first fog whose box
        // overlaps it.
        for (const Fog &f : _fogs) {
            bool in = true;
            for (size_t k = 0; k < 3 && in; ++k)
                in = touching ? low[k] <= f.maxs[k] && high[k] >= f.mins[k] : low[k] < f.maxs[k] && high[k] > f.mins[k];
            if (in)
                return &f;
        }
        return nullptr;
    }
    // As the original's renderer for models, sprites and polygons
    // (jk2sp.exe 0x4749a0, 0x467bc0, 0x472990, 0x477a85): the fogs in
    // turn; one holding the whole box is taken; one holding a corner of
    // it is taken if it's the one the eye is in or shares its red and
    // green with it (0x4731e0), else kept if it's the first such; at the
    // end, the one kept. The whole level's fog holds everything.
    auto inside = [](const Fog &f, const std::array<float, 3> &p) {
        for (size_t k = 0; k < 3; ++k)
            if (p[k] < f.mins[k] || p[k] > f.maxs[k])
                return false;
        return true;
    };
    const Fog *first = nullptr;
    for (size_t i = 0; i < _fogs.size(); ++i) {
        const Fog &f = _fogs[i];
        if (inside(f, low) && inside(f, high))
            return &f;
        if (!inside(f, low) && !inside(f, high))
            continue;
        if (_eyeFog >= 0) {
            const Fog &eye = _fogs[size_t(_eyeFog)];
            if (int(i) == _eyeFog || (eye.color[0] == f.color[0] && eye.color[1] == f.color[1]))
                return &f;
        }
        if (!first)
            first = &f;
    }
    return first;
}

void WorldRenderer::setView(int slot, const std::array<float, 3> &eye, const std::array<uint8_t, 32> &areaMask,
                            const gfx::Mat4 &viewProj) {
    // The fog the eye is in (0x473230): only where the level's contents
    // say fog, which only a fog volume's brush gives; then the first fog
    // whose box holds it.
    _eyeFog = -1;
    auto holds = [&eye](const Fog &f) {
        for (size_t k = 0; k < 3; ++k)
            if (eye[k] < f.mins[k] || eye[k] > f.maxs[k])
                return false;
        return true;
    };
    if (std::any_of(_fogs.begin(), _fogs.end(), [&](const Fog &f) { return f.brush && holds(f); }))
        for (size_t i = 0; i < _fogs.size() && _eyeFog < 0; ++i)
            if (holds(_fogs[i]))
                _eyeFog = int(i);
    _slots[size_t(slot)].eye = eye;
    _slots[size_t(slot)].eyeSet = true;
    // As the original's renderer: the leaves whose cluster the eye's can
    // see (the map's vis data) and whose area a closed door doesn't hide
    // (the area mask, a bit set for each hidden one), and their surfaces,
    // worked out again when the cluster or the mask changes; then, each
    // frame the view moves, those of them inside the view. Outside the map
    // (no cluster), everything.
    _activeSlot = std::clamp(slot, 0, int(_slots.size()) - 1);
    ViewSlot &v = _slots[size_t(_activeSlot)];
    if (!_mesh)
        return;
    const int leaf = leafAt(eye);
    const int cluster = leaf >= 0 && size_t(leaf) < _visLeafs.size() ? _visLeafs[size_t(leaf)].cluster : -1;
    bool changed = false;
    if (cluster != v.cluster || areaMask != v.mask) {
        changed = true;
        v.cluster = cluster;
        v.mask = areaMask;
        v.pvsSurfaces.clear();
        if (cluster >= 0 && !_visData.empty()) {
            if (v.visibleMark.size() != _surfaceRanges.size())
                v.visibleMark.assign(_surfaceRanges.size(), 0);
            ++v.visibleStamp;
            const uint8_t *pvs = &_visData[size_t(cluster) * size_t(_visClusterBytes)];
            for (const BspLeaf &l : _visLeafs) {
                if (l.cluster < 0 || l.cluster >= _visClusters || !(pvs[l.cluster >> 3] & (1 << (l.cluster & 7))))
                    continue;
                if (l.area >= 0 && l.area < 256 && (areaMask[size_t(l.area >> 3)] & (1 << (l.area & 7))))
                    continue; // behind a closed door
                for (int i = 0; i < l.numLeafSurfaces; ++i) {
                    const int32_t sf = _visLeafSurfaces[size_t(l.firstLeafSurface + i)];
                    if (sf >= 0 && size_t(sf) < v.visibleMark.size() && v.visibleMark[size_t(sf)] != v.visibleStamp) {
                        v.visibleMark[size_t(sf)] = v.visibleStamp;
                        if (_surfaceRanges[size_t(sf)].batch >= 0)
                            v.pvsSurfaces.push_back(sf);
                    }
                }
            }
        }
    }
    if (cluster < 0 || _visData.empty()) {
        v.culling = false; // everything, from the level's own list
        return;
    }
    if (!changed && v.culling && viewProj == v.viewProj && v.lodCurveError == _lodCurveError)
        return;
    v.viewProj = viewProj;
    v.lodCurveError = _lodCurveError;
    // The way it looks: its matrix's last row, which gives each point's
    // distance in front of the eye.
    {
        const std::array<float, 3> w{viewProj[3], viewProj[7], viewProj[11]};
        const float len = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        v.forward = len > 0 ? std::array<float, 3>{w[0] / len, w[1] / len, w[2] / len} : std::array<float, 3>{};
    }
    // The view's four sides (left, right, bottom, top) from its matrix's
    // rows: a point is inside where each plane's a x + b y + c z + d >= 0.
    // A box is out when its corner furthest along a plane's normal is.
    auto row = [&](int r) {
        return std::array<float, 4>{viewProj[size_t(r)], viewProj[size_t(4 + r)], viewProj[size_t(8 + r)],
                                    viewProj[size_t(12 + r)]};
    };
    const auto r0 = row(0);
    const auto r1 = row(1);
    const auto r3 = row(3);
    std::array<std::array<float, 4>, 4> planes{};
    for (size_t k = 0; k < 4; ++k) {
        planes[0][k] = r3[k] + r0[k];
        planes[1][k] = r3[k] - r0[k];
        planes[2][k] = r3[k] + r1[k];
        planes[3][k] = r3[k] - r1[k];
    }
    auto inside = [&](const SurfaceRange &r) {
        for (const auto &p : planes) {
            float d = p[3];
            for (size_t k = 0; k < 3; ++k)
                d += p[k] * (p[k] >= 0 ? r.maxs[k] : r.mins[k]);
            if (d < 0)
                return false;
        }
        return true;
    };
    if (v.frameMark.size() != _surfaceRanges.size()) {
        v.frameMark.assign(_surfaceRanges.size(), 0);
        v.frameFirst.assign(_surfaceRanges.size(), 0);
    }
    ++v.frameStamp;
    std::vector<std::vector<int32_t>> perBatch(_batches.size());
    for (int32_t sf : v.pvsSurfaces)
        if (inside(_surfaceRanges[size_t(sf)]))
            perBatch[size_t(_surfaceRanges[size_t(sf)].batch)].push_back(sf);
    // Each batch's surfaces one after another: the frame's whole list. The
    // brush entities' (doors, lifts: placed where the game moves them, not
    // culled) whole.
    v.frameIndices.clear();
    v.frameSurfaces = 0;
    v.batchRanges.assign(_batches.size(), {0, 0});
    for (size_t b = 0; b < _batches.size(); ++b) {
        const auto first = uint32_t(v.frameIndices.size());
        if (_batches[b].model != 0) {
            v.frameIndices.insert(v.frameIndices.end(), _allIndices.begin() + _batches[b].firstIndex,
                                  _allIndices.begin() + _batches[b].firstIndex + _batches[b].indexCount);
        } else {
            for (int32_t sf : perBatch[b]) {
                const SurfaceRange &r = _surfaceRanges[size_t(sf)];
                v.frameMark[size_t(sf)] = v.frameStamp;
                v.frameFirst[size_t(sf)] = uint32_t(v.frameIndices.size());
                if (size_t(sf) < _curveOf.size() && _curveOf[size_t(sf)] >= 0)
                    appendCurve(_curves[size_t(_curveOf[size_t(sf)])], eye, v.forward, v.frameIndices);
                else
                    v.frameIndices.insert(v.frameIndices.end(), _allIndices.begin() + r.firstIndex,
                                          _allIndices.begin() + r.firstIndex + r.count);
                ++v.frameSurfaces;
            }
        }
        v.batchRanges[b] = {first, uint32_t(v.frameIndices.size()) - first};
    }
    if (v.frameIndices.empty())
        v.frameIndices.push_back(0); // a buffer can't be empty; nothing draws from it
    Error err =
        v.mesh ? _r.setMeshIndices(v.mesh, v.frameIndices) : _r.createIndexedMesh(_mesh, v.frameIndices, v.mesh);
    v.culling = !err;
}

void WorldRenderer::appendCurve(const Curve &curve, const std::array<float, 3> &eye,
                                const std::array<float, 3> &forward, std::vector<uint32_t> &out) const {
    // The rows and columns the original keeps at this distance, the same
    // for every patch of a group, so they still meet (RB_SurfaceGrid:
    // stvoyHM.exe 0x4767f0; the distance as jk2sp.exe 1.03's 0x482de0).
    const float lodError = curveLodError(curve.grid, eye, forward, _lodCurveError, _lodCurveNegativeIsZero);
    const std::vector<uint32_t> triangles = originalGridTriangles(curve.grid, curve.base, lodError);
    for (size_t t = 0; t + 2 < triangles.size(); t += 3)
        if (curve.turned)
            out.insert(out.end(), {triangles[t], triangles[t + 2], triangles[t + 1]});
        else
            out.insert(out.end(), {triangles[t], triangles[t + 1], triangles[t + 2]});
}

std::vector<WorldRenderer::Portal> WorldRenderer::visiblePortals(const std::array<float, 3> &eye) const {
    // Those the current view draws, facing the eye, nearest first.
    std::vector<std::pair<float, Portal>> found;
    const ViewSlot *view = culled();
    for (Portal p : _portals) {
        if (view && view->frameMark[size_t(p.surface)] != view->frameStamp)
            continue;
        float side = -p.dist;
        for (size_t k = 0; k < 3; ++k)
            side += p.normal[k] * eye[k];
        if (side < 0) { // seen from behind: the plane turned to face the eye
            for (float &n : p.normal)
                n = -n;
            p.dist = -p.dist;
        }
        float d2 = 0;
        for (size_t k = 0; k < 3; ++k) {
            const float c = std::clamp(eye[k], p.mins[k], p.maxs[k]) - eye[k];
            d2 += c * c;
        }
        found.emplace_back(d2, p);
    }
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<Portal> out;
    for (const auto &[d2, p] : found)
        out.push_back(p);
    return out;
}

void WorldRenderer::drawSurfaceShape(int surface, const gfx::DrawState &state) const {
    if (surface < 0 || size_t(surface) >= _surfaceRanges.size() || _surfaceRanges[size_t(surface)].batch < 0)
        return;
    gfx::DrawCall call;
    call.mesh = drawMesh();
    call.firstIndex = _surfaceRanges[size_t(surface)].firstIndex;
    call.indexCount = _surfaceRanges[size_t(surface)].count;
    if (const ViewSlot *view = culled()) {
        if (view->frameMark[size_t(surface)] != view->frameStamp)
            return;
        call.firstIndex = view->frameFirst[size_t(surface)];
    }
    call.state = state;
    _r.draw(call);
}

void WorldRenderer::setCamera(const std::array<float, 3> &left, const std::array<float, 3> &up,
                              const std::array<float, 3> &forward, bool mirrored) {
    _camera = {left, up, forward};
    _cameraMirrored = mirrored;
    _cameraSet = true;
}

void WorldRenderer::drawSprites(float time, float sortMin, float sortMax) const {
    // As the original: an autosprite's every quad rebuilt round its middle
    // facing the camera (as wide as its corners reach / sqrt 2, its texture
    // the whole image); an autosprite2's turned about its long axis (the
    // line between its two short edges' middles) to face it, its corners
    // keeping their texture coordinates. Without a camera (setCamera), as
    // they're laid out.
    const ViewSlot *view = culled();
    std::vector<gfx::Vertex> verts;
    std::vector<uint32_t> idx;
    struct Part {
        const Sprite *sprite;
        uint32_t first;
        uint32_t count;
    };
    std::vector<Part> parts;
    using V = std::array<float, 3>;
    auto at = [](const gfx::Vertex &v) { return V{v.pos[0], v.pos[1], v.pos[2]}; };
    auto put = [](gfx::Vertex &v, const V &p) {
        for (size_t k = 0; k < 3; ++k)
            v.pos[k] = p[k];
    };
    V left = _camera[0];
    if (_cameraMirrored)
        for (float &c : left)
            c = -c;
    for (const Sprite &sp : _sprites) {
        if (sp.sort < sortMin || sp.sort > sortMax)
            continue;
        if (view && (size_t(sp.surface) >= view->visibleMark.size() ||
                     view->visibleMark[size_t(sp.surface)] != view->visibleStamp))
            continue;
        const auto first = uint32_t(idx.size());
        for (size_t q = 0; q + 3 < sp.vertices.size(); q += 4) {
            const gfx::Vertex *in = &sp.vertices[q];
            const auto qb = uint32_t(verts.size());
            if (!_cameraSet) {
                verts.insert(verts.end(), in, in + 4);
            } else if (sp.kind == 1) {
                V mid{};
                for (int i = 0; i < 4; ++i)
                    for (size_t k = 0; k < 3; ++k)
                        mid[k] += in[i].pos[k] / 4;
                V d{in[0].pos[0] - mid[0], in[0].pos[1] - mid[1], in[0].pos[2] - mid[2]};
                const float radius = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) * 0.707f;
                const float corners[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}}; // left, up
                const float st[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
                for (int i = 0; i < 4; ++i) {
                    gfx::Vertex v = in[0];
                    put(v, {mid[0] + (left[0] * corners[i][0] + _camera[1][0] * corners[i][1]) * radius,
                            mid[1] + (left[1] * corners[i][0] + _camera[1][1] * corners[i][1]) * radius,
                            mid[2] + (left[2] * corners[i][0] + _camera[1][2] * corners[i][1]) * radius});
                    v.uv[0] = st[i][0];
                    v.uv[1] = st[i][1];
                    verts.push_back(v);
                }
            } else {
                gfx::Vertex out[4] = {in[0], in[1], in[2], in[3]};
                static const int kEdge[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
                int nums[2] = {0, 0};
                float lengths[2] = {1e30f, 1e30f};
                for (int j = 0; j < 6; ++j) {
                    const V a = at(in[kEdge[j][0]]);
                    const V b = at(in[kEdge[j][1]]);
                    const float l =
                        (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
                    if (l < lengths[0]) {
                        nums[1] = nums[0];
                        lengths[1] = lengths[0];
                        nums[0] = j;
                        lengths[0] = l;
                    } else if (l < lengths[1]) {
                        nums[1] = j;
                        lengths[1] = l;
                    }
                }
                V mid[2];
                for (int j = 0; j < 2; ++j) {
                    const V a = at(in[kEdge[nums[j]][0]]);
                    const V b = at(in[kEdge[nums[j]][1]]);
                    mid[j] = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2};
                }
                const V major{mid[1][0] - mid[0][0], mid[1][1] - mid[0][1], mid[1][2] - mid[0][2]};
                const V &f = _camera[2];
                V minor{major[1] * f[2] - major[2] * f[1], major[2] * f[0] - major[0] * f[2],
                        major[0] * f[1] - major[1] * f[0]};
                const float ml = std::sqrt(minor[0] * minor[0] + minor[1] * minor[1] + minor[2] * minor[2]);
                if (ml > 1e-6f)
                    for (float &c : minor)
                        c /= ml;
                const uint32_t *qi = &sp.indices[q / 4 * 6];
                for (int j = 0; j < 2; ++j) {
                    const int e0 = kEdge[nums[j]][0];
                    const int e1 = kEdge[nums[j]][1];
                    const float l = 0.5f * std::sqrt(lengths[j]);
                    // Which way round the edge runs in the triangles says which
                    // way to spread it.
                    int k = 0;
                    for (; k < 5; ++k)
                        if (qi[k] == uint32_t(q) + uint32_t(e0) && qi[k + 1] == uint32_t(q) + uint32_t(e1))
                            break;
                    const float s = k == 5 ? 1.0f : -1.0f;
                    put(out[e0],
                        {mid[j][0] + minor[0] * l * s, mid[j][1] + minor[1] * l * s, mid[j][2] + minor[2] * l * s});
                    put(out[e1],
                        {mid[j][0] - minor[0] * l * s, mid[j][1] - minor[1] * l * s, mid[j][2] - minor[2] * l * s});
                }
                verts.insert(verts.end(), out, out + 4);
            }
            for (uint32_t i : {0u, 1u, 2u, 3u, 4u, 5u})
                idx.push_back(qb + sp.indices[q / 4 * 6 + i] - uint32_t(q));
        }
        parts.push_back({&sp, first, uint32_t(idx.size()) - first});
    }
    if (parts.empty())
        return;
    gfx::MeshId mesh = 0;
    if (_r.createMesh(verts, idx, mesh) || !mesh)
        return;
    for (const Part &p : parts) {
        gfx::DrawCall base;
        base.mesh = mesh;
        base.firstIndex = p.first;
        base.indexCount = p.count;
        const int lm = p.sprite->lightmap;
        _shaders.draw(p.sprite->material, base, lightmapTexture(lm), time);
        drawFog(p.sprite->material, base, p.sprite->fog, time);
    }
    _r.destroyMesh(mesh);
}

// A sprite stage's material: the stage alone, its colour and alpha the
// sprites' own, both sides drawn. Only a shader's second stage on can be
// one, as the original draws them.
std::vector<WorldRenderer::SpriteStage> WorldRenderer::spriteStages(const ShaderDef &def, float sort) {
    std::vector<SpriteStage> out;
    for (size_t i = 1; i < def.stages.size(); ++i) {
        const ShaderStage &stage = def.stages[i];
        if (stage.sprites.type == SurfaceSprites::Type::kNone)
            continue;
        ShaderDef &own = _spriteShaders.emplace_back();
        own.name = def.name;
        own.file = def.file;
        own.cull = ShaderDef::Cull::kNone;
        own.sort = sort;
        own.noMipmaps = def.noMipmaps;
        own.noPicmip = def.noPicmip;
        ShaderStage &drawn = own.stages.emplace_back(stage);
        drawn.sprites = SurfaceSprites{};
        drawn.rgbGen = ShaderStage::RgbGen::kExactVertex;
        drawn.alphaGen = ShaderStage::AlphaGen::kVertex;
        drawn.tcGen = ShaderStage::TcGen::kDefault;
        drawn.tcMods.clear();
        const int material = _shaders.material(own, Lighting::kEffect);
        const bool additive = stage.blendSrc == "gl_one" && stage.blendDst == "gl_one";
        out.push_back({material, additive, stage.sprites});
    }
    return out;
}

void WorldRenderer::addSurfaceSprites(int surface, const std::vector<SpriteStage> &stages, int fog, float sort,
                                      const std::vector<gfx::Vertex> &vertices, const uint32_t *indices,
                                      size_t indexCount, int variant) const {
    for (const SpriteStage &st : stages)
        _surfaceSprites.add(surface, st.material, fog, sort, st.additive, st.parms, vertices, indices, indexCount,
                            variant);
}

void WorldRenderer::drawSurfaceSprites(float time, float sortMin, float sortMax) const {
    const ViewSlot &slot = _slots[size_t(_activeSlot)];
    if (_surfaceSprites.empty() || !_cameraSet || !slot.eyeSet)
        return;
    const ViewSlot *view = culled();
    auto visible = [view](int surface) {
        return !view ||
               (size_t(surface) < view->visibleMark.size() && view->visibleMark[size_t(surface)] == view->visibleStamp);
    };
    // Each curve's sprites at the detail this view draws it with (its
    // group's distance in front of the eye), placed when first needed.
    for (SpriteCurve &curve : _spriteCurves) {
        if (!visible(curve.surface))
            continue;
        const float lodError = curveLodError(curve.grid, slot.eye, _camera[2], _lodCurveError, _lodCurveNegativeIsZero);
        const GridDetail kept = gridDetail(curve.grid, lodError);
        const std::pair<int, int> key{int(kept.cols.size()), int(kept.rows.size())};
        auto it = curve.variants.find(key);
        if (it == curve.variants.end()) {
            const std::vector<uint32_t> triangles = originalGridTriangles(curve.grid, 0, lodError);
            const int variant = int(curve.variants.size());
            addSurfaceSprites(curve.surface, curve.stages, curve.fog, curve.sort, curve.vertices, triangles.data(),
                              triangles.size(), variant);
            it = curve.variants.emplace(key, variant).first;
        }
        _surfaceSprites.showVariant(curve.surface, it->second);
    }
    std::array<float, 3> left = _camera[0];
    if (_cameraMirrored)
        for (float &c : left)
            c = -c;
    std::vector<gfx::Vertex> verts;
    std::vector<uint32_t> idx;
    std::vector<SurfaceSpriteSet::Part> parts;
    _surfaceSprites.build(slot.eye, left, _camera[1], time * 1000, sortMin, sortMax, visible, verts, idx, parts);
    if (parts.empty())
        return;
    gfx::MeshId mesh = 0;
    if (_r.createMesh(verts, idx, mesh) || !mesh)
        return;
    for (const SurfaceSpriteSet::Part &p : parts) {
        gfx::DrawCall base;
        base.mesh = mesh;
        base.firstIndex = p.firstIndex;
        base.indexCount = p.indexCount;
        _shaders.draw(p.material, base, 0, time);
        drawFog(p.material, base, p.fog, time);
    }
    _r.destroyMesh(mesh);
}

WorldRenderer::Visibility WorldRenderer::visibility() const {
    Visibility v;
    const ViewSlot &view = _slots[0];
    v.cluster = view.cluster < -1 ? -1 : view.cluster;
    v.culling = view.culling;
    for (const SurfaceRange &r : _surfaceRanges)
        v.total += r.batch >= 0;
    v.potentiallyVisible = view.culling ? view.pvsSurfaces.size() : v.total;
    v.visible = view.culling ? view.frameSurfaces : v.total;
    for (uint8_t byte : view.mask)
        for (int bit = 0; bit < 8; ++bit)
            v.hiddenAreas += (byte >> bit) & 1;
    return v;
}

void WorldRenderer::drawModel(int model, const gfx::Mat4 &transform, float time, float sortMin, float sortMax,
                              int animFrame) const {
    const ViewSlot *view = culled();
    _shaders.setWhiteVertexLight(_goggles.has_value());
    for (size_t i = 0; i < _batches.size(); ++i) {
        const Batch &b = _batches[i];
        if (b.model != model || b.sort < sortMin || b.sort > sortMax)
            continue;
        gfx::DrawCall base;
        base.mesh = drawMesh();
        base.model = transform;
        // From the frame's list while culling (setView), else as loaded.
        base.firstIndex = view ? view->batchRanges[i].first : b.firstIndex;
        base.indexCount = b.indexCount;
        const std::vector<ShaderCache::StyledLightmap> styles = stylePasses(b);
        _shaders.draw(b.material, base, lightmapTexture(b.lightmap), time, false, nullptr,
                      styles.empty() ? nullptr : &styles, animFrame);
        drawFog(b.material, base, b.fog, time);
    }
    _shaders.setWhiteVertexLight(false);
}

} // namespace reluva::idtech3

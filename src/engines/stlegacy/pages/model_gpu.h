// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The viewer's models drawn on the GPU through Legacy's effects as a
// Graphics Detail draws them (render/effects.h): each face group with the
// effect the game would pick for it and the technique the level picks of
// it, lit by two lights, shadowed by the model's own shadow map where the
// level makes one (render/shadow.h), then the glow pass and the bloom
// (render/post.h).

#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/pages/pages.h"
#include "engines/stlegacy/render/effects.h"
#include "engines/stlegacy/render/post.h"
#include "engines/stlegacy/render/shadow.h"
#include "graphics/gfx3d.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/**
 * The effect 0x592e60 picks for a face group (in lower case, as the program
 * names them): `glow`, or `blackzfill` without a glow texture, in the glow
 * pass; else `diffuse` and `bump`, `specular`, `detail` for the maps there
 * are, bump only with a tangent frame.
 */
std::string effectFor(const std::array<bool, 5> &slots, bool tangents, bool glowPass);

/** Where a model is seen from: the view, and what the light is placed by. */
struct GpuView {
    gfx::Mat4 viewProj = gfx::identity();
    gfx::Vec3 eye{};
    gfx::Vec3 centre{};
    float radius = 1;
    gfx::Vec3 toLight{0, 0, 1}; // from the centre, in the view's world
    int width = kViewerW;
    int height = kViewerH - kStatusH; // the viewport, from the top left
    float screenSize = 0;             // the model's radius on the screen, in pixels (shadowScreenSize)
};

/** A model's face groups on a renderer, which must outlive it (clear() before it goes). */
class GpuModel {
public:
    GpuModel() = default;
    GpuModel(const GpuModel &) = delete;
    GpuModel &operator=(const GpuModel &) = delete;
    ~GpuModel() { clear(); }

    /** Starts again on `renderer`, the effects' programs and the post-process targets made there. */
    Error begin(gfx::Renderer3D &renderer, TextureCache &textures);
    /** The Graphics Detail the techniques are picked for (Low until set). */
    void setDetail(GraphicsDetail detail) { _detail = detail; }
    GraphicsDetail detail() const { return _detail; }
    /**
     * Adds a mesh's face groups, its points through `place` (M3dNode::transform's
     * layout: three axis rows, then the position) then `toView` (the viewer's
     * axes from the game's); `textures` names each group's textures by slot.
     */
    void addMesh(const M3dMesh &mesh, const float *place, const M3dModel *model,
                 const std::vector<std::array<std::string, 5>> &textures);
    /** Draws the frame: the groups, then the glows and the bloom; `overlay` on top. */
    void draw(const GpuView &view, Color background, const Surface *overlay);
    /** Frees what's on the renderer. */
    void clear();

    /** The triangles added, and how many groups' effects drew. */
    ///@{
    size_t triangles() const { return _triangles; }
    size_t groups() const { return _groups.size(); }
    ///@}
    /** Whether the renderer draws the effects' programs: else the built-in drawing's nearest. */
    bool programs() const { return _programs[size_t(EffectProgram::kLit)] != 0; }
    /** Each effect drawn by how many groups, by name. */
    const std::map<std::string, size_t> &effectCounts() const { return _effectCounts; }
    /** What the last frame drew. */
    const GpuStats &stats() const { return _stats; }

private:
    struct Group {
        gfx::MeshId mesh = 0;
        uint32_t indices = 0;
        const EffectInfo *effect = nullptr;
        const EffectInfo *glow = nullptr;
        std::array<gfx::TextureId, 5> textures{};
        std::array<float, 4> ambient{0.3f, 0.3f, 0.3f, 1};
        std::array<float, 4> diffuse{1, 1, 1, 1};
        std::array<float, 4> specular{1, 1, 1, 1};
        float power = 16;
        bool alpha = false;
        bool additive = false;
        gfx::Cull cull = gfx::Cull::kBack;
    };

    gfx::TextureId texture(const std::string &name);
    void drawGroup(const Group &g, const EffectInfo &effect, const EffectInputs &base);
    // Draws the model into its shadow map, made at `size` on first use, by
    // the light's view; the map, 0 without render targets.
    gfx::TextureId drawShadow(int size, const ShadowView &light);

    gfx::Renderer3D *_renderer = nullptr;
    TextureCache *_textures = nullptr;
    EffectPrograms _programs{};
    PostChain _post;
    std::vector<Group> _groups;
    std::map<std::string, gfx::TextureId> _gpuTextures; // by name, lower case; 0 where not found
    std::map<std::string, size_t> _effectCounts;
    std::map<int, gfx::TextureId> _shadowMaps; // by side
    size_t _triangles = 0;
    GraphicsDetail _detail = GraphicsDetail::kLow;
    GpuStats _stats;
};

} // namespace reluva::stlegacy

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Models drawn on the GPU through Legacy's effects as a Graphics Detail
// draws them (render/effects.h): each face group with the effect the game
// would pick for it and the technique the level picks of it on the card
// chosen, the device's states kept from draw to draw as the program keeps
// them, shadowed by shadow maps where the level makes them
// (render/shadow.h), then the glow pass and the bloom (render/post.h). One
// model alone, lit by two lights of the viewer's; or a scene of several
// placed, each lit by the scene's lights (render/lights.h) and shadowed by
// the others.

#include "common/types.h"
#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/render/effects.h"
#include "engines/stlegacy/render/post.h"
#include "engines/stlegacy/render/shadow.h"
#include "engines/stlegacy/render/textures.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/** What a frame drew: for the frame times measured (stlegacy bench). */
struct GpuStats {
    size_t draws = 0;       // draw calls, the post-process chain's among them
    size_t passes = 0;      // of the face groups' effects, the glow pass's among them
    size_t shadowDraws = 0; // into the shadow maps
    int shadowSize = 0;     // the largest shadow map's side; 0: none drawn
    size_t shadowMaps = 0;  // drawn
    size_t casters = 0;     // others' objects drawn into them, summed over the maps
    size_t targets = 0;     // render targets made: the chain's and the shadow maps
    size_t objects = 0;     // the objects drawn
    size_t undrawn = 0;     // face groups with no technique the card validates, not drawn
};

/** The size a view is drawn at unless it says: the viewer's picture, above its status line. */
///@{
constexpr int kViewW = 1024;
constexpr int kViewH = 754;
///@}

/** The textures drawn on models, at most this wide: a smaller level of each. */
constexpr uint32_t kModelTexture = 256;

/**
 * The effect 0x592e60 picks for a face group (in lower case, as the program
 * names them): `glow`, or `blackzfill` without a glow texture, in the glow
 * pass; else `diffuse` and `bump`, `specular`, `detail` for the maps there
 * are, bump only with a tangent frame.
 */
std::string effectFor(const std::array<bool, 5> &slots, bool tangents, bool glowPass);

/** A node's place: three axis rows, then the position, as M3dNode::transform holds them. */
struct Xform {
    std::array<float, 12> m = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};

    std::array<float, 3> apply(const float *p) const {
        return {p[0] * m[0] + p[1] * m[3] + p[2] * m[6] + m[9], p[0] * m[1] + p[1] * m[4] + p[2] * m[7] + m[10],
                p[0] * m[2] + p[1] * m[5] + p[2] * m[8] + m[11]};
    }
    /** This, then `outer`: a child's place, then its parent's. */
    Xform then(const Xform &outer) const;
};

/**
 * Each node's place in the model: its own transform, then its parents',
 * up the tree (docs/engines/stlegacy/systems/viewer.md says how that was
 * chosen).
 */
std::vector<Xform> placeNodes(const M3dModel &model);

/** The levels of detail: the children of the node `geometry` named `lod<n>`, in order. */
std::vector<int> modelLods(const M3dModel &model);
/** Whether node `n` is drawn at level `lods[lod]`: under no other level's node (a `lod` past the levels: all). */
bool shownAtLod(const M3dModel &model, const std::vector<int> &lods, size_t lod, int n);

/**
 * A mesh's face groups' textures by slot, as the program finds them:
 * before 1.94 the mesh's own; without a glow, the diffuse's `_Glow` if
 * there's one (0x6d7734). All empty without `textured`.
 */
std::vector<std::array<std::string, 5>> modelTextures(const GameFiles &files, const M3dMesh &mesh, bool textured);

/** A game point (Direct3D's axes, y up) in the viewer's (z up): y and z swapped. */
inline gfx::Vec3 viewerAxes(const float *p) {
    return {p[0], p[2], p[1]};
}
/** A game object's matrix (three axis rows, then the position) as one placing points in the viewer's axes. */
gfx::Mat4 viewerMatrix(const float *m);

/** Where a model is seen from: the view, and what the light is placed by. */
struct GpuView {
    gfx::Mat4 viewProj = gfx::identity();
    gfx::Vec3 eye{};
    gfx::Vec3 centre{};
    float radius = 1;
    gfx::Vec3 toLight{0, 0, 1}; // from the centre, in the view's world
    int width = kViewW;
    int height = kViewH;  // the viewport, from the top left
    float fovY = 1;       // radians, for the scene's objects' sizes on the screen
    float screenSize = 0; // the model's radius on the screen, in pixels (shadowScreenSize)
};

/** A part placed in a scene (GpuModel::addInstance), lit by the scene's lights. */
struct GpuInstance {
    size_t part = 0;
    gfx::Mat4 world = gfx::identity(); // the part's points into the world
    gfx::Vec3 centre{};                // its sphere, in the world
    float radius = 1;
    std::array<EffectLight, kMaxEffectLights> lights{}; // gatherLights'
    uint8_t lightCount = 0;
    gfx::Vec3 ambient{};        // the scene's, added to each material's (materialAmbient)
    gfx::Vec3 toLight{0, 0, 1}; // towards the shadow light, for its map; none with `shadowed` off
    bool shadowed = false;      // there's a shadow light
    bool visible = true;        // drawn, and given a shadow map; else only cast into others'
    bool casts = true;
};

/** A model's face groups on a renderer, which must outlive it (clear() before it goes). */
class GpuModel {
public:
    GpuModel() = default;
    GpuModel(const GpuModel &) = delete;
    GpuModel &operator=(const GpuModel &) = delete;
    ~GpuModel() { clear(); }

    /** Starts again on `renderer`, the effects' programs and the post-process targets made there; part 0 begun. */
    Error begin(gfx::Renderer3D &renderer, TextureCache &textures);
    /** The Graphics Detail the techniques are picked for (Low until set). */
    void setDetail(GraphicsDetail detail) { _detail = detail; }
    GraphicsDetail detail() const { return _detail; }
    /** The card's pixel shaders the techniques are picked for (ps_2_b until set). */
    void setShaders(PixelShaders shaders) { _shaders = shaders; }
    PixelShaders shaders() const { return _shaders; }
    /** Begins another part: the meshes added from now go to it. @return Its index. */
    size_t addPart();
    /**
     * Adds a mesh's face groups to the part begun last, its points through
     * `place` (Xform's layout) then into the viewer's axes; `textures`
     * names each group's textures by slot.
     */
    void addMesh(const M3dMesh &mesh, const float *place, const M3dModel *model,
                 const std::vector<std::array<std::string, 5>> &textures);
    /** Adds an object to the scene. Without any, draw() draws part 0 alone, lit by the viewer's lights. */
    void addInstance(const GpuInstance &instance) { _instances.push_back(instance); }
    /** Empties the scene, the parts kept: for the next frame's objects. */
    void clearInstances() { _instances.clear(); }
    /**
     * Draws the frame: the shadow maps, the groups, then the glows and the
     * bloom; `overlay` on top. A scene's objects are drawn in the order
     * added, the opaque groups of all first.
     * @param annotate Called with stats() filled, before `overlay` is laid
     *                 on: for a status line that tells of the frame
     */
    void draw(const GpuView &view, Color background, const Surface *overlay,
              const std::function<void()> &annotate = {});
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
    /** The groups whose effect has no technique the card validates, so not drawn. */
    size_t undrawable() const;
    /** What the last frame drew. */
    const GpuStats &stats() const { return _stats; }

private:
    struct Group {
        size_t part = 0;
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
    // An instance's shadow map this frame: none with `size` 0.
    struct Shadow {
        gfx::TextureId map = 0;
        gfx::Mat4 viewProj = gfx::identity();
        int size = 0;
    };

    gfx::TextureId texture(const std::string &name);
    void drawGroup(const Group &g, const EffectInfo &effect, const EffectInputs &base);
    // The k-th map of a side this frame, made on first use; 0 without render targets.
    gfx::TextureId shadowMap(int size, size_t k);
    // Draws the instances listed into a map by the light's view.
    void drawShadow(gfx::TextureId map, int size, const ShadowView &light, const std::vector<GpuInstance> &instances,
                    const std::vector<size_t> &drawn);
    // The inputs every group of an instance shares.
    EffectInputs instanceInputs(const GpuInstance &instance, const Shadow &shadow) const;

    gfx::Renderer3D *_renderer = nullptr;
    TextureCache *_textures = nullptr;
    EffectPrograms _programs{};
    PostChain _post;
    std::vector<Group> _groups;
    size_t _parts = 0;
    std::vector<GpuInstance> _instances;
    std::map<std::string, gfx::TextureId> _gpuTextures; // by name, lower case; 0 where not found
    std::map<std::string, size_t> _effectCounts;
    std::map<int, std::vector<gfx::TextureId>> _shadowMaps; // by side, as many as a frame has used
    EffectStates _states;
    size_t _triangles = 0;
    GraphicsDetail _detail = GraphicsDetail::kLow;
    PixelShaders _shaders = PixelShaders::kPs2b;
    GpuStats _stats;
};

/** What a status says of the card below ps_2_b, and of the groups it can't draw; nothing on ps_2_b. */
std::string gpuCardNote(const GpuModel &gpu);

/** A card's pixel shaders by name (`ps2b`, `ps20`, `ps11`); false for another. */
bool parsePixelShaders(std::string_view name, PixelShaders &out);
/** Its name as parsePixelShaders takes it; "ps_2_b" and the like with `profile`. */
const char *pixelShadersName(PixelShaders shaders, bool profile = false);
/** The next the P key steps to: ps_2_b, ps_2_0, below ps_2_0, then ps_2_b again. */
PixelShaders nextShaders(PixelShaders shaders);

} // namespace reluva::stlegacy

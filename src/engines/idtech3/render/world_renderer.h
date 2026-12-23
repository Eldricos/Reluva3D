// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/render/light_grid.h"
#include "engines/idtech3/render/patch.h"
#include "engines/idtech3/render/shader_cache.h"
#include "engines/idtech3/render/surface_sprites.h"

#include "graphics/gfx3d.h"

#include <array>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * Draws a map's surfaces (every model's: the world's and brush entities')
 * with their shaders through a ShaderCache: sorted by the shaders' sort
 * order, the sky box and cloud layers behind, fog passes over fogged
 * surfaces. See docs/engines/idtech3/README.md for what's approximate or missing.
 *
 * The draws go between the renderer's beginFrame() and endFrame(), `time`
 * seconds into the map. Drawing opaque surfaces, then models, then
 * translucent surfaces keeps what's behind glass right.
 */
class WorldRenderer {
public:
    /** Drawing with `renderer` and `shaders`, which must outlive it. */
    WorldRenderer(gfx::Renderer3D &renderer, ShaderCache &shaders) : _r(renderer), _shaders(shaders) {}
    ~WorldRenderer() { clear(); }
    WorldRenderer(const WorldRenderer &) = delete;
    WorldRenderer &operator=(const WorldRenderer &) = delete;

    /**
     * The video settings for the next load: the level lit by its vertices
     * instead of its lightmaps; how far curves may stray from round, in
     * units; the sky left plain (the frame's clear colour shows).
     */
    void setOptions(bool vertexLight, float subdivisions, bool fastSky) {
        _vertexLight = vertexLight;
        _subdivisions = subdivisions;
        _fastSky = fastSky;
    }
    /**
     * Whether load() doubles the level's light (brightenLight): on unless
     * the game draws it as stored (Jedi Outcast in a window).
     */
    void setOverbright(bool on) { _overbright = on; }
    /**
     * Builds the GPU data for `bsp`, its shaders from `library`.
     * @return An error if the map has nothing to draw.
     */
    Error load(const Bsp &bsp, const ShaderLibrary &library);
    /** Frees the GPU data of the map loaded, if any. */
    void clear();
    /**
     * Raven's light styles' colours, as the game's code sets them: the
     * lightmaps and vertex colours that use a style that changed are made
     * again (docs/engines/idtech3/formats/rbsp.md). All full after load().
     */
    void setLightStyles(const LightStyleColors &colors);
    /** Raven's surface sprites' wind and weather settings. */
    void setSurfaceSpriteWeather(const SurfaceSpriteWeather &weather) { _spriteWeather = weather; }
    /**
     * How much detail far curves keep (r_lodCurveError, 250 by default);
     * `negativeIsZero` as jk2mp.exe takes a setting under 0 (curveLodError).
     */
    void setCurveDetail(float lodCurveError, bool negativeIsZero) {
        _lodCurveError = lodCurveError;
        _lodCurveNegativeIsZero = negativeIsZero;
    }
    /**
     * Moves the surface sprites on, once for each frame's time, with its
     * first view's horizontal field of view (SurfaceSpriteSet::frame).
     */
    void surfaceSpriteFrame(int32_t timeMs, float fovX) { _surfaceSprites.frame(timeMs, fovX, _spriteWeather); }
    /** The engine's flrand its surface sprites' gusts draw from. */
    void setSpriteRandom(std::function<float(float, float)> flrand) { _surfaceSprites.flrand = std::move(flrand); }
    /**
     * The sky box and its cloud layers round the camera, first, as the rest
     * covers them; call between beginFrame() and endFrame(). Drawing opaque
     * surfaces, then models, then translucent surfaces keeps what's behind
     * glass right.
     */
    void drawSky(float time) const;
    /**
     * The level's sky surfaces seen (setView), drawn with `state`: where the
     * sky shows, as the original draws it only there (cracks in the level
     * elsewhere show nothing behind them, not the sky).
     */
    void drawSkyShape(const gfx::DrawState &state) const;
    /** Whether the map has a sky. */
    bool hasSky() const { return _skyMesh != 0; }
    /**
     * The level's fog a model is drawn in, as the original picks it for a
     * sphere about it (see the .cpp); none without the level's fogs.
     */
    const ShaderCache::Fog *fogFor(const std::array<float, 3> &center, float radius) const;
    /**
     * The same for a box: a polygon's bounds (`touching`: a box only
     * touching a fog's is in it, as Quake III's polygons), or an effect's.
     */
    const ShaderCache::Fog *fogForBox(const std::array<float, 3> &low, const std::array<float, 3> &high,
                                      bool touching = false) const;
    /** Whether the map is Raven's RBSP (Jedi Outcast's). */
    bool raven() const { return _raven; }
    /**
     * What each frame starts from with the level loaded: the whole level's
     * fog colour (in bytes, cut down) where it has one (0x45d09e; RBSP's
     * fog of brush -1, the last if several, 0x45f160), else black.
     */
    Color clearColor() const;
    /**
     * Single player's light amplification goggles this frame (R_LAGoggles,
     * jk2sp.exe 0x45fa60), with their fog; null: off. On, every surface
     * and model is in that fog, frames clear to its colour and the level
     * is drawn unlit (lightmaps white, vertex light white).
     */
    void setGoggles(const ShaderCache::Fog *fog);
    /** The goggles' fog while they're on, else null. */
    const ShaderCache::Fog *goggles() const { return _goggles ? &*_goggles : nullptr; }
    /**
     * The map's surfaces whose shaders sort in sortMin..sortMax, `time`
     * seconds into the map.
     * @param worldOnly The level's own surfaces, not its brush entities'
     *        (doors, lifts), which the game places (drawModel).
     */
    void drawSurfaces(float time, float sortMin = 0, float sortMax = 1e9f, bool worldOnly = false) const;
    /**
     * Brush entity `model` (*1, *2...) placed by `transform`, its surfaces
     * that sort in sortMin..sortMax.
     * @param animFrame As ShaderCache::draw's.
     */
    void drawModel(int model, const gfx::Mat4 &transform, float time, float sortMin = 0, float sortMax = 1e9f,
                   int animFrame = -1) const;
    /**
     * Adds `lights` to the opaque surfaces within their reach, as the
     * original's dynamic lights: each pixel brightened in proportion to
     * its colour. After the opaque surfaces are drawn.
     */
    void drawDynamicLights(const std::vector<gfx::DynamicLight> &lights) const;
    /** Every sort its shaders have (brush entities' included), in order. */
    const std::vector<float> &sorts() const { return _sorts; }
    /**
     * Where a view is and which areas closed doors hide (refdef_t's area
     * mask: a bit set for each hidden one): from then on the draws are of
     * only the level's surfaces that can be seen from there, as the
     * original's renderer does, until another setView. `viewProj` (the
     * view's projection times its placement) leaves out, each frame, the
     * surfaces wholly outside the view. Each view `slot` (0 the player's,
     * 1 a mirror's or portal's) keeps its own selection. Without it, every
     * surface is drawn.
     */
    void setView(int slot, const std::array<float, 3> &eye, const std::array<uint8_t, 32> &areaMask,
                 const gfx::Mat4 &viewProj);
    /**
     * Which way the current view looks (its left, up and forward axes, and
     * whether it's a mirror's): autosprite surfaces are turned to face it,
     * and text faces back along it.
     */
    void setCamera(const std::array<float, 3> &left, const std::array<float, 3> &up,
                   const std::array<float, 3> &forward, bool mirrored);
    /**
     * A mirror or portal surface: the plane it lies in, its bounds, and how
     * far off a portal's view is drawn (0: a mirror's always is).
     */
    struct Portal {
        int surface = -1;
        std::array<float, 3> normal{};
        float dist = 0;
        std::array<float, 3> mins{};
        std::array<float, 3> maxs{};
        float range = 0;
    };
    /**
     * The mirror and portal surfaces the current view draws, nearest
     * first, their planes' normals turned to face `eye`.
     */
    std::vector<Portal> visiblePortals(const std::array<float, 3> &eye) const;
    /**
     * A mirror or portal surface's triangles in the current view, drawn
     * with `state` (untextured: for marking where it is, or its depth).
     */
    void drawSurfaceShape(int surface, const gfx::DrawState &state) const;

    /** How many draws the map's surfaces are batched into. */
    size_t batchCount() const { return _batches.size(); }
    /**
     * What the last setView found, for the info line: the eye's cluster
     * (-1 outside the map), whether only what's visible is drawn, how many
     * of the level's surfaces are, of how many, and the areas hidden.
     */
    struct Visibility {
        int cluster = -1;
        bool culling = false;
        // drawn, past the vis data and doors, all
        size_t visible = 0;
        size_t potentiallyVisible = 0;
        size_t total = 0;
        int hiddenAreas = 0;
    };
    /** What the last setView found. */
    Visibility visibility() const;
    /** How many triangles the map's surfaces have. */
    size_t triangleCount() const { return _triangles; }

private:
    bool _vertexLight = false;
    bool _fastSky = false;
    float _subdivisions = 4;
    struct Batch {
        float sort = 3;
        int material = 0;
        int lightmap = -1; // index into _lightmaps, or -1
        // Its surfaces' other lightmap styles (Raven's), kNoStyle for none:
        // each drawn as a pass of its own.
        std::array<uint8_t, kLightStyles - 1> styles{kNoStyle, kNoStyle, kNoStyle};
        int fog = -1; // index into _fogs, or -1
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        int model = 0; // the map's model the surfaces belong to (0: the world)
    };
    struct Fog : ShaderCache::Fog {
        std::array<float, 3> mins{};
        std::array<float, 3> maxs{};
        bool brush = false; // a volume, not the whole level's
    };

    void buildSky(const ShaderDef &sky);
    // The passes for a batch's other styles, as their colours are now.
    std::vector<ShaderCache::StyledLightmap> stylePasses(const Batch &b) const;
    // A vertex of a surface lit by styles other than 0 alone: kept with its
    // styles' colours, to light it again as they change.
    void noteStyledVertex(const BspVertex &v, const BspSurface &s, uint32_t index);
    // Over a surface in `fog` (-1: none), or in the goggles' fog.
    void drawFog(int material, const gfx::DrawCall &base, int fog, float time) const;
    gfx::TextureId lightmapTexture(int lightmap) const; // 0 for none

    gfx::Renderer3D &_r;
    ShaderCache &_shaders;
    gfx::MeshId _mesh = 0;
    std::vector<gfx::TextureId> _lightmaps;
    // Light styles (Raven's): for each lightmap, and each surface's second,
    // third and fourth style, that style's light laid where the surface's
    // first is, so the same coordinates find it (0: no surface has one);
    // the styles' colours now; the mesh's vertices, and those of
    // multi-style surfaces with each style's light.
    std::vector<std::array<gfx::TextureId, kLightStyles - 1>> _styleLightmaps;
    LightStyleColors _styles = fullLightStyles();
    bool _raven = false;
    bool _overbright = true;
    std::vector<gfx::Vertex> _vertices;
    struct StyledVertex {
        uint32_t vertex = 0;
        std::array<uint8_t, kLightStyles> styles{};
        std::array<std::array<uint8_t, 3>, kLightStyles> rgb{};
    };
    std::vector<StyledVertex> _styledVertices;
    std::vector<Fog> _fogs;
    std::optional<ShaderCache::Fog> _goggles;
    int _eyeFog = -1;            // the fog the current view's eye is in, or -1
    std::vector<Batch> _batches; // in drawing order
    std::vector<float> _sorts;   // its batches' and sprites' sorts, in order
    // Each opaque surface's triangles (in the index buffer) and bounds,
    // for dynamic lights.
    struct LitSurface {
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        std::array<float, 3> mins{};
        std::array<float, 3> maxs{};
        int surface = -1; // the map's
    };
    std::vector<LitSurface> _litSurfaces;
    // Visibility (setView): each world surface's triangles, the map's
    // leaves and vis data, and what the last view could see.
    struct SurfaceRange {
        int batch = -1; // -1: drawn by no batch
        uint32_t firstIndex = 0;
        uint32_t count = 0;
        // its bounds
        std::array<float, 3> mins{};
        std::array<float, 3> maxs{};
    };
    int leafAt(const std::array<float, 3> &p) const;
    std::vector<SurfaceRange> _surfaceRanges;
    std::vector<uint32_t> _allIndices;
    // The level's curves (its own, not its brush entities'), by surface:
    // the grid (without its points), where its points start in the level's
    // vertices, and whether its triangles are wound the other way from the
    // original's order (so as to face the way the map's normals do).
    struct Curve {
        PatchGrid grid;
        uint32_t base = 0;
        bool turned = false;
    };
    std::vector<int> _curveOf; // each surface's in _curves, or -1
    std::vector<Curve> _curves;
    float _lodCurveError = 250;
    bool _lodCurveNegativeIsZero = false;
    // A curve's triangles at the detail a view draws it with.
    void appendCurve(const Curve &curve, const std::array<float, 3> &eye, const std::array<float, 3> &forward,
                     std::vector<uint32_t> &out) const;
    std::vector<BspPlane> _visPlanes;
    std::vector<BspNode> _visNodes;
    std::vector<BspLeaf> _visLeafs;
    std::vector<int32_t> _visLeafSurfaces;
    int32_t _visClusters = 0;
    int32_t _visClusterBytes = 0;
    std::vector<uint8_t> _visData;
    // A view's selection (setView): its cluster and area mask, the
    // surfaces past them (visibleMark == visibleStamp), and this frame's
    // inside the view (frameMark == frameStamp), where each starts in its
    // index list, the list (in its own mesh, over the level's vertices)
    // and where each batch's part of it is.
    struct ViewSlot {
        gfx::MeshId mesh = 0;
        bool culling = false;
        int cluster = -2;
        std::array<uint8_t, 32> mask{};
        std::vector<uint32_t> visibleMark;
        uint32_t visibleStamp = 0;
        std::vector<int32_t> pvsSurfaces;
        gfx::Mat4 viewProj{};
        std::vector<uint32_t> frameMark;
        std::vector<uint32_t> frameFirst;
        uint32_t frameStamp = 0;
        std::vector<uint32_t> frameIndices;
        size_t frameSurfaces = 0;
        std::vector<std::pair<uint32_t, uint32_t>> batchRanges; // first, count
        std::array<float, 3> eye{};
        bool eyeSet = false;
        std::array<float, 3> forward{}; // the way the view looks, from its matrix
        float lodCurveError = -1e30f;   // the setting its list was made with
    };
    std::array<ViewSlot, 2> _slots;
    int _activeSlot = 0;
    const ViewSlot *culled() const {
        return _slots[size_t(_activeSlot)].culling ? &_slots[size_t(_activeSlot)] : nullptr;
    }
    gfx::MeshId drawMesh() const { return culled() ? culled()->mesh : _mesh; }
    // The level's mirror and portal surfaces.
    std::vector<Portal> _portals;
    // Its autosprite and text surfaces, kept as laid out and rebuilt as drawn.
    struct Sprite {
        int surface = -1;
        int material = 0;
        int lightmap = -1;
        int fog = -1;
        float sort = 3;
        uint8_t kind = 1; // 1 autosprite, 2 autosprite2
        int text = -1;    // or the view's string written over it
        std::vector<gfx::Vertex> vertices;
        std::vector<uint32_t> indices; // relative to the vertices
    };
    std::vector<Sprite> _sprites;
    std::array<std::array<float, 3>, 3> _camera{}; // left, up, forward
    bool _cameraMirrored = false;
    bool _cameraSet = false;
    void drawSprites(float time, float sortMin, float sortMax) const;
    // Raven's surface sprites on the level's surfaces, and the shaders
    // their materials are made from (each a sprite stage alone). A
    // curve's are added as views first need them (drawSurfaceSprites).
    mutable SurfaceSpriteSet _surfaceSprites;
    SurfaceSpriteWeather _spriteWeather;
    std::deque<ShaderDef> _spriteShaders;
    // A shader's sprite stages, each with its own material.
    struct SpriteStage {
        int material = 0;
        bool additive = false; // blended GL_ONE GL_ONE
        SurfaceSprites parms;
    };
    std::vector<SpriteStage> spriteStages(const ShaderDef &def, float sort);
    void addSurfaceSprites(int surface, const std::vector<SpriteStage> &stages, int fog, float sort,
                           const std::vector<gfx::Vertex> &vertices, const uint32_t *indices, size_t indexCount,
                           int variant = -1) const;
    // A curve with sprites: they stand on its triangles at the detail each
    // view draws it with (RB_SurfaceGrid's, jk2mp.exe 0x493f50), each
    // level's placed the first time a view needs it.
    struct SpriteCurve {
        int surface = -1;
        int fog = -1;
        float sort = 3;
        std::vector<SpriteStage> stages;
        std::vector<gfx::Vertex> vertices;           // the grid's, as drawn
        PatchGrid grid;                              // its shape and errors (no points)
        std::map<std::pair<int, int>, int> variants; // by columns and rows kept
    };
    mutable std::vector<SpriteCurve> _spriteCurves;
    void drawSurfaceSprites(float time, float sortMin, float sortMax) const;
    size_t _triangles = 0;

    // The sky: a box around the camera, the far box's six sides then the
    // sky shader's stages (cloud layers) over it.
    gfx::MeshId _skyMesh = 0;
    std::array<gfx::TextureId, 6> _skySides{};
    std::array<uint32_t, 6> _skySideFirst{}; // index ranges in _skyMesh
    uint32_t _skySideCount = 0;
    int _skyMaterial = -1;
    Color _clearColor;
    uint32_t _cloudCount = 0; // the box without its bottom, from index 0
};

/**
 * Doubles a light colour the way the original does on loading (it's
 * stored at half brightness), keeping its hue when a component would pass
 * 255. Used for lightmaps, vertex colours and the light grid. Jedi
 * Outcast's engine never does this itself (0x470230): its fullscreen
 * gamma ramp doubles the screen instead, and in a window nothing does.
 */
void brightenLight(uint8_t *rgb);

} // namespace reluva::idtech3

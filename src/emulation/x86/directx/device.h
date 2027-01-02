// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 7's device and vertex buffers: the fixed-function pipeline
// (transform, lighting, clipping, texture stages, fog, alpha and depth
// tests, blending), drawn in software into DirectDraw surfaces. Constants
// are the DirectX 7 SDK's (d3dtypes.h).

#pragma once

#include "emulation/x86/directx/internal.h"
#include "emulation/x86/directx/shader.h"

#include <array>
#include <cstddef>
#include <cstring>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <unordered_map>
#include <vector>

namespace reluva::x86::dx {

/** A D3DMATRIX: row-major, for row vectors. */
using Matrix = std::array<float, 16>;
/** The identity matrix. */
Matrix identity();
/** `a` then `b`: a × b, as row vectors take them. */
Matrix multiply(const Matrix &a, const Matrix &b);

/** A D3DCOLORVALUE: red, green, blue and alpha, 0 to 1 for a colour. */
struct Color {
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 0;
};

/** A D3DLIGHT7, and whether it's on. */
struct Light {
    // POINT 1, SPOT 2, DIRECTIONAL 3, and before Direct3D 7 PARALLELPOINT 4
    // (directional, from the light to the object's origin), GLSPOT 5.
    uint32_t type = 3;
    Color diffuse;
    Color specular;
    Color ambient;
    float position[3]{};
    float direction[3]{0, 0, 1};
    float range = 0;
    float falloff = 0;
    float att0 = 0;
    float att1 = 0;
    float att2 = 0;
    float theta = 0;
    float phi = 0;
    bool enabled = false;
    // Direct3D 1 to 3's attenuation: with d the distance left to the range,
    // 1 at the light and 0 at the range, att0 + att1 d + att2 d², at most 1.
    bool attenuationByRange = false;
    bool attenuationAtMostOne = false; // Retained Mode's lights: never brighter for it
};

/** A D3DMATERIAL7. */
struct Material {
    Color diffuse;
    Color ambient;
    Color specular;
    Color emissive;
    float power = 0;
};

/** A vertex on its way through the pipeline. */
struct ClipVertex {
    // clip space; after projection, screen x, y, z and 1/w
    float x;
    float y;
    float z;
    float w;
    // 0..1; specular's alpha is the fog factor
    Color diffuse;
    Color specular;
    // Each texture stage's u and v; with a pixel shader, what
    // PixelShader::pack makes of the coordinates.
    float tex[10][2];
};
constexpr int kAttributes = 8 + 2 * 10; // the floats from ClipVertex::diffuse on

/**
 * A texture's pixels decoded to 0xAARRGGBB, one array per mip level, kept
 * until the surface changes.
 */
struct DecodedTexture {
    /** One mip level's pixels. */
    struct Level {
        int width;
        int height;
        std::vector<uint32_t> argb;
        std::vector<uint8_t> keyed; // 1 where the colour key matches
    };
    std::vector<Level> levels;
    /** 6 for a cube, whose faces' levels follow one another; else 1. */
    size_t faces = 1;
    // The channels that are signed (PixelFormat::signedChannels), -1 to 1
    // as 1 to 255.
    uint32_t signedChannels = 0;
    std::vector<uint64_t> versions; // each level's surface's, when decoded
    // Drawn by the GPU, which copies it there from the surface: its one
    // level has no pixels here.
    bool onGpu = false;
    std::weak_ptr<Surface> owner;
    // The top level as scenes kept for the engine take it, made once (by
    // a draw holding the texture as it's bound, const).
    mutable std::shared_ptr<const DirectX::Scene::Texture> scene;
};

class Device;
class GpuRaster;
class LegacyViewport;
struct VertexLayout;

/** std::ceil and std::floor of what fits an int, without the calls they are on a plain x86-64. */
///@{
inline int ceilOf(double v) {
    const int i = int(v);
    return i + int(double(i) < v);
}
inline int floorOf(double v) {
    const int i = int(v);
    return i - int(double(i) > v);
}
///@}

/** A D3DVIEWPORT7: the area drawn to, in pixels, and the depths it maps z to. */
struct Viewport {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    float minZ = 0;
    float maxZ = 1;
};

/**
 * How a device's triangles are set up for drawing, from its states when
 * they're given: clipped to the view volume (unless they came projected),
 * projected to the viewport, and culled by their winding.
 */
struct TriangleSetup {
    Viewport viewport;
    bool projected = false; // the vertices came transformed (XYZRHW)
    bool flat = false;      // flat shaded: the first vertex's colours
    uint32_t cull = 1;      // D3DCULL: 1 none, 2 clockwise, 3 counter-clockwise
    // Planes to clip to besides the view volume's, in clip space.
    std::vector<std::array<float, 4>> planes;

    /** Takes a clip-space vertex to the screen: x, y, z and 1/w. */
    void place(ClipVertex &v) const;
    ClipVertex project(ClipVertex v) const {
        place(v);
        return v;
    }
    /** Adds what's left of the triangle to `out`, as triangles on the screen. */
    void add(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c,
             std::vector<std::array<ClipVertex, 3>> &out) const;
    /** How many triangles a list, strip or fan (D3DPRIMITIVETYPE 4 to 6) of so many indices makes. */
    static size_t count(uint32_t primitive, size_t indices);
    /** Where among the indices a primitive's `t`th triangle has its own. */
    static std::array<size_t, 3> corners(uint32_t primitive, size_t t) {
        // Every other one of a strip is turned round to keep the winding.
        const bool turned = primitive == 5 && (t & 1);
        const size_t base = primitive == 4 ? 3 * t : t;
        return {primitive == 6 ? 0 : base + size_t(turned), base + size_t(!turned), base + 2};
    }
    /** What projectAll keeps of a primitive's vertices. */
    struct Projected {
        std::vector<std::array<float, 4>> clip; // where they were in clip space; empty if they came projected
        // A bit for each plane a vertex is outside of; kAlone if its
        // triangles have to be set up by add.
        std::vector<uint16_t> outside;
    };
    static constexpr uint16_t kAlone = 0x8000;
    /** Projects vertices where they are, once for all their triangles, for each. */
    void projectAll(std::vector<ClipVertex> &v, Projected &was) const;
    /** The same for one, given in clip space: what's in `outside` for it. */
    uint16_t projectOne(ClipVertex &v) const;
    /**
     * Whether a triangle of vertices so projected shows at all: not all
     * beyond one plane, and if it needs no clipping, facing the viewer with
     * a pixel's centre among those it spans.
     */
    bool mayShow(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c, uint32_t allOutside,
                 uint32_t anyOutside) const;
    /**
     * Calls `f(a, b, c)` with each of a primitive's triangles from `first`
     * to `last` (not included), as add leaves them; `order` indexes `v`,
     * which projectAll projected, giving `was`.
     */
    template<class F>
    void each(uint32_t primitive, const std::vector<ClipVertex> &v, const Projected &was,
              std::span<const uint32_t> order, size_t first, size_t last, F &&f) const {
        std::vector<std::array<ClipVertex, 3>> parts;
        for (size_t t = first; t < last; ++t) {
            const std::array<size_t, 3> at = corners(primitive, t);
            const uint32_t a = order[at[0]];
            const uint32_t b = order[at[1]];
            const uint32_t c = order[at[2]];
            if (was.outside[a] & was.outside[b] & was.outside[c] & uint16_t(~kAlone))
                continue;
            if (!(was.outside[a] | was.outside[b] | was.outside[c])) {
                if (faces(v[a], v[b], v[c]))
                    f(v[a], v[b], v[c]);
                continue;
            }
            const auto before = [&](uint32_t i) {
                ClipVertex p = v[i];
                if (!was.clip.empty())
                    p.x = was.clip[i][0], p.y = was.clip[i][1], p.z = was.clip[i][2], p.w = was.clip[i][3];
                return p;
            };
            parts.clear();
            add(before(a), before(b), before(c), parts);
            for (const auto &part : parts)
                f(part[0], part[1], part[2]);
        }
    }
    /** Adds such a primitive's triangles `first` to `last` (not included), `order` indexing `v`. */
    void addRange(uint32_t primitive, std::vector<ClipVertex> v, std::span<const uint32_t> order, size_t first,
                  size_t last, std::vector<std::array<ClipVertex, 3>> &out) const;

private:
    // Whether a triangle on the screen isn't culled by its winding, or without an area.
    bool faces(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) const {
        float area = 0;
        area += a.x * b.y - b.x * a.y;
        area += b.x * c.y - c.x * b.y;
        area += c.x * a.y - a.x * c.y;
        return !((cull == 2 && area > 0) || (cull == 3 && area < 0) || area == 0);
    }
};

struct VertexTransform;

/**
 * Memory for what draws waiting to be drawn were given, in large blocks
 * used again once the draws in them are done: a frame's is megabytes, which
 * an allocator gives back to the system and has to have cleared again.
 * Taken on one thread; let go of on any.
 */
class DrawMemory {
public:
    DrawMemory();
    /** So many bytes, aligned for any number, there while `keep` is held. */
    uint8_t *take(size_t bytes, std::shared_ptr<const void> &keep);

private:
    using Block = std::unique_ptr<uint8_t[]>;
    struct Spare {
        std::mutex mutex;
        std::vector<Block> blocks;
    };
    std::shared_ptr<Spare> _spare; // blocks may outlast this
    std::shared_ptr<uint8_t> _block;
    size_t _used = 0;
};

/**
 * A triangle primitive's vertices, to be lit, and set up into triangles
 * (clipped, projected, culled), by the threads that draw them.
 */
struct Primitives {
    TriangleSetup setup;
    uint32_t primitive = 0;
    std::span<const uint32_t> order;
    std::vector<ClipVertex> vertices; // lit; or, to be lit by the threads:
    std::shared_ptr<const VertexTransform> transform;
    const uint8_t *raw = nullptr; // as the program gave them
    // What `order` and `raw` are in.
    std::shared_ptr<const void> keepOrder;
    std::shared_ptr<const void> keepRaw;
    uint32_t stride = 0;
    uint32_t vertexCount = 0;
    float nearer = 0; // taken from the depth of vertices that came projected

    size_t count() const { return TriangleSetup::count(primitive, order.size()); }
    /** All its triangles, set up once, by whichever thread comes to them first. */
    const std::vector<std::array<ClipVertex, 3>> &triangles();
    /**
     * Calls `f(a, b, c)` with the triangles from `first` to `last` (not
     * included) that may show; not after triangles(). Several threads may
     * each do some: a thread lights the vertices of its own, and those at
     * the edge of two threads' are lit twice rather than waited for.
     */
    template<class F>
    void each(size_t first, size_t last, F &&f) const {
        const Part &part = lit(first, last);
        setup.each(4, part.vertices, part.projected, part.order, 0, part.order.size() / 3, f);
    }

private:
    /** Some of the triangles, as a list, with their vertices alone, lit and projected. */
    struct Part {
        std::vector<uint32_t> order;
        std::vector<ClipVertex> vertices;
        TriangleSetup::Projected projected;
        std::vector<uint8_t> raw;
        std::vector<uint32_t> used;    // which of the primitive's vertices these are
        std::vector<ClipVertex> spots; // where they are on the screen, and no more of them
        std::vector<uint32_t> renumbered;
        std::vector<uint32_t> kept;
        std::vector<uint16_t> outside; // those, as TriangleSetup::Projected has it
        std::vector<uint32_t> place;   // each of the primitive's vertices' among these; kNone outside lit()
    };
    // The calling thread's own, kept until its next call.
    const Part &lit(size_t first, size_t last) const;
    void light();
    std::once_flag _once;
    std::vector<std::array<ClipVertex, 3>> _triangles;
};

/**
 * One draw's pixels: the states they go through, taken from the device
 * when it's made, and the drawing itself. A draw holds what it draws into,
 * so it can be drawn later, on another thread, whatever the device does
 * meanwhile.
 */
struct Draw {
    /** A texture stage's states, taken once per draw. */
    struct StageConfig {
        uint32_t colorOp;
        uint32_t colorArg1;
        uint32_t colorArg2;
        uint32_t alphaOp;
        uint32_t alphaArg1;
        uint32_t alphaArg2;
        uint32_t addressU;
        uint32_t addressV;
        uint32_t border;
        uint32_t magFilter;
        uint32_t minFilter;
        uint32_t mipFilter;
        // Bump mapping (D3DTOP_BUMPENVMAP): the matrix (00, 01, 10, 11) its
        // du and dv go through, and what its luminance does.
        float bump[4];
        float luminanceScale;
        float luminanceOffset;
        // For the quick path (PixelConfig::simpleStages): the arguments as
        // sources (0 diffuse, 1 current, 2 texture, 3 factor, 4 specular),
        // and whether the texture is one.
        uint8_t source[4];
        bool usesTexture;
        // OpenGL's (OpenGL's environments blend three arguments): the third
        // argument (Direct3D 8's too), a constant of the stage's own (argument 6), and what the
        // results are multiplied by.
        uint32_t colorArg0 = 1;
        uint32_t alphaArg0 = 1;
        Color constant;
        float colorScale = 1;
        float alphaScale = 1;
        // Direct3D 8's: whether the result goes to the temporary register
        // instead of the current colour.
        bool toTemp = false;
        // Where a cube's third coordinate is among a pixel's attributes; 0
        // for a flat texture.
        int third = 0;
    };
    /** What the pixels go through, taken from the render states once per draw. */
    struct PixelConfig {
        bool zTest = false;
        bool zWrite = false;
        bool alphaTest = false;
        bool blend = false;
        bool fog = false;
        bool colorKey = false;
        bool specular = false;
        bool flat = false;
        uint32_t zFunc = 0;
        uint32_t alphaFunc = 0;
        uint32_t srcBlend = 0;
        uint32_t destBlend = 0;
        uint32_t fogTableMode = 0;
        float alphaRef = 0;
        float fogStart = 0;
        float fogEnd = 0;
        float fogDensity = 0;
        bool fogByZ = false; // table fog by depth, not by the eye's distance
        Color fogColor;
        Color factor;
        StageConfig stage[8];
        // Every stage SELECTARG1, SELECTARG2 or MODULATE (alpha also
        // DISABLE) of plain arguments: they're combined the quick way.
        bool simpleStages = false;
        // Direct3D 8's: how source and destination are combined
        // (D3DBLENDOP). `beyond7` says that the draw uses this, a pixel
        // shader or a stage's, which only the pixel-by-pixel path draws.
        uint32_t blendOp = 1;
        bool beyond7 = false;
        int thirds = 0; // the stages with a third coordinate, after the stages' pairs in ClipVertex::tex
        /** The target's format, where a quick path knows it: 565, X888, or any other. */
        enum class Target { kGeneric, kRgb565, kRgb888 } target = Target::kGeneric;
        double zMax = 0;
        uint32_t zBytes = 0;
        uint32_t zMask = 0;
        // The stencil beside the Z in the depth buffer's pixels, tested and
        // written with `stencil`; else kept as it is.
        bool stencil = false;
        uint32_t stencilMask = 0; // 0: the buffer has none
        uint32_t stencilShift = 0;
        uint32_t stencilFail = 0;
        uint32_t stencilZFail = 0;
        uint32_t stencilPass = 0;
        uint32_t stencilFunc = 0;
        uint32_t stencilRef = 0;
        uint32_t stencilRead = 0;
        uint32_t stencilWrite = 0;
        // OpenGL's: the target's bits left as they are (its colour mask, and
        // Direct3D 8's), its
        // logic operation (GL_CLEAR's 0 to GL_SET's 15; -1 for none), and its
        // polygon stipple, 32 rows from the top of the target.
        uint32_t keep = 0;
        int logicOp = -1;
        std::shared_ptr<const std::array<uint32_t, 32>> stipple;
        // Where the target and the depth buffer are, for this draw.
        uint8_t *targetAt = nullptr;
        uint8_t *depthAt = nullptr;
        int targetWidth = 0;
        int targetHeight = 0;
        int targetPitch = 0;
        int depthWidth = 0;
        int depthHeight = 0;
        int depthPitch = 0;
        uint32_t targetBytes = 0;
        /** Sets where `color` and `z` (or null) are, and their formats, within `memory`. */
        void setSurfaces(uint8_t *memory, const Surface &color, const Surface *z);
        /** Finds whether the first `stages` stages can go the quick way. */
        void findQuickStages(int stages);
    };
    /**
     * A stage's texture as it's sampled for the triangle being drawn (its
     * mip level, by Raster::lod), set by prepareSamplers.
     */
    struct Sampler {
        const uint32_t *argb = nullptr; // none: no texture
        const uint8_t *keyed = nullptr;
        int width = 0;
        int height = 0;
        float fw = 0;
        float fh = 0;
        bool linear = false;
        bool wrapPow2 = false;  // both ways wrap, and the sizes are powers of two
        bool clampBoth = false; // both ways clamp
        uint32_t addressU = 0;
        uint32_t addressV = 0;
        uint32_t border = 0;
        size_t level = 0; // the mip level, of a cube's faces
    };
    /**
     * What a thread drawing needs of its own: the triangle's mip levels
     * and samplers, and which rows are its (groups of 8, every `bands`th
     * from `band`).
     */
    struct Raster {
        float lod[8]{}; // the mip level each stage samples
        Sampler samplers[8];
        int band = 0;
        int bands = 1;
    };

    PixelConfig cfg;
    int stages = 0; // texture stages in use
    const DecodedTexture *bound[8]{};
    std::shared_ptr<const PixelProgram> program; // in place of the texture stages
    Viewport viewport;
    std::shared_ptr<Surface> target;
    std::shared_ptr<Surface> depth;
    std::shared_ptr<Palette> palette; // an 8-bit target's
    std::shared_ptr<const NearestColors> nearest;
    // What `bound` points to, where it isn't the device's own: kept while the draw waits.
    std::vector<std::shared_ptr<const DecodedTexture>> held;

    /**
     * Fills a projected triangle, within the viewport and the target: the
     * pixels of `r`'s rows whose centres are inside, or on a top or left edge.
     */
    void rasterize(Raster &r, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) const;
    /**
     * One pixel: stencil and depth tests, texture stages, alpha test, fog,
     * blending.
     * `attributes` are the vertex attributes there (attributesOf).
     */
    void pixel(Raster &r, int x, int y, float z, float eyeW, const float *attributes) const;
    /** Sets `r`'s samplers for its mip levels (Raster::lod). */
    void prepareSamplers(Raster &r) const;
    /**
     * A stage's mip level for a triangle covering `area` twice over (texels
     * per pixel), its texture's top level `width` by `height`.
     */
    float lodOf(int stage, int width, int height, bool cube, const ClipVertex &a, const ClipVertex &b,
                const ClipVertex &c, double area) const;
    /** The pairs of ClipVertex::tex the pixels take. */
    int pairs() const { return program ? int(program->shader->packed() / 2) : stages + (cfg.thirds + 1) / 2; }
    /** A vertex's attributes in the order pixels take them: diffuse, specular, then its pairs. */
    static void attributesOf(const ClipVertex &v, float (&attributes)[kAttributes]) {
        // All of them, whatever pairs() says: a copy of a known size takes a few instructions.
        static_assert(offsetof(ClipVertex, diffuse) + sizeof attributes == sizeof(ClipVertex));
        std::memcpy(attributes, &v.diffuse, sizeof attributes);
    }

private:
    // A pixel's place in the depth buffer, and what goes there if it's drawn.
    struct Depth {
        uint8_t *at = nullptr; // nothing to write if null
        uint32_t value = 0;
        // Failed the stencil or depth test: only `value` is written, and only
        // if the pixel is there at all (the colour key, the alpha test).
        bool hidden = false;
    };
    bool depthTest(int x, int y, float z, Depth &out) const;
    // Whether a pixel goes on to be shaded: by its depth and stencil
    // tests, or, where the shader gives its depth, before them.
    bool passes(int x, int y, float z, Depth &out) const;
    void shade(const Raster &r, int x, int y, float z, float eyeW, const float *attributes,
               const Depth &depthHere) const;
    void finish(int x, int y, float z, float eyeW, const float *attributes, Color current,
                const Depth &depthHere) const;
    // shade, by the pixel shader.
    void shadeByProgram(const Raster &r, int x, int y, float z, float eyeW, const float *attributes,
                        Depth depthHere) const;
    // A texel of a stage's texture at u, v (0xffffffff without one); with
    // `keyed`, whether it's keyed out by the colour key.
    uint32_t sample(const Raster &r, int stage, float u, float v, bool *keyed) const;
    static uint32_t sampleFrom(const Sampler &sampler, float u, float v, bool *keyed);
    // A cube's texel in a direction.
    uint32_t sampleCube(const Raster &r, int stage, float x, float y, float z) const;
    // Whether span4 can draw this draw's pixels: quick stages, no colour
    // key, no stencil, a 16- or 32-bit RGB target, the usual blend or none,
    // linear or vertex fog or none.
    bool span4Fits() const;
    // Pixels x on of row y four at a time, while four fit up to `last`,
    // exactly as one at a time: `row` (z, 1/w, the attributes over w) is
    // stepped by `fx` for each. Returns where it stopped.
    int span4(const Raster &r, int x, int last, int y, float *row, const float *fx, int n, int count,
              const float *flatColors) const;
#if defined(__SSE2__) || defined(_M_X64)
    bool sample4(const Raster &r, int stage, __m128 u, __m128 v, __m128i &out) const;
#endif
};

struct DrawQueue;

/** A colour's brightness, as the Ramp device takes a light's. */
float greyOf(const Color &c);

/** Render states' numbers that more than one file here uses. */
///@{
constexpr uint32_t kRsTextureMapBlend = 21;
constexpr uint32_t kRsAmbient = 139;
///@}

/** An IDirect3DVertexBuffer or IDirect3DVertexBuffer7: `count` vertices of the `fvf` layout, in the process's memory. */
class VertexBuffer : public ComObject {
public:
    uint32_t fvf = 0;
    uint32_t count = 0;
    uint32_t memory = 0;
    uint32_t caps = 0;
    DirectX::State *s = nullptr;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    ~VertexBuffer() override;
};

/**
 * An IDirect3DDevice7, drawing into its target surface (and the Z buffer
 * attached to it). Its draws are queued and drawn on threads of their own,
 * unless DirectX::drawThreads is kOne.
 */
class Device : public ComObject {
public:
    DirectX::State *s = nullptr;
    std::shared_ptr<Surface> target;
    std::shared_ptr<Surface> depth;
    std::array<uint32_t, 256> renderStates{};
    std::array<std::array<uint32_t, 32>, 8> stageStates{};
    std::array<std::shared_ptr<Surface>, 8> textures;
    std::map<uint32_t, Matrix> transforms; // by D3DTRANSFORMSTATETYPE
    /** The viewport's type, by the name the device's methods use. */
    using Viewport = dx::Viewport;
    Viewport viewport;
    Material material;
    std::map<uint32_t, Light> lights;
    /**
     * Retained Mode's lighting: the lights falling on a vertex added up and
     * held to white, then taken on its colour (its material's ambient and
     * diffuse, the same there), where Direct3D's holds only what comes of
     * them; so lights adding up past white don't wash a colour out.
     */
    bool lightsAtMostWhite = false;
    /** Every state as a new device has it, its viewport the whole target. */
    void setDefaults();
    /**
     * A Direct3D 8 device: its render and texture stage states are read as
     * Direct3D 8 numbers them, with those Direct3D 7 hasn't got.
     */
    bool version8 = false;
    /**
     * The Ramp device's (the monochromatic lighting model): lights are grey,
     * a vertex has a shade, 0 to 1, and its material's ramp a colour for
     * each. The material's own is used if `rampMaterial`; else white's.
     */
    ///@{
    bool ramp = false;
    bool rampMaterial = false;
    uint32_t rampShades = 0; // the material's dwRampSize
    ///@}
    /** A colour (0xAARRGGBB) as the target has it: with a palette, its nearest entry. */
    uint32_t targetValue(uint32_t color) const;
    /**
     * Direct3D 1 to 3's viewports: those added, the one drawn through
     * (Direct3D 2 and 3), and the part of the volume it shows, applied after
     * projection.
     */
    ///@{
    std::vector<std::shared_ptr<LegacyViewport>> viewports;
    std::shared_ptr<LegacyViewport> currentViewport;
    Matrix clipVolume = identity();
    ///@}
    /** The program's own clip planes, in the world, each used while its bit of CLIPPLANEENABLE is on. */
    ///@{
    static constexpr size_t kClipPlanes = 6;
    std::array<std::array<float, 4>, kClipPlanes> clipPlanes{};
    ///@}
    std::vector<uint32_t> clipStatus = std::vector<uint32_t>(6, 0);

    /** A state block: what it sets, replayed by ApplyStateBlock. */
    struct StateBlock {
        std::map<uint32_t, uint32_t> renderStates;
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> stageStates;
        std::map<uint32_t, std::shared_ptr<Surface>> textures;
        std::map<uint32_t, Matrix> transforms;
        std::optional<Viewport> viewport;
        std::optional<Material> material;
        std::map<uint32_t, Light> lights;
    };
    std::map<uint32_t, StateBlock> blocks;
    std::optional<StateBlock> recording;
    uint32_t nextBlock = 1;

    std::unordered_map<const Surface *, DecodedTexture> decoded;

    /**
     * A device drawing into `renderTarget`, with the Z buffer attached to
     * it if there is one, and Direct3D 7's default states.
     */
    Device(DirectX::State *state, std::shared_ptr<Surface> renderTarget);
    ~Device() override;
    /**
     * Waits for the draws given so far to be drawn (they may be drawing on
     * another thread): before anything else reads or writes the surfaces.
     */
    void finishDraws();
    /** Waits for the draws drawing on threads here (not the GPU's). */
    void finishQueue();
    /** The draws (and clears) queued so far, and waiting for the first so many to be drawn. */
    ///@{
    uint64_t drawsQueued();
    void finishDrawsThrough(uint64_t count);
    ///@}
    /** IDirect3DDevice2's and 3's own methods (d3d6.cpp); nothing for those they share with IDirect3DDevice7. */
    std::optional<uint32_t> invokeLegacy(const ComInterface &iface, MethodName method, Cpu &c);
    /**
     * SetRenderState before Direct3D 7: the states texture stages replaced
     * (the texture by its handle, how it's blended, filtered and wrapped)
     * go to the first stage.
     */
    void setLegacyState(uint32_t state, uint32_t value);
    /** EnumTextureFormats before Direct3D 3: each format given to the program's `callback` in a DDSURFACEDESC. */
    void enumLegacyFormats(uint32_t callback, uint32_t context) const;
    /**
     * The nearest of a triangle's pixels at x, y of the target, its corners
     * `fvf` vertices: how near (0 to 1), or nothing if it isn't there.
     */
    std::optional<float> depthAt(uint32_t fvf, const uint8_t *vertices, uint32_t stride,
                                 const std::array<uint32_t, 3> &corners, int x, int y);
    /** A point of the program's, in clip space (its colours and coordinates aren't set). */
    ClipVertex transformed(float x, float y, float z) const;
    /** Where a clip-space vertex is on the screen: x, y, z and 1/w. */
    ClipVertex project(const ClipVertex &v) const;
    /**
     * DrawPrimitiveStrided's vertices (a D3DDRAWPRIMITIVESTRIDEDDATA at
     * `data`) put together in `out` as `fvf` lays them out.
     * @return False if any is outside memory.
     */
    static bool readStrided(Cpu &c, uint32_t fvf, uint32_t data, uint32_t count, std::vector<uint8_t> &out);
    /**
     * IDirect3DVertexBuffer's ProcessVertices: vertices transformed, and lit
     * if `operations` (D3DVOP_) says so, into `to` from its `first`. A
     * vertex behind the viewer isn't clipped when it's drawn later.
     */
    uint32_t processVertices(VertexBuffer &to, uint32_t first, uint32_t count, uint32_t fvf, const uint8_t *vertices,
                             uint32_t stride, uint32_t operations);
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;

    /**
     * Draws vertices in the program's memory (FVF layout, `stride` apart);
     * `indices` are 16-bit, or none.
     */
    void draw(uint32_t primitive, uint32_t fvf, uint32_t vertices, uint32_t stride, uint32_t vertexCount,
              uint32_t indices, uint32_t indexCount);
    /** What holds a draw's vertices or indices unchanged for as long as it's held; null where nothing does. */
    struct Shared {
        std::shared_ptr<const void> vertices;
        std::shared_ptr<const std::vector<uint32_t>> indices; // all within the vertices
    };
    /** As draw, but the vertices (and the indices, if any) are the host's: copied, but for what `kept` holds. */
    void drawVertices(uint32_t primitive, uint32_t fvf, const uint8_t *vertices, uint32_t stride, uint32_t vertexCount,
                      const std::vector<uint32_t> *indices, const Shared &kept = {});
    /**
     * IDirect3DDevice7::Clear: the target to `color` (0xAARRGGBB, flag 1),
     * the Z buffer to `z` (0 to 1, flag 2) and its stencil to `stencil`
     * (flag 4), within the viewport.
     * @param rects `count` D3DRECTs in the program's memory, clipped to the
     *        viewport; 0 for the whole viewport.
     */
    void clear(uint32_t count, uint32_t rects, uint32_t flags, uint32_t color, float z, uint32_t stencil);
    /**
     * Work on the target's pixels done in turn with the draws, on their
     * threads: `rows(band, bands)` does the rows a thread draws (groups of
     * 8, dealt round: those with (y >> 3) % bands == band; all with one
     * band). With one draw thread, here and now.
     * @param area The pixels it comes to, roughly.
     */
    void queueRows(std::function<void(int band, int bands)> rows, double area);
    /**
     * Draws a draw of the caller's own, its triangles projected and culled,
     * in turn with the device's: for a library with a pipeline of its own
     * (OpenGL's). What it holds isn't changed until finishQueue().
     */
    void submit(Draw draw, std::vector<std::array<ClipVertex, 3>> triangles);
    /** EndScene: with DirectX::SceneCapture::kAlso, the scene kept gets the picture drawn. */
    void endScene();
    /** The Z buffer filled with `value` (Blt's depth fill), in the scene kept if there is one. */
    void depthFilled(uint32_t value);

protected:
    /** Before a draw's vertices: takes its states, and its textures. `projected` if they come transformed. */
    void beginVertices(bool projected);
    /**
     * Draws vertices in clip space (or on the screen, as beginVertices was told), lit.
     * @param indices Into them; nullptr for all in turn.
     * @param sizes Direct3D 8's points', in pixels, one a vertex; only for points.
     */
    void drawClipVertices(uint32_t primitive, std::vector<ClipVertex> vertices, const std::vector<uint32_t> *indices,
                          const std::vector<float> &sizes);
    /**
     * How a vertex's coordinates, a set for each texture stage, are
     * written as the stages take them.
     */
    struct Placing {
        int stages = 0;
        std::array<bool, 8> divided{}; // by the fourth
        std::array<int, 8> thirds{};   // StageConfig::third
        void operator()(const std::array<ShaderValue, 8> &coordinates, ClipVertex &out) const;
    };
    Placing placing() const;
    /** Direct3D 8's pixel shader for the draws that follow; none for the texture stages. */
    std::shared_ptr<const PixelProgram> _pixelProgram;

private:
    // A D3DTRANSFORMSTATETYPE as `transforms` has it: Direct3D 8's world
    // matrices are from kWorldMatrices on, the first the only one before it.
    static constexpr uint32_t kWorldMatrices = 256;
    uint32_t transformIndex(uint32_t type) const { return version8 && type == kWorldMatrices ? 1 : type; }
    // Points as Direct3D 8 draws them: squares of their size on the screen.
    void drawPoints(const std::vector<ClipVertex> &points, const std::vector<uint32_t> &order,
                    const std::vector<float> &sizes);
    // Each vertex's size as a point, by its own or the state, and scaled by its distance.
    std::vector<float> pointSizes(const VertexLayout &layout, const uint8_t *vertices, uint32_t stride,
                                  uint32_t count) const;
    // Begin's to End's vertices (Direct3D 2 and 3).
    struct Begun {
        uint32_t primitive = 0;
        uint32_t fvf = 0;
        uint32_t flags = 0;
        bool indexed = false;
        std::vector<uint8_t> vertices;
        std::vector<uint32_t> indices;
    };
    std::optional<Begun> _begun;
    std::array<uint32_t, 9> _lightStates{0, 0, 0, 0, 0, 0, 0, 0, 1}; // D3DLIGHTSTATE_; COLORVERTEX on
    const LegacyViewport *_viewportUsed = nullptr;                   // as last taken by prepareLegacyDraw
    uint64_t _viewportChanges = 0;
    void setLegacyBlend(uint32_t value);
    void prepareLegacyDraw(uint32_t fvf, uint32_t flags);
    std::optional<uint32_t> invokeLegacyDraw(MethodName method, bool third, Cpu &c);
    std::optional<uint32_t> invokeImmediate(MethodName method, bool third, Cpu &c);
    uint32_t drawStrided(Cpu &c, bool indexed);
    uint32_t sphereVisibility(Cpu &c, bool legacy) const;
    // `transforms`'s, or the identity.
    Matrix transform(uint32_t which) const;
    Matrix worldToClip() const;
    std::vector<std::array<float, 4>> _clipPlanes; // in clip space, for this draw
    void setClipPlanes();
    // The scene kept for the target, made if need be; none if draws into it
    // are drawn here (DirectX::sceneCapture).
    DirectX::Scene *capturing();
    // With SceneCapture::kInstead: what the batch's triangles would draw
    // over filled with sceneKey, by each one's pixels' bounds.
    void cover();
    // The batch's triangles kept in the scene, with the states.
    void keep(DirectX::Scene &scene);
    void setRenderState(uint32_t state, uint32_t value);
    friend struct VertexTransform;
    void transformAndLight(const VertexLayout &layout, const uint8_t *vertices, uint32_t stride, uint32_t count,
                           std::vector<ClipVertex> &out);
    void triangle(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c);
    void line(const ClipVertex &a, const ClipVertex &b);
    void point(const ClipVertex &a);
    TriangleSetup setup() const;
    float nearerBy() const; // Direct3D 8's Z bias
    // The indices to draw by, all of the vertices in turn without any; none if one's past the vertices.
    static std::vector<uint32_t> orderOf(uint32_t vertices, const std::vector<uint32_t> *indices);
    static bool within(const std::vector<uint32_t> &indices, uint32_t vertices);
    GpuRaster *gpu() const;                // with DirectX::DrawThreads::kGpu, if there's a GPU
    DirectX::DrawThreads drawMode() const; // DirectX::drawThreads, kGpu only if there's a GPU
    // The GPU, ready for `d`, if it can draw it: else what's waiting there is drawn first.
    GpuRaster *gpuFor(const Draw &d) const;
    void drawTriangles(uint32_t primitive, std::vector<ClipVertex> vertices, std::vector<uint32_t> order);
    // Their setup is added here.
    void drawTriangles(std::shared_ptr<Primitives> primitives);
    // A stage's texture; one the GPU drew without its pixels (DecodedTexture::onGpu), unless they're `needed` here.
    const DecodedTexture *texture(int stage, bool needed = false);
    // The draw as the states are now.
    Draw current() const;
    // A draw's triangles, projected: drawn by rows on several threads, and
    // (but with DirectX::DrawThreads::kOne) on threads of their own while
    // the program goes on (DrawQueue).
    std::vector<std::array<ClipVertex, 3>> _batch;
    bool _batching = false;
    void drawBatch();
    DrawMemory _drawMemory;
    std::shared_ptr<DrawQueue> _queue; // (shared: its type is raster.cpp's alone)
    bool _projected = false;           // the vertices being drawn came transformed (XYZRHW)
    int _stages = 0;                   // texture stages in use
    const DecodedTexture *_bound[8]{};
    std::vector<Surface *> _levels; // texture()'s, its memory kept
    using PixelConfig = Draw::PixelConfig;
    using StageConfig = Draw::StageConfig;
    PixelConfig _cfg;
    // An 8-bit target's palette, and which entry each colour gets: taken
    // for a draw, once the palette has the colours it needs.
    std::shared_ptr<Palette> _palette;
    std::shared_ptr<const NearestColors> _nearest;
    void takePalette();
    std::shared_ptr<Palette> targetPalette() const;
    // Whether the texture's colours are drawn as they are, by its blend.
    bool copiesTexture() const;
    // A shade's colour in the ramp: what a texture is lit by, and what's
    // added for its highlight.
    std::pair<Color, Color> rampAt(float shade) const;
    // Whether the ramp's last quarter is the highlight's.
    bool rampSpecular() const;
    void configure();
    void configure8(); // what Direct3D 8's states add to it
};

/** The largest point Direct3D 8 draws, in pixels across (D3DCAPS8's MaxPointSize). */
constexpr float kMaxPointSize = 64;

/** Where a vertex's parts are, by its D3DFVF code; offsets in bytes, -1 for none. */
struct VertexLayout {
    int position = 0; // floats: 3 (XYZ), 4 (XYZRHW), 3 + blend weights
    bool rhw = false;
    bool normal = false;
    bool reserved = false;
    bool diffuse = false;
    bool specular = false;
    int texSets = 0;
    int texSize[8]{};
    int normalAt = -1;
    int pointSizeAt = -1; // Direct3D 8's PSIZE, where Direct3D 7 has RESERVED1
    int diffuseAt = -1;
    int specularAt = -1;
    int texAt[8]{};
    int size = 0; // bytes
    /** The layout `fvf` gives; `position` 0 if it has none. */
    explicit VertexLayout(uint32_t fvf);
};

/**
 * Writes the D3DDEVICEDESC7 at `p` for the device `iid` names: the same
 * for each, but the hardware one (kIidHalDevice) says it's hardware.
 */
void writeDeviceDesc(Cpu &c, uint32_t p, const std::string &iid, DirectX::Formats formats);
/** What a device says of its stencil and its texture operations (D3DSTENCILCAPS_, D3DTEXOPCAPS_). */
///@{
uint32_t stencilCaps(DirectX::Formats formats);
uint32_t textureOpCaps(DirectX::Formats formats);
///@}
/** SwapTextureHandles: the textures at two pointers take each other's D3DTEXTUREHANDLE. */
void swapTextureHandles(DirectX::State &s, uint32_t first, uint32_t second);
/** Writes the D3DPRIMCAPS (56 bytes) every device offers for lines and triangles at `p`. */
void writePrimCaps(Cpu &c, uint32_t p);

} // namespace reluva::x86::dx

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 7's device and vertex buffers: the fixed-function pipeline
// (transform, lighting, clipping, texture stages, fog, alpha and depth
// tests, blending), drawn in software into DirectDraw surfaces. Constants
// are the DirectX 7 SDK's (d3dtypes.h). Direct3D 6's device is the same
// object, with its viewports, materials and lights (d3d6.cpp).

#pragma once

#include "emulation/x86/directx/internal.h"

#include <array>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
#include <map>
#include <memory>
#include <set>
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
    uint32_t type = 3; // POINT 1, SPOT 2, DIRECTIONAL 3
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
    float tex[8][2];
};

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
    std::vector<uint64_t> versions; // each level's surface's, when decoded
    std::weak_ptr<Surface> owner;
};

class Device;
struct VertexLayout;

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
        // For the quick path (PixelConfig::simpleStages): the arguments as
        // sources (0 diffuse, 1 current, 2 texture, 3 factor, 4 specular),
        // and whether the texture is one.
        uint8_t source[4];
        bool usesTexture;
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
        /** The target's format, where a quick path knows it: 565, X888, or any other. */
        enum class Target { kGeneric, kRgb565, kRgb888 } target = Target::kGeneric;
        double zMax = 0;
        uint32_t zBytes = 0;
        uint32_t zMask = 0;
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
    Viewport viewport;
    std::shared_ptr<Surface> target;
    std::shared_ptr<Surface> depth;

    /**
     * Fills a projected triangle, within the viewport and the target: the
     * pixels of `r`'s rows whose centres are inside, or on a top or left edge.
     */
    void rasterize(Raster &r, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c) const;
    /**
     * One pixel: depth test, texture stages, alpha test, fog, blending.
     * `attributes` are the vertex attributes there (diffuse, specular, then
     * each stage's u and v).
     */
    void pixel(Raster &r, int x, int y, float z, float eyeW, const float *attributes) const;
    /** Sets `r`'s samplers for its mip levels (Raster::lod). */
    void prepareSamplers(Raster &r) const;

private:
    bool depthTest(int x, int y, float z, uint8_t *&zAt, uint32_t &zNew) const;
    void shade(const Raster &r, int x, int y, float z, float eyeW, const float *attributes, uint8_t *zAt,
               uint32_t zNew) const;
    void finish(int x, int y, float z, float eyeW, const float *attributes, Color current, uint8_t *zAt,
                uint32_t zNew) const;
    // A texel of a stage's texture at u, v (0xffffffff without one); with
    // `keyed`, whether it's keyed out by the colour key.
    uint32_t sample(const Raster &r, int stage, float u, float v, bool *keyed) const;
    // Whether span4 can draw this draw's pixels: quick stages, no colour
    // key, a 16- or 32-bit RGB target, the usual blend or none, linear or
    // vertex fog or none.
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

/** An IDirect3DVertexBuffer7: `count` vertices of the `fvf` layout, in the process's memory. */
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

    // Direct3D 6: the viewports added to the device and the current one,
    // the material its MATERIAL light state names (a handle, 0 for none),
    // and the matrix after the projection that maps the current
    // viewport's clip volume to Direct3D 7's (identity for Direct3D 7).
    std::vector<std::shared_ptr<ComObject>> viewports;
    std::shared_ptr<ComObject> currentViewport;
    uint32_t materialHandle = 0;
    Matrix clipAdjust = identity();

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
    /**
     * Finishes the draws and ends the threads drawing them, which start
     * again with the next draw: before a fork(), which copies no thread.
     */
    void endDrawThreads();
    /** The draws (and clears) queued so far, and waiting for the first so many to be drawn. */
    ///@{
    uint64_t drawsQueued();
    void finishDrawsThrough(uint64_t count);
    ///@}
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    /**
     * IDirect3DDevice3's methods that aren't IDirect3DDevice7's (d3d6.cpp);
     * nothing for those that are, which invoke then runs.
     */
    std::optional<uint32_t> invoke6(const ComInterface &iface, int index, Cpu &c);

    /**
     * Draws vertices in the program's memory (FVF layout, `stride` apart);
     * `indices` are 16-bit, or none.
     */
    void draw(uint32_t primitive, uint32_t fvf, uint32_t vertices, uint32_t stride, uint32_t vertexCount,
              uint32_t indices, uint32_t indexCount);
    /**
     * IDirect3DDevice7::Clear: the target to `color` (0xAARRGGBB, flag 1)
     * and the Z buffer to `z` (0 to 1, flag 2), within the viewport.
     * @param rects `count` D3DRECTs in the program's memory, clipped to the
     *        viewport; 0 for the whole viewport.
     */
    void clear(uint32_t count, uint32_t rects, uint32_t flags, uint32_t color, float z);

private:
    void setRenderState(uint32_t state, uint32_t value);
    void transformAndLight(const VertexLayout &layout, uint32_t vertices, uint32_t stride, uint32_t count,
                           std::vector<ClipVertex> &out);
    void triangle(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c);
    void line(const ClipVertex &a, const ClipVertex &b);
    void point(const ClipVertex &a);
    ClipVertex project(const ClipVertex &v) const;
    const DecodedTexture *texture(int stage);
    // The draw as the states are now.
    Draw current() const;
    // A draw's triangles, projected: drawn by rows on several threads, and
    // (but with DirectX::DrawThreads::kOne) on threads of their own while
    // the program goes on (DrawQueue).
    std::vector<std::array<ClipVertex, 3>> _batch;
    bool _batching = false;
    void drawBatch();
    std::shared_ptr<DrawQueue> _queue; // (shared: its type is raster.cpp's alone)
    bool _projected = false;           // the vertices being drawn came transformed (XYZRHW)
    int _stages = 0;                   // texture stages in use
    const DecodedTexture *_bound[8]{};
    using PixelConfig = Draw::PixelConfig;
    using StageConfig = Draw::StageConfig;
    PixelConfig _cfg;
    void configure();
};

/**
 * An IDirect3DViewport3: a rectangle of a device's target and the clip
 * volume mapped onto it (D3DVIEWPORT2), its background, and its lights.
 */
class ViewportObject : public ComObject {
public:
    DirectX::State *s = nullptr;
    Viewport area;    // x, y, width, height (minZ and maxZ 0 and 1)
    float clipX = -1; // the clip volume: its left
    float clipY = 1;  // top
    float clipWidth = 2;
    float clipHeight = 2;
    float minZ = 0;               // its nearest z
    float maxZ = 1;               // farthest
    uint32_t background = 0;      // a material's handle, whose diffuse colour Clear fills with
    std::weak_ptr<Device> device; // the one it was added to
    std::vector<std::shared_ptr<ComObject>> lights;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    /** The matrix after the projection that maps its clip volume to Direct3D 7's. */
    Matrix clipMatrix() const;
};

/** An IDirect3DMaterial3: a D3DMATERIAL, and its handle once asked for. */
class MaterialObject : public ComObject {
public:
    DirectX::State *s = nullptr;
    Material material;
    uint32_t handle = 0;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
    ~MaterialObject() override;
};

/** An IDirect3DLight: a D3DLIGHT or D3DLIGHT2, as a Direct3D 7 light. */
class LightObject : public ComObject {
public:
    DirectX::State *s = nullptr;
    Light light;        // `enabled` is D3DLIGHT2's D3DLIGHT_ACTIVE (always, for a D3DLIGHT)
    uint32_t flags = 0; // D3DLIGHT2's
    uint32_t size = 0;  // the structure's, as it was set
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;
};

/** Writes a D3DPRIMCAPS (56 bytes) at `p`: what the device draws, for lines and for triangles alike. */
void writePrimCaps(Cpu &c, uint32_t p);

/**
 * Writes the D3DDEVICEDESC (Direct3D 6's, 252 bytes, or less if `size`
 * says so) at `p`: the device's capabilities, or, with `filled` false,
 * only its size, as for the hardware description of a software device.
 */
void writeDeviceDesc6(Cpu &c, uint32_t p, uint32_t size, bool filled);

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
void writeDeviceDesc(Cpu &c, uint32_t p, const std::string &iid);

} // namespace reluva::x86::dx

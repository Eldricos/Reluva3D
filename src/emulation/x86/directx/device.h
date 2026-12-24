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
    std::weak_ptr<Surface> owner;
    // The top level as scenes kept for the engine take it, made once (by
    // a draw holding the texture as it's bound, const).
    mutable std::shared_ptr<const DirectX::Scene::Texture> scene;
};

class Device;
class GpuRaster;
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
 * How a device's triangles are set up for drawing, from its states when
 * they're given: clipped to the view volume (unless they came projected),
 * projected to the viewport, and culled by their winding.
 */
struct TriangleSetup {
    Viewport viewport;
    bool projected = false; // the vertices came transformed (XYZRHW)
    bool flat = false;      // flat shaded: the first vertex's colours
    uint32_t cull = 1;      // D3DCULL: 1 none, 2 clockwise, 3 counter-clockwise

    /** A clip-space vertex on the screen: x, y, z and 1/w. */
    ClipVertex project(const ClipVertex &v) const;
    /** Adds what's left of the triangle to `out`, as triangles on the screen. */
    void add(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c,
             std::vector<std::array<ClipVertex, 3>> &out) const;
    /** How many triangles a list, strip or fan (D3DPRIMITIVETYPE 4 to 6) of so many indices makes. */
    static size_t count(uint32_t primitive, size_t indices);
    /** Adds such a primitive's triangles `first` to `last` (not included), `order` indexing `v`. */
    void addRange(uint32_t primitive, const std::vector<ClipVertex> &v, const std::vector<uint32_t> &order,
                  size_t first, size_t last, std::vector<std::array<ClipVertex, 3>> &out) const;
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
        // Direct3D 8's: a third argument, and whether the result goes to
        // the temporary register instead of the current colour.
        uint32_t colorArg0 = 1;
        uint32_t alphaArg0 = 1;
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
        // Direct3D 8's: the target's bits left as they are (by the channels
        // written), and how source and destination are combined
        // (D3DBLENDOP). `beyond7` says that the draw uses these or a
        // stage's, which only the pixel-by-pixel path draws.
        uint32_t keepBits = 0;
        uint32_t blendOp = 1;
        bool beyond7 = false;
        int thirds = 0; // the stages with a third coordinate, after the stages' pairs in ClipVertex::tex
        /** The target's format, where a quick path knows it: 565, X888, or any other. */
        enum class Target { kGeneric, kRgb565, kRgb888 } target = Target::kGeneric;
        double zMax = 0;
        uint32_t zBytes = 0;
        uint32_t zMask = 0;
        // The depth buffer's stencil bits (0 for none), kept by a draw that
        // doesn't use them.
        uint32_t stencilBits = 0;
        bool stencil = false;
        uint32_t stencilFunc = 0;
        uint32_t stencilRef = 0;
        uint32_t stencilMask = 0;
        uint32_t stencilWriteMask = 0;
        uint32_t stencilFail = 0;  // D3DSTENCILOP: the stencil test failed
        uint32_t stencilZFail = 0; // it passed, the depth test failed
        uint32_t stencilPass = 0;  // both passed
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
    /** The pairs of ClipVertex::tex the pixels take. */
    int pairs() const { return program ? int(program->shader->packed() / 2) : stages + (cfg.thirds + 1) / 2; }
    /** A vertex's attributes in the order pixels take them: diffuse, specular, then its pairs. */
    void attributesOf(const ClipVertex &v, float *attributes) const;

private:
    bool depthTest(int x, int y, float z, uint8_t *&zAt, uint32_t &zNew) const;
    // depthTest, with the stencil test before it. `drawn` is false for a
    // pixel that fails either but still has to go through the alpha test,
    // which decides whether its stencil changes.
    bool stencilTest(int x, int y, float z, uint8_t *&zAt, uint32_t &zNew, bool &drawn) const;
    void shade(const Raster &r, int x, int y, float z, float eyeW, const float *attributes, uint8_t *zAt, uint32_t zNew,
               bool drawn) const;
    void finish(int x, int y, float z, float eyeW, const float *attributes, Color current, uint8_t *zAt, uint32_t zNew,
                bool drawn) const;
    // shade, by the pixel shader.
    void shadeByProgram(const Raster &r, int x, int y, float z, float eyeW, const float *attributes, uint8_t *zAt,
                        uint32_t zNew, bool drawn) const;
    // Whether a pixel goes on to be shaded: by its depth and stencil
    // tests, or, where the shader gives its depth, before them.
    bool passes(int x, int y, float z, uint8_t *&zAt, uint32_t &zNew, bool &drawn) const;
    // A stage's mip level for a triangle covering `area` twice over: texels per pixel.
    float lodOf(int stage, const ClipVertex &a, const ClipVertex &b, const ClipVertex &c, double area) const;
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
    /** IDirect3DDevice2's own methods (d3d5.cpp); nothing for those it shares with IDirect3DDevice7. */
    std::optional<uint32_t> invoke2(std::string_view method, Cpu &c) const;
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override;
    const ComInterface *query(const std::string &iid) override;

    /**
     * Draws vertices in the program's memory (FVF layout, `stride` apart);
     * `indices` are 16-bit, or none.
     */
    void draw(uint32_t primitive, uint32_t fvf, uint32_t vertices, uint32_t stride, uint32_t vertexCount,
              uint32_t indices, uint32_t indexCount);
    /** As draw, but the vertices (and the indices, if any) are the host's. */
    void drawVertices(uint32_t primitive, uint32_t fvf, const uint8_t *vertices, uint32_t stride, uint32_t vertexCount,
                      const std::vector<uint32_t> *indices);
    /**
     * IDirect3DDevice7::Clear: the target to `color` (0xAARRGGBB, flag 1)
     * the Z buffer to `z` (0 to 1, flag 2) and its stencil to `stencil`
     * (flag 4), within the viewport. What isn't there isn't cleared.
     * @param rects `count` D3DRECTs in the program's memory, clipped to the
     *        viewport; 0 for the whole viewport.
     */
    void clear(uint32_t count, uint32_t rects, uint32_t flags, uint32_t color, float z, uint32_t stencil = 0);
    /**
     * Work on the target's pixels done in turn with the draws, on their
     * threads: `rows(band, bands)` does the rows a thread draws (groups of
     * 8, dealt round: those with (y >> 3) % bands == band; all with one
     * band). With one draw thread, here and now.
     * @param area The pixels it comes to, roughly.
     */
    void queueRows(std::function<void(int band, int bands)> rows, double area);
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
     * Writes a vertex's coordinates, a set for each texture stage, as the
     * stages take them: divided by the fourth where they're projected.
     */
    void placeCoordinates(const std::array<ShaderValue, 8> &coordinates, ClipVertex &out) const;
    /** Direct3D 8's pixel shader for the draws that follow; none for the texture stages. */
    std::shared_ptr<const PixelProgram> _pixelProgram;

private:
    // A D3DTRANSFORMSTATETYPE as `transforms` has it: Direct3D 8's world
    // matrices are from 256 on.
    uint32_t transformIndex(uint32_t type) const { return version8 && type == 256 ? 1 : type; }
    // Points as Direct3D 8 draws them: squares of their size on the screen.
    void drawPoints(const std::vector<ClipVertex> &points, const std::vector<uint32_t> &order,
                    const std::vector<float> &sizes);
    // Each vertex's size as a point, by its own or the state, and scaled by its distance.
    std::vector<float> pointSizes(const VertexLayout &layout, const uint8_t *vertices, uint32_t stride,
                                  uint32_t count) const;
    // The scene kept for the target, made if need be; none if draws into it
    // are drawn here (DirectX::sceneCapture).
    DirectX::Scene *capturing();
    // With SceneCapture::kInstead: what the batch's triangles would draw
    // over filled with sceneKey, by each one's pixels' bounds.
    void cover();
    // The batch's triangles kept in the scene, with the states.
    void keep(DirectX::Scene &scene);
    void setRenderState(uint32_t state, uint32_t value);
    void transformAndLight(const VertexLayout &layout, const uint8_t *vertices, uint32_t stride, uint32_t count,
                           std::vector<ClipVertex> &out);
    void triangle(const ClipVertex &a, const ClipVertex &b, const ClipVertex &c);
    void line(const ClipVertex &a, const ClipVertex &b);
    void point(const ClipVertex &a);
    ClipVertex project(const ClipVertex &v) const;
    TriangleSetup setup() const;
    GpuRaster *gpu() const;                // with DirectX::DrawThreads::kGpu, if there's a GPU
    DirectX::DrawThreads drawMode() const; // DirectX::drawThreads, kGpu only if there's a GPU
    bool drawOnGpu(const Draw &d, const std::vector<std::array<ClipVertex, 3>> &triangles);
    void drawTriangles(uint32_t primitive, std::vector<ClipVertex> vertices, std::vector<uint32_t> order);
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
 * `stencil` as DirectX::offerStencil.
 */
void writeDeviceDesc(Cpu &c, uint32_t p, const std::string &iid, bool stencil);
/** Writes the D3DPRIMCAPS (56 bytes) every device offers for lines and triangles at `p`. */
void writePrimCaps(Cpu &c, uint32_t p);

} // namespace reluva::x86::dx

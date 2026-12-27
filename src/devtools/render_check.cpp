// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-render-check: draws a test frame through the 3D renderer (the
// SDL3 GPU backend: Vulkan, or Metal on macOS) and compares it with a
// reference image, for checking a backend on a machine nobody plays on
// (continuous integration).
//
// The frame is a grid of 80x80 cells, each trying one feature: textures and
// their filtering, vertex colours, blending, the alpha test, depth, culling,
// lighting, mipmaps, texture coordinate rows, the stencil and vertex
// deforms; a second frame tries the brightness pass, a third texture
// stages, render targets, full-screen passes and copies of the frame, a
// fourth textures given as they're stored: blocks, cubes, volumes,
// addressing, a DDS file's and a float target's; a fifth programs of an
// engine's own, tangent frames and stencil functions.
// Each has probes: small
// blocks whose average colour must be within a tolerance of the
// reference's. The whole frame must also match, in 4x4 blocks, but for a
// few (edges rasterize a little differently from one GPU to another).
//
//   reluva-render-check <reference folder> [--out <folder>] [--update]
//
// --out writes the frames drawn (and, if they differ, how) as TGA files;
// --update writes them into the reference folder instead of comparing.

#include "backends/platform/sdl3/sdl_system.h"
#include "devtools/probe_program.h"
#include "graphics/gfx3d.h"
#include "image/dds.h"
#include "image/dxt.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using image::Image;
using image::decode;
using image::encodeTga;

constexpr int kWidth = 320;
constexpr int kHeight = 320;
constexpr int kCell = 80;
constexpr Color kClear{16, 16, 16};

// Pixels to clip space: x right, y down, z (0 near, 1 far) as given.
gfx::Mat4 pixelProjection() {
    gfx::Mat4 m{};
    m[0] = 2.0f / kWidth;
    m[5] = -2.0f / kHeight;
    m[10] = 1;
    m[12] = -1;
    m[13] = 1;
    m[15] = 1;
    return m;
}

struct Rgba {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

// A probe: the average of the 6x6 block around (x, y), and how far each
// channel may stray from the reference's.
struct Probe {
    const char *what;
    int x;
    int y;
    int tolerance = 12;
    bool needsStencil = false;
};

class Scene {
public:
    explicit Scene(gfx::Renderer3D &r) : _r(r) {}
    ~Scene() {
        for (gfx::MeshId m : _meshes)
            _r.destroyMesh(m);
        for (gfx::TextureId t : _textures)
            _r.destroyTexture(t);
    }

    gfx::TextureId texture(int w, int h, const std::vector<Rgba> &pixels, gfx::TextureParams params) {
        gfx::TextureId id = 0;
        if (Error err = _r.createTexture(w, h, reinterpret_cast<const uint8_t *>(pixels.data()), params, id))
            std::fprintf(stderr, "createTexture: %s\n", err.message.c_str());
        _textures.push_back(id);
        return id;
    }

    // A rectangle in pixels at depth z, its corners' colours (top left,
    // top right, bottom right, bottom left), texture coordinates (u0, v0)
    // to (u1, v1); `flip` winds it the other way round.
    gfx::MeshId quad(float x0, float y0, float x1, float y1, float z, const std::array<Rgba, 4> &colors, float u0 = 0,
                     float v0 = 0, float u1 = 1, float v1 = 1, bool flip = false, gfx::Vec3 normal = {0, 0, 1}) {
        const float xs[4] = {x0, x1, x1, x0};
        const float ys[4] = {y0, y0, y1, y1};
        const float us[4] = {u0, u1, u1, u0};
        const float vs[4] = {v0, v0, v1, v1};
        std::vector<gfx::Vertex> v(4);
        for (int i = 0; i < 4; ++i) {
            v[size_t(i)] = {{xs[i], ys[i], z},
                            {us[i], vs[i]},
                            {us[i], vs[i]},
                            {normal[0], normal[1], normal[2]},
                            {colors[size_t(i)].r, colors[size_t(i)].g, colors[size_t(i)].b, colors[size_t(i)].a}};
        }
        std::vector<uint32_t> idx =
            flip ? std::vector<uint32_t>{0, 2, 1, 0, 3, 2} : std::vector<uint32_t>{0, 1, 2, 0, 2, 3};
        return mesh(v, idx);
    }
    gfx::MeshId quad(float x0, float y0, float x1, float y1, float z, Rgba color) {
        return quad(x0, y0, x1, y1, z, {color, color, color, color});
    }
    gfx::MeshId triangle(gfx::Vec3 a, gfx::Vec3 b, gfx::Vec3 c, Rgba color) {
        std::vector<gfx::Vertex> v(3);
        const gfx::Vec3 p[3] = {a, b, c};
        for (int i = 0; i < 3; ++i)
            v[size_t(i)] = {
                {p[i][0], p[i][1], p[i][2]}, {0, 0}, {0, 0}, {0, 0, 1}, {color.r, color.g, color.b, color.a}};
        return mesh(v, {0, 1, 2});
    }

    gfx::MeshId mesh(const std::vector<gfx::Vertex> &v, const std::vector<uint32_t> &idx) {
        gfx::MeshId id = 0;
        if (Error err = _r.createMesh(v, idx, id))
            std::fprintf(stderr, "createMesh: %s\n", err.message.c_str());
        _meshes.push_back(id);
        return id;
    }
    gfx::MeshId mesh(const std::vector<gfx::Vertex> &v, const std::vector<uint32_t> &idx,
                     const std::vector<gfx::Tangent> &tangents) {
        gfx::MeshId id = 0;
        if (Error err = _r.createMesh(v, idx, tangents, id))
            std::fprintf(stderr, "createMesh: %s\n", err.message.c_str());
        _meshes.push_back(id);
        return id;
    }

    // A draw of a whole mesh: vertex colours unless told otherwise, opaque,
    // no culling, depth tested and written.
    static gfx::DrawCall call(gfx::MeshId mesh, uint32_t indices = 6) {
        gfx::DrawCall c;
        c.mesh = mesh;
        c.indexCount = indices;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kVertex;
        c.state.cull = gfx::Cull::kNone;
        return c;
    }

    gfx::TextureId texture(const gfx::TextureDesc &d, const std::vector<std::vector<uint8_t>> &levels) {
        std::vector<const uint8_t *> p;
        for (const std::vector<uint8_t> &l : levels)
            p.push_back(l.data());
        gfx::TextureId id = 0;
        if (Error err = _r.createTexture(d, p, id))
            std::fprintf(stderr, "createTexture: %s\n", err.message.c_str());
        _textures.push_back(id);
        return id;
    }
    // A rectangle of one colour facing along `normal`, for a cube's coordinates.
    gfx::MeshId facing(float x0, float y0, float x1, float y1, const gfx::Vec3 &normal) {
        const Rgba white{255, 255, 255, 255};
        return quad(x0, y0, x1, y1, 0.5f, {white, white, white, white}, 0, 0, 1, 1, false, normal);
    }

    // A texture made elsewhere (a render target), freed with the scene.
    void keep(gfx::TextureId id) { _textures.push_back(id); }

private:
    gfx::Renderer3D &_r;
    std::vector<gfx::MeshId> _meshes;
    std::vector<gfx::TextureId> _textures;
};

constexpr Rgba kRed{255, 0, 0, 255};
constexpr Rgba kGreen{0, 255, 0, 255};
constexpr Rgba kBlue{0, 0, 255, 255};
constexpr Rgba kWhite{255, 255, 255, 255};
constexpr Rgba kGrey{64, 64, 64, 255};
constexpr Rgba kMagenta{255, 0, 255, 255};
constexpr Rgba kBlack{0, 0, 0, 255};

// The cell at column c, row r: its top left corner.
float cx(int c) {
    return float(c * kCell);
}
float cy(int r) {
    return float(r * kCell);
}

std::vector<Probe> probes() {
    auto at = [](int c, int r, int x, int y) { return std::pair{c * kCell + x, r * kCell + y}; };
    std::vector<Probe> out;
    auto add = [&](const char *what, std::pair<int, int> p, int tolerance = 12, bool stencil = false) {
        out.push_back({what, p.first, p.second, tolerance, stencil});
    };
    add("texture, nearest: top left (red)", at(0, 0, 20, 20));
    add("texture, nearest: top right (green)", at(0, 0, 60, 20));
    add("texture, nearest: bottom left (blue)", at(0, 0, 20, 60));
    add("texture, nearest: bottom right (white)", at(0, 0, 60, 60));
    add("vertex colours: centre", at(1, 0, 40, 40), 16);
    add("vertex colours: near top left", at(1, 0, 10, 10), 16);
    add("additive blend: added", at(2, 0, 20, 40));
    add("additive blend: alone", at(2, 0, 60, 40));
    add("alpha blend: half white over blue", at(3, 0, 40, 40));
    add("alpha test: kept (yellow)", at(0, 1, 20, 40));
    add("alpha test: discarded (magenta under)", at(0, 1, 60, 40));
    add("depth: nearer drawn first stays", at(1, 1, 20, 20));
    add("depth: farther where nothing nearer", at(1, 1, 60, 20));
    add("depth equal: pass over the nearer", at(1, 1, 20, 60));
    add("depth equal: not over the farther", at(1, 1, 60, 60));
    add("culling: left triangle (one winding)", at(2, 1, 12, 25));
    add("culling: right triangle (the other)", at(2, 1, 52, 25));
    add("lighting: facing the light", at(3, 1, 20, 40));
    add("lighting: facing away", at(3, 1, 60, 40));
    add("mipmaps: minified checker averages", at(0, 2, 40, 40), 24);
    add("texture rows: shifted half a texture", at(1, 2, 20, 20));
    add("stencil: drawn inside the mark", at(2, 2, 40, 40), 12, true);
    add("stencil: not outside it", at(2, 2, 8, 8), 12, true);
    add("deform move: moved right", at(3, 2, 50, 40));
    add("deform move: left behind", at(3, 2, 10, 40));
    add("specular: added to grey (192, 64, 64)", at(0, 3, 40, 40));
    add("vertex fog: a quarter red, the rest blue (64, 0, 191)", at(1, 3, 40, 40));
    add("alpha compare: 100 > 128 fails (magenta under)", at(2, 3, 20, 40));
    add("alpha compare: 200 > 128 kept (yellow)", at(2, 3, 60, 40));
    return out;
}

void drawFrame(gfx::Renderer3D &r, Scene &s) {
    using gfx::Blend;
    const gfx::Mat4 proj = pixelProjection();
    r.beginFrame(proj, {0, 0, -1}, kClear);

    // (0,0) A 2x2 texture, nearest and clamped: four solid quarters.
    {
        gfx::TextureParams p;
        p.nearest = true;
        p.clamp = true;
        p.mipmaps = false;
        const gfx::TextureId t = s.texture(2, 2, {kRed, kGreen, kBlue, kWhite}, p);
        gfx::DrawCall c = Scene::call(s.quad(cx(0), cy(0), cx(1), cy(1), 0.5f, kWhite));
        c.texture = t;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        r.draw(c);
    }
    // (1,0) Vertex colours, blended across.
    r.draw(Scene::call(s.quad(cx(1), cy(0), cx(2), cy(1), 0.5f, {kRed, kGreen, kBlue, kWhite})));
    // (2,0) Additive: orange added over the left half of a grey square.
    {
        r.draw(Scene::call(s.quad(cx(2), cy(0), cx(3), cy(1), 0.5f, kGrey)));
        gfx::DrawCall c = Scene::call(s.quad(cx(2), cy(0), cx(2) + 40, cy(1), 0.4f, Rgba{128, 64, 0, 255}));
        c.state.src = Blend::kOne;
        c.state.dst = Blend::kOne;
        c.state.depthWrite = false;
        r.draw(c);
    }
    // (3,0) Alpha blending: white at half alpha (the constant's) over blue.
    {
        r.draw(Scene::call(s.quad(cx(3), cy(0), cx(4), cy(1), 0.5f, kBlue)));
        gfx::DrawCall c = Scene::call(s.quad(cx(3), cy(0), cx(4), cy(1), 0.4f, kWhite));
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        c.color = {1, 1, 1, 0.5f};
        c.state.src = Blend::kSrcAlpha;
        c.state.dst = Blend::kOneMinusSrcAlpha;
        c.state.depthWrite = false;
        r.draw(c);
    }
    // (0,1) The alpha test: a texture opaque on the left, clear on the
    // right, over magenta; only alpha >= 128 is drawn.
    {
        r.draw(Scene::call(s.quad(cx(0), cy(1), cx(1), cy(2), 0.5f, kMagenta)));
        gfx::TextureParams p;
        p.nearest = true;
        p.clamp = true;
        p.mipmaps = false;
        const gfx::TextureId t = s.texture(2, 1, {Rgba{255, 255, 0, 255}, Rgba{0, 255, 255, 0}}, p);
        gfx::DrawCall c = Scene::call(s.quad(cx(0), cy(1), cx(1), cy(2), 0.4f, kWhite));
        c.texture = t;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        c.state.alphaTest = gfx::AlphaTest::kGe128;
        r.draw(c);
    }
    // (1,1) Depth: a nearer red left half drawn first, then a farther green
    // square; then blue added only where the depth equals the nearer's.
    {
        r.draw(Scene::call(s.quad(cx(1), cy(1), cx(1) + 40, cy(2), 0.2f, kRed)));
        r.draw(Scene::call(s.quad(cx(1), cy(1), cx(2), cy(2), 0.8f, kGreen)));
        gfx::DrawCall c = Scene::call(s.quad(cx(1), cy(1) + 40, cx(2), cy(2), 0.2f, kBlue));
        c.state.depthEqual = true;
        c.state.depthWrite = false;
        c.state.src = Blend::kOne;
        c.state.dst = Blend::kOne;
        r.draw(c);
    }
    // (2,1) Culling of back faces: the same triangles wound both ways.
    {
        const float x = cx(2);
        const float y = cy(1);
        gfx::DrawCall a =
            Scene::call(s.triangle({x + 4, y + 10, 0.5f}, {x + 36, y + 10, 0.5f}, {x + 4, y + 70, 0.5f}, kGreen), 3);
        gfx::DrawCall b =
            Scene::call(s.triangle({x + 44, y + 10, 0.5f}, {x + 44, y + 70, 0.5f}, {x + 76, y + 10, 0.5f}, kRed), 3);
        a.state.cull = b.state.cull = gfx::Cull::kBack;
        r.draw(a);
        r.draw(b);
    }
    // (3,1) Lighting: ambient 0.2 and 0.6 from the light, the left half
    // facing it, the right half away.
    {
        for (int half = 0; half < 2; ++half) {
            const gfx::Vec3 normal = half == 0 ? gfx::Vec3{0, 0, 1} : gfx::Vec3{0, 0, -1};
            gfx::DrawCall c =
                Scene::call(s.quad(cx(3) + 40.0f * float(half), cy(1), cx(3) + 40.0f * float(half + 1), cy(2), 0.5f,
                                   {kWhite, kWhite, kWhite, kWhite}, 0, 0, 1, 1, false, normal));
            c.rgbSource = gfx::ColorSource::kLighting;
            c.alphaSource = gfx::ColorSource::kConstant;
            c.ambientLight = {0.2f, 0.2f, 0.2f};
            c.directedLight = {0.6f, 0.6f, 0.6f};
            c.lightDirection = {0, 0, 1};
            r.draw(c);
        }
    }
    // (0,2) Mipmaps: a black and white checker of 8-pixel squares repeated
    // eight times over the cell, so the smaller levels average it grey.
    {
        std::vector<Rgba> checker(64 * 64);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                checker[size_t(y * 64 + x)] = ((x / 8) + (y / 8)) % 2 ? kWhite : kBlack;
        const gfx::TextureId t = s.texture(64, 64, checker, gfx::TextureParams{});
        gfx::DrawCall c =
            Scene::call(s.quad(cx(0), cy(2), cx(1), cy(3), 0.5f, {kWhite, kWhite, kWhite, kWhite}, 0, 0, 8, 8));
        c.texture = t;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        r.draw(c);
    }
    // (1,2) Texture coordinate rows: the four-colour texture shifted half
    // its width, so its right column (green over white) fills the left.
    {
        gfx::TextureParams p;
        p.nearest = true;
        p.clamp = true;
        p.mipmaps = false;
        const gfx::TextureId t = s.texture(2, 2, {kRed, kGreen, kBlue, kWhite}, p);
        gfx::DrawCall c = Scene::call(s.quad(cx(1), cy(2), cx(2), cy(3), 0.5f, kWhite));
        c.texture = t;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        c.postRow0 = {1, 0, 0.5f};
        r.draw(c);
    }
    // (2,2) The stencil: the middle marked (drawn red), then green drawn
    // over the whole cell only inside the mark.
    if (r.hasStencil()) {
        r.setStencilMode(gfx::Renderer3D::StencilMode::kMark);
        r.draw(Scene::call(s.quad(cx(2) + 20, cy(2) + 20, cx(2) + 60, cy(2) + 60, 0.5f, kRed)));
        r.setStencilMode(gfx::Renderer3D::StencilMode::kInside);
        gfx::DrawCall c = Scene::call(s.quad(cx(2), cy(2), cx(3), cy(3), 0.1f, kGreen));
        r.draw(c);
        r.setStencilMode(gfx::Renderer3D::StencilMode::kNone);
    }
    // (3,2) A vertex deform: a quad over the left 30 pixels moved 30 to the
    // right (by a constant wave).
    {
        gfx::DrawCall c = Scene::call(s.quad(cx(3), cy(2), cx(3) + 30, cy(3), 0.5f, kBlue));
        c.deforms[0].type = gfx::Deform::Type::kMove;
        c.deforms[0].vector = {30, 0, 0};
        c.deforms[0].wave = {gfx::WaveFunc::kSin, 1, 0, 0, 0};
        r.draw(c);
    }

    // (0,3) Direct3D's specular colour, from the normal: (0.5, 0, 0) added
    // to grey.
    {
        gfx::DrawCall c = Scene::call(
            s.quad(cx(0), cy(3), cx(1), cy(4), 0.5f, {kGrey, kGrey, kGrey, kGrey}, 0, 0, 1, 1, false, {0.5f, 0, 0}));
        c.specularFromNormal = true;
        r.draw(c);
    }
    // (1,3) Vertex fog: a quarter of the colour (uv2's u, 0.25 throughout)
    // stays, the rest the fog's blue.
    {
        gfx::DrawCall c =
            Scene::call(s.quad(cx(1), cy(3), cx(2), cy(4), 0.5f, {kRed, kRed, kRed, kRed}, 0.25f, 0, 0.25f, 1));
        c.vertexFog = true;
        c.tableFogColor = {0, 0, 1};
        r.draw(c);
    }
    // (2,3) An alpha test of a function and reference: alpha (as 0 to 255)
    // greater than 128 kept, over magenta: 100 on the left, 200 on the right.
    {
        r.draw(Scene::call(s.quad(cx(2), cy(3), cx(3), cy(4), 0.7f, kMagenta)));
        for (const auto &[x0, alpha] : {std::pair{cx(2), uint8_t(100)}, std::pair{cx(2) + 40, uint8_t(200)}}) {
            gfx::DrawCall c = Scene::call(s.quad(x0, cy(3), x0 + 40, cy(4), 0.5f, Rgba{255, 255, 0, alpha}));
            c.state.alphaTest = gfx::AlphaTest::kCompare;
            c.alphaFunc = gfx::Compare::kGreater;
            c.alphaRef = 128.0f / 255;
            r.draw(c);
        }
    }
}

// The brightness pass: a frame of mid grey shown at gamma 2.
void drawGammaFrame(gfx::Renderer3D &r, Scene &s) {
    r.beginFrame(pixelProjection(), {0, 0, -1}, kClear);
    r.setGamma(2);
    r.draw(Scene::call(s.quad(0, 0, kWidth, kHeight, 0.5f, Rgba{64, 128, 192, 255})));
}

// Texture stages, then render targets: a target drawn into and shown, one
// made from it by a full-screen pass, a copy of the frame, and a target's
// own depth.
void drawTargetsFrame(gfx::Renderer3D &r, Scene &s) {
    using gfx::StageOp;
    const gfx::Mat4 proj = pixelProjection();
    r.beginFrame(proj, {0, 0, -1}, kClear);
    gfx::TextureParams p;
    p.nearest = true;
    p.clamp = true;
    p.mipmaps = false;
    const gfx::TextureId quarters = s.texture(2, 2, {kRed, kGreen, kBlue, kWhite}, p);
    const gfx::TextureId grey = s.texture(1, 1, {Rgba{128, 128, 128, 255}}, p);
    const gfx::TextureId blue = s.texture(1, 1, {kBlue}, p);
    const gfx::TextureId quarterGreen = s.texture(1, 1, {Rgba{0, 255, 0, 64}}, p);
    gfx::TextureParams linear = p;
    linear.nearest = false;
    const gfx::TextureId ramp = s.texture(2, 1, {kBlack, kWhite}, linear);
    auto textured = [&](gfx::MeshId mesh, gfx::TextureId t) {
        gfx::DrawCall c = Scene::call(mesh);
        c.texture = t;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        return c;
    };
    // (0,0) The four colours times a grey stage: each halved.
    {
        gfx::DrawCall c = textured(s.quad(cx(0), cy(0), cx(1), cy(1), 0.5f, kWhite), quarters);
        c.stages[0] = {grey, StageOp::kModulate, StageOp::kCurrent};
        r.draw(c);
    }
    // (1,0) Red vertices, blue added by a stage: magenta.
    {
        gfx::DrawCall c = Scene::call(s.quad(cx(1), cy(0), cx(2), cy(1), 0.5f, kRed));
        c.stages[0] = {blue, StageOp::kAdd, StageOp::kCurrent};
        r.draw(c);
    }
    // (2,0) A light ramp by the second coordinates (0.25 to 0.75 across;
    // the first run the other way), doubled over mid grey: black on the
    // left to white on the right.
    {
        const float xs[4] = {cx(2), cx(3), cx(3), cx(2)};
        const float ys[4] = {cy(0), cy(0), cy(1), cy(1)};
        const float us[4] = {0.25f, 0.75f, 0.75f, 0.25f};
        std::vector<gfx::Vertex> v(4);
        for (size_t i = 0; i < 4; ++i)
            v[i] = {{xs[i], ys[i], 0.5f}, {1 - us[i], 0.5f}, {us[i], 0.5f}, {0, 0, 1}, {64, 64, 64, 255}};
        gfx::DrawCall c = Scene::call(s.mesh(v, {0, 1, 2, 0, 2, 3}));
        c.color = {2, 2, 2, 1};
        c.stages[0] = {ramp, StageOp::kModulate2x, StageOp::kCurrent, gfx::StageCoord::kUv2};
        r.draw(c);
    }
    // (3,0) Red, green mixed in by its alpha of a quarter.
    {
        gfx::DrawCall c = Scene::call(s.quad(cx(3), cy(0), cx(4), cy(1), 0.5f, kRed));
        c.stages[0] = {quarterGreen, StageOp::kBlendTextureAlpha, StageOp::kCurrent};
        r.draw(c);
    }
    if (!r.hasRenderTargets())
        return;
    gfx::RenderTargetParams tp;
    tp.nearest = true;
    gfx::TextureId scene = 0;
    gfx::TextureId half = 0;
    gfx::TextureId copy = 0;
    gfx::RenderTargetParams flat = tp;
    flat.depth = false;
    if (r.createRenderTarget(40, 40, tp, scene) || r.createRenderTarget(20, 20, flat, half) ||
        r.createRenderTarget(kWidth, kHeight, tp, copy))
        return;
    s.keep(scene);
    s.keep(half);
    s.keep(copy);
    // (1,1) first, so the copy (2,1) has it: cyan, copied, white over it,
    // then the copy's lower half drawn back.
    r.draw(Scene::call(s.quad(cx(2), cy(1), cx(3), cy(2), 0.5f, Rgba{0, 255, 255, 255})));
    r.copyTarget(copy);
    {
        gfx::DrawCall c = Scene::call(s.quad(cx(2), cy(1), cx(3), cy(2), 0.1f, kWhite));
        c.state.depthTest = false;
        r.draw(c);
        const float u0 = cx(2) / kWidth;
        const float u1 = cx(3) / kWidth;
        const float v0 = (cy(1) + 40) / kHeight;
        const float v1 = cy(2) / kHeight;
        gfx::DrawCall back = textured(
            s.quad(cx(2), cy(1) + 40, cx(3), cy(2), 0.1f, {kWhite, kWhite, kWhite, kWhite}, u0, v0, u1, v1), copy);
        back.state.depthTest = false;
        r.draw(back);
    }
    r.draw(Scene::call(s.quad(cx(3), cy(1), cx(4), cy(2), 0.2f, kMagenta)));
    // The target: blue, a near red left half, a far green top half over
    // all of it (behind the red), its own depth testing them.
    const Color clearBlue{0, 0, 255};
    r.setRenderTarget(scene, &clearBlue);
    gfx::Mat4 targetProj = gfx::identity();
    targetProj[0] = 2.0f / 40;
    targetProj[5] = -2.0f / 40;
    targetProj[12] = -1;
    targetProj[13] = 1;
    r.setView(targetProj, {0, 0, -1});
    r.draw(Scene::call(s.quad(0, 0, 20, 40, 0.2f, kRed)));
    r.draw(Scene::call(s.quad(0, 0, 40, 20, 0.8f, kGreen)));
    // A full-screen pass: the target halved into one of half its size.
    const Color clearBlack{0, 0, 0};
    r.setRenderTarget(half, &clearBlack);
    r.setView(gfx::identity(), {0, 0, -1});
    std::vector<gfx::Vertex> fv;
    std::vector<uint32_t> fi;
    gfx::fullScreenQuad(fv, fi);
    gfx::DrawCall pass = textured(s.mesh(fv, fi), scene);
    pass.color = {0.5f, 0.5f, 0.5f, 1};
    pass.state.depthTest = pass.state.depthWrite = false;
    r.draw(pass);
    r.setRenderTarget(0);
    r.setView(proj, {0, 0, -1});
    // (0,1) The target; (1,1) the halved one.
    r.draw(textured(s.quad(cx(0), cy(1), cx(1), cy(2), 0.5f, kWhite), scene));
    r.draw(textured(s.quad(cx(1), cy(1), cx(2), cy(2), 0.5f, kWhite), half));
    // (3,1) The frame's own depth, kept through the targets: magenta drawn
    // before them, nearer than the yellow drawn now.
    r.draw(Scene::call(s.quad(cx(3), cy(1), cx(4), cy(2), 0.8f, Rgba{255, 255, 0, 255})));
}

std::vector<Probe> targetsProbes() {
    auto at = [](int c, int r, int x, int y) { return std::pair{c * kCell + x, r * kCell + y}; };
    std::vector<Probe> out;
    auto add = [&](const char *what, std::pair<int, int> p) { out.push_back({what, p.first, p.second}); };
    add("stage modulate: red halved", at(0, 0, 20, 20));
    add("stage modulate: white halved", at(0, 0, 60, 60));
    add("stage add: red and blue", at(1, 0, 40, 40));
    add("stage 2x by uv2: dark on the left", at(2, 0, 8, 40));
    add("stage 2x by uv2: light on the right", at(2, 0, 72, 40));
    add("stage blend by alpha: a quarter green", at(3, 0, 40, 40));
    add("target: near red kept", at(0, 1, 20, 60));
    add("target: far green beside it", at(0, 1, 60, 20));
    add("target: cleared blue", at(0, 1, 60, 60));
    add("full-screen pass: red halved", at(1, 1, 20, 60));
    add("full-screen pass: green halved", at(1, 1, 60, 20));
    add("copy: white over it", at(2, 1, 40, 20));
    add("copy: drawn back", at(2, 1, 40, 60));
    add("the frame's depth kept: magenta nearer", at(3, 1, 40, 40));
    return out;
}

// A block of DXT1 (BC1): two 565 colours, then each texel's code by rows.
std::vector<uint8_t> bc1Block(uint16_t c0, uint16_t c1, const std::array<uint8_t, 16> &codes) {
    std::vector<uint8_t> b = {uint8_t(c0), uint8_t(c0 >> 8), uint8_t(c1), uint8_t(c1 >> 8), 0, 0, 0, 0};
    for (size_t i = 0; i < 16; ++i)
        b[4 + i / 4] |= uint8_t(codes[i] << (2 * (i % 4)));
    return b;
}

// Textures given as they're stored (Renderer3D::createTexture of a
// TextureDesc): blocks with DXT1's one-bit alpha and DXT5's, a cube by
// the normal and by the reflection, a volume's slices, mirrored
// addressing, a DDS file written here and read, and a float target.
void drawTexturesFrame(gfx::Renderer3D &r, Scene &s) {
    using gfx::StageOp;
    const gfx::Mat4 proj = pixelProjection();
    r.beginFrame(proj, {0, 0, -1}, kClear);
    gfx::TextureDesc d;
    d.sampling.nearest = true;
    d.u = d.v = d.w = gfx::Address::kClamp;
    auto textured = [&](gfx::MeshId mesh, gfx::TextureId t) {
        gfx::DrawCall c = Scene::call(mesh);
        c.texture = t;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        return c;
    };
    auto staged = [&](gfx::MeshId mesh, gfx::TextureId t, gfx::StageCoord coord, float w = 0) {
        gfx::DrawCall c = Scene::call(mesh);
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        c.stages[0] = {t, StageOp::kTexture, StageOp::kTexture, coord, w};
        return c;
    };
    // (0,0) DXT1 of three colours: blue on the left, transparent on the
    // right, alpha tested over magenta.
    {
        d.format = gfx::TextureFormat::kBc1;
        d.width = d.height = 4;
        const gfx::TextureId t =
            s.texture(d, {bc1Block(0x001f, 0xffe0, {0, 0, 3, 3, 0, 0, 3, 3, 0, 0, 3, 3, 0, 0, 3, 3})});
        r.draw(Scene::call(s.quad(cx(0), cy(0), cx(1), cy(1), 0.6f, kMagenta)));
        gfx::DrawCall c = textured(s.quad(cx(0), cy(0), cx(1), cy(1), 0.5f, kWhite), t);
        c.state.alphaTest = gfx::AlphaTest::kGt0;
        r.draw(c);
    }
    // (1,0) DXT5: red, opaque above and clear below, blended over white.
    {
        d.format = gfx::TextureFormat::kBc3;
        std::vector<uint8_t> block = {255, 0};
        const uint64_t codes = 0x249249000000ull; // the top two rows code 0 (255), the bottom two 1 (0)
        for (int i = 0; i < 6; ++i)
            block.push_back(uint8_t(codes >> (8 * i)));
        const std::vector<uint8_t> colors = bc1Block(0xf800, 0, {});
        block.insert(block.end(), colors.begin(), colors.end());
        const gfx::TextureId t = s.texture(d, {block});
        r.draw(Scene::call(s.quad(cx(1), cy(0), cx(2), cy(1), 0.6f, kWhite)));
        gfx::DrawCall c = textured(s.quad(cx(1), cy(0), cx(2), cy(1), 0.5f, kWhite), t);
        c.state.src = gfx::Blend::kSrcAlpha;
        c.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        r.draw(c);
    }
    // A cube of one colour a face: +X red, -X green, +Y blue, -Y yellow,
    // +Z magenta, -Z cyan.
    gfx::TextureDesc cube = d;
    cube.type = gfx::TextureType::kCube;
    cube.format = gfx::TextureFormat::kRgba8;
    cube.width = cube.height = 1;
    const Rgba faces[6] = {kRed, kGreen, kBlue, Rgba{255, 255, 0, 255}, kMagenta, Rgba{0, 255, 255, 255}};
    std::vector<std::vector<uint8_t>> faceTexels;
    for (const Rgba &c : faces)
        faceTexels.push_back({c.r, c.g, c.b, c.a});
    const gfx::TextureId cubeTex = s.texture(cube, faceTexels);
    // (2,0) The cube by the normal: +X, +Y, -Z and -X, a quarter each.
    {
        const gfx::Vec3 normals[4] = {{1, 0, 0}, {0, 1, 0}, {0, 0, -1}, {-1, 0, 0}};
        for (int i = 0; i < 4; ++i) {
            const float x = cx(2) + float(i % 2 * 40);
            const float y = cy(0) + float(i / 2 * 40);
            r.draw(staged(s.facing(x, y, x + 40, y + 40, normals[i]), cubeTex, gfx::StageCoord::kNormal));
        }
    }
    // (3,0) A volume of four slices (red, green, blue, white), a strip each by w.
    {
        gfx::TextureDesc volume = d;
        volume.type = gfx::TextureType::kVolume;
        volume.format = gfx::TextureFormat::kRgba8;
        volume.width = volume.height = 1;
        volume.depth = 4;
        const gfx::TextureId t =
            s.texture(volume, {{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255}});
        for (int k = 0; k < 4; ++k)
            r.draw(staged(s.quad(cx(3) + float(k * 20), cy(0), cx(3) + float(k * 20 + 20), cy(1), 0.5f, kWhite), t,
                          gfx::StageCoord::kUv, (float(k) + 0.5f) / 4));
    }
    // (0,1) Red and green, mirrored across u from 0 to 2: red, green,
    // green, red.
    {
        gfx::TextureDesc mirror = d;
        mirror.format = gfx::TextureFormat::kRgba8;
        mirror.width = 2;
        mirror.height = 1;
        mirror.u = gfx::Address::kMirror;
        const gfx::TextureId t = s.texture(mirror, {{255, 0, 0, 255, 0, 255, 0, 255}});
        r.draw(textured(s.quad(cx(0), cy(1), cx(1), cy(2), 0.5f, {kWhite, kWhite, kWhite, kWhite}, 0, 0, 2, 1), t));
    }
    // (1,1) A DDS file of DXT5 written here, read as a texture: its 8 x 8
    // top level in four colours, nearest, and its 4 x 4 level unseen.
    {
        image::dds::Texture t;
        t.width = t.height = 8;
        t.levels = 2;
        t.format.flags = image::dds::PixelFormat::kFourCC;
        t.format.fourCC = image::kDxt5;
        std::vector<uint8_t> blocks;
        for (const uint16_t c : {0xf800, 0x07e0, 0x001f, 0xffff, 0x0000}) {
            blocks.insert(blocks.end(), {255, 255, 0, 0, 0, 0, 0, 0});
            const std::vector<uint8_t> b = bc1Block(c, 0, {});
            blocks.insert(blocks.end(), b.begin(), b.end());
        }
        const std::vector<uint8_t> file = image::dds::write(t, blocks);
        image::dds::Texture read;
        image::dds::TextureData data;
        if (image::dds::read(file, read) || image::dds::toTexture(file, read, data)) {
            std::fprintf(stderr, "the DDS file couldn't be read\n");
        } else {
            data.desc.sampling.nearest = true;
            data.desc.sampling.mipNearest = true;
            r.draw(textured(s.quad(cx(1), cy(1), cx(2), cy(2), 0.5f, kWhite), s.texture(data.desc, data.levels)));
        }
    }
    // (3,1) The cube by the reflection, the camera far off along -Z: a
    // normal leaning to +X (red) reflects its ray there, though the
    // normal itself is nearer -Z (cyan, the left half).
    {
        r.setView(proj, {cx(3) + 40, cy(1) + 40, -100000});
        const gfx::Vec3 leaning{0.6f, 0, -0.8f};
        r.draw(staged(s.facing(cx(3), cy(1), cx(3) + 40, cy(2), leaning), cubeTex, gfx::StageCoord::kNormal));
        r.draw(staged(s.facing(cx(3) + 40, cy(1), cx(4), cy(2), leaning), cubeTex, gfx::StageCoord::kReflection));
        r.setView(proj, {0, 0, -1});
    }
    // (2,1) A float target keeps -1, drawn back times -0.5: grey 128 in red.
    if (!r.hasRenderTargets())
        return;
    gfx::RenderTargetParams fp;
    fp.depth = false;
    fp.nearest = true;
    fp.format = gfx::TextureFormat::kR32Float;
    gfx::TextureId target = 0;
    if (r.createRenderTarget(8, 8, fp, target))
        return;
    s.keep(target);
    const Color black{0, 0, 0};
    r.setRenderTarget(target, &black);
    r.setView(gfx::identity(), {0, 0, -1});
    std::vector<gfx::Vertex> fv;
    std::vector<uint32_t> fi;
    gfx::fullScreenQuad(fv, fi);
    gfx::DrawCall fill = textured(s.mesh(fv, fi), 0);
    fill.color = {-1, 0, 0, 1};
    fill.state.depthTest = fill.state.depthWrite = false;
    r.draw(fill);
    r.setRenderTarget(0);
    r.setView(proj, {0, 0, -1});
    gfx::DrawCall back = textured(s.quad(cx(2), cy(1), cx(3), cy(2), 0.5f, kWhite), target);
    back.color = {-0.5f, 1, 1, 1};
    r.draw(back);
}

std::vector<Probe> texturesProbes() {
    auto at = [](int c, int r, int x, int y) { return std::pair{c * kCell + x, r * kCell + y}; };
    std::vector<Probe> out;
    auto add = [&](const char *what, std::pair<int, int> p) { out.push_back({what, p.first, p.second}); };
    add("DXT1: blue kept", at(0, 0, 20, 40));
    add("DXT1: one-bit alpha (magenta under)", at(0, 0, 60, 40));
    add("DXT5: opaque red", at(1, 0, 40, 20));
    add("DXT5: clear (white under)", at(1, 0, 40, 60));
    add("cube by the normal: +X red", at(2, 0, 20, 20));
    add("cube by the normal: +Y blue", at(2, 0, 60, 20));
    add("cube by the normal: -Z cyan", at(2, 0, 20, 60));
    add("cube by the normal: -X green", at(2, 0, 60, 60));
    add("volume: slice 0 red", at(3, 0, 10, 40));
    add("volume: slice 1 green", at(3, 0, 30, 40));
    add("volume: slice 2 blue", at(3, 0, 50, 40));
    add("volume: slice 3 white", at(3, 0, 70, 40));
    add("mirror: red", at(0, 1, 10, 40));
    add("mirror: green", at(0, 1, 30, 40));
    add("mirror: green again", at(0, 1, 50, 40));
    add("mirror: red again", at(0, 1, 70, 40));
    add("DDS file: red top left", at(1, 1, 20, 20));
    add("DDS file: green top right", at(1, 1, 60, 20));
    add("DDS file: blue bottom left", at(1, 1, 20, 60));
    add("DDS file: white bottom right", at(1, 1, 60, 60));
    add("float target: -1 kept (red 128)", at(2, 1, 40, 40));
    add("cube by the normal: -Z cyan", at(3, 1, 20, 40));
    add("cube by the reflection: +X red", at(3, 1, 60, 40));
    return out;
}

// A probe program's draw: its uniforms kept with the call, which points
// at them.
struct ProbeDraw {
    probe::VertexUniforms vertex;
    probe::FragmentUniforms fragment;
    gfx::DrawCall call;
    ProbeDraw(gfx::ProgramId program, gfx::MeshId mesh, probe::Pick pick) {
        call = Scene::call(mesh);
        call.program = program;
        fragment.pick[0] = float(int(pick));
        call.vertexUniforms = gfx::uniformBytes(vertex);
        call.fragmentUniforms = gfx::uniformBytes(fragment);
    }
    ProbeDraw(const ProbeDraw &) = delete;
    ProbeDraw &operator=(const ProbeDraw &) = delete;
};

// Engines' programs (devtools/probe_program.h): one against the built-in
// drawing, uniforms in both stages, a sampler of each type, the tangent
// frames as colours, blending, Legacy's stencil passes by the calls' own
// stencil functions, and render targets drawn by a program. A renderer
// without programs draws none of them.
void drawProgramsFrame(gfx::Renderer3D &r, Scene &s) {
    r.beginFrame(pixelProjection(), {0, 0, -1}, kClear);
    gfx::ProgramId program = 0;
    gfx::ProgramId flat = 0;
    if (!r.hasPrograms() || r.createProgram(probe::desc(true), program) || r.createProgram(probe::desc(false), flat))
        return;
    gfx::TextureParams p;
    p.nearest = true;
    p.clamp = true;
    p.mipmaps = false;
    const gfx::TextureId quarters = s.texture(2, 2, {kRed, kGreen, kBlue, kWhite}, p);
    gfx::TextureDesc d;
    d.type = gfx::TextureType::kCube;
    d.width = d.height = 1;
    d.sampling.nearest = true;
    const std::vector<std::vector<uint8_t>> faces = {{255, 0, 0, 255},   {0, 255, 0, 255},   {0, 0, 255, 255},
                                                     {255, 255, 0, 255}, {255, 0, 255, 255}, {0, 255, 255, 255}};
    const gfx::TextureId cube = s.texture(d, faces);
    d.type = gfx::TextureType::kVolume;
    d.depth = 4;
    const gfx::TextureId volume = s.texture(d, {{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255}});
    const std::array<Rgba, 4> corners{kWhite, Rgba{255, 255, 0, 255}, kMagenta, Rgba{0, 255, 255, 255}};
    auto cell = [&](int c, int row, float z = 0.5f) {
        return s.quad(cx(c), cy(row), cx(c + 1), cy(row + 1), z, corners);
    };
    auto staged = [&](ProbeDraw &pd) {
        pd.call.stages[0].texture = cube;
        pd.call.stages[1].texture = volume;
        pd.call.stages[2].texture = quarters;
    };
    // (0,0) The built-in drawing's texture x colour, (1,0) the program's.
    gfx::DrawCall builtIn = Scene::call(cell(0, 0));
    builtIn.texture = quarters;
    r.draw(builtIn);
    ProbeDraw same(flat, cell(1, 0), probe::Pick::kFirst);
    same.call.texture = quarters;
    r.draw(same.call);
    // (2,0) The vertex colours tinted (vertex) and scaled (fragment).
    ProbeDraw uniforms(flat, cell(2, 0), probe::Pick::kColor);
    uniforms.vertex.tint[1] = 0.5f;
    uniforms.fragment.scale[2] = 0.25f;
    r.draw(uniforms.call);
    // (3,0) The fourth sampler's 2D texture.
    ProbeDraw fourth(flat, cell(3, 0), probe::Pick::kFourth);
    staged(fourth);
    r.draw(fourth.call);
    // (0,1) The cube's -Z, (1,1) the volume's third slice.
    ProbeDraw minusZ(flat, cell(0, 1), probe::Pick::kCube);
    staged(minusZ);
    minusZ.fragment.at[2] = -1;
    r.draw(minusZ.call);
    ProbeDraw slice(flat, cell(1, 1), probe::Pick::kVolume);
    staged(slice);
    slice.fragment.at[3] = 0.625f;
    r.draw(slice.call);
    // (2,1) A mesh's tangents, worked out from its texture coordinates (u
    // along x), and (3,1) its binormals (v down), as colours.
    for (int c = 2; c < 4; ++c) {
        const float xs[4] = {cx(c), cx(c + 1), cx(c + 1), cx(c)};
        const float ys[4] = {cy(1), cy(1), cy(2), cy(2)};
        std::vector<gfx::Vertex> v(4);
        for (size_t i = 0; i < 4; ++i)
            v[i] = {{xs[i], ys[i], 0.5f},
                    {i == 1 || i == 2 ? 1.0f : 0.0f, i >= 2 ? 1.0f : 0.0f},
                    {0, 0},
                    {0, 0, -1},
                    {255, 255, 255, 255}};
        const std::vector<uint32_t> idx{0, 1, 2, 0, 2, 3};
        ProbeDraw frame(program, s.mesh(v, idx, gfx::computeTangents(v, idx)), probe::Pick::kColor);
        frame.vertex.shown[0] = float(c - 1);
        r.draw(frame.call);
    }
    // (0,2) Half of a program's colour blended by its alpha over red.
    r.draw(Scene::call(s.quad(cx(0), cy(2), cx(1), cy(3), 0.6f, kRed)));
    ProbeDraw half(flat, cell(0, 2), probe::Pick::kColor);
    half.vertex.tint[3] = 0.5f;
    half.call.state.src = gfx::Blend::kSrcAlpha;
    half.call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
    r.draw(half.call);
    // (1,2) to (3,2) Legacy's stencil passes: 1 written by Replace in
    // the first, by Incr where 0 in the first two (the first kept), then
    // grey where Equal 1 over the top of all three and green where 1 <=
    // the stencil (LessEqual 1) over the bottom of the last two.
    if (r.hasStencil()) {
        auto func = [](gfx::Compare c, uint8_t ref, gfx::StencilOp pass) {
            gfx::StencilFunc f;
            f.enabled = true;
            f.compare = c;
            f.ref = ref;
            f.pass = pass;
            return f;
        };
        gfx::DrawCall write = Scene::call(cell(1, 2));
        write.stencil = func(gfx::Compare::kAlways, 1, gfx::StencilOp::kReplace);
        write.rgbSource = gfx::ColorSource::kConstant;
        write.color = {0, 0, 1, 1};
        r.draw(write);
        gfx::DrawCall incr = Scene::call(s.quad(cx(1), cy(2), cx(3), cy(3), 0.5f, kRed));
        incr.stencil = func(gfx::Compare::kEqual, 0, gfx::StencilOp::kIncrementClamp);
        incr.state.depthTest = false;
        r.draw(incr);
        ProbeDraw equal(flat, s.quad(cx(1), cy(2), cx(4), cy(2) + 40, 0.5f, kGrey), probe::Pick::kColor);
        equal.call.stencil = func(gfx::Compare::kEqual, 1, gfx::StencilOp::kKeep);
        equal.call.state.depthTest = false;
        r.draw(equal.call);
        gfx::DrawCall lessEqual = Scene::call(s.quad(cx(2), cy(2) + 40, cx(4), cy(3), 0.5f, kGreen));
        lessEqual.stencil = func(gfx::Compare::kLessEqual, 1, gfx::StencilOp::kKeep);
        lessEqual.state.depthTest = false;
        r.draw(lessEqual);
    }
    // (0,3) A target the program draws into, sampled by the built-in
    // drawing; (1,3) a float one, its 2 kept, sampled by the program
    // halving it; (2,3) the program behind a nearer built-in blue.
    gfx::TextureId bytes = 0;
    gfx::TextureId floats = 0;
    gfx::RenderTargetParams tp;
    tp.nearest = true;
    if (!r.createRenderTarget(40, 40, tp, bytes)) {
        s.keep(bytes);
        tp.format = gfx::TextureFormat::kRgba16Float;
        if (!r.createRenderTarget(40, 40, tp, floats))
            s.keep(floats);
    }
    std::vector<gfx::Vertex> fv;
    std::vector<uint32_t> fi;
    gfx::fullScreenQuad(fv, fi);
    const gfx::MeshId full = s.mesh(fv, fi);
    if (bytes && floats) {
        const Color black{0, 0, 0};
        r.setRenderTarget(bytes, &black);
        r.setView(gfx::identity(), {0, 0, -1});
        ProbeDraw into(flat, full, probe::Pick::kFirst);
        into.call.texture = quarters;
        into.call.state.depthTest = false;
        r.draw(into.call);
        r.setRenderTarget(floats, &black);
        ProbeDraw bright(flat, full, probe::Pick::kColor);
        std::fill(std::begin(bright.fragment.scale), std::end(bright.fragment.scale), 2.0f);
        bright.vertex.tint[0] = 0.25f;
        bright.call.state.depthTest = false;
        r.draw(bright.call);
        r.setRenderTarget(0);
        r.setView(pixelProjection(), {0, 0, -1});
        gfx::DrawCall shown = Scene::call(s.quad(cx(0), cy(3), cx(1), cy(4), 0.5f, kWhite));
        shown.texture = bytes;
        r.draw(shown);
        ProbeDraw halved(flat, s.quad(cx(1), cy(3), cx(2), cy(4), 0.5f, kWhite), probe::Pick::kFirst);
        halved.call.texture = floats;
        std::fill(std::begin(halved.fragment.scale), std::end(halved.fragment.scale), 0.5f);
        r.draw(halved.call);
    }
    r.draw(Scene::call(s.quad(cx(2) + 20, cy(3) + 20, cx(3) - 20, cy(4) - 20, 0.2f, kBlue)));
    ProbeDraw behind(flat, cell(2, 3, 0.7f), probe::Pick::kColor);
    r.draw(behind.call);
    r.destroyProgram(program);
    r.destroyProgram(flat);
}

std::vector<Probe> programsProbes() {
    auto at = [](int c, int r, int x, int y) { return std::pair{c * kCell + x, r * kCell + y}; };
    std::vector<Probe> out;
    auto add = [&](const char *what, std::pair<int, int> p, bool stencil = false) {
        out.push_back({what, p.first, p.second, 12, stencil});
    };
    add("built-in: red texel x white", at(0, 0, 10, 10));
    add("built-in: white texel x magenta", at(0, 0, 70, 70));
    add("program: red texel x white", at(1, 0, 10, 10));
    add("program: white texel x magenta", at(1, 0, 70, 70));
    add("uniforms: white tinted and scaled", at(2, 0, 10, 10));
    add("uniforms: cyan tinted and scaled", at(2, 0, 10, 70));
    add("fourth sampler: green texel", at(3, 0, 70, 10));
    add("cube: -Z cyan", at(0, 1, 40, 40));
    add("volume: third slice blue", at(1, 1, 40, 40));
    add("tangents: +X", at(2, 1, 40, 40));
    add("binormals: +Y", at(3, 1, 40, 40));
    add("blended by alpha over red", at(0, 2, 10, 10));
    add("stencil: Replace's 1, Equal 1", at(1, 2, 40, 20), true);
    add("stencil: Replace's blue below", at(1, 2, 40, 60), true);
    add("stencil: Incr's 1, Equal 1", at(2, 2, 40, 20), true);
    add("stencil: Incr's 1, LessEqual 1", at(2, 2, 40, 60), true);
    add("stencil: 0, not Equal 1", at(3, 2, 40, 20), true);
    add("stencil: 0, not LessEqual 1", at(3, 2, 40, 60), true);
    add("program into a target: blue texel", at(0, 3, 10, 70));
    add("program into a float target, halved", at(1, 3, 40, 40));
    add("program behind a nearer blue", at(2, 3, 40, 40));
    add("program beside it", at(2, 3, 10, 10));
    return out;
}

std::vector<Probe> gammaProbes() {
    return {{"gamma 2: colours raised to 1/2", kWidth / 2, kHeight / 2, 12, false}};
}

bool capture(SdlSystem &system, gfx::Renderer3D &r, Scene &s, void (*draw)(gfx::Renderer3D &, Scene &), Image &out) {
    r.captureNextFrame();
    draw(r, s);
    r.endFrame(nullptr);
    std::vector<uint8_t> rgba;
    if (!r.takeCapture(rgba) || rgba.size() != size_t(kWidth) * kHeight * 4)
        return false;
    out.w = kWidth;
    out.h = kHeight;
    out.rgba = std::move(rgba);
    for (size_t i = 3; i < out.rgba.size(); i += 4)
        out.rgba[i] = 255;
    r.setGamma(1);
    Event ev;
    while (system.pollEvent(ev)) {}
    return true;
}

std::array<int, 3> average(const Image &img, int x, int y) {
    std::array<int, 3> sum{};
    int n = 0;
    for (int dy = -3; dy < 3; ++dy)
        for (int dx = -3; dx < 3; ++dx) {
            const int px = std::clamp(x + dx, 0, img.w - 1);
            const int py = std::clamp(y + dy, 0, img.h - 1);
            const uint8_t *p = img.pixel(px, py);
            for (int c = 0; c < 3; ++c)
                sum[size_t(c)] += p[c];
            ++n;
        }
    for (int &v : sum)
        v /= n;
    return sum;
}

bool writeFile(const std::filesystem::path &path, const std::vector<uint8_t> &data) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    return bool(out);
}

bool readImage(const std::filesystem::path &path, Image &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return !decode(data, out) && out.w == kWidth && out.h == kHeight;
}

// The frame against its reference: each probe, then the whole frame. True
// if it passes.
bool compare(const char *name, const Image &got, const Image &want, const std::vector<Probe> &list, bool stencil,
             const std::filesystem::path &outDir) {
    bool ok = true;
    for (const Probe &p : list) {
        if (p.needsStencil && !stencil) {
            std::printf("  skip  %-48s (no stencil buffer)\n", p.what);
            continue;
        }
        const auto g = average(got, p.x, p.y);
        const auto w = average(want, p.x, p.y);
        int worst = 0;
        for (int c = 0; c < 3; ++c)
            worst = std::max(worst, std::abs(g[size_t(c)] - w[size_t(c)]));
        const bool pass = worst <= p.tolerance;
        ok = ok && pass;
        std::printf("  %s  %-48s got %3d %3d %3d, want %3d %3d %3d\n", pass ? "ok  " : "FAIL", p.what, g[0], g[1], g[2],
                    w[0], w[1], w[2]);
    }
    // The whole frame, in 4x4 blocks (their averages, so fine detail a
    // GPU filters its own way, as the minified checker, doesn't count):
    // blocks off by more than 48 in a channel, at most 2% of them (edges
    // differ a little between GPUs). The diff image shows each pixel's.
    Image diff;
    diff.w = kWidth;
    diff.h = kHeight;
    diff.rgba.assign(got.rgba.size(), 0);
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x) {
            const uint8_t *g = got.pixel(x, y);
            const uint8_t *w = want.pixel(x, y);
            int worst = 0;
            for (int c = 0; c < 3; ++c)
                worst = std::max(worst, std::abs(int(g[c]) - int(w[c])));
            uint8_t *d = diff.pixel(x, y);
            d[0] = d[1] = d[2] = uint8_t(std::min(255, worst * 4));
            d[3] = 255;
        }
    constexpr int kBlock = 4;
    int off = 0;
    int blocks = 0;
    for (int by = 0; by < kHeight; by += kBlock)
        for (int bx = 0; bx < kWidth; bx += kBlock) {
            int worst = 0;
            for (int c = 0; c < 3; ++c) {
                int sg = 0;
                int sw = 0;
                for (int y = by; y < by + kBlock; ++y)
                    for (int x = bx; x < bx + kBlock; ++x) {
                        sg += got.pixel(x, y)[c];
                        sw += want.pixel(x, y)[c];
                    }
                worst = std::max(worst, std::abs(sg - sw) / (kBlock * kBlock));
            }
            off += worst > 48;
            ++blocks;
        }
    const double share = double(off) / blocks;
    const bool frameOk = share <= 0.02;
    ok = ok && frameOk;
    std::printf("  %s  %-48s %d of %d 4x4 blocks (%.2f%%) differ by more than 48\n", frameOk ? "ok  " : "FAIL",
                "whole frame", off, blocks, share * 100);
    if (!outDir.empty() && off > 0)
        writeFile(outDir / (std::string(name) + "-diff.tga"), encodeTga(diff));
    return ok;
}

} // namespace

int main(int argc, char **argv) {
    std::filesystem::path refDir;
    std::filesystem::path outDir;
    bool update = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--out" && i + 1 < argc)
            outDir = argv[++i];
        else if (a == "--update")
            update = true;
        else if (refDir.empty())
            refDir = a;
        else {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    if (refDir.empty()) {
        std::fprintf(stderr, "usage: reluva-render-check <reference folder> [--out <folder>] [--update]\n");
        return 2;
    }

    SdlSystem system;
    if (Error err = system.init()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    gfx::Renderer3D *r = nullptr;
    if (Error err = system.init3D(kWidth, kHeight, r)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("Renderer: %s, stencil: %s\n", r->deviceName().c_str(), r->hasStencil() ? "yes" : "no");

    struct Frame {
        const char *name;
        void (*draw)(gfx::Renderer3D &, Scene &);
        std::vector<Probe> probes;
    };
    const Frame frames[] = {{"render-check", drawFrame, probes()},
                            {"render-check-gamma", drawGammaFrame, gammaProbes()},
                            {"render-check-targets", drawTargetsFrame, targetsProbes()},
                            {"render-check-textures", drawTexturesFrame, texturesProbes()},
                            {"render-check-programs", drawProgramsFrame, programsProbes()}};
    bool ok = true;
    for (const Frame &f : frames) {
        Image got;
        {
            Scene scene(*r);
            if (!capture(system, *r, scene, f.draw, got)) {
                std::fprintf(stderr, "%s: the frame couldn't be read back\n", f.name);
                return 1;
            }
        }
        if (!outDir.empty()) {
            std::error_code ec;
            std::filesystem::create_directories(outDir, ec);
            writeFile(outDir / (std::string(f.name) + ".tga"), encodeTga(got));
        }
        const std::filesystem::path ref = refDir / (std::string(f.name) + ".tga");
        if (update) {
            std::error_code ec;
            std::filesystem::create_directories(refDir, ec);
            if (!writeFile(ref, encodeTga(got))) {
                std::fprintf(stderr, "couldn't write %s\n", ref.generic_string().c_str());
                return 1;
            }
            std::printf("%s: reference written\n", f.name);
            continue;
        }
        Image want;
        if (!readImage(ref, want)) {
            std::fprintf(stderr, "%s: no reference image %s (make one with --update)\n", f.name,
                         ref.generic_string().c_str());
            return 1;
        }
        std::printf("%s:\n", f.name);
        ok = compare(f.name, got, want, f.probes, r->hasStencil(), outDir) && ok;
    }
    std::printf(update ? "References written.\n" : ok ? "All checks passed.\n" : "Some checks failed.\n");
    return ok || update ? 0 : 1;
}

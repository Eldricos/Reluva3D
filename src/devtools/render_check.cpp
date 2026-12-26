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
// deforms; a second frame tries the brightness pass, a third, again of
// cells, draws with several textures (gfx::Shading), and a fourth their
// reflections of a cube map and lightmaps. Each has probes: small
// blocks whose average colour must be within a tolerance of the
// reference's. The whole frame must also match, in 4x4 blocks, but for a
// few (edges rasterize a little differently from one GPU to another).
//
//   reluva-render-check <reference folder> [--out <folder>] [--update]
//
// --out writes the frames drawn (and, if they differ, how) as TGA files;
// --update writes them into the reference folder instead of comparing.

#include "backends/platform/sdl3/sdl_system.h"
#include "graphics/gfx3d.h"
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

std::vector<Probe> gammaProbes() {
    return {{"gamma 2: colours raised to 1/2", kWidth / 2, kHeight / 2, 12, false}};
}

// What a cell of the shading frame draws: grey light all round, no sun.
gfx::Shading shading(gfx::Shading::Kind kind, float ambient) {
    gfx::Shading out;
    out.kind = kind;
    out.ambientTop = out.ambientBottom = {ambient, ambient, ambient};
    return out;
}

// Draw calls with a Shading. Every vertex is at depth 1 along the view but
// where a cell sets the view again, scaled: at that depth.
void drawShadingFrame(gfx::Renderer3D &r, Scene &s) {
    using Kind = gfx::Shading::Kind;
    using Colors = gfx::Shading::VertexColors;
    const gfx::Vec3 eye{kWidth / 2.0f, kHeight / 2.0f, 10000};
    const gfx::Mat4 proj = pixelProjection();
    const auto atDepth = [&](float depth) {
        gfx::Mat4 m = proj;
        for (float &v : m)
            v *= depth;
        r.setView(m, eye);
    };
    gfx::TextureParams sharp;
    sharp.nearest = true;
    sharp.clamp = true;
    sharp.mipmaps = false;
    const auto plain = [&](Rgba color) { return s.texture(1, 1, {color}, sharp); };
    // A half or whole cell, facing `normal`, drawn as `how` says.
    const auto draw = [&](float x0, float y0, float width, const gfx::Shading &how, gfx::TextureId texture,
                          gfx::Vec3 normal = {0, 0, 1}, Rgba color = kWhite, bool blend = false) {
        gfx::DrawCall c = Scene::call(
            s.quad(x0, y0, x0 + width, y0 + kCell, 0.5f, {color, color, color, color}, 0, 0, 1, 1, false, normal));
        c.texture = texture;
        c.shading = &how;
        if (blend) {
            c.state.src = gfx::Blend::kSrcAlpha;
            c.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        }
        r.draw(c);
    };
    const gfx::TextureId half = plain({128, 128, 128, 255});
    const gfx::TextureId red = plain(kRed);
    const gfx::TextureId green = plain(kGreen);
    const gfx::TextureId blue = plain(kBlue);
    r.beginFrame(proj, eye, kClear);

    // (0,0) Ambient light: red from above on the left, blue from below on the right.
    {
        gfx::Shading how;
        how.ambientTop = {1, 0, 0};
        how.ambientBottom = {0, 0, 1};
        draw(cx(0), cy(0), 40, how, 0, {0, 1, 0});
        draw(cx(0) + 40, cy(0), 40, how, 0, {0, -1, 0});
    }
    // (1,0) The sun: on the left, not on the right, which faces away.
    {
        gfx::Shading how = shading(Kind::kPlain, 0.25f);
        how.sun = {0.5f, 0.5f, 0};
        how.toSun = {0, 0, 1};
        draw(cx(1), cy(0), 40, how, 0);
        draw(cx(1) + 40, cy(0), 40, how, 0, {0, 0, -1});
    }
    // (2,0) The vertices' colour, green: a tint on the left, light on the right.
    {
        gfx::Shading how = shading(Kind::kPlain, 0.5f);
        how.vertexColors = Colors::kTint;
        draw(cx(2), cy(0), 40, how, 0, {0, 0, 1}, {0, 128, 0, 255});
        how.vertexColors = Colors::kLight;
        how.vertexLightScale = 0.5f;
        draw(cx(2) + 40, cy(0), 40, how, 0, {0, 0, 1}, {0, 128, 0, 255});
    }
    // (3,0) A point light in front of the left half's middle, whose radius
    // the right half is outside.
    {
        gfx::Shading how = shading(Kind::kPlain, 0.1f);
        how.lightCount = 1;
        how.lights[0].position = {cx(3) + 20, cy(0) + 40, 40};
        how.lights[0].radius = 100;
        how.lights[0].color = {1, 1, 0};
        draw(cx(3), cy(0), 40, how, 0);
        how.lights[0].radius = 30;
        draw(cx(3) + 40, cy(0), 40, how, 0);
    }
    // (0,1) A detail texture: full on the left; faded away on the right, further off.
    {
        gfx::Shading how = shading(Kind::kDetail, 1);
        how.textures[0] = plain({192, 64, 128, 255});
        how.detailNear = 1;
        how.detailFar = 2;
        draw(cx(0), cy(1), 40, how, half);
        atDepth(3);
        draw(cx(0) + 40, cy(1), 40, how, half);
        atDepth(1);
    }
    // (1,1) Three textures mixed: from red to green, a quarter blue on the right.
    {
        gfx::Shading how = shading(Kind::kMix, 1);
        how.textures = {green, blue, half};
        for (int right = 0; right < 2; ++right) {
            const float u = right ? 0.25f : 0.5f;
            gfx::DrawCall c = Scene::call(s.quad(cx(1) + 40.0f * float(right), cy(1), cx(1) + 40.0f * float(right + 1),
                                                 cy(2), 0.5f, {kWhite, kWhite, kWhite, kWhite}, u, 0.5f, u, 0.5f));
            c.texture = red;
            c.shading = &how;
            r.draw(c);
        }
    }
    // (2,1) A normal map, the sun low on the right: the left half's
    // bumps lean towards it, the right's away.
    {
        gfx::Shading how = shading(Kind::kBump, 0.1f);
        how.sun = {0.9f, 0.9f, 0.9f};
        how.toSun = {0.8f, 0, 0.6f};
        how.textures[0] = s.texture(2, 1, {Rgba{230, 128, 204, 0}, Rgba{26, 128, 204, 0}}, sharp);
        draw(cx(2), cy(1), 80, how, 0);
    }
    // (3,1) The same down the texture: the sun from below, where v grows.
    {
        gfx::Shading how = shading(Kind::kBump, 0.1f);
        how.sun = {0.9f, 0.9f, 0.9f};
        how.toSun = {0, 0.8f, 0.6f};
        how.textures[0] = s.texture(2, 1, {Rgba{128, 230, 204, 0}, Rgba{128, 26, 204, 0}}, sharp);
        draw(cx(3), cy(1), 80, how, 0);
    }
    // (0,2) Fog, halfway into it.
    {
        gfx::Shading how = shading(Kind::kPlain, 1);
        how.fogColor = {0, 0, 1};
        how.fogNear = 1;
        how.fogFar = 3;
        atDepth(2);
        draw(cx(0), cy(2), 80, how, red);
        atDepth(1);
    }
    // (1,2) Fading out, a quarter left, over green.
    {
        draw(cx(1), cy(2), 80, shading(Kind::kPlain, 1), green);
        gfx::Shading how = shading(Kind::kPlain, 1);
        how.fadeNear = 1;
        how.fadeFar = 5;
        atDepth(4);
        draw(cx(1), cy(2), 80, how, red, {0, 0, 1}, kWhite, true);
        atDepth(1);
    }
    // (2,2) Shown only from a distance: the left half isn't, the right is.
    {
        gfx::Shading how = shading(Kind::kPlain, 1);
        how.showFrom = 2;
        draw(cx(2), cy(2), 40, how, red);
        atDepth(3);
        draw(cx(2) + 40, cy(2), 40, how, red);
        atDepth(1);
    }
    // (3,2) Cut out by the texture's alpha, which isn't used otherwise.
    {
        gfx::Shading how = shading(Kind::kPlain, 1);
        how.cutOut = 0.25f;
        how.textureAlpha = false;
        draw(cx(3), cy(2), 80, how, s.texture(2, 1, {Rgba{255, 255, 0, 100}, Rgba{255, 255, 0, 30}}, sharp), {0, 0, 1},
             kWhite, true);
    }
    // (0,3) A shine straight back at the eye, as much as the texture's alpha.
    {
        gfx::Shading how = shading(Kind::kShine, 0.5f);
        how.toSun = {0, 0, 1};
        how.shine = {0, 1, 0};
        draw(cx(0), cy(3), 80, how, s.texture(2, 1, {Rgba{128, 0, 0, 255}, Rgba{128, 0, 0, 0}}, sharp));
    }
    // (1,3) A glint where two textures, a quarter of the way between them, have it.
    {
        gfx::Shading how = shading(Kind::kGlint, 0);
        how.toSun = {0, 0, 1};
        how.shine = {1, 1, 1};
        how.textures = {red, blue, 0};
        how.glintMix = 0.25f;
        draw(cx(1), cy(3), 80, how, 0);
    }
    // (2,3) More light than one, as far as it goes: half grey, doubled on
    // the left, and no further on the right.
    {
        gfx::Shading how = shading(Kind::kPlain, 1.5f);
        how.mostLight = 2;
        draw(cx(2), cy(3), 40, how, half);
        how.mostLight = 1;
        draw(cx(2) + 40, cy(3), 40, how, half);
    }
    // (3,3) Texture coordinates from the place in the world: red, green,
    // blue and white across the frame's last 80 pixels.
    {
        gfx::Shading how = shading(Kind::kPlain, 1);
        how.mapFromWorld = true;
        how.map[0] = {{{1.0f / kCell, 0, 0, -float(kWidth - kCell) / kCell}, {0, 0, 0, 0.5f}}};
        draw(cx(3), cy(3), 80, how, s.texture(4, 1, {kRed, kGreen, kBlue, kWhite}, sharp));
    }
}

std::vector<Probe> shadingProbes() {
    const auto at = [](const char *what, int c, int r, int x, int y = 40) {
        return Probe{what, c * kCell + x, r * kCell + y};
    };
    return {
        at("ambient: from above (red)", 0, 0, 20),
        at("ambient: from below (blue)", 0, 0, 60),
        at("sun: facing it (191, 191, 64)", 1, 0, 20),
        at("sun: facing away (64)", 1, 0, 60),
        at("vertex colours: a tint (0, 64, 0)", 2, 0, 20),
        at("vertex colours: light (128, 191, 128)", 2, 0, 60),
        at("point light: within its radius", 3, 0, 20),
        at("point light: outside it (26)", 3, 0, 60),
        at("detail: doubled (193, 64, 128)", 0, 1, 20),
        at("detail: faded (128)", 0, 1, 60),
        at("mix: red and green (128, 128, 0)", 1, 1, 20),
        at("mix: blue takes what's left (64, 128, 64)", 1, 1, 60),
        at("normal map along u: towards the sun", 2, 1, 20),
        at("normal map along u: away from it (26)", 2, 1, 60),
        at("normal map along v: towards the sun", 3, 1, 20),
        at("normal map along v: away from it (26)", 3, 1, 60),
        at("fog: half (128, 0, 128)", 0, 2, 40),
        at("fade: a quarter left (64, 191, 0)", 1, 2, 40),
        at("shown from a distance: nearer (16)", 2, 2, 20),
        at("shown from a distance: further (red)", 2, 2, 60),
        at("cut out: kept, and solid (yellow)", 3, 2, 20),
        at("cut out: not drawn (16)", 3, 2, 60),
        at("shine: where the alpha says (64, 255, 0)", 0, 3, 20),
        at("shine: not where it's 0 (64, 0, 0)", 0, 3, 60),
        at("glint: a quarter mixed (191, 0, 64)", 1, 3, 40),
        at("most light: 2 (192)", 2, 3, 20),
        at("most light: 1 (128)", 2, 3, 60),
        at("from the world: green", 3, 3, 30),
        at("from the world: blue", 3, 3, 50),
    };
}

// Reflections of a cube map, its faces each a colour: +x red, -x cyan,
// +y green, -y magenta, +z blue, -z yellow. The eye looks straight down z
// from far off, so a surface facing it reflects its ray back into +z.
void drawReflectionFrame(gfx::Renderer3D &r, Scene &s) {
    using Kind = gfx::Shading::Kind;
    using Share = gfx::Shading::ReflectionShare;
    const gfx::Vec3 eye{kWidth / 2.0f, kHeight / 2.0f, 10000};
    gfx::TextureParams sharp;
    sharp.nearest = true;
    sharp.clamp = true;
    sharp.mipmaps = false;
    const auto plain = [&](Rgba color) { return s.texture(1, 1, {color}, sharp); };
    const Rgba faces[6] = {kRed, {0, 255, 255, 255}, kGreen, kMagenta, kBlue, {255, 255, 0, 255}};
    std::array<const uint8_t *, 6> pixels{};
    for (size_t i = 0; i < 6; ++i)
        pixels[i] = reinterpret_cast<const uint8_t *>(&faces[i]);
    gfx::TextureId cube = 0;
    if (Error err = r.createCubeTexture(1, pixels, sharp, cube))
        std::fprintf(stderr, "createCubeTexture: %s\n", err.message.c_str());
    const auto draw = [&](float x0, float y0, const gfx::Shading &how, gfx::TextureId texture, gfx::Vec3 normal) {
        gfx::DrawCall c = Scene::call(
            s.quad(x0, y0, x0 + 40, y0 + kCell, 0.5f, {kWhite, kWhite, kWhite, kWhite}, 0, 0, 1, 1, false, normal));
        c.texture = texture;
        c.shading = &how;
        r.draw(c);
    };
    const float lean = 0.70710678f;
    const gfx::TextureId black = plain(kBlack);
    gfx::Shading how;
    how.reflection = cube;
    r.beginFrame(pixelProjection(), eye, kClear);

    // (0,0) Facing the eye: +z, blue; leaning to +x: red.
    draw(cx(0), cy(0), how, black, {0, 0, 1});
    draw(cx(0) + 40, cy(0), how, black, {lean, 0, lean});
    // (1,0) Leaning to -x: cyan; to +y: green.
    draw(cx(1), cy(0), how, black, {-lean, 0, lean});
    draw(cx(1) + 40, cy(0), how, black, {0, lean, lean});
    // (2,0) Rows taking z to x: red; the colour at a half: half blue.
    {
        gfx::Shading turned = how;
        turned.reflectionRows = {{{0, 0, 1}, {0, 1, 0}, {1, 0, 0}}};
        draw(cx(2), cy(0), turned, black, {0, 0, 1});
        gfx::Shading dim = how;
        dim.reflectionColor = {0.5f, 0.5f, 0.5f};
        draw(cx(2) + 40, cy(0), dim, black, {0, 0, 1});
    }
    // (3,0) By the texture's alpha, a quarter: added over black; one minus
    // it, mixed over red.
    {
        gfx::Shading added = how;
        added.reflectionShare = Share::kAlpha;
        draw(cx(3), cy(0), added, plain({0, 0, 0, 64}), {0, 0, 1});
        gfx::Shading mixed = how;
        mixed.reflectionShare = Share::kOneMinusAlpha;
        mixed.reflectionMixes = true;
        draw(cx(3) + 40, cy(0), mixed, plain({255, 0, 0, 64}), {0, 0, 1});
    }
    // (0,1) A lightmap: white by (128, 64, 255); red by grey.
    {
        gfx::Shading lit;
        lit.kind = Kind::kLightmap;
        lit.textures[0] = plain({128, 64, 255, 255});
        draw(cx(0), cy(1), lit, 0, {0, 0, 1});
        lit.textures[0] = plain({128, 128, 128, 255});
        draw(cx(0) + 40, cy(1), lit, plain(kRed), {0, 0, 1});
    }
    // (1,1) Bumps leaning to +x reflect mostly into it: red; none on the right: blue.
    {
        gfx::Shading bumpy = how;
        bumpy.kind = Kind::kBump;
        bumpy.ambientTop = bumpy.ambientBottom = {0, 0, 0};
        bumpy.textures[0] = plain({230, 128, 204, 255});
        draw(cx(1), cy(1), bumpy, black, {0, 0, 1});
        bumpy.textures[0] = plain({128, 128, 255, 255});
        draw(cx(1) + 40, cy(1), bumpy, black, {0, 0, 1});
    }
    if (cube)
        r.destroyTexture(cube);
}

std::vector<Probe> reflectionProbes() {
    const auto at = [](const char *what, int c, int r, int x, int y = 40) {
        return Probe{what, c * kCell + x, r * kCell + y};
    };
    return {
        at("facing the eye: +z (blue)", 0, 0, 20),
        at("leaning to +x (red)", 0, 0, 60),
        at("leaning to -x (cyan)", 1, 0, 20),
        at("leaning to +y (green)", 1, 0, 60),
        at("rows taking z to x (red)", 2, 0, 20),
        at("its colour halved (0, 0, 128)", 2, 0, 60),
        at("a quarter added by alpha (0, 0, 64)", 3, 0, 20),
        at("three quarters mixed by one minus it (64, 0, 191)", 3, 0, 60),
        at("lightmap (128, 64, 255)", 0, 1, 20),
        at("lightmap: red by grey (128, 0, 0)", 0, 1, 60),
        at("bumps reflect towards +x (red)", 1, 1, 20),
        at("no bumps (blue)", 1, 1, 60),
    };
}

// Shadow volumes over a grey floor at depth 0.5, each a front face and a
// back face over half a cell, then a half-black quad drawn where shadowed.
void drawShadowFrame(gfx::Renderer3D &r, Scene &s) {
    using Mode = gfx::Renderer3D::StencilMode;
    const gfx::Vec3 eye{kWidth / 2.0f, kHeight / 2.0f, -10000};
    r.beginFrame(pixelProjection(), eye, kClear);
    r.draw(Scene::call(s.quad(cx(0), cy(0), cx(3), cy(1), 0.5f, {kGrey, kGrey, kGrey, kGrey})));
    const auto volume = [&](float x0, float x1, float y0, float y1, float nearZ, float farZ) {
        for (const bool back : {false, true}) {
            gfx::DrawCall c = Scene::call(
                s.quad(x0, y0, x1, y1, back ? farZ : nearZ, {kWhite, kWhite, kWhite, kWhite}, 0, 0, 1, 1, back));
            c.state.src = gfx::Blend::kZero;
            c.state.dst = gfx::Blend::kOne;
            c.state.depthWrite = false;
            r.draw(c);
        }
    };
    const auto shade = [&](float x0, float x1) {
        const Rgba half{0, 0, 0, 128};
        gfx::DrawCall c = Scene::call(s.quad(x0, cy(0), x1, cy(1), 0.0f, {half, half, half, half}));
        c.state.src = gfx::Blend::kSrcAlpha;
        c.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        c.state.depthTest = false;
        c.state.depthWrite = false;
        r.draw(c);
    };
    r.setStencilMode(Mode::kVolume);
    // (0,0) Through the floor: shadowed; wholly in front of it: not.
    volume(cx(0), cx(0) + 40, cy(0), cy(1), 0.3f, 0.7f);
    volume(cx(0) + 40, cx(1), cy(0), cy(1), 0.1f, 0.3f);
    // (1,0) Two through the floor, overlapping: shadowed once; wholly
    // behind it: not.
    volume(cx(1), cx(1) + 40, cy(0), cy(1), 0.3f, 0.7f);
    volume(cx(1), cx(1) + 40, cy(0), cy(1), 0.2f, 0.8f);
    volume(cx(1) + 40, cx(2), cy(0), cy(1), 0.7f, 0.9f);
    r.setStencilMode(Mode::kShadowed);
    shade(cx(0), cx(2));
    // (2,0) Shaded twice where shadowed: the count went back to 0 the
    // first time, so once.
    r.setStencilMode(Mode::kVolume);
    volume(cx(2), cx(2) + 40, cy(0), cy(1), 0.3f, 0.7f);
    r.setStencilMode(Mode::kShadowed);
    shade(cx(2), cx(3));
    shade(cx(2), cx(3));
    r.setStencilMode(Mode::kNone);
}

std::vector<Probe> shadowProbes() {
    const auto at = [](const char *what, int c, int x) { return Probe{what, c * kCell + x, 40, 12, true}; };
    return {
        at("a volume through the floor: shadowed (32)", 0, 20), at("one in front of it: not (64)", 0, 60),
        at("two overlapping: shadowed once (32)", 1, 20),       at("one behind the floor: not (64)", 1, 60),
        at("shaded twice: darkened once (32)", 2, 20),          at("no volume, shaded twice: not (64)", 2, 60),
    };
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
                            {"render-check-shading", drawShadingFrame, shadingProbes()},
                            {"render-check-reflection", drawReflectionFrame, reflectionProbes()},
                            {"render-check-shadow", drawShadowFrame, shadowProbes()}};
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

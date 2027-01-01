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
// deforms; a second frame tries the brightness pass. Each has probes: small
// blocks whose average colour must be within a tolerance of the
// reference's. The whole frame must also match, in 4x4 blocks, but for a
// few (edges rasterize a little differently from one GPU to another).
// Last, overlays smaller and larger than the frame, which the renderer
// brings to its size, must show in the window as one it's given at the
// frame's size. (Exactly twice would sample on texels' edges, which GPUs
// round either way.) And the post stage (sdl_post.h), on an offscreen
// renderer of its own: its pixels against the sums done here; and an
// 8-bit frame's palette looked up by the GPU (sdl_indexed_picture.h),
// against the same lookup done here.
//
//   reluva-render-check <reference folder> [--out <folder>] [--update]
//
// --out writes the frames drawn (and, if they differ, how) as TGA files;
// --update writes them into the reference folder instead of comparing.

#include "backends/graphics/sdl3/sdl_gpu.h"
#include "backends/platform/sdl3/sdl_indexed_picture.h"
#include "backends/platform/sdl3/sdl_look_preview.h"
#include "backends/platform/sdl3/sdl_post.h"
#include "backends/platform/sdl3/sdl_presenter.h"
#include "common/crt.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/maths.h"
#include "common/picture_adjust.h"
#include "graphics/gfx3d.h"
#include "graphics/glide/video_filter.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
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

// An overlay of `w` x `h`: a colour of its own at each pixel, opaque but for
// a band the frame shows through and pixels half through.
Surface overlayPicture(int w, int h) {
    Surface s;
    s.create(w, h, PixelFormat::kRGBA32);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t *p = s.row(y) + size_t(x) * 4;
            p[0] = uint8_t(x * 37 + y * 11);
            p[1] = uint8_t(x * 5 + y * 53);
            p[2] = uint8_t((x ^ y) * 29);
            p[3] = x >= w / 4 && x < w / 2 ? 0 : (x + y) % 7 == 0 ? 128 : 255;
        }
    return s;
}

// `small` brought to the frame's size: each pixel takes the one nearest
// its centre, as a GPU's nearest sampling does.
Surface enlarged(const Surface &small) {
    Surface s;
    s.create(kWidth, kHeight, PixelFormat::kRGBA32);
    for (int y = 0; y < kHeight; ++y) {
        const uint8_t *src = small.row((2 * y + 1) * small.h / (2 * kHeight));
        for (int x = 0; x < kWidth; ++x)
            std::memcpy(s.row(y) + size_t(x) * 4, src + size_t((2 * x + 1) * small.w / (2 * kWidth)) * 4, 4);
    }
    return s;
}

// The picture's part of the window as the test frame and `overlay` over it
// leave it, read back before it's presented; empty if it can't be.
std::vector<uint8_t> shown(SdlSystem &system, SdlGpuRenderer &r, const Surface *overlay, int &w, int &h) {
    std::vector<uint8_t> out;
    r.setBeforePresent([&] {
        const PictureLayout layout = system.pictureLayout();
        const SDL_Rect picture{int(layout.dest.x), int(layout.dest.y), int(layout.dest.w), int(layout.dest.h)};
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> raw(
            SDL_RenderReadPixels(system.renderer(), layout.empty() ? nullptr : &picture), SDL_DestroySurface);
        if (!raw)
            return;
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> rgba(
            SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
        if (!rgba)
            return;
        w = rgba->w;
        h = rgba->h;
        for (int y = 0; y < h; ++y) {
            const auto *row = static_cast<const uint8_t *>(rgba->pixels) + size_t(rgba->pitch) * size_t(y);
            out.insert(out.end(), row, row + size_t(w) * 4);
        }
    });
    {
        Scene scene(r);
        drawFrame(r, scene);
        r.endFrame(overlay);
    }
    r.setBeforePresent({});
    Event ev;
    while (system.pollEvent(ev)) {}
    return out;
}

// Overlays of half, three quarters and one and a half the frame's size, which the
// renderer brings to it: the picture, with its pixels scaled as `mode`
// says, must be as with each brought to it here, pixel for pixel.
bool checkOverlays(SdlSystem &system, SdlGpuRenderer &r, const char *mode, const std::filesystem::path &outDir) {
    std::printf("overlay, pixels %s:\n", mode);
    int w = 0;
    int h = 0;
    const std::vector<uint8_t> bare = shown(system, r, nullptr, w, h);
    bool ok = !bare.empty();
    for (const int size : {kWidth / 2, kWidth * 3 / 4, kWidth * 3 / 2}) {
        const Surface small = overlayPicture(size, size * kHeight / kWidth);
        const Surface big = enlarged(small);
        const std::vector<uint8_t> want = shown(system, r, &big, w, h);
        const std::vector<uint8_t> got = shown(system, r, &small, w, h);
        size_t differ = 0;
        size_t over = 0;
        const size_t n = std::min({bare.size(), want.size(), got.size()}) / 4;
        for (size_t i = 0; i < n * 4; i += 4) {
            differ += std::memcmp(&got[i], &want[i], 3) != 0;
            over += std::memcmp(&got[i], &bare[i], 3) != 0;
        }
        // The overlay covers most of the window, so most of it changes.
        const bool pass = n > 0 && got.size() == want.size() && differ == 0 && over > n / 2;
        ok = ok && pass;
        char what[64];
        std::snprintf(what, sizeof what, "%dx%d, brought to the frame by the renderer", small.w, small.h);
        std::printf("  %s  %-48s %zu of %zu pixels differ from one brought to it here (%zu over the frame)\n",
                    pass ? "ok  " : "FAIL", what, differ, n, over);
        if (!outDir.empty() && !got.empty()) {
            Image img;
            img.w = w;
            img.h = h;
            img.rgba = got;
            for (size_t i = 3; i < img.rgba.size(); i += 4)
                img.rgba[i] = 255;
            writeFile(outDir / ("render-check-overlay-" + std::string(mode) + "-" + std::to_string(small.w) + ".tga"),
                      encodeTga(img));
        }
    }
    return ok;
}

// The frame and a see-through overlay are one picture before it's scaled
// into the window: the same as the overlay blended over the frame here
// and shown opaque. Shown one over the other, they would be scaled apart,
// and at the see-through band's edges the window would differ.
bool checkComposed(SdlSystem &system, SdlGpuRenderer &r, const char *mode) {
    int w = 0;
    int h = 0;
    r.captureNextFrame();
    shown(system, r, nullptr, w, h);
    std::vector<uint8_t> frame;
    bool ok = r.takeCapture(frame) && frame.size() == size_t(kWidth) * kHeight * 4;
    const Surface overlay = overlayPicture(kWidth, kHeight);
    Surface blended;
    blended.create(kWidth, kHeight, PixelFormat::kRGBA32);
    for (int y = 0; ok && y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x) {
            const uint8_t *o = overlay.row(y) + size_t(x) * 4;
            const uint8_t *f = frame.data() + (size_t(y) * kWidth + x) * 4;
            uint8_t *b = blended.row(y) + size_t(x) * 4;
            for (int c = 0; c < 3; ++c)
                b[c] = uint8_t((o[c] * o[3] + f[c] * (255 - o[3]) + 127) / 255);
            b[3] = 255;
        }
    const std::vector<uint8_t> want = ok ? shown(system, r, &blended, w, h) : std::vector<uint8_t>{};
    const std::vector<uint8_t> got = ok ? shown(system, r, &overlay, w, h) : std::vector<uint8_t>{};
    // One step either way for the GPU's own rounding of the blend.
    size_t differ = 0;
    for (size_t i = 0; i < std::min(want.size(), got.size()); ++i)
        differ += (i % 4 != 3) && std::abs(int(got[i]) - int(want[i])) > 1;
    ok = ok && !got.empty() && got.size() == want.size() && differ == 0;
    std::printf("  %s  %-48s %zu of %zu values differ by more than 1 (pixels %s)\n", ok ? "ok  " : "FAIL",
                "frame and overlay as one picture", differ, got.size() / 4 * 3, mode);
    return ok;
}

// screenshot_source=game's picture: the frame and a see-through overlay as
// one, at the frame's size, as the check blends them, whatever the window.
// The player's Graphics page (GraphicsOptions) on the GPU renderer. A
// checker of single texels, black and white, drawn a texel a pixel: its
// first level is the checker, the levels below it its average, grey. So a
// level bias greys it, and between levels, at a bias of 0.4, the nearest
// level stays black and white where trilinear blends 40% of the grey in.
// And multisampling, forced on and off whatever the game asks.
bool checkGraphics(SdlSystem &system, SdlGpuRenderer &r) {
    bool ok = true;
    std::vector<Rgba> checker(64 * 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            checker[size_t(y * 64 + x)] = (x + y) % 2 ? kWhite : kBlack;
    // The frame drawn by `draw`, its reds.
    const auto frame = [&](const GraphicsOptions &g, int askedSamples, auto draw) {
        r.setGraphicsOptions(g);
        r.setMultisampling(askedSamples);
        std::vector<uint8_t> rgba;
        {
            Scene s(r);
            r.captureNextFrame();
            r.beginFrame(pixelProjection(), {0, 0, -1}, kClear);
            draw(s);
            r.endFrame(nullptr);
        }
        r.takeCapture(rgba);
        Event ev;
        while (system.pollEvent(ev)) {}
        std::vector<int> reds;
        for (size_t i = 0; i + 3 < rgba.size(); i += 4)
            reds.push_back(rgba[i]);
        return reds;
    };
    // The darkest and lightest red inside the checker.
    const auto range = [&](const GraphicsOptions &g, bool mipNearest) {
        const std::vector<int> reds = frame(g, 1, [&](Scene &s) {
            gfx::TextureParams p;
            p.mipNearest = mipNearest;
            gfx::DrawCall c = Scene::call(s.quad(0, 0, 64, 64, 0.5f, kWhite));
            c.texture = s.texture(64, 64, checker, p);
            c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
            r.draw(c);
        });
        std::pair<int, int> out{255, 0};
        for (int y = 8; reds.size() == size_t(kWidth) * kHeight && y < 56; ++y)
            for (int x = 8; x < 56; ++x) {
                out.first = std::min(out.first, reds[size_t(y * kWidth + x)]);
                out.second = std::max(out.second, reds[size_t(y * kWidth + x)]);
            }
        return out;
    };
    const auto check = [&](const char *what, std::pair<int, int> got, int lowFrom, int lowTo, int highFrom,
                           int highTo) {
        const bool good = got.first >= lowFrom && got.first <= lowTo && got.second >= highFrom && got.second <= highTo;
        std::printf("  %s  %-48s darkest %d, lightest %d\n", good ? "ok  " : "FAIL", what, got.first, got.second);
        ok = ok && good;
    };
    GraphicsOptions g;
    check("graphics: the checker as the game draws it", range(g, true), 0, 8, 247, 255);
    g.lodBias = 2;
    check("graphics: level bias 2, its average", range(g, true), 100, 155, 100, 155);
    g.lodBias = 0.4f;
    check("graphics: bias 0.4, the nearest level", range(g, true), 0, 8, 247, 255);
    g.trilinear = true;
    check("graphics: bias 0.4, trilinear", range(g, true), 30, 80, 175, 225);

    // Anisotropy: stripes a texel wide squeezed 16 times as much one way as
    // the other. Without it, their level is the 16-texel one, grey; with
    // it the stripes stay. `asked` is what the game asks.
    std::vector<Rgba> stripes(64 * 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            stripes[size_t(y * 64 + x)] = x % 2 ? kWhite : kBlack;
    const auto squeezed = [&](const GraphicsOptions &opts, bool asked) {
        const std::vector<int> reds = frame(opts, 1, [&](Scene &s) {
            gfx::TextureParams p;
            p.anisotropic = asked;
            gfx::DrawCall c = Scene::call(s.quad(0, 0, 64, 4, 0.5f, {kWhite, kWhite, kWhite, kWhite}, 0, 0, 1, 1));
            c.texture = s.texture(64, 64, stripes, p);
            c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
            r.draw(c);
        });
        std::pair<int, int> out{255, 0};
        for (int x = 8; reds.size() == size_t(kWidth) * kHeight && x < 56; ++x) {
            out.first = std::min(out.first, reds[size_t(2 * kWidth + x)]);
            out.second = std::max(out.second, reds[size_t(2 * kWidth + x)]);
        }
        return out;
    };
    GraphicsOptions aniso;
    check("graphics: squeezed stripes as the game draws them", squeezed(aniso, false), 100, 155, 100, 155);
    aniso.anisotropy = 16;
    check("graphics: anisotropy 16 forced on", squeezed(aniso, false), 0, 40, 215, 255);
    aniso.anisotropy = 1;
    check("graphics: anisotropy forced off, the game's ignored", squeezed(aniso, true), 100, 155, 100, 155);

    // A triangle's slanting edges: how many pixels are neither it nor the clear colour.
    const auto edge = [&](const GraphicsOptions &opts, int asked) {
        const std::vector<int> reds = frame(opts, asked, [&](Scene &s) {
            r.draw(Scene::call(s.triangle({10, 10, 0.5f}, {150, 40, 0.5f}, {40, 150, 0.5f}, kWhite), 3));
        });
        int between = 0;
        for (int v : reds)
            between += v > kClear.r + 8 && v < 247;
        return between;
    };
    GraphicsOptions forced;
    forced.samples = 4;
    const int none = edge(GraphicsOptions{}, 1);
    const int on = edge(forced, 1);
    forced.samples = 1;
    const int off = edge(forced, 4);
    const bool msaa = none == 0 && on > 50 && off == 0;
    std::printf("  %s  %-48s %d, %d forced on, %d forced off\n", msaa ? "ok  " : "FAIL",
                "graphics: multisampling's edge pixels", none, on, off);
    ok = ok && msaa;
    // Edge smoothing: the same triangle's steps smoothed after it's drawn,
    // and a box left square, as its sides cross each edge the same way at
    // both ends.
    GraphicsOptions smoothing;
    smoothing.edgeSmoothing = true;
    const int smoothed = edge(smoothing, 1);
    const std::vector<int> box =
        frame(smoothing, 1, [&](Scene &s) { r.draw(Scene::call(s.quad(20, 20, 100, 90, 0.5f, kWhite))); });
    int boxBetween = 0;
    for (int v : box)
        boxBetween += v > kClear.r + 8 && v < 247;
    // And the brightness curve with it: the clear colour's red, 16, through
    // a gamma of 2 is 64 (255 * (16 / 255) ^ 0.5).
    r.setGamma(2);
    const std::vector<int> bright = frame(smoothing, 1, [](Scene &) {});
    r.setGamma(1);
    const int brightRed = bright.empty() ? -1 : bright.front();
    const bool morphological = smoothed > 50 && boxBetween == 0 && !box.empty() && std::abs(brightRed - 64) <= 1;
    std::printf("  %s  %-48s %d at the triangle's edges, %d at the box's, %d brightened\n",
                morphological ? "ok  " : "FAIL", "graphics: edge smoothing's edge pixels", smoothed, boxBetween,
                brightRed);
    ok = ok && morphological;
    r.setGraphicsOptions({});
    r.setMultisampling(1);
    return ok;
}

// A frame drawn at twice a 160x120 picture's size (init3DScaled, or with
// `twoD` initGraphicsScaled), shown as that picture: the window twice the
// picture's size, 320x240, not twice the frame's; and the mouse at its
// centre at the picture's centre.
bool checkScaled(SdlSystem &system, bool twoD) {
    DisplayOptions options;
    options.windowScale = 2;
    system.setDisplayOptions(options);
    gfx::Renderer3D *r = nullptr;
    if (Error err = twoD ? system.initGraphicsScaled(320, 240, 160, 120, PixelFormat::kRGBA32)
                         : system.init3DScaled(320, 240, 160, 120, r)) {
        std::printf("  FAIL  %-48s %s\n", twoD ? "scaled: initGraphicsScaled" : "scaled: init3DScaled",
                    err.message.c_str());
        return false;
    }
    SDL_SyncWindow(system.window());
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(system.window(), &w, &h);
    Event ev;
    while (system.pollEvent(ev)) {}
    SDL_Event motion{};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.windowID = SDL_GetWindowID(system.window());
    motion.motion.x = float(w) / 2;
    motion.motion.y = float(h) / 2;
    SDL_PushEvent(&motion);
    int mx = -1;
    int my = -1;
    while (system.pollEvent(ev))
        if (ev.type == EventType::kMouseMove) {
            mx = ev.mouseX;
            my = ev.mouseY;
        }
    const bool ok = w == 320 && h == 240 && mx == 80 && my == 60;
    std::printf("  %s  %-48s window %dx%d, mouse %d,%d\n", ok ? "ok  " : "FAIL",
                twoD ? "scaled 2D: shown as the logical picture" : "scaled: shown as the logical picture", w, h, mx,
                my);
    system.setDisplayOptions({});
    return ok;
}

// The render scale (GraphicsOptions::renderScale), through the system as a
// game has it: at 2, a 320x320 game's frame is 640x640, its viewports still
// in its own pixels, its capture back at 320x320; a triangle's slanting
// edges, drawn finer, come back with pixels between its colour and the
// clear one, which at 1 they haven't. As the window, the frame is the
// picture's size in the window, and follows the window when it changes.
bool checkRenderScale(SdlSystem &system) {
    bool ok = true;
    const auto report = [&](bool good, const char *what, const std::string &got) {
        std::printf("  %s  %-48s %s\n", good ? "ok  " : "FAIL", what, got.c_str());
        ok = ok && good;
    };
    struct Drawn {
        int frameW = 0;
        int frameH = 0;
        int between = -1; // pixels neither the triangle's nor the clear colour
        bool viewport = false;
    };
    const auto drawAt = [&](int scale) {
        Drawn d;
        GraphicsOptions g;
        g.renderScale = scale;
        system.setGraphicsOptions(g);
        gfx::Renderer3D *r = nullptr;
        if (system.init3D(kWidth, kHeight, r))
            return d;
        auto *gpu = dynamic_cast<SdlGpuRenderer *>(r);
        if (!gpu || r->width() != kWidth || r->height() != kHeight)
            return d;
        std::vector<uint8_t> rgba;
        {
            Scene s(*r);
            r->captureNextFrame();
            r->beginFrame(pixelProjection(), {0, 0, -1}, kClear);
            // The right half's viewport, a white quad over the whole game in it.
            r->setViewport(kWidth / 2, 0, kWidth / 2, kHeight);
            r->draw(Scene::call(s.quad(0, 0, kWidth, 40, 0.5f, kWhite)));
            r->setViewport(0, 0, 0, 0);
            r->draw(Scene::call(s.triangle({10, 60, 0.5f}, {150, 90, 0.5f}, {40, 200, 0.5f}, kWhite), 3));
            r->endFrame(nullptr);
        }
        Event ev;
        while (system.pollEvent(ev)) {}
        d.frameW = gpu->frameWidth();
        d.frameH = gpu->frameHeight();
        if (!r->takeCapture(rgba) || rgba.size() != size_t(kWidth) * kHeight * 4)
            return d;
        const auto red = [&](int x, int y) { return int(rgba[(size_t(y) * kWidth + size_t(x)) * 4]); };
        // The quad squeezed across into the viewport's half, its 40 rows as they were.
        d.viewport = red(kWidth / 2 - 1, 10) == kClear.r && red(kWidth / 2, 10) == 255 && red(kWidth - 1, 10) == 255 &&
                     red(kWidth / 2 + 5, 45) == kClear.r;
        d.between = 0;
        for (int y = 50; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x)
                d.between += red(x, y) > kClear.r + 8 && red(x, y) < 247;
        return d;
    };
    const Drawn one = drawAt(1);
    const Drawn two = drawAt(2);
    report(one.frameW == kWidth && two.frameW == 2 * kWidth && two.frameH == 2 * kHeight,
           "render scale: the frame's size",
           std::to_string(one.frameW) + " at 1x, " + std::to_string(two.frameW) + "x" + std::to_string(two.frameH) +
               " at 2x");
    report(one.viewport && two.viewport, "render scale: viewports in the game's pixels",
           std::string(one.viewport ? "1x right" : "1x wrong") + (two.viewport ? ", 2x right" : ", 2x wrong"));
    report(one.between == 0 && two.between > 50, "render scale: finer edges, captured at the game's size",
           std::to_string(one.between) + " pixels between at 1x, " + std::to_string(two.between) + " at 2x");

    // Sharp 2D (GraphicsOptions::sharp2D): a checker of single texels on a
    // quad at a texel a pixel, bilinear. Captured back at the game's size,
    // at 1x it's pure black and white; at 2x the samples mix neighbouring
    // texels into grey, unless the draw is the game's 2D (DrawCall::flat2D)
    // with sharp2D on.
    const auto greys = [&](int scale, bool sharp, bool flat) {
        GraphicsOptions g;
        g.renderScale = scale;
        g.sharp2D = sharp;
        system.setGraphicsOptions(g);
        gfx::Renderer3D *r = nullptr;
        if (system.init3D(kWidth, kHeight, r))
            return -1;
        std::vector<uint8_t> rgba;
        {
            Scene s(*r);
            std::vector<Rgba> checker(64 * 64);
            for (size_t i = 0; i < checker.size(); ++i)
                checker[i] = (i % 64 + i / 64) % 2 ? kWhite : kBlack;
            gfx::TextureParams params;
            params.clamp = true;
            params.mipmaps = false;
            const gfx::TextureId tex = s.texture(64, 64, checker, params);
            r->captureNextFrame();
            r->beginFrame(pixelProjection(), {0, 0, -1}, kClear);
            gfx::DrawCall c = Scene::call(s.quad(100, 100, 164, 164, 0.5f, kWhite));
            c.texture = tex;
            c.flat2D = flat;
            r->draw(c);
            r->endFrame(nullptr);
        }
        Event ev;
        while (system.pollEvent(ev)) {}
        if (!r->takeCapture(rgba) || rgba.size() != size_t(kWidth) * kHeight * 4)
            return -1;
        int grey = 0;
        for (int y = 100; y < 164; ++y)
            for (int x = 100; x < 164; ++x) {
                const int v = rgba[(size_t(y) * kWidth + size_t(x)) * 4];
                grey += v > 4 && v < 251;
            }
        return grey;
    };
    const int atOne = greys(1, false, true);
    const int blurred = greys(2, false, true);
    const int sharp = greys(2, true, true);
    const int not2D = greys(2, true, false);
    report(atOne == 0 && blurred > 2000 && sharp == 0 && not2D > 2000, "sharp 2D: a texel a pixel under 2x",
           std::to_string(atOne) + " grey at 1x, " + std::to_string(blurred) + " at 2x, " + std::to_string(sharp) +
               " sharp, " + std::to_string(not2D) + " sharp but not 2D");

    // As the window: twice the picture's size, then three times.
    DisplayOptions options;
    options.windowScale = 2;
    system.setDisplayOptions(options);
    GraphicsOptions g;
    g.renderScale = GraphicsOptions::kAsTheWindow;
    system.setGraphicsOptions(g);
    gfx::Renderer3D *r = nullptr;
    int first = 0;
    int resized = 0;
    int fitted = 0;
    if (!system.init3D(kWidth, kHeight, r)) {
        auto *gpu = dynamic_cast<SdlGpuRenderer *>(r);
        const auto frame = [&] {
            r->beginFrame(pixelProjection(), {0, 0, -1}, kClear);
            r->endFrame(nullptr);
            return gpu ? gpu->frameWidth() : 0;
        };
        SDL_SyncWindow(system.window());
        Event ev;
        while (system.pollEvent(ev)) {}
        first = frame();
        SDL_SetWindowSize(system.window(), 3 * kWidth, 3 * kHeight);
        SDL_SyncWindow(system.window());
        while (system.pollEvent(ev)) {}
        resized = frame();
        // The picture fitted to the size the window got: a system can keep
        // a window to its screen (CI's Macs made this one 645 high).
        int pw = 0;
        int ph = 0;
        SDL_GetWindowSizeInPixels(system.window(), &pw, &ph);
        fitted = std::min(pw, ph * kWidth / kHeight);
    }
    report(first == 2 * kWidth && resized > first && resized == fitted, "render scale: as the window, and resized",
           std::to_string(first) + ", then " + std::to_string(resized) + " (" + std::to_string(fitted) +
               " fits the window)");
    system.setDisplayOptions({});
    system.setGraphicsOptions({});
    return ok;
}

bool checkGamePicture(SdlSystem &system, SdlGpuRenderer &r) {
    r.captureNextFrame();
    int w = 0;
    int h = 0;
    shown(system, r, nullptr, w, h);
    std::vector<uint8_t> frame;
    bool ok = r.takeCapture(frame) && frame.size() == size_t(kWidth) * kHeight * 4;
    const Surface overlay = overlayPicture(kWidth, kHeight);
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> got(nullptr, SDL_DestroySurface);
    SDL_DestroySurface(system.takeGamePicture()); // the earlier frames'
    r.setBeforePresent([&] { got.reset(system.takeGamePicture()); });
    {
        Scene scene(r);
        drawFrame(r, scene);
        r.endFrame(&overlay);
    }
    r.setBeforePresent({});
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> rgba(
        got ? SDL_ConvertSurface(got.get(), SDL_PIXELFORMAT_RGBA32) : nullptr, SDL_DestroySurface);
    ok = ok && rgba && rgba->w == kWidth && rgba->h == kHeight;
    size_t differ = 0;
    for (int y = 0; ok && y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x) {
            const uint8_t *o = overlay.row(y) + size_t(x) * 4;
            const uint8_t *f = frame.data() + (size_t(y) * kWidth + x) * 4;
            const uint8_t *g = static_cast<const uint8_t *>(rgba->pixels) + size_t(rgba->pitch) * size_t(y) + x * 4;
            for (int c = 0; c < 3; ++c)
                differ += std::abs(int(g[c]) - (o[c] * o[3] + f[c] * (255 - o[3]) + 127) / 255) > 1;
        }
    ok = ok && differ == 0;
    std::printf("  %s  %-48s %zu values differ by more than 1, %dx%d\n", ok ? "ok  " : "FAIL",
                "the game's picture, for screenshots", differ, rgba ? rgba->w : 0, rgba ? rgba->h : 0);
    return ok;
}

} // namespace

namespace {

// sRGB's curve both ways, as post.frag has it.
double toLinear(double c) {
    return c <= 0.04045 ? c / 12.92 : double(maths::pow((c + 0.055) / 1.055, 2.4));
}

int toValue(double light) {
    light = std::clamp(light, 0.0, 1.0);
    const double c = light <= 0.0031308 ? light * 12.92 : 1.055 * double(maths::pow(light, 1.0 / 2.4)) - 0.055;
    return int(std::floor(c * 255 + 0.5));
}

// One grey picture through the post stage into a target, read back.
struct PostTarget {
    SDL_Renderer *renderer = SDL_CreateGPURenderer(nullptr, nullptr);
    SDL_Texture *target = nullptr;
    std::unique_ptr<SdlPost> post;
    mutable std::vector<std::array<int, 3>> colours; // the last draw's, each pixel's
    PostTarget() {
        if (!renderer)
            return;
        target = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 64, 32);
        post = SdlPost::create(renderer, SDL_GetGPURendererDevice(renderer));
    }
    PostTarget(const PostTarget &) = delete;
    PostTarget &operator=(const PostTarget &) = delete;
    ~PostTarget() {
        post.reset();
        if (target)
            SDL_DestroyTexture(target);
        if (renderer)
            SDL_DestroyRenderer(renderer);
    }
    // `greys` is the picture, w x h; drawn `scaleX` x `scaleY` times its size.
    std::vector<int> draw(const std::vector<uint8_t> &greys, int w, int h, float scaleX, float scaleY,
                          const DisplayOptions &options, int &outW, int linesPerRow = 1, bool fresh = true,
                          const float *ramp = nullptr) const {
        std::vector<uint8_t> rgba;
        for (uint8_t g : greys)
            rgba.insert(rgba.end(), {g, g, g, 255});
        return drawRgba(rgba, w, h, scaleX, scaleY, options, outW, linesPerRow, fresh, ramp);
    }
    // As draw, from RGBA bytes.
    std::vector<int> drawRgba(const std::vector<uint8_t> &rgba, int w, int h, float scaleX, float scaleY,
                              const DisplayOptions &options, int &outW, int linesPerRow = 1, bool fresh = true,
                              const float *ramp = nullptr, SDL_Texture *smoothable = nullptr,
                              bool looked = false) const {
        SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
        SDL_UpdateTexture(t, nullptr, rgba.data(), w * 4);
        SDL_SetRenderTarget(renderer, target);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        const SDL_FRect source{0, 0, float(w), float(h)};
        const SDL_FRect dest{0, 0, float(w) * scaleX, float(h) * scaleY};
        post->draw(renderer, t, source, dest, options, {1, linesPerRow, fresh, ramp, smoothable, looked});
        SDL_Surface *s = SDL_RenderReadPixels(renderer, nullptr);
        SDL_SetRenderTarget(renderer, nullptr);
        SDL_DestroyTexture(t);
        std::vector<int> reds;
        colours.clear();
        outW = s ? s->w : 0;
        for (int y = 0; s && y < s->h; ++y)
            for (int x = 0; x < s->w; ++x) {
                uint8_t r = 0;
                uint8_t g = 0;
                uint8_t b = 0;
                uint8_t a = 0;
                SDL_ReadSurfacePixel(s, x, y, &r, &g, &b, &a);
                reds.push_back(r);
                colours.push_back({r, g, b});
            }
        SDL_DestroySurface(s);
        return reds;
    }
};

bool checkPost() {
    PostTarget t;
    if (!t.post) {
        std::fprintf(stderr, "post: no post stage: %s\n", SDL_GetError());
        return false;
    }
    bool ok = true;
    int w = 0;
    auto near = [&](const char *what, int got, int want, int within) {
        if (std::abs(got - want) > within) {
            std::printf("  post %s: %d, not %d\n", what, got, want);
            ok = false;
        }
    };
    const std::vector<uint8_t> greys{0, 64, 128, 255};
    DisplayOptions o;
    o.shaderScaling = true;
    o.pixels = DisplayOptions::Pixels::kNearest;
    // Unchanged through linear light and back.
    std::vector<int> px = t.draw(greys, 4, 1, 8, 8, o, w);
    for (int i = 0; i < 4; ++i)
        near("identity", px[size_t(4 * w + 4 + 8 * i)], greys[size_t(i)], 1);
    // A gamma ramp, with nothing else: red turned over, green halved, blue kept.
    {
        std::vector<float> ramp(768);
        for (int v = 0; v < 256; ++v) {
            ramp[size_t(v)] = float(255 - v) / 255.0f;
            ramp[size_t(256 + v)] = float(v) / 510.0f;
            ramp[size_t(512 + v)] = float(v) / 255.0f;
        }
        DisplayOptions none;
        none.pixels = DisplayOptions::Pixels::kNearest;
        t.draw(greys, 4, 1, 8, 8, none, w, 1, true, ramp.data());
        for (int i = 0; i < 4; ++i) {
            const std::array<int, 3> &got = t.colours[size_t(4 * w + 4 + 8 * i)];
            const int g = greys[size_t(i)];
            near("ramp red", got[0], 255 - g, 1);
            near("ramp green", got[1], (g + 1) / 2, 1);
            near("ramp blue", got[2], g, 1);
        }
    }
    // Twice the light; black stays black.
    o.brightness = 200;
    px = t.draw(greys, 4, 1, 8, 8, o, w);
    for (int i = 0; i < 4; ++i)
        near("brightness", px[size_t(4 * w + 4 + 8 * i)], toValue(2 * toLinear(greys[size_t(i)] / 255.0)), 2);
    // Contrast about middle grey: black kept, 128 about kept, darks darker.
    o.brightness = 100;
    o.contrast = 150;
    px = t.draw(greys, 4, 1, 8, 8, o, w);
    near("contrast black", px[size_t(4 * w + 4)], 0, 1);
    near("contrast grey", px[size_t(4 * w + 20)], 128, 3);
    near("contrast dark", px[size_t(4 * w + 12)],
         toValue(0.214 * double(maths::pow(toLinear(64 / 255.0) / 0.214, 1.5))), 2);
    // Brightness, contrast and colour vision as the processor does them
    // where there's no stage (PictureAdjustment): the same colours.
    o.brightness = 125;
    o.contrast = 125;
    for (const DisplayOptions::ColourVision vision :
         {DisplayOptions::ColourVision::kOff, DisplayOptions::ColourVision::kDeuteranopia,
          DisplayOptions::ColourVision::kShowProtanopia, DisplayOptions::ColourVision::kTritanopia}) {
        o.colourVision = vision;
        const std::vector<uint8_t> colours = {200, 40, 40, 255, 40, 180, 60, 255, 50, 60, 220, 255, 230, 200, 30, 255};
        t.drawRgba(colours, 4, 1, 8, 8, o, w);
        const PictureAdjustment cpu(o);
        for (int i = 0; i < 4; ++i) {
            const size_t at = size_t(i) * 4;
            const Color want = cpu.apply({colours[at], colours[at + 1], colours[at + 2]});
            const std::array<int, 3> &got = t.colours[size_t(4 * w + 4 + 8 * i)];
            near("adjusted red", got[0], want.r, 2);
            near("adjusted green", got[1], want.g, 2);
            near("adjusted blue", got[2], want.b, 2);
        }
    }
    o.colourVision = DisplayOptions::ColourVision::kOff;
    // Scanlines: two lines, bright over dark, 8 window pixels each.
    o.brightness = 100;
    o.contrast = 100;
    o.scanlines = 100;
    px = t.draw({255, 64}, 1, 2, 8, 8, o, w);
    const double brightEdge = px[0];
    const double brightMiddle = px[size_t(4 * w)];
    const double darkEdge = px[size_t(8 * w)];
    const double darkMiddle = px[size_t(12 * w)];
    if (!(brightMiddle > brightEdge && darkMiddle > darkEdge &&
          brightEdge / brightMiddle > 2 * (darkEdge / darkMiddle))) {
        std::printf("  post scanlines: bright %g/%g, dark %g/%g\n", brightEdge, brightMiddle, darkEdge, darkMiddle);
        ok = false;
    }
    // One window pixel a line: none.
    px = t.draw({128, 128, 128, 128}, 2, 2, 1, 1, o, w);
    near("no scanlines", px[size_t(w)], 128, 1);
    // By area: a whole scale stays hard; at 2.5 the middle pixel is half each.
    o.scanlines = 0;
    o.pixels = DisplayOptions::Pixels::kSharp;
    px = t.draw({0, 255}, 2, 1, 3, 4, o, w);
    for (int x = 0; x < 6; ++x)
        near("area whole", px[size_t(w + x)], x < 3 ? 0 : 255, 1);
    px = t.draw({0, 255}, 2, 1, 2.5f, 4, o, w);
    near("area left", px[size_t(w + 1)], 0, 1);
    near("area middle", px[size_t(w + 2)], 128, 3);
    near("area right", px[size_t(w + 3)], 255, 1);
    // Smoothed as light, against the sampler's own blend of the values.
    o.pixels = DisplayOptions::Pixels::kSmooth;
    px = t.draw({0, 255}, 2, 1, 4, 4, o, w);
    near("light blend", px[size_t(w + 3)], toValue(0.375), 2);
    o.shaderScaling = false;
    px = t.draw({0, 255}, 2, 1, 4, 4, o, w);
    near("value blend", px[size_t(w + 3)], 96, 2);
    // The CRT model (common/crt.h): each mask at full strength on white,
    // by the window's pixels.
    auto colour = [&](const char *what, int x, int y, std::array<int, 3> want) {
        const std::array<int, 3> got = t.colours[size_t(y * w + x)];
        for (int c = 0; c < 3; ++c)
            if (std::abs(got[size_t(c)] - want[size_t(c)]) > 1) {
                std::printf("  post %s at %d,%d: %d,%d,%d\n", what, x, y, got[0], got[1], got[2]);
                ok = false;
                return;
            }
    };
    DisplayOptions c;
    c.pixels = DisplayOptions::Pixels::kNearest;
    c.mask = 100;
    t.draw({255, 255, 255, 255}, 2, 2, 8, 8, c, w);
    colour("grille", 0, 0, {255, 0, 0});
    colour("grille", 1, 5, {0, 255, 0});
    colour("grille", 5, 2, {0, 0, 255});
    c.maskType = DisplayOptions::Mask::kSlot;
    t.draw({255, 255, 255, 255}, 2, 2, 8, 8, c, w);
    colour("slot", 0, 0, {255, 0, 0});
    colour("slot", 1, 3, {0, 0, 0});
    colour("slot", 4, 3, {0, 255, 0});
    colour("slot", 4, 1, {0, 0, 0});
    c.maskType = DisplayOptions::Mask::kShadow;
    t.draw({255, 255, 255, 255}, 2, 2, 8, 8, c, w);
    colour("shadow", 0, 0, {255, 0, 0});
    colour("shadow", 0, 1, {0, 255, 0});
    colour("shadow", 2, 1, {255, 0, 0});
    // Convergence of a whole pixel: one white pixel's red lands a pixel
    // right, its blue a pixel left, its green where it was.
    c.mask = 0;
    c.convergence = 100;
    t.draw({0, 255, 0, 0}, 4, 1, 8, 8, c, w);
    colour("convergence", 4, 4, {0, 0, 255});
    colour("convergence", 12, 4, {0, 255, 0});
    colour("convergence", 20, 4, {255, 0, 0});
    // Double-scanned: two beams a line, so the line's middle is between two.
    c.convergence = 0;
    c.scanlines = 100;
    px = t.draw({255, 255}, 1, 2, 8, 8, c, w, 2);
    if (!(px[size_t(2 * w)] > px[size_t(4 * w)] + 40 && px[size_t(6 * w)] > px[size_t(4 * w)] + 40)) {
        std::printf("  post double scan: %d, %d, %d\n", px[size_t(2 * w)], px[size_t(4 * w)], px[size_t(6 * w)]);
        ok = false;
    }
    // The vignette: the middle as it was, the corners dark.
    c.scanlines = 0;
    c.vignette = 100;
    px = t.draw({255, 255}, 2, 1, 32, 32, c, w);
    // As the basic tier has it: (0.5, 0.5) of 64x32 is 0.958 of the way past.
    near("vignette middle", px[size_t(16 * w + 32)], 255, 1);
    {
        const double u = 0.5 / 32 - 1;
        const double v = 0.5 / 16 - 1;
        const double past = std::clamp((std::sqrt(u * u + v * v) - 0.6) / (1.41421356 - 0.6), 0.0, 1.0);
        near("vignette corner", px[0], int(std::floor(255 * (1 - past * past) + 0.5)), 2);
    }
    // Curvature: the corners outside the tube, the middle and the edges'
    // middles as they were. Corners alone: rounded, the edges kept.
    c.vignette = 0;
    c.curvature = 100;
    px = t.draw({255, 255}, 2, 1, 32, 32, c, w);
    near("curved corner", px[0], 0, 1);
    near("curved middle", px[size_t(16 * w + 32)], 255, 1);
    near("curved edge", px[size_t(16 * w + 1)], 255, 1);
    c.curvature = 0;
    c.corners = 100;
    px = t.draw({255, 255}, 2, 1, 32, 32, c, w);
    near("rounded corner", px[0], 0, 1);
    near("rounded edge", px[size_t(16 * w + 1)], 255, 1);
    near("rounded top", px[32], 255, 1);
    // Glow: a white bar on black spreads either side, the same each way;
    // halation warmer than it's blue. None without either.
    {
        c.curvature = 0;
        c.corners = 0;
        std::vector<uint8_t> line(16 * 8, 0);
        for (int y = 0; y < 8; ++y)
            for (int x = 6; x < 10; ++x)
                line[size_t(y * 16 + x)] = 255;
        const auto at = [&](int x) { return t.colours[size_t(16 * w + x)]; };
        px = t.draw(line, 16, 8, 4, 4, c, w);
        near("no glow", at(44)[0], 0, 0);
        c.bloom = 100;
        px = t.draw(line, 16, 8, 4, 4, c, w);
        // The bar is 24 to 39; 46 and 17 are as far from it each way.
        const int right = at(46)[1];
        const int left = at(17)[1];
        if (right < 8 || std::abs(right - left) > 2 || at(62)[1] >= right || at(34)[1] != 255) {
            std::printf("  post bloom: %d, %d, far %d, line %d\n", left, right, at(62)[1], at(34)[1]);
            ok = false;
        }
        c.bloom = 0;
        c.halation = 100;
        px = t.draw(line, 16, 8, 4, 4, c, w);
        if (at(46)[0] < 8 || at(46)[0] <= at(46)[2] + 2) {
            std::printf("  post halation: %d,%d,%d\n", at(46)[0], at(46)[1], at(46)[2]);
            ok = false;
        }
        c.halation = 0;
    }
    // The source pass. Composite: a red bar's colour spreads across, a
    // white bar's brightness doesn't; neither moves far.
    {
        DisplayOptions s;
        s.pixels = DisplayOptions::Pixels::kNearest;
        s.composite = 100;
        std::vector<uint8_t> bars(16 * 8 * 4, 0);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 16; ++x) {
                uint8_t *p = &bars[size_t(y * 16 + x) * 4];
                p[3] = 255;
                if (x >= 2 && x < 5)
                    p[0] = 255;
                if (x >= 10 && x < 13)
                    p[0] = p[1] = p[2] = 255;
            }
        const auto at = [&](int x) { return t.colours[size_t(16 * w + x)]; };
        t.drawRgba(bars, 16, 8, 4, 4, s, w);
        // Picture pixel 6 is one right of the red bar; 9 one left of the white.
        if (at(26)[0] < 20 || at(38)[1] > 1 || at(38)[0] > 1 || at(62)[0] > 1) {
            std::printf("  post composite: next to red %d, next to white %d,%d, far %d\n", at(26)[0], at(38)[0],
                        at(38)[1], at(62)[0]);
            ok = false;
        }
        // Persistence: white, then black frames, each keeping 0.9 of the
        // last's light; a frame drawn again doesn't step.
        s.composite = 0;
        s.persistence = 100;
        const std::vector<uint8_t> white(16 * 8, 255);
        const std::vector<uint8_t> black(16 * 8, 0);
        const auto kept = [](double light) {
            return int(std::floor(
                255 * (light <= 0.0031308 ? light * 12.92 : 1.055 * maths::pow(light, 1 / 2.4) - 0.055) + 0.5));
        };
        t.draw(white, 16, 8, 4, 4, s, w);
        t.draw(black, 16, 8, 4, 4, s, w);
        near("persistence", at(30)[1], kept(0.9), 2);
        t.draw(black, 16, 8, 4, 4, s, w, 1, false);
        near("persistence again", at(30)[1], kept(0.9), 2);
        t.draw(black, 16, 8, 4, 4, s, w);
        near("persistence after two", at(30)[1], kept(0.81), 2);
        // Interlace: after white, a black frame's field is black, the other
        // field's lines half the white's light; the next frame the other way.
        s.persistence = 0;
        s.interlace = true;
        const auto line = [&](int row) { return t.colours[size_t((row * 4 + 2) * w + 30)][1]; };
        t.draw(white, 16, 8, 4, 4, s, w);
        t.draw(white, 16, 8, 4, 4, s, w);
        t.draw(black, 16, 8, 4, 4, s, w);
        const bool evenNow = line(0) == 0;
        if (line(0) + line(1) == 0 || std::abs(std::max(line(0), line(1)) - kept(0.5)) > 2 ||
            (line(2) == 0) != evenNow) {
            std::printf("  post interlace: %d, %d, %d\n", line(0), line(1), line(2));
            ok = false;
        }
        t.draw(black, 16, 8, 4, 4, s, w);
        if ((line(0) == 0) == evenNow) {
            std::printf("  post interlace field: %d, %d\n", line(0), line(1));
            ok = false;
        }
    }
    // The Voodoo look: a 32-bit picture, shaded and with a hard edge, as
    // the processor dithers it into 5:6:5 and glide::videoFilter shows it;
    // a frame already looked, or no look, as it is.
    {
        constexpr int kW = 32;
        constexpr int kH = 16;
        std::vector<uint8_t> rgba(size_t(kW) * kH * 4);
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                uint8_t *p = &rgba[size_t(y * kW + x) * 4];
                const bool edge = x >= 26;
                p[0] = uint8_t(edge ? 255 : 40 + x * 5);
                p[1] = uint8_t(edge ? 255 : 100 + y * 3 + x);
                p[2] = uint8_t(edge ? 255 : 200 - x * 4);
                p[3] = 255;
            }
        static constexpr int kOrder[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
        std::vector<uint16_t> drawn(size_t(kW) * kH);
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const double t = (kOrder[(y & 3) * 4 + (x & 3)] + 0.5) / 16;
                const uint8_t *p = &rgba[size_t(y * kW + x) * 4];
                const auto level = [&](int c, int steps) {
                    return std::min(int(std::floor(c / 255.0 * steps + t)), steps);
                };
                drawn[size_t(y * kW + x)] = uint16_t(level(p[0], 31) << 11 | level(p[1], 63) << 5 | level(p[2], 31));
            }
        glide::Pipeline::GammaTables identity{};
        for (auto &table : identity)
            for (size_t i = 0; i < table.size(); ++i)
                table[i] = uint8_t(i);
        Surface want;
        glide::videoFilter(drawn.data(), kW, kH, glide::kDither4x4, glide::kVideoFilterDelta, identity, want);
        DisplayOptions v;
        v.pixels = DisplayOptions::Pixels::kNearest;
        v.voodooLook = true;
        t.drawRgba(rgba, kW, kH, 2, 2, v, w);
        int worst = 0;
        bool changed = false;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                for (int ch = 0; ch < 3; ++ch) {
                    const int got = t.colours[size_t(2 * y * w + 2 * x)][size_t(ch)];
                    worst = std::max(worst, std::abs(got - int(want.row(y)[x * 4 + ch])));
                    changed = changed || got != rgba[size_t(y * kW + x) * 4 + size_t(ch)];
                }
        if (worst > 2 || !changed) {
            std::printf("  post voodoo look: %d levels from the filter's, %s\n", worst,
                        changed ? "changed" : "unchanged");
            ok = false;
        }
        const std::vector<std::array<int, 3>> looks = t.colours;
        DisplayOptions none = v;
        none.voodooLook = false;
        t.drawRgba(rgba, kW, kH, 2, 2, none, w);
        const std::vector<std::array<int, 3>> plain = t.colours;
        t.drawRgba(rgba, kW, kH, 2, 2, v, w, 1, true, nullptr, nullptr, true);
        int off = 0;
        for (size_t i = 0; i < plain.size() && i < t.colours.size(); ++i)
            for (size_t ch = 0; ch < 3; ++ch)
                off = std::max(off, std::abs(t.colours[i][ch] - plain[i][ch]));
        if (off > 1 || looks == plain) {
            std::printf("  post voodoo look on a looked frame: %d levels from none\n", off);
            ok = false;
        }
    }
    // The mouse through the same warp: a point the player sees near a
    // corner is the picture's point the tube shows there.
    {
        c.corners = 0;
        c.curvature = 100;
        SdlPresenter p;
        p.setPost(t.post.get());
        p.setPicture(64, 32);
        p.setOptions(c);
        SDL_SetRenderTarget(t.renderer, t.target);
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.x = 8;
        e.motion.y = 4;
        p.mapEvent(t.renderer, e);
        float u = 8.0f / 32 - 1;
        float v = 4.0f / 16 - 1;
        crt::warp(crt::bulge(100), u, v);
        if (std::abs(e.motion.x - (u + 1) * 32) > 0.01f || std::abs(e.motion.y - (v + 1) * 16) > 0.01f) {
            std::printf("  post mouse: %g,%g\n", double(e.motion.x), double(e.motion.y));
            ok = false;
        }
        float x = e.motion.x;
        float y = e.motion.y;
        p.bend(t.renderer, x, y, false);
        if (std::abs(x - 8) > 0.01f || std::abs(y - 4) > 0.01f) {
            std::printf("  post cursor: %g,%g\n", double(x), double(y));
            ok = false;
        }
        SDL_SetRenderTarget(t.renderer, nullptr);
    }
    // Edge smoothing with a mask (System::setFrameMask): the same steps,
    // white over black, on each half of a 64x32 picture, the right half
    // kept, as the processor's 2D. The mask is the picture's at half its
    // size, as a supersampled frame's is. The left's steps are smoothed;
    // the right's pixels are all as they were.
    {
        std::vector<uint8_t> rgba;
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 64; ++x) {
                const uint8_t v = 2 * y > (x % 32) + 8 ? 255 : 0;
                rgba.insert(rgba.end(), {v, v, v, 255});
            }
        SDL_Texture *mask = SDL_CreateTexture(t.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 32, 16);
        std::vector<uint32_t> words(32 * 16);
        for (size_t i = 0; i < words.size(); ++i)
            words[i] = i % 32 < 16 ? 0xffffffffu : 0xff000000u;
        if (mask)
            SDL_UpdateTexture(mask, nullptr, words.data(), 32 * 4);
        DisplayOptions none;
        none.pixels = DisplayOptions::Pixels::kNearest;
        const std::vector<int> px = t.drawRgba(rgba, 64, 32, 1, 1, none, w, 1, true, nullptr, mask);
        int smoothed = 0;
        int changed = 0;
        for (int y = 0; px.size() >= size_t(64 * 32) && y < 32; ++y)
            for (int x = 0; x < 64; ++x) {
                const int v = px[size_t(y * w + x)];
                if (x < 32)
                    smoothed += v > 8 && v < 247;
                else
                    changed += v != rgba[size_t(y * 64 + x) * 4];
            }
        if (!mask || smoothed < 10 || changed != 0) {
            std::printf("  post edge smoothing: %d smoothed, %d kept pixels changed\n", smoothed, changed);
            ok = false;
        }
        if (mask)
            SDL_DestroyTexture(mask);
    }
    // The launcher's look preview through the stage: the testbed's pattern
    // bent, its corners the tube's black, its middle lit.
    {
        SdlLookPreview preview(t.renderer, t.post.get(), nullptr);
        DisplayOptions look;
        look.curvature = 100;
        SDL_Texture *tex = preview.draw(look, 500, 64, 48);
        SDL_SetRenderTarget(t.renderer, tex);
        SDL_Surface *s = tex ? SDL_RenderReadPixels(t.renderer, nullptr) : nullptr;
        SDL_SetRenderTarget(t.renderer, nullptr);
        std::array<uint8_t, 3> corner{};
        std::array<uint8_t, 3> middle{};
        uint8_t a = 0;
        if (s) {
            SDL_ReadSurfacePixel(s, 0, 0, &corner[0], &corner[1], &corner[2], &a);
            SDL_ReadSurfacePixel(s, 32, 24, &middle[0], &middle[1], &middle[2], &a);
        }
        if (!s || corner[0] + corner[1] + corner[2] != 0 || middle[0] + middle[1] + middle[2] < 30) {
            std::printf("  post preview: corner %d, middle %d\n", corner[0] + corner[1] + corner[2],
                        middle[0] + middle[1] + middle[2]);
            ok = false;
        }
        SDL_DestroySurface(s);
    }
    std::printf("post: %s\n", ok ? "ok" : "failed");
    return ok;
}

// The GPU's palette lookup gives each index its colour exactly, sees a
// change to the palette, and makes the same picture through the post
// stage as the processor's expansion.
bool checkPalette() {
    PostTarget t;
    if (!t.post) {
        std::fprintf(stderr, "palette: no post stage: %s\n", SDL_GetError());
        return false;
    }
    bool ok = SdlIndexedPicture::native(t.renderer);
    if (!ok)
        std::printf("  palette: the GPU renderer doesn't take 8-bit textures\n");
    // Each colour's red, green and blue unlike its neighbours' and each other's.
    std::array<Color, 256> palette{};
    for (int i = 0; i < 256; ++i)
        palette[static_cast<size_t>(i)] = {static_cast<uint8_t>(i), static_cast<uint8_t>((i * 37) & 255),
                                           static_cast<uint8_t>(255 - ((i * 11) & 255))};
    Surface frame;
    frame.create(16, 16, PixelFormat::kCLUT8);
    for (int i = 0; i < 256; ++i)
        frame.pixels[static_cast<size_t>(i)] = static_cast<uint8_t>((i * 7) & 255);
    const auto expanded = [&] {
        std::vector<uint8_t> rgba;
        for (uint8_t i : frame.pixels)
            rgba.insert(rgba.end(), {palette[i].r, palette[i].g, palette[i].b, 255});
        return rgba;
    };
    SdlIndexedPicture indexed(t.renderer, 16, 16);
    SDL_Texture *picture = SDL_CreateTexture(t.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 16, 16);
    SDL_SetTextureScaleMode(picture, SDL_SCALEMODE_NEAREST);
    const auto lookedUp = [&](const char *what) {
        if (!indexed.draw(frame, picture)) {
            std::printf("  palette %s: not drawn: %s\n", what, SDL_GetError());
            ok = false;
            return;
        }
        SDL_SetRenderTarget(t.renderer, picture);
        SDL_Surface *s = SDL_RenderReadPixels(t.renderer, nullptr);
        SDL_SetRenderTarget(t.renderer, nullptr);
        const std::vector<uint8_t> want = expanded();
        int wrong = 0;
        for (int i = 0; s && i < 256; ++i) {
            std::array<uint8_t, 4> got{};
            SDL_ReadSurfacePixel(s, i % 16, i / 16, &got[0], &got[1], &got[2], &got[3]);
            if (std::memcmp(got.data(), want.data() + i * 4, 3) != 0)
                ++wrong;
        }
        if (!s || wrong) {
            std::printf("  palette %s: %d of 256 pixels not their colour\n", what, wrong);
            ok = false;
        }
        SDL_DestroySurface(s);
    };
    indexed.setColors(palette.data(), 0, 256);
    lookedUp("lookup");
    palette[7] = {255, 255, 255};
    palette[200] = {1, 2, 3};
    indexed.setColors(&palette[7], 7, 1);
    indexed.setColors(&palette[200], 200, 1);
    lookedUp("change");

    // Through the post stage, with a look, beside the processor's expansion.
    DisplayOptions look;
    look.scanlines = 50;
    look.brightness = 150;
    int w = 0;
    const std::vector<int> cpu = t.drawRgba(expanded(), 16, 16, 2, 2, look, w);
    const std::vector<std::array<int, 3>> cpuColours = t.colours;
    SDL_SetRenderTarget(t.renderer, t.target);
    SDL_SetRenderDrawColor(t.renderer, 0, 0, 0, 255);
    SDL_RenderClear(t.renderer);
    const SDL_FRect source{0, 0, 16, 16};
    const SDL_FRect dest{0, 0, 32, 32};
    t.post->draw(t.renderer, picture, source, dest, look, {1, 1, true});
    SDL_Surface *s = SDL_RenderReadPixels(t.renderer, nullptr);
    SDL_SetRenderTarget(t.renderer, nullptr);
    int differ = 0;
    for (int y = 0; s && y < s->h; ++y)
        for (int x = 0; x < s->w; ++x) {
            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
            uint8_t a = 0;
            SDL_ReadSurfacePixel(s, x, y, &r, &g, &b, &a);
            const std::array<int, 3> &c = cpuColours[static_cast<size_t>(y * s->w + x)];
            if (c[0] != r || c[1] != g || c[2] != b)
                ++differ;
        }
    if (!s || cpu.empty() || differ) {
        std::printf("  palette post: %d pixels unlike the processor's\n", differ);
        ok = false;
    }
    SDL_DestroySurface(s);
    SDL_DestroyTexture(picture);
    std::printf("palette: %s\n", ok ? "ok" : "failed");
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
                            {"render-check-gamma", drawGammaFrame, gammaProbes()}};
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
    // Needs no reference: it compares two ways to the same window, in each
    // of the ways its pixels can be scaled.
    if (!update) {
        if (!outDir.empty()) {
            std::error_code ec;
            std::filesystem::create_directories(outDir, ec);
        }
        const std::pair<DisplayOptions::Pixels, const char *> modes[] = {
            {DisplayOptions::Pixels::kSharp, "sharp"},
            {DisplayOptions::Pixels::kNearest, "nearest"},
            {DisplayOptions::Pixels::kSmooth, "smooth"},
            {DisplayOptions::Pixels::kPrescaled, "prescaled"}};
        for (const auto &[pixels, mode] : modes) {
            DisplayOptions options;
            options.pixels = pixels;
            system.setDisplayOptions(options);
            if (Error err = system.init3D(kWidth, kHeight, r)) {
                std::fprintf(stderr, "%s\n", err.message.c_str());
                return 1;
            }
            auto *gpu = dynamic_cast<SdlGpuRenderer *>(r);
            if (!gpu) {
                std::fprintf(stderr, "overlay: the renderer isn't SDL's GPU one\n");
                return 1;
            }
            ok = checkOverlays(system, *gpu, mode, outDir) && ok;
            ok = checkComposed(system, *gpu, mode) && ok;
            ok = checkGamePicture(system, *gpu) && ok;
            // Drawing alone, the same in every mode the frame is shown with.
            if (pixels == modes[0].first)
                ok = checkGraphics(system, *gpu) && ok;
        }
        ok = checkScaled(system, false) && ok;
        ok = checkScaled(system, true) && ok;
        ok = checkRenderScale(system) && ok;
        ok = checkPost() && ok;
        ok = checkPalette() && ok;
    }
    std::printf(update ? "References written.\n" : ok ? "All checks passed.\n" : "Some checks failed.\n");
    return ok || update ? 0 : 1;
}

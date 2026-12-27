// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// gfx::Renderer3D's texture stages, render targets, full-screen passes and
// copies of what's drawn (graphics/gfx3d.h): gfx::combine() against
// Direct3D's texture operations, then scenes made up here drawn through
// the SDL GPU backend, their pixels checked against what the operations
// give. Without a GPU (no device with Vulkan or Metal) the GPU cases say
// so and pass. They draw with SDL's offscreen video driver unless
// SDL_VIDEODRIVER names another, so no display is needed.

#include "backends/platform/sdl3/sdl_system.h"
#include "graphics/gfx3d.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using gfx::StageOp;

constexpr int kSize = 64;

struct Rgba {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

// Pixels of a w x h target to clip space: x right, y down, z as given.
gfx::Mat4 pixels(int w, int h) {
    gfx::Mat4 m{};
    m[0] = 2.0f / float(w);
    m[5] = -2.0f / float(h);
    m[10] = 1;
    m[12] = -1;
    m[13] = 1;
    m[15] = 1;
    return m;
}

bool near(float a, float b) {
    return std::fabs(a - b) < 1e-6f;
}

void testCombine() {
    const std::array<float, 4> c{0.5f, 0.25f, 1.0f, 0.5f};
    const std::array<float, 4> t{0.5f, 1.0f, 0.25f, 0.25f};
    auto rgb = [&](StageOp op) { return gfx::combine({0, op, StageOp::kCurrent, false}, c, t); };
    CHECK(near(rgb(StageOp::kCurrent)[0], 0.5f) && near(rgb(StageOp::kCurrent)[3], 0.5f));
    CHECK(near(rgb(StageOp::kTexture)[1], 1.0f));
    CHECK(near(rgb(StageOp::kModulate)[0], 0.25f) && near(rgb(StageOp::kModulate)[2], 0.25f));
    CHECK(near(rgb(StageOp::kModulate2x)[1], 0.5f));
    CHECK(near(rgb(StageOp::kModulate4x)[0], 1.0f));                               // 0.25 x 4
    CHECK(near(rgb(StageOp::kAdd)[0], 1.0f) && near(rgb(StageOp::kAdd)[2], 1.0f)); // 1.25 clamped
    CHECK(near(rgb(StageOp::kAddSigned)[1], 0.75f) && near(rgb(StageOp::kAddSigned)[0], 0.5f));
    CHECK(near(rgb(StageOp::kBlendTextureAlpha)[0], 0.5f) && near(rgb(StageOp::kBlendTextureAlpha)[1], 0.4375f));
    CHECK(near(rgb(StageOp::kBlendCurrentAlpha)[1], 0.625f));
    // The alpha by its own operation, the colour's leaving it be.
    const auto a = gfx::combine({0, StageOp::kCurrent, StageOp::kModulate, false}, c, t);
    CHECK(near(a[3], 0.125f) && near(a[0], 0.5f));
    // Results below 0 are clamped too.
    const auto low = gfx::combine({0, StageOp::kAddSigned, StageOp::kCurrent, false}, {0, 0, 0, 1}, {0, 0, 0, 1});
    CHECK(near(low[0], 0.0f));
}

void testFullScreenQuad() {
    std::vector<gfx::Vertex> v;
    std::vector<uint32_t> idx;
    gfx::fullScreenQuad(v, idx);
    CHECK(v.size() == 4 && idx.size() == 6);
    if (v.size() != 4 || idx.size() != 6)
        return;
    // The top left of clip space (y up) is (0, 0) of the texture, in both sets.
    bool topLeft = false;
    for (const gfx::Vertex &x : v) {
        CHECK(std::fabs(x.pos[0]) == 1 && std::fabs(x.pos[1]) == 1 && x.pos[2] == 0);
        CHECK(x.uv[0] == (x.pos[0] + 1) / 2 && x.uv[1] == (1 - x.pos[1]) / 2);
        CHECK(x.uv2[0] == x.uv[0] && x.uv2[1] == x.uv[1] && x.color[0] == 255 && x.color[3] == 255);
        topLeft = topLeft || (x.pos[0] == -1 && x.pos[1] == 1 && x.uv[0] == 0 && x.uv[1] == 0);
    }
    CHECK(topLeft);
    // Both triangles counter-clockwise, so culling back faces keeps them.
    for (size_t t = 0; t < 6; t += 3) {
        const float *a = v[idx[t]].pos;
        const float *b = v[idx[t + 1]].pos;
        const float *c = v[idx[t + 2]].pos;
        CHECK((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0);
    }
}

// A renderer of nothing but Renderer3D's own defaults.
class Bare : public gfx::Renderer3D {
public:
    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &out) override {
        out = 1;
        return {};
    }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = 1;
        return {};
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = 1;
        return {};
    }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return {}; }
    void destroyMesh(gfx::MeshId) override {}
    int width() const override { return 1; }
    int height() const override { return 1; }
    std::string deviceName() const override { return "bare"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &) override {}
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override {}
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }
};

// An engine's renderer of its own, made before render targets, still
// works: it has none, and says so.
void testDefaults() {
    Bare r;
    CHECK(!r.hasRenderTargets());
    gfx::TextureId id = 7;
    CHECK(bool(r.createRenderTarget(16, 16, {}, id)));
    CHECK(id == 0);
    r.setRenderTarget(0);
    r.copyTarget(0);
    const gfx::DrawCall call;
    for (const gfx::TextureStage &s : call.stages)
        CHECK(s.color == StageOp::kCurrent && s.texture == 0);
}

// The SDL backend on whatever GPU there is, or none.
class Gpu {
public:
    Gpu() {
        if (!std::getenv("SDL_VIDEODRIVER"))
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        _system = std::make_unique<SdlSystem>();
        if (Error err = _system->init())
            _why = err.message;
        else if (Error err3 = _system->init3D(kSize, kSize, _r))
            _why = err3.message;
    }
    gfx::Renderer3D *renderer() const { return _r; }
    const std::string &why() const { return _why; }

    gfx::TextureId texture(int w, int h, const std::vector<Rgba> &px, bool nearest = true) {
        gfx::TextureParams p;
        p.mipmaps = false;
        p.clamp = true;
        p.nearest = nearest;
        gfx::TextureId id = 0;
        CHECK(!_r->createTexture(w, h, reinterpret_cast<const uint8_t *>(px.data()), p, id));
        return id;
    }
    // A rectangle in pixels at depth z, of one colour, texture coordinates
    // (u0, v0) to (u1, v1), and uv2 all (s, t).
    gfx::MeshId quad(float x0, float y0, float x1, float y1, float z, Rgba c = {255, 255, 255, 255}, float u0 = 0,
                     float v0 = 0, float u1 = 1, float v1 = 1, float s = 0, float t = 0) {
        const float xs[4] = {x0, x1, x1, x0};
        const float ys[4] = {y0, y0, y1, y1};
        const float us[4] = {u0, u1, u1, u0};
        const float vs[4] = {v0, v0, v1, v1};
        std::vector<gfx::Vertex> v(4);
        for (size_t i = 0; i < 4; ++i)
            v[i] = {{xs[i], ys[i], z}, {us[i], vs[i]}, {s, t}, {0, 0, 1}, {c.r, c.g, c.b, c.a}};
        gfx::MeshId id = 0;
        CHECK(!_r->createMesh(v, {0, 1, 2, 0, 2, 3}, id));
        return id;
    }
    static gfx::DrawCall call(gfx::MeshId mesh, gfx::TextureId texture = 0) {
        gfx::DrawCall c;
        c.mesh = mesh;
        c.indexCount = 6;
        c.texture = texture;
        c.rgbSource = c.alphaSource = gfx::ColorSource::kVertex;
        c.state.cull = gfx::Cull::kNone;
        return c;
    }
    // The frame `draw` draws, read back.
    template<typename F>
    std::vector<uint8_t> frame(F draw) {
        _r->captureNextFrame();
        _r->beginFrame(pixels(kSize, kSize), {0, 0, -1}, Color{16, 16, 16});
        draw();
        _r->endFrame(nullptr);
        std::vector<uint8_t> rgba;
        CHECK(_r->takeCapture(rgba) && rgba.size() == size_t(kSize) * kSize * 4);
        rgba.resize(size_t(kSize) * kSize * 4);
        return rgba;
    }

private:
    std::unique_ptr<SdlSystem> _system;
    gfx::Renderer3D *_r = nullptr;
    std::string _why;
};

// Whether the pixel at (x, y) is within `tolerance` of `want` (alpha too
// when `alpha`), saying what it is if not.
bool pixel(const std::vector<uint8_t> &rgba, int x, int y, Rgba want, const char *what, int tolerance = 2,
           bool alpha = false) {
    const uint8_t *p = &rgba[(size_t(y) * kSize + size_t(x)) * 4];
    const int d = std::max({std::abs(p[0] - want.r), std::abs(p[1] - want.g), std::abs(p[2] - want.b),
                            alpha ? std::abs(p[3] - want.a) : 0});
    if (d <= tolerance)
        return true;
    std::fprintf(stderr, "renderer3d: %s at (%d, %d): got %d %d %d %d, want %d %d %d %d\n", what, x, y, p[0], p[1],
                 p[2], p[3], want.r, want.g, want.b, want.a);
    return false;
}

// What combine() makes of two 8-bit colours, as 8 bits.
Rgba expect(const gfx::TextureStage &s, Rgba c, Rgba t) {
    auto f = [](Rgba x) { return std::array<float, 4>{x.r / 255.0f, x.g / 255.0f, x.b / 255.0f, x.a / 255.0f}; };
    const auto o = gfx::combine(s, f(c), f(t));
    auto b = [](float v) { return uint8_t(std::lround(v * 255)); };
    return {b(o[0]), b(o[1]), b(o[2]), b(o[3])};
}

// Each operation in a 16-pixel cell: a texture times the vertices' colour,
// then the stages.
void testStages(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    const Rgba base{200, 100, 50, 255};
    const Rgba other{128, 255, 64, 128};
    const gfx::TextureId a = gpu.texture(1, 1, {base});
    const gfx::TextureId b = gpu.texture(1, 1, {other});
    // Red on the left, green on the right: sampled at uv2's (0.75, 0.5).
    const gfx::TextureId split = gpu.texture(2, 1, {{255, 0, 0, 255}, {0, 255, 0, 255}});
    const gfx::TextureId grey = gpu.texture(1, 1, {{64, 64, 64, 255}});
    struct Cell {
        const char *what;
        std::array<gfx::TextureStage, 3> stages;
    };
    const Cell cells[] = {
        {"modulate", {{{b, StageOp::kModulate, StageOp::kCurrent, false}}}},
        {"modulate 2x", {{{b, StageOp::kModulate2x, StageOp::kCurrent, false}}}},
        {"add", {{{b, StageOp::kAdd, StageOp::kCurrent, false}}}},
        {"add signed", {{{b, StageOp::kAddSigned, StageOp::kCurrent, false}}}},
        {"blend by the texture's alpha", {{{b, StageOp::kBlendTextureAlpha, StageOp::kCurrent, false}}}},
        {"the alpha modulated", {{{b, StageOp::kCurrent, StageOp::kModulate, false}}}},
        {"three stages",
         {{{b, StageOp::kModulate, StageOp::kCurrent, false},
           {grey, StageOp::kAdd, StageOp::kCurrent, false},
           {b, StageOp::kModulate4x, StageOp::kTexture, false}}}},
        {"a stage after an unused one is unused",
         {{{b, StageOp::kCurrent, StageOp::kCurrent, false}, {grey, StageOp::kAdd, StageOp::kCurrent, false}}}},
    };
    const Rgba vertex{255, 128, 255, 255};
    const auto got = gpu.frame([&] {
        int i = 0;
        for (const Cell &c : cells) {
            const float x = float(i % 4 * 16);
            const float y = float(i / 4 * 16);
            gfx::DrawCall call = Gpu::call(gpu.quad(x, y, x + 16, y + 16, 0.5f, vertex), a);
            std::copy(c.stages.begin(), c.stages.end(), call.stages.begin());
            r.draw(call);
            ++i;
        }
        // The second coordinates, a nearest texture's right texel.
        gfx::DrawCall call =
            Gpu::call(gpu.quad(0, 32, 16, 48, 0.5f, {255, 255, 255, 255}, 0.25f, 0.5f, 0.25f, 0.5f, 0.75f, 0.5f));
        call.stages[0] = {split, StageOp::kTexture, StageOp::kCurrent, true};
        r.draw(call);
        // And the first, its left one.
        call = Gpu::call(gpu.quad(16, 32, 32, 48, 0.5f, {255, 255, 255, 255}, 0.25f, 0.5f, 0.25f, 0.5f, 0.75f, 0.5f));
        call.stages[0] = {split, StageOp::kTexture, StageOp::kCurrent, false};
        r.draw(call);
        // No stages: texture x colour, as ever.
        r.draw(Gpu::call(gpu.quad(32, 32, 48, 48, 0.5f, vertex), a));
    });
    const Rgba first{200, 50, 50, 255}; // base x vertex, rounded as the GPU does
    int i = 0;
    for (const Cell &c : cells) {
        Rgba want = first;
        for (const gfx::TextureStage &s : c.stages) {
            if (s.color == StageOp::kCurrent)
                break;
            want = expect(s, want, s.texture == grey ? Rgba{64, 64, 64, 255} : other);
        }
        CHECK(pixel(got, i % 4 * 16 + 8, i / 4 * 16 + 8, want, c.what, 3, true));
        ++i;
    }
    CHECK(pixel(got, 8, 40, {0, 255, 0, 255}, "the second coordinates"));
    CHECK(pixel(got, 24, 40, {255, 0, 0, 255}, "the first coordinates"));
    CHECK(pixel(got, 40, 40, first, "no stages"));
    for (gfx::TextureId t : {a, b, split, grey})
        r.destroyTexture(t);
}

// A scene drawn into a render target with its own depth, shown in the
// frame; the target halved by a full-screen pass into another; the
// frame's depth kept while drawing elsewhere; and a copy of the frame.
void testTargets(Gpu &gpu, int samples) {
    gfx::Renderer3D &r = *gpu.renderer();
    r.setMultisampling(samples);
    gfx::TextureId scene = 0;
    gfx::TextureId half = 0;
    gfx::TextureId copy = 0;
    gfx::RenderTargetParams nearest;
    nearest.nearest = true;
    CHECK(!r.createRenderTarget(32, 32, nearest, scene));
    gfx::RenderTargetParams flat = nearest;
    flat.depth = false;
    CHECK(!r.createRenderTarget(16, 16, flat, half));
    CHECK(!r.createRenderTarget(kSize, kSize, nearest, copy));
    std::vector<gfx::Vertex> fv;
    std::vector<uint32_t> fi;
    gfx::fullScreenQuad(fv, fi);
    gfx::MeshId full = 0;
    CHECK(!r.createMesh(fv, fi, full));
    const auto got = gpu.frame([&] {
        // The frame's near yellow, before the targets.
        r.draw(Gpu::call(gpu.quad(0, 32, 32, 64, 0.2f, {255, 255, 0, 255})));
        const Color blue{0, 0, 255};
        r.setRenderTarget(scene, &blue);
        r.setView(pixels(32, 32), {0, 0, -1});
        // Red near on the left, then green far over all of it, on the
        // right of the blue: depth tested in the target.
        r.draw(Gpu::call(gpu.quad(0, 0, 16, 32, 0.2f, {255, 0, 0, 255})));
        r.draw(Gpu::call(gpu.quad(0, 0, 32, 16, 0.8f, {0, 255, 0, 255})));
        const Color black{0, 0, 0};
        r.setRenderTarget(half, &black);
        r.setView(gfx::identity(), {0, 0, -1});
        gfx::DrawCall pass = Gpu::call(full, scene);
        pass.rgbSource = pass.alphaSource = gfx::ColorSource::kConstant;
        pass.color = {0.5f, 0.5f, 0.5f, 1};
        pass.state.depthTest = pass.state.depthWrite = false;
        r.draw(pass);
        r.setRenderTarget(0);
        r.setView(pixels(kSize, kSize), {0, 0, -1});
        r.draw(Gpu::call(gpu.quad(0, 0, 32, 32, 0.5f), scene));
        r.draw(Gpu::call(gpu.quad(32, 0, 64, 32, 0.5f), half));
        // Farther than the yellow drawn before: hidden by it.
        r.draw(Gpu::call(gpu.quad(0, 32, 32, 64, 0.8f, {255, 0, 255, 255})));
        // Cyan, copied, painted over white, then the copy's lower half
        // drawn back over the lower half.
        r.draw(Gpu::call(gpu.quad(32, 32, 64, 64, 0.5f, {0, 255, 255, 255})));
        r.copyTarget(copy);
        gfx::DrawCall white = Gpu::call(gpu.quad(32, 32, 64, 64, 0.1f));
        white.state.depthTest = false;
        r.draw(white);
        gfx::DrawCall back = Gpu::call(gpu.quad(32, 48, 64, 64, 0.1f, {255, 255, 255, 255}, 0.5f, 0.75f, 1, 1), copy);
        back.state.depthTest = false;
        r.draw(back);
    });
    const std::string n = " (" + std::to_string(samples) + " samples)";
    CHECK(pixel(got, 8, 24, {255, 0, 0, 255}, ("a target: near red kept" + n).c_str()));
    CHECK(pixel(got, 24, 8, {0, 255, 0, 255}, ("a target: far green where nothing nearer" + n).c_str()));
    CHECK(pixel(got, 24, 24, {0, 0, 255, 255}, ("a target: cleared blue" + n).c_str()));
    CHECK(pixel(got, 36, 28, {128, 0, 0, 255}, ("a full-screen pass: red halved" + n).c_str()));
    CHECK(pixel(got, 60, 4, {0, 128, 0, 255}, ("a full-screen pass: green halved" + n).c_str()));
    CHECK(pixel(got, 60, 28, {0, 0, 128, 255}, ("a full-screen pass: blue halved" + n).c_str()));
    CHECK(pixel(got, 16, 48, {255, 255, 0, 255}, ("the frame's depth kept" + n).c_str()));
    CHECK(pixel(got, 48, 40, {255, 255, 255, 255}, ("over the copy" + n).c_str()));
    CHECK(pixel(got, 48, 56, {0, 255, 255, 255}, ("the copy" + n).c_str()));
    r.destroyMesh(full);
    for (gfx::TextureId t : {scene, half, copy})
        r.destroyTexture(t);
    r.setMultisampling(1);
}

void testGpu() {
    Gpu gpu;
    if (!gpu.renderer()) {
        std::printf("renderer3d: no GPU here (%s); skipped\n", gpu.why().c_str());
        return;
    }
    std::printf("renderer3d: %s\n", gpu.renderer()->deviceName().c_str());
    CHECK(gpu.renderer()->hasRenderTargets());
    testStages(gpu);
    testTargets(gpu, 1);
    testTargets(gpu, 4);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.renderer3d",
                                        {
                                            {"combine", [](const auto &) { testCombine(); }},
                                            {"full-screen quad", [](const auto &) { testFullScreenQuad(); }},
                                            {"defaults", [](const auto &) { testDefaults(); }},
                                            {"gpu", [](const auto &) { testGpu(); }},
                                        });

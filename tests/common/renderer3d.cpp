// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// gfx::Renderer3D's texture stages, render targets, full-screen passes,
// copies of what's drawn, textures given as they're stored, tangent
// frames, programs and stencil functions (graphics/gfx3d.h):
// gfx::combine() against Direct3D's texture operations, gfx::
// computeTangents and gfx::checkProgram, then scenes made up here drawn
// through the SDL GPU backend, their pixels checked against what the
// operations, the CPU's decoding of blocks and the programs give. Without a GPU (no device with Vulkan or Metal) the GPU cases say
// so and pass. They draw with SDL's offscreen video driver unless
// SDL_VIDEODRIVER names another, so no display is needed.

#include "backends/graphics/sdl3/sdl_gpu.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "devtools/probe_program.h"
#include "graphics/bc_decode.h"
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
    auto rgb = [&](StageOp op) { return gfx::combine({0, op, StageOp::kCurrent}, c, t); };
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
    const auto a = gfx::combine({0, StageOp::kCurrent, StageOp::kModulate}, c, t);
    CHECK(near(a[3], 0.125f) && near(a[0], 0.5f));
    // Results below 0 are clamped too.
    const auto low = gfx::combine({0, StageOp::kAddSigned, StageOp::kCurrent}, {0, 0, 0, 1}, {0, 0, 0, 1});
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

bool nearVec(const float *v, float x, float y, float z) {
    return std::fabs(v[0] - x) < 1e-5f && std::fabs(v[1] - y) < 1e-5f && std::fabs(v[2] - z) < 1e-5f;
}

// A unit square in the XY plane facing +Z, its u along +X (or -X when
// `mirrored`) and v down from +Y, as textures run down their rows.
std::vector<gfx::Vertex> square(bool mirrored, const gfx::Vec3 &normal = {0, 0, 1}) {
    const float xs[4] = {0, 1, 1, 0};
    const float ys[4] = {0, 0, 1, 1};
    std::vector<gfx::Vertex> v(4);
    for (size_t i = 0; i < 4; ++i)
        v[i] = {{xs[i], ys[i], 0},
                {mirrored ? 1 - xs[i] : xs[i], 1 - ys[i]},
                {0, 0},
                {normal[0], normal[1], normal[2]},
                {255, 255, 255, 255}};
    return v;
}

void testTangents() {
    const std::vector<uint32_t> idx{0, 1, 2, 0, 2, 3};
    std::vector<gfx::Tangent> t = gfx::computeTangents(square(false), idx);
    CHECK(t.size() == 4);
    for (const gfx::Tangent &x : t)
        CHECK(nearVec(x.tangent, 1, 0, 0) && nearVec(x.binormal, 0, -1, 0));
    // Mirrored, the tangent turns round; the binormal stays where v runs.
    t = gfx::computeTangents(square(true), idx);
    for (const gfx::Tangent &x : t)
        CHECK(nearVec(x.tangent, -1, 0, 0) && nearVec(x.binormal, 0, -1, 0));
    // A normal leaning: both made perpendicular to it, unit length.
    const float s = std::sqrt(0.5f);
    t = gfx::computeTangents(square(false, {s, 0, s}), idx);
    for (const gfx::Tangent &x : t) {
        CHECK(nearVec(x.tangent, s, 0, -s));
        CHECK(nearVec(x.binormal, 0, -1, 0));
    }
    // No area in texture space, an index past the end, a vertex no
    // triangle uses: a direction perpendicular to the normal all the same.
    std::vector<gfx::Vertex> v = square(false);
    for (gfx::Vertex &x : v)
        x.uv[0] = x.uv[1] = 0.5f;
    v.push_back(v[0]);
    t = gfx::computeTangents(v, {0, 1, 2, 0, 2, 9});
    CHECK(t.size() == 5);
    for (const gfx::Tangent &x : t) {
        const float len = x.tangent[0] * x.tangent[0] + x.tangent[1] * x.tangent[1] + x.tangent[2] * x.tangent[2];
        CHECK(std::fabs(len - 1) < 1e-5f && std::fabs(x.tangent[2]) < 1e-6f);
        CHECK(nearVec(x.binormal, -x.tangent[1], x.tangent[0], 0)); // the normal across the tangent
    }
    CHECK(gfx::computeTangents({}, {}).empty());
}

// The probe program's shaders as they are, and changed so that each of
// checkProgram's refusals turns up.
void testCheckProgram() {
    CHECK(!gfx::checkProgram(probe::desc(true)));
    CHECK(!gfx::checkProgram(probe::desc(false)));
    auto refused = [](const gfx::ProgramDesc &d, const char *what) {
        const Error err = gfx::checkProgram(d);
        if (err)
            std::printf("renderer3d: %s refused: %s\n", what, err.message.c_str());
        else
            std::fprintf(stderr, "renderer3d: %s not refused\n", what);
        return bool(err);
    };
    gfx::ProgramDesc d = probe::desc(true);
    d.tangents = false;
    CHECK(refused(d, "tangents read but not described"));
    d = probe::desc(true);
    d.samplers.pop_back();
    CHECK(refused(d, "three samplers described of four"));
    d.samplers.push_back(gfx::TextureType::k2D);
    d.samplers.push_back(gfx::TextureType::k2D);
    CHECK(refused(d, "five samplers"));
    d = probe::desc(true);
    d.samplers[1] = gfx::TextureType::k2D;
    CHECK(refused(d, "a cube described as 2D"));
    d = probe::desc(true);
    d.fragmentUniformBytes = 32;
    CHECK(refused(d, "a fragment block bigger than described"));
    d = probe::desc(true);
    d.vertexUniformBytes = 0;
    CHECK(refused(d, "a vertex block not described"));
    d = probe::desc(true);
    d.vertexUniformBytes = gfx::kMaxProgramUniformBytes + 16;
    CHECK(refused(d, "too many uniforms"));
    d = probe::desc(true);
    d.fragment.msl = nullptr;
    CHECK(refused(d, "no Metal source"));
    d = probe::desc(true);
    std::swap(d.vertex, d.fragment);
    CHECK(refused(d, "the stages swapped"));
    // Bytes that aren't SPIR-V, cut short, and a word count past the end.
    const std::vector<uint8_t> code(probe::shaders::kProbeFragmentSpirv,
                                    probe::shaders::kProbeFragmentSpirv + sizeof(probe::shaders::kProbeFragmentSpirv));
    std::vector<uint8_t> bad = code;
    bad[0] ^= 0xff;
    d = probe::desc(true);
    d.fragment.spirv = bad.data();
    CHECK(refused(d, "no magic number"));
    d.fragment.spirv = code.data();
    d.fragment.spirvSize = 18;
    CHECK(refused(d, "18 bytes"));
    bad = code;
    bad[bad.size() - 2] = 5; // the last instruction's word count, past the end
    d.fragment.spirv = bad.data();
    d.fragment.spirvSize = bad.size();
    CHECK(refused(d, "the last instruction cut short"));
}

// A renderer of nothing but Renderer3D's own defaults.
class Bare : public gfx::Renderer3D {
public:
    Error createTexture(int w, int h, const uint8_t *rgba, const gfx::TextureParams &params,
                        gfx::TextureId &out) override {
        made.assign(rgba, rgba + size_t(w) * size_t(h) * 4);
        madeParams = params;
        out = 1;
        return {};
    }
    std::vector<uint8_t> made; // the last texture's pixels
    gfx::TextureParams madeParams;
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
        CHECK(s.color == StageOp::kCurrent && s.texture == 0 && s.coord == gfx::StageCoord::kUv);
    CHECK(gfx::RenderTargetParams{}.format == gfx::TextureFormat::kRgba8);

    // Textures given as they're stored: a 2D one of blocks decoded for the
    // renderer's own createTexture, mipmaps made again, clamped if u or v
    // is; the other types and formats refused.
    gfx::Renderer3D &base = r;
    gfx::TextureDesc d;
    d.format = gfx::TextureFormat::kBc1;
    d.width = 4, d.height = 4, d.levels = 2;
    d.v = gfx::Address::kClamp;
    d.u = gfx::Address::kMirror;
    const uint8_t red[8] = {0x00, 0xf8, 0, 0, 0, 0, 0, 0};
    const uint8_t blue[8] = {0x1f, 0, 0, 0, 0, 0, 0, 0};
    id = 0;
    CHECK(!base.createTexture(d, {red, blue}, id) && id == 1);
    CHECK(r.made.size() == 64 && r.made[0] == 255 && r.made[2] == 0 && r.made[63] == 255);
    CHECK(r.madeParams.clamp && r.madeParams.mipmaps);
    d.levels = 1;
    d.v = gfx::Address::kWrap;
    CHECK(!base.createTexture(d, {red}, id) && !r.madeParams.clamp && !r.madeParams.mipmaps);
    CHECK(bool(base.createTexture(d, {red, blue}, id)) && id == 0); // more levels than said
    d.format = gfx::TextureFormat::kR32Float;
    CHECK(bool(base.createTexture(d, {red}, id)));
    d.format = gfx::TextureFormat::kRgba8;
    d.type = gfx::TextureType::kCube;
    CHECK(bool(base.createTexture(d, std::vector<const uint8_t *>(6, red), id)));

    // No programs; a mesh's tangents left out, but counted.
    CHECK(!r.hasPrograms());
    gfx::ProgramId program = 7;
    CHECK(bool(r.createProgram(probe::desc(true), program)) && program == 0);
    r.destroyProgram(0);
    const std::vector<gfx::Vertex> v = square(false);
    gfx::MeshId mesh = 0;
    CHECK(!base.createMesh(v, {0, 1, 2}, gfx::computeTangents(v, {0, 1, 2}), mesh) && mesh == 1);
    CHECK(bool(base.createMesh(v, {0, 1, 2}, {}, mesh)) && mesh == 0);
    CHECK(bool(base.setMeshVertices(1, v, {})));
    CHECK(!call.program && call.vertexUniforms.empty() && call.fragmentUniforms.empty() && !call.stencil.enabled);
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
    // A white rectangle facing along `normal`, for a cube's coordinates.
    gfx::MeshId facing(float x0, float y0, float x1, float y1, const gfx::Vec3 &normal) {
        const float xs[4] = {x0, x1, x1, x0};
        const float ys[4] = {y0, y0, y1, y1};
        std::vector<gfx::Vertex> v(4);
        for (size_t i = 0; i < 4; ++i)
            v[i] = {{xs[i], ys[i], 0.5f}, {0, 0}, {0, 0}, {normal[0], normal[1], normal[2]}, {255, 255, 255, 255}};
        gfx::MeshId id = 0;
        CHECK(!_r->createMesh(v, {0, 1, 2, 0, 2, 3}, id));
        return id;
    }
    // A texture of a description and its levels, sampled nearest.
    gfx::TextureId texture(gfx::TextureDesc d, const std::vector<std::vector<uint8_t>> &levels) {
        d.sampling.nearest = true;
        std::vector<const uint8_t *> p;
        for (const std::vector<uint8_t> &l : levels)
            p.push_back(l.data());
        gfx::TextureId id = 0;
        CHECK(!_r->createTexture(d, p, id));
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
        {"modulate", {{{b, StageOp::kModulate, StageOp::kCurrent}}}},
        {"modulate 2x", {{{b, StageOp::kModulate2x, StageOp::kCurrent}}}},
        {"add", {{{b, StageOp::kAdd, StageOp::kCurrent}}}},
        {"add signed", {{{b, StageOp::kAddSigned, StageOp::kCurrent}}}},
        {"blend by the texture's alpha", {{{b, StageOp::kBlendTextureAlpha, StageOp::kCurrent}}}},
        {"the alpha modulated", {{{b, StageOp::kCurrent, StageOp::kModulate}}}},
        {"three stages",
         {{{b, StageOp::kModulate, StageOp::kCurrent},
           {grey, StageOp::kAdd, StageOp::kCurrent},
           {b, StageOp::kModulate4x, StageOp::kTexture}}}},
        {"a stage after an unused one is unused",
         {{{b, StageOp::kCurrent, StageOp::kCurrent}, {grey, StageOp::kAdd, StageOp::kCurrent}}}},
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
        call.stages[0] = {split, StageOp::kTexture, StageOp::kCurrent, gfx::StageCoord::kUv2};
        r.draw(call);
        // And the first, its left one.
        call = Gpu::call(gpu.quad(16, 32, 32, 48, 0.5f, {255, 255, 255, 255}, 0.25f, 0.5f, 0.25f, 0.5f, 0.75f, 0.5f));
        call.stages[0] = {split, StageOp::kTexture, StageOp::kCurrent};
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

// Bytes made up here for blocks of `format`: a fixed pattern, so every
// kind of block turns up (BC1's with the first colour greater and not).
std::vector<uint8_t> madeUpBlocks(gfx::TextureFormat format, int blocks) {
    std::vector<uint8_t> out(size_t(blocks) * (format == gfx::TextureFormat::kBc1 ? 8 : 16));
    uint32_t x = 0x2545f491u;
    for (uint8_t &b : out) {
        x = x * 1103515245u + 12345u;
        b = uint8_t(x >> 24);
    }
    return out;
}

// The texel at the centre of each 4 x 4 pixels of a quad at (x0, y0).
Rgba drawnTexel(const std::vector<uint8_t> &rgba, int x0, int y0, int tx, int ty) {
    const uint8_t *p = &rgba[(size_t(y0 + ty * 4 + 2) * kSize + size_t(x0 + tx * 4 + 2)) * 4];
    return {p[0], p[1], p[2], p[3]};
}

// Blocks of each format, 8 x 8 texels drawn 4 pixels each: as blocks on
// the GPU (where the device has them) on the left, decoded by the CPU on
// the right; both as gfx::decodeLevel gives them, alpha too (one bit of
// it in BC1's). Then a chain of levels given, not made.
void testBlocks(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    auto *sdl = dynamic_cast<SdlGpuRenderer *>(&r);
    CHECK(sdl != nullptr);
    if (!sdl)
        return;
    for (const gfx::TextureFormat f : {gfx::TextureFormat::kBc1, gfx::TextureFormat::kBc2, gfx::TextureFormat::kBc3}) {
        const std::string name = f == gfx::TextureFormat::kBc1 ? "BC1" : f == gfx::TextureFormat::kBc2 ? "BC2" : "BC3";
        std::printf("renderer3d: %s %s\n", name.c_str(),
                    sdl->storesBlocks(f, gfx::TextureType::k2D) ? "kept as blocks" : "decoded (no such format)");
        const std::vector<uint8_t> blocks = madeUpBlocks(f, 4);
        std::vector<uint8_t> want(8 * 8 * 4);
        gfx::decodeLevel(f, 8, 8, 1, blocks.data(), want.data());
        gfx::TextureDesc d;
        d.format = f;
        d.width = d.height = 8;
        d.u = d.v = gfx::Address::kClamp;
        const gfx::TextureId kept = gpu.texture(d, {blocks});
        sdl->setDecodeCompressed(true);
        const gfx::TextureId decoded = gpu.texture(d, {blocks});
        sdl->setDecodeCompressed(false);
        const auto got = gpu.frame([&] {
            r.draw(Gpu::call(gpu.quad(0, 0, 32, 32, 0.5f), kept));
            r.draw(Gpu::call(gpu.quad(32, 0, 64, 32, 0.5f), decoded));
        });
        int worst[2] = {}; // as blocks, decoded
        for (int ty = 0; ty < 8; ++ty)
            for (int tx = 0; tx < 8; ++tx) {
                const uint8_t *w = &want[size_t(ty * 8 + tx) * 4];
                for (int i = 0; i < 2; ++i) {
                    const Rgba x = drawnTexel(got, i * 32, 0, tx, ty);
                    worst[i] = std::max({worst[i], std::abs(x.r - w[0]), std::abs(x.g - w[1]), std::abs(x.b - w[2]),
                                         std::abs(x.a - w[3])});
                }
            }
        std::printf("renderer3d: %s as blocks at most %d off the CPU's decoding, decoded %d\n", name.c_str(), worst[0],
                    worst[1]);
        // A GPU rounds the mixes of colours its own way (Mesa's software
        // Vulkan within 1); what's decoded here is exact.
        CHECK(worst[0] <= 4);
        CHECK(worst[1] == 0);
        r.destroyTexture(kept);
        r.destroyTexture(decoded);
    }
    // BC1's levels, each a colour of its own, drawn 1, 2, 4 and 8 texels
    // a pixel: each level seen where it's the size drawn.
    gfx::TextureDesc d;
    d.format = gfx::TextureFormat::kBc1;
    d.width = d.height = 8;
    d.levels = 4;
    auto solid = [](uint16_t c, int n) {
        std::vector<uint8_t> out;
        for (int i = 0; i < n; ++i)
            out.insert(out.end(), {uint8_t(c), uint8_t(c >> 8), 0, 0, 0, 0, 0, 0});
        return out;
    };
    const gfx::TextureId chain =
        gpu.texture(d, {solid(0xf800, 4), solid(0x07e0, 1), solid(0x001f, 1), solid(0xffff, 1)});
    const auto got = gpu.frame([&] {
        r.draw(Gpu::call(gpu.quad(0, 0, 8, 8, 0.5f), chain));
        r.draw(Gpu::call(gpu.quad(16, 0, 20, 4, 0.5f), chain));
        r.draw(Gpu::call(gpu.quad(24, 0, 26, 2, 0.5f), chain));
        r.draw(Gpu::call(gpu.quad(32, 0, 33, 1, 0.5f), chain));
    });
    CHECK(pixel(got, 4, 4, {255, 0, 0, 255}, "level 0"));
    CHECK(pixel(got, 17, 1, {0, 255, 0, 255}, "level 1"));
    CHECK(pixel(got, 24, 0, {0, 0, 255, 255}, "level 2"));
    CHECK(pixel(got, 32, 0, {255, 255, 255, 255}, "level 3"));
    r.destroyTexture(chain);
}

// A cube's faces by the normal (each face a colour), where in a face each
// direction lands (a face of four), and the camera's ray reflected.
void testCubes(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    const Rgba colors[6] = {{255, 0, 0, 255},   {0, 255, 0, 255},   {0, 0, 255, 255},
                            {255, 255, 0, 255}, {255, 0, 255, 255}, {0, 255, 255, 255}};
    gfx::TextureDesc d;
    d.type = gfx::TextureType::kCube;
    d.width = d.height = 1;
    std::vector<std::vector<uint8_t>> faces;
    for (const Rgba &c : colors)
        faces.push_back({c.r, c.g, c.b, c.a});
    const gfx::TextureId solid = gpu.texture(d, faces);
    // Each face's four texels: its number times 40 in red, the texel's
    // (by rows) times 60 in green.
    d.width = d.height = 2;
    faces.clear();
    for (uint8_t f = 0; f < 6; ++f) {
        faces.emplace_back();
        for (uint8_t i = 0; i < 4; ++i)
            faces.back().insert(faces.back().end(), {uint8_t(f * 40), uint8_t(i * 60), 0, 255});
    }
    const gfx::TextureId quarters = gpu.texture(d, faces);
    auto staged = [&](gfx::MeshId mesh, gfx::TextureId cube, gfx::StageCoord coord) {
        gfx::DrawCall c = Gpu::call(mesh);
        c.stages[0] = {cube, StageOp::kTexture, StageOp::kCurrent, coord};
        return c;
    };
    const gfx::Vec3 axes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    // Directions and the texel of a face (+X 0, +Y 2, +Z 4, -Z 5) by
    // Vulkan's cube map face selection, Direct3D's faces the same.
    struct Aim {
        gfx::Vec3 dir;
        int face;
        int texel;
    };
    const Aim aims[] = {{{1, 0.5f, 0.5f}, 0, 0}, {{1, -0.5f, -0.5f}, 0, 3}, {{1, 0.5f, -0.5f}, 0, 1},
                        {{0.5f, 1, 0.5f}, 2, 3}, {{-0.5f, 1, -0.5f}, 2, 0}, {{0.5f, 0.5f, -1}, 5, 0},
                        {{0.5f, 0.5f, 1}, 4, 1}, {{-0.5f, -0.5f, 1}, 4, 2}};
    const auto got = gpu.frame([&] {
        for (int i = 0; i < 6; ++i)
            r.draw(staged(gpu.facing(float(i * 8), 0, float(i * 8 + 8), 8, axes[i]), solid, gfx::StageCoord::kNormal));
        int i = 0;
        for (const Aim &a : aims) {
            r.draw(
                staged(gpu.facing(float(i * 8), 16, float(i * 8 + 8), 24, a.dir), quarters, gfx::StageCoord::kNormal));
            ++i;
        }
        // The camera far off along -Z: a normal leaning to +X reflects
        // its ray onto +X, though the normal itself is nearer -Z.
        r.setView(pixels(kSize, kSize), {36, 36, -100000});
        const gfx::Vec3 leaning{0.6f, 0, -0.8f};
        r.draw(staged(gpu.facing(32, 32, 40, 40, leaning), solid, gfx::StageCoord::kNormal));
        r.draw(staged(gpu.facing(40, 32, 48, 40, leaning), solid, gfx::StageCoord::kReflection));
    });
    for (int i = 0; i < 6; ++i)
        CHECK(pixel(got, i * 8 + 4, 4, colors[i], ("cube face " + std::to_string(i)).c_str()));
    int i = 0;
    for (const Aim &a : aims) {
        const Rgba want{uint8_t(a.face * 40), uint8_t(a.texel * 60), 0, 255};
        CHECK(pixel(got, i * 8 + 4, 20, want, ("a cube's texel, aim " + std::to_string(i)).c_str()));
        ++i;
    }
    CHECK(pixel(got, 36, 36, colors[5], "a cube by the normal: -Z"));
    CHECK(pixel(got, 44, 36, colors[0], "a cube by the reflection: +X"));
    r.destroyTexture(solid);
    r.destroyTexture(quarters);
}

// A volume's slices by the stage's w, of RGBA8 and of blocks.
void testVolumes(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    const Rgba colors[4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 255, 255}};
    gfx::TextureDesc d;
    d.type = gfx::TextureType::kVolume;
    d.width = d.height = 2;
    d.depth = 4;
    d.w = gfx::Address::kClamp;
    std::vector<uint8_t> texels;
    for (const Rgba &c : colors)
        for (int i = 0; i < 4; ++i)
            texels.insert(texels.end(), {c.r, c.g, c.b, c.a});
    const gfx::TextureId flat = gpu.texture(d, {texels});
    // BC3, 4 x 4 x 2: a block a slice, red then blue, alpha 255.
    d.format = gfx::TextureFormat::kBc3;
    d.width = d.height = 4;
    d.depth = 2;
    std::vector<uint8_t> blocks;
    for (const uint16_t c : {0xf800, 0x001f})
        blocks.insert(blocks.end(), {255, 255, 0, 0, 0, 0, 0, 0, uint8_t(c), uint8_t(c >> 8), 0, 0, 0, 0, 0, 0});
    const gfx::TextureId packed = gpu.texture(d, {blocks});
    const auto got = gpu.frame([&] {
        for (int k = 0; k < 4; ++k) {
            gfx::DrawCall c = Gpu::call(gpu.quad(float(k * 8), 0, float(k * 8 + 8), 8, 0.5f));
            c.stages[0] = {flat, StageOp::kTexture, StageOp::kCurrent, gfx::StageCoord::kUv, (float(k) + 0.5f) / 4};
            r.draw(c);
        }
        for (int k = 0; k < 2; ++k) {
            gfx::DrawCall c = Gpu::call(gpu.quad(float(k * 8), 16, float(k * 8 + 8), 24, 0.5f));
            c.stages[0] = {packed, StageOp::kTexture, StageOp::kCurrent, gfx::StageCoord::kUv, (float(k) + 0.5f) / 2};
            r.draw(c);
        }
    });
    for (int k = 0; k < 4; ++k)
        CHECK(pixel(got, k * 8 + 4, 4, colors[k], ("volume slice " + std::to_string(k)).c_str()));
    CHECK(pixel(got, 4, 20, {255, 0, 0, 255}, "a volume of blocks: slice 0"));
    CHECK(pixel(got, 12, 20, {0, 0, 255, 255}, "a volume of blocks: slice 1"));
    r.destroyTexture(flat);
    r.destroyTexture(packed);
}

// Red and green side by side, u from 0 to 2: mirrored, repeated, clamped;
// and the same down v.
void testAddressing(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    const Rgba red{255, 0, 0, 255};
    const Rgba green{0, 255, 0, 255};
    const std::vector<uint8_t> pair = {255, 0, 0, 255, 0, 255, 0, 255};
    gfx::TextureDesc across;
    across.width = 2;
    across.height = 1;
    across.v = gfx::Address::kClamp;
    gfx::TextureDesc down = across;
    down.width = 1;
    down.height = 2;
    down.u = gfx::Address::kClamp;
    gfx::TextureId ids[3] = {};
    gfx::TextureId downIds[3] = {};
    const gfx::Address modes[3] = {gfx::Address::kMirror, gfx::Address::kWrap, gfx::Address::kClamp};
    for (int i = 0; i < 3; ++i) {
        across.u = modes[i];
        down.v = modes[i];
        ids[i] = gpu.texture(across, {pair});
        downIds[i] = gpu.texture(down, {pair});
    }
    const auto got = gpu.frame([&] {
        for (int i = 0; i < 3; ++i) {
            r.draw(Gpu::call(gpu.quad(0, float(i * 8), 32, float(i * 8 + 8), 0.5f, {255, 255, 255, 255}, 0, 0, 2, 1),
                             ids[i]));
            r.draw(
                Gpu::call(gpu.quad(float(40 + i * 8), 0, float(48 + i * 8), 32, 0.5f, {255, 255, 255, 255}, 0, 0, 1, 2),
                          downIds[i]));
        }
    });
    const char *names[3] = {"mirror", "wrap", "clamp"};
    const Rgba want[3][4] = {{red, green, green, red}, {red, green, red, green}, {red, green, green, green}};
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 4; ++k) {
            const std::string what = std::string(names[i]) + " at quarter " + std::to_string(k);
            CHECK(pixel(got, k * 8 + 4, i * 8 + 4, want[i][k], ("u " + what).c_str()));
            CHECK(pixel(got, 44 + i * 8, k * 8 + 4, want[i][k], ("v " + what).c_str()));
        }
    for (int i = 0; i < 3; ++i) {
        r.destroyTexture(ids[i]);
        r.destroyTexture(downIds[i]);
    }
}

// Float targets keep what an 8-bit one can't: below 0, and finer than
// 1/255. Drawn into, then sampled times a colour that brings it back.
void testFloatTargets(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    const gfx::TextureFormat formats[3] = {gfx::TextureFormat::kR32Float, gfx::TextureFormat::kRgba16Float,
                                           gfx::TextureFormat::kRgba8};
    gfx::TextureId targets[3] = {};
    for (int i = 0; i < 3; ++i) {
        gfx::RenderTargetParams p;
        p.depth = false;
        p.nearest = true;
        p.format = formats[i];
        CHECK(!r.createRenderTarget(8, 8, p, targets[i]));
    }
    gfx::TextureId refused = 0;
    gfx::RenderTargetParams blocks;
    blocks.format = gfx::TextureFormat::kBc1;
    CHECK(bool(r.createRenderTarget(8, 8, blocks, refused)));
    auto constant = [](gfx::MeshId mesh, const std::array<float, 4> &color, gfx::TextureId t = 0) {
        gfx::DrawCall c = Gpu::call(mesh, t);
        c.rgbSource = c.alphaSource = gfx::ColorSource::kConstant;
        c.color = color;
        c.state.depthTest = c.state.depthWrite = false;
        return c;
    };
    const float fine = 1.0f / 1024;
    const auto got = gpu.frame([&] {
        for (int i = 0; i < 3; ++i) {
            const Color black{0, 0, 0};
            r.setRenderTarget(targets[i], &black);
            r.setView(pixels(8, 8), {0, 0, -1});
            r.draw(constant(gpu.quad(0, 0, 4, 8, 0.5f), {-1, fine, 0.5f, 1}));
            r.draw(constant(gpu.quad(4, 0, 8, 8, 0.5f), {fine, -1, 0.25f, 1}));
        }
        r.setRenderTarget(0);
        r.setView(pixels(kSize, kSize), {0, 0, -1});
        for (int i = 0; i < 3; ++i) {
            const float y = float(i * 16);
            r.draw(constant(gpu.quad(0, y, 16, y + 16, 0.5f, {255, 255, 255, 255}, 0, 0, 0.5f, 1), {-0.5f, 256, 1, 1},
                            targets[i]));
            r.draw(constant(gpu.quad(16, y, 32, y + 16, 0.5f, {255, 255, 255, 255}, 0.5f, 0, 1, 1), {256, -0.5f, 1, 1},
                            targets[i]));
        }
    });
    // One channel: red alone, green and blue 0.
    CHECK(pixel(got, 8, 8, {128, 0, 0, 255}, "R32 float: -1 kept"));
    CHECK(pixel(got, 24, 8, {64, 0, 0, 255}, "R32 float: 1/1024 kept"));
    CHECK(pixel(got, 8, 24, {128, 64, 128, 255}, "RGBA16 float: -1 and 1/1024 kept"));
    CHECK(pixel(got, 24, 24, {64, 128, 64, 255}, "RGBA16 float: the other way round"));
    CHECK(pixel(got, 8, 40, {0, 0, 128, 255}, "RGBA8: neither kept"));
    CHECK(pixel(got, 24, 40, {0, 0, 64, 255}, "RGBA8: neither kept, the other way round"));
    for (gfx::TextureId t : targets)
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

// A probe program's draw of a mesh: `pick` of the fragment shader,
// tints and scales, the textures given.
struct ProbeDraw {
    probe::VertexUniforms vertex;
    probe::FragmentUniforms fragment;
    gfx::DrawCall call;
    ProbeDraw(gfx::ProgramId program, gfx::MeshId mesh, probe::Pick pick) {
        call = Gpu::call(mesh);
        call.program = program;
        fragment.pick[0] = float(int(pick));
        call.vertexUniforms = gfx::uniformBytes(vertex);
        call.fragmentUniforms = gfx::uniformBytes(fragment);
    }
    ProbeDraw(const ProbeDraw &) = delete;
    ProbeDraw &operator=(const ProbeDraw &) = delete;
};

// A rectangle in pixels as Gpu::quad makes it, with a tangent frame of
// its own for every vertex.
gfx::MeshId tangentQuad(gfx::Renderer3D &r, float x0, float y0, float x1, float y1, const gfx::Tangent &t) {
    const float xs[4] = {x0, x1, x1, x0};
    const float ys[4] = {y0, y0, y1, y1};
    std::vector<gfx::Vertex> v(4);
    for (size_t i = 0; i < 4; ++i)
        v[i] = {{xs[i], ys[i], 0.5f}, {0, 0}, {0, 0}, {0, 0, 1}, {255, 255, 255, 255}};
    gfx::MeshId id = 0;
    CHECK(!r.createMesh(v, {0, 1, 2, 0, 2, 3}, std::vector<gfx::Tangent>(4, t), id));
    return id;
}

// The probe program against the built-in drawing, its uniforms in both
// stages, a sampler of each type (and white where a texture isn't of
// it), the tangent stream, and the draw state's blending, depth and
// culling, in 16-pixel cells.
void testPrograms(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    CHECK(r.hasPrograms());
    gfx::ProgramId program = 0;
    gfx::ProgramId flat = 0;
    CHECK(!r.createProgram(probe::desc(true), program) && program != 0);
    CHECK(!r.createProgram(probe::desc(false), flat) && flat != 0);
    gfx::ProgramDesc wrong = probe::desc(true);
    wrong.samplers.pop_back();
    gfx::ProgramId none = 5;
    CHECK(bool(r.createProgram(wrong, none)) && none == 0);

    const Rgba texel{128, 255, 64, 255};
    const Rgba vertex{255, 128, 255, 255};
    const gfx::TextureId first = gpu.texture(1, 1, {texel});
    const gfx::TextureId fourth = gpu.texture(1, 1, {{0, 0, 255, 255}});
    const Rgba faces[6] = {{255, 0, 0, 255},   {0, 255, 0, 255},   {0, 0, 255, 255},
                           {255, 255, 0, 255}, {255, 0, 255, 255}, {0, 255, 255, 255}};
    gfx::TextureDesc d;
    d.type = gfx::TextureType::kCube;
    d.width = d.height = 1;
    std::vector<std::vector<uint8_t>> levels;
    for (const Rgba &c : faces)
        levels.push_back({c.r, c.g, c.b, c.a});
    const gfx::TextureId cube = gpu.texture(d, levels);
    d.type = gfx::TextureType::kVolume;
    d.depth = 4;
    levels = {{255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255}};
    const gfx::TextureId volume = gpu.texture(d, levels);
    const gfx::MeshId plain = gpu.quad(0, 0, 1, 1, 0.5f); // drawn through the model matrix
    auto at = [](float x, float y, float z = 0) {
        gfx::Mat4 m = gfx::identity();
        m[0] = m[5] = 16;
        m[12] = x;
        m[13] = y;
        m[14] = z;
        return m;
    };
    const gfx::Tangent frame{{1, 0, 0}, {0, -1, 0}};
    const gfx::MeshId tangents = tangentQuad(r, 0, 32, 16, 48, frame);
    const gfx::MeshId tangents2 = tangentQuad(r, 16, 32, 32, 48, frame);
    auto staged = [&](ProbeDraw &p) {
        p.call.stages[0].texture = cube;
        p.call.stages[1].texture = volume;
        p.call.stages[2].texture = fourth;
    };
    const auto got = gpu.frame([&] {
        // Row 0: the built-in texture x colour, the program's the same;
        // the colour by a tint (vertex) and a scale (fragment); the fourth
        // texture.
        gfx::DrawCall builtIn = Gpu::call(gpu.quad(0, 0, 16, 16, 0.5f, vertex), first);
        r.draw(builtIn);
        ProbeDraw same(flat, gpu.quad(16, 0, 32, 16, 0.5f, vertex), probe::Pick::kFirst);
        same.call.texture = first;
        r.draw(same.call);
        ProbeDraw both(flat, gpu.quad(32, 0, 48, 16, 0.5f, vertex), probe::Pick::kColor);
        both.vertex.tint[0] = 0.5f;
        both.fragment.scale[1] = 0.5f;
        r.draw(both.call);
        ProbeDraw four(flat, plain, probe::Pick::kFourth);
        staged(four);
        four.call.model = at(48, 0);
        r.draw(four.call);
        // Row 1: the cube's +X and -Y, the volume's second slice, and a
        // 2D texture where the cube goes: white.
        ProbeDraw px(flat, plain, probe::Pick::kCube);
        staged(px);
        px.fragment.at[0] = 1;
        px.call.model = at(0, 16);
        r.draw(px.call);
        ProbeDraw ny(flat, plain, probe::Pick::kCube);
        staged(ny);
        ny.fragment.at[1] = -1;
        ny.call.model = at(16, 16);
        r.draw(ny.call);
        ProbeDraw slice(flat, plain, probe::Pick::kVolume);
        staged(slice);
        slice.fragment.at[3] = 0.375f;
        slice.call.model = at(32, 16);
        r.draw(slice.call);
        ProbeDraw white(flat, plain, probe::Pick::kCube);
        staged(white);
        white.call.stages[0].texture = fourth;
        white.fragment.at[0] = 1;
        white.call.model = at(48, 16);
        r.draw(white.call);
        // Row 2: the tangent, the binormal; a program reading tangents on
        // a mesh without them, skipped; one that doesn't read them.
        ProbeDraw tangent(program, tangents, probe::Pick::kColor);
        tangent.vertex.shown[0] = 1;
        r.draw(tangent.call);
        ProbeDraw binormal(program, tangents2, probe::Pick::kColor);
        binormal.vertex.shown[0] = 2;
        r.draw(binormal.call);
        ProbeDraw skipped(program, plain, probe::Pick::kColor);
        skipped.call.model = at(32, 32);
        r.draw(skipped.call);
        ProbeDraw plainOne(flat, plain, probe::Pick::kColor);
        plainOne.call.model = at(48, 32);
        plainOne.vertex.tint[2] = 0;
        r.draw(plainOne.call);
        // Row 3: red, then green added (One, One); far white behind near
        // built-in blue; a front face kept and a back face culled (the
        // quads wind clockwise on the screen, mirrored the other way),
        // then half of white blended by its alpha over black there.
        ProbeDraw red(flat, plain, probe::Pick::kColor);
        red.vertex.tint[1] = red.vertex.tint[2] = 0;
        red.call.model = at(0, 48);
        r.draw(red.call);
        ProbeDraw green(flat, plain, probe::Pick::kColor);
        green.vertex.tint[0] = green.vertex.tint[2] = 0;
        green.call.model = at(0, 48);
        green.call.state.src = green.call.state.dst = gfx::Blend::kOne;
        green.call.state.depthTest = false;
        r.draw(green.call);
        r.draw(Gpu::call(gpu.quad(16, 48, 32, 64, 0.2f, {0, 0, 255, 255})));
        ProbeDraw far(flat, plain, probe::Pick::kColor);
        far.call.model = at(16, 48, 0.3f);
        r.draw(far.call);
        ProbeDraw front(flat, plain, probe::Pick::kColor);
        front.call.model = at(48, 48);
        front.call.model[0] = -16;
        front.vertex.tint[0] = front.vertex.tint[2] = 0;
        front.call.state.cull = gfx::Cull::kBack;
        r.draw(front.call);
        ProbeDraw back(flat, plain, probe::Pick::kColor);
        back.call.model = at(48, 48);
        back.call.state.cull = gfx::Cull::kBack;
        r.draw(back.call);
        r.draw(Gpu::call(gpu.quad(48, 48, 64, 64, 0.9f, {0, 0, 0, 255})));
        ProbeDraw half(flat, plain, probe::Pick::kColor);
        half.vertex.tint[3] = 0.5f;
        half.call.model = at(48, 48);
        half.call.state.src = gfx::Blend::kSrcAlpha;
        half.call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        r.draw(half.call);
    });
    const Rgba modulated{128, 128, 64, 255};
    CHECK(pixel(got, 8, 8, modulated, "built-in texture x colour"));
    CHECK(pixel(got, 24, 8, modulated, "a program's texture x colour, as the built-in"));
    CHECK(pixel(got, 40, 8, {128, 64, 255, 255}, "a vertex tint and a fragment scale"));
    CHECK(pixel(got, 56, 8, {0, 0, 255, 255}, "the fourth sampler's 2D texture"));
    CHECK(pixel(got, 8, 24, faces[0], "the cube's +X"));
    CHECK(pixel(got, 24, 24, faces[3], "the cube's -Y"));
    CHECK(pixel(got, 40, 24, {0, 255, 0, 255}, "the volume's second slice"));
    CHECK(pixel(got, 56, 24, {255, 255, 255, 255}, "a 2D texture where a cube goes: white"));
    CHECK(pixel(got, 8, 40, {255, 128, 128, 255}, "the tangent stream: the tangent"));
    CHECK(pixel(got, 24, 40, {128, 0, 128, 255}, "the tangent stream: the binormal"));
    CHECK(pixel(got, 40, 40, {16, 16, 16, 255}, "no tangents for a program that reads them: not drawn"));
    CHECK(pixel(got, 56, 40, {255, 255, 0, 255}, "a program without tangents"));
    CHECK(pixel(got, 8, 56, {255, 255, 0, 255}, "a program's blending"));
    CHECK(pixel(got, 24, 56, {0, 0, 255, 255}, "a program's depth test"));
    CHECK(pixel(got, 40, 56, {0, 255, 0, 255}, "a program's front face kept"));
    CHECK(pixel(got, 56, 56, {128, 128, 128, 255}, "a program's back face culled, then blended by alpha"));
    for (gfx::TextureId t : {first, fourth, cube, volume})
        r.destroyTexture(t);
    r.destroyProgram(program);
    r.destroyProgram(flat);
}

// A program drawing into render targets, 8-bit and float (its pipeline
// by the target's format), and into a multisampled frame.
void testProgramTargets(Gpu &gpu, int samples) {
    gfx::Renderer3D &r = *gpu.renderer();
    r.setMultisampling(samples);
    gfx::ProgramId flat = 0;
    CHECK(!r.createProgram(probe::desc(false), flat));
    gfx::TextureId bytes = 0;
    gfx::TextureId floats = 0;
    gfx::RenderTargetParams p;
    p.nearest = true;
    CHECK(!r.createRenderTarget(16, 16, p, bytes));
    p.format = gfx::TextureFormat::kRgba16Float;
    CHECK(!r.createRenderTarget(16, 16, p, floats));
    std::vector<gfx::Vertex> fv;
    std::vector<uint32_t> fi;
    gfx::fullScreenQuad(fv, fi);
    gfx::MeshId full = 0;
    CHECK(!r.createMesh(fv, fi, full));
    const auto got = gpu.frame([&] {
        const Color black{0, 0, 0};
        r.setView(gfx::identity(), {0, 0, -1});
        r.setRenderTarget(bytes, &black);
        ProbeDraw cyan(flat, full, probe::Pick::kColor);
        cyan.vertex.tint[0] = 0;
        cyan.call.state.depthTest = false;
        r.draw(cyan.call);
        // Twice white, kept above 1 in floats, then a quarter of it: grey.
        r.setRenderTarget(floats, &black);
        ProbeDraw bright(flat, full, probe::Pick::kColor);
        std::fill(std::begin(bright.fragment.scale), std::end(bright.fragment.scale), 2.0f);
        bright.call.state.depthTest = false;
        r.draw(bright.call);
        r.setRenderTarget(0);
        r.setView(pixels(kSize, kSize), {0, 0, -1});
        ProbeDraw fromBytes(flat, gpu.quad(0, 0, 32, 32, 0.5f), probe::Pick::kFirst);
        fromBytes.call.texture = bytes;
        r.draw(fromBytes.call);
        ProbeDraw fromFloats(flat, gpu.quad(32, 0, 64, 32, 0.5f), probe::Pick::kFirst);
        fromFloats.call.texture = floats;
        std::fill(std::begin(fromFloats.fragment.scale), std::end(fromFloats.fragment.scale), 0.25f);
        r.draw(fromFloats.call);
        ProbeDraw magenta(flat, gpu.quad(0, 32, 64, 64, 0.5f), probe::Pick::kColor);
        magenta.vertex.tint[1] = 0;
        r.draw(magenta.call);
    });
    const std::string n = " (" + std::to_string(samples) + " samples)";
    CHECK(pixel(got, 16, 16, {0, 255, 255, 255}, ("a program into a target" + n).c_str()));
    CHECK(pixel(got, 48, 16, {128, 128, 128, 255}, ("a program into a float target, 2 kept" + n).c_str()));
    CHECK(pixel(got, 32, 48, {255, 0, 255, 255}, ("a program into the frame" + n).c_str()));
    r.destroyMesh(full);
    r.destroyTexture(bytes);
    r.destroyTexture(floats);
    r.destroyProgram(flat);
    r.setMultisampling(1);
}

// Legacy's stencil passes (a write of 1 by Replace, a write by Incr where
// equal to 0, tests by Equal and LessEqual), then the masks, the depth
// test's failure, and the renderer's own stencil modes kept beside them.
void testStencilFunc(Gpu &gpu) {
    gfx::Renderer3D &r = *gpu.renderer();
    if (!r.hasStencil()) {
        std::printf("renderer3d: no stencil buffer; stencil functions skipped\n");
        return;
    }
    gfx::ProgramId flat = 0;
    CHECK(!r.createProgram(probe::desc(false), flat));
    auto func = [](gfx::Compare c, uint8_t ref, gfx::StencilOp pass = gfx::StencilOp::kKeep) {
        gfx::StencilFunc f;
        f.enabled = true;
        f.compare = c;
        f.ref = ref;
        f.pass = pass;
        return f;
    };
    const gfx::MeshId all = gpu.quad(0, 0, 64, 64, 0.5f, {0, 0, 255, 255});
    auto got = gpu.frame([&] {
        gfx::DrawCall write = Gpu::call(gpu.quad(0, 0, 32, 64, 0.5f, {255, 0, 0, 255}));
        write.stencil = func(gfx::Compare::kAlways, 1, gfx::StencilOp::kReplace);
        r.draw(write);
        gfx::DrawCall incr = Gpu::call(gpu.quad(0, 0, 64, 32, 0.5f, {0, 255, 0, 255}));
        incr.stencil = func(gfx::Compare::kEqual, 0, gfx::StencilOp::kIncrementClamp);
        incr.state.depthTest = false;
        r.draw(incr);
        // Where 1 <= the stencil, by the program: all but the bottom right.
        ProbeDraw lessEqual(flat, all, probe::Pick::kColor);
        lessEqual.call.stencil = func(gfx::Compare::kLessEqual, 1);
        lessEqual.call.state.depthTest = false;
        r.draw(lessEqual.call);
        gfx::DrawCall equal = Gpu::call(gpu.quad(32, 0, 64, 64, 0.5f, {255, 255, 0, 255}));
        equal.stencil = func(gfx::Compare::kEqual, 1);
        equal.state.depthTest = false;
        r.draw(equal);
        gfx::DrawCall zero = Gpu::call(gpu.quad(0, 0, 64, 64, 0.5f, {255, 255, 255, 255}));
        zero.stencil = func(gfx::Compare::kEqual, 0);
        zero.state.depthTest = false;
        r.draw(zero);
    });
    CHECK(pixel(got, 16, 16, {0, 0, 255, 255}, "written by Replace, LessEqual 1 passed"));
    CHECK(pixel(got, 48, 16, {255, 255, 0, 255}, "written by Incr where 0, Equal 1 passed"));
    CHECK(pixel(got, 16, 48, {0, 0, 255, 255}, "written by Replace below, LessEqual 1 passed"));
    CHECK(pixel(got, 48, 48, {255, 255, 255, 255}, "never written, Equal 0 passed"));

    got = gpu.frame([&] {
        r.setStencilMode(gfx::Renderer3D::StencilMode::kMark);
        gfx::DrawCall mark = Gpu::call(gpu.quad(0, 0, 16, 64, 0.5f, {64, 64, 64, 255}));
        mark.state.depthWrite = false;
        r.draw(mark);
        r.setStencilMode(gfx::Renderer3D::StencilMode::kNone);
        gfx::DrawCall bit = Gpu::call(gpu.quad(16, 0, 48, 64, 0.5f, {128, 0, 0, 255}));
        bit.stencil = func(gfx::Compare::kAlways, 0xff, gfx::StencilOp::kReplace);
        bit.stencil.writeMask = 2;
        bit.state.depthWrite = false;
        r.draw(bit);
        r.draw(Gpu::call(gpu.quad(32, 0, 64, 64, 0.2f, {0, 0, 128, 255})));
        gfx::DrawCall behind = Gpu::call(gpu.quad(0, 0, 64, 64, 0.8f, {255, 0, 255, 255}));
        behind.stencil = func(gfx::Compare::kAlways, 4);
        behind.stencil.depthFail = gfx::StencilOp::kReplace;
        behind.stencil.writeMask = 4;
        r.draw(behind);
        // Calls' own functions in place of the mode, then a draw by the
        // mode, with its own reference again.
        r.setStencilMode(gfx::Renderer3D::StencilMode::kInside);
        gfx::DrawCall two = Gpu::call(gpu.quad(0, 0, 64, 64, 0.5f, {0, 255, 0, 255}));
        two.stencil = func(gfx::Compare::kEqual, 2);
        two.stencil.readMask = 2;
        two.state.depthTest = false;
        r.draw(two);
        gfx::DrawCall four = Gpu::call(gpu.quad(0, 32, 64, 64, 0.5f, {0, 255, 255, 255}));
        four.stencil = func(gfx::Compare::kEqual, 4);
        four.stencil.readMask = 4;
        four.state.depthTest = false;
        r.draw(four);
        gfx::DrawCall inside = Gpu::call(gpu.quad(0, 48, 64, 64, 0.5f));
        inside.state.depthTest = false;
        r.draw(inside);
        r.setStencilMode(gfx::Renderer3D::StencilMode::kNone);
    });
    CHECK(pixel(got, 8, 8, {255, 0, 255, 255}, "drawn where the depth test passed"));
    CHECK(pixel(got, 24, 8, {0, 255, 0, 255}, "bit 2 written alone, tested alone"));
    CHECK(pixel(got, 40, 8, {0, 255, 0, 255}, "bit 2 under a nearer draw"));
    CHECK(pixel(got, 56, 8, {0, 0, 128, 255}, "neither bit: the nearer draw kept"));
    CHECK(pixel(got, 56, 40, {0, 255, 255, 255}, "bit 4 written where the depth test failed"));
    CHECK(pixel(got, 8, 40, {255, 0, 255, 255}, "bit 4 not written where it passed"));
    CHECK(pixel(got, 8, 56, {255, 255, 255, 255}, "the mode's mark, inside again"));
    CHECK(pixel(got, 24, 56, {0, 255, 0, 255}, "no mark: not inside"));
    r.destroyProgram(flat);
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
    testBlocks(gpu);
    testCubes(gpu);
    testVolumes(gpu);
    testAddressing(gpu);
    testFloatTargets(gpu);
    testPrograms(gpu);
    testProgramTargets(gpu, 1);
    testProgramTargets(gpu, 4);
    testStencilFunc(gpu);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.renderer3d",
                                        {
                                            {"combine", [](const auto &) { testCombine(); }},
                                            {"full-screen quad", [](const auto &) { testFullScreenQuad(); }},
                                            {"defaults", [](const auto &) { testDefaults(); }},
                                            {"tangents", [](const auto &) { testTangents(); }},
                                            {"check program", [](const auto &) { testCheckProgram(); }},
                                            {"gpu", [](const auto &) { testGpu(); }},
                                        });

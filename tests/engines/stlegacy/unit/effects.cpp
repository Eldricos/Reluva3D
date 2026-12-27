// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests of its effects (render/effects.h,
// render/post.h): the table, the passes chosen and their states, then
// each program drawn by the SDL GPU backend on SDL's offscreen video
// driver over a scene made up here, its pixels against what the effect
// computes worked out here, and the post-process chain over a scene, run
// pass by pass here too. Without a GPU the drawing says so and passes.

#include "engines/stlegacy/render/effects.h"
#include "engines/stlegacy/render/post.h"

#include "backends/platform/sdl3/sdl_system.h"
#include "common/maths.h"
#include "graphics/gfx3d.h"

#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;

namespace {

constexpr int kSize = 32;

using Rgba = std::array<float, 4>;
using V3 = std::array<float, 3>;

float dot(const V3 &a, const V3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

float length(const V3 &a) {
    return std::sqrt(dot(a, a));
}

V3 sub(const V3 &a, const V3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

V3 unit(const V3 &a) {
    const float l = length(a);
    return l > 0 ? V3{a[0] / l, a[1] / l, a[2] / l} : V3{0, 0, 0};
}

float clamp01(float x) {
    return std::clamp(x, 0.0f, 1.0f);
}

void testTable() {
    const auto all = effects();
    CHECK(all.size() == 36);
    int drawing = 0;
    int post = 0;
    std::set<EffectProgram> used;
    for (const EffectInfo &e : all) {
        CHECK(findEffect(e.name) == &e);
        drawing += e.passCount > 0;
        post += e.postProcess;
        for (size_t i = 0; i < e.passCount; ++i) {
            used.insert(e.passes[i].program);
            CHECK(e.passes[i].program != EffectProgram::kNone);
            CHECK(e.passes[i].textureCount <= e.mostTextures || e.mostTextures == 0);
        }
    }
    CHECK(drawing == 34 && post == 5);
    CHECK(used.size() == kEffectProgramCount - 1);
    CHECK(findEffect("diffusebump") == findEffect("DiffuseBump") && !findEffect("Nothing"));
    for (size_t i = 1; i < kEffectProgramCount; ++i) {
        const Error err = gfx::checkProgram(effectProgramDesc(EffectProgram(i)));
        if (err)
            std::fprintf(stderr, "effects: %s: %s\n", effectProgramName(EffectProgram(i)), err.message.c_str());
        CHECK(!err);
    }
    int fixed = 0;
    for (const EffectInfo &e : all)
        fixed += std::string(e.technique) == "FixedDiffuse";
    CHECK(fixed == 6);
    CHECK(blurKernel(*findEffect("ColorBloomH"))->taps == 13 && blurKernel(*findEffect("ColorGlowV"))->taps == 9 &&
          !blurKernel(*findEffect("Diffuse")));
}

// 0x567d40's count and 0x567bc0's choice: a technique with a shadow, a
// base and a per-light pass; one with none of them.
void testPasses() {
    const EffectInfo &bump = *findEffect("DiffuseBump");
    const EffectInfo &plain = *findEffect("Diffuse");
    CHECK(effectPassCount(bump, 0) == 0 && effectPassCount(bump, 3) == 3);
    CHECK(effectPassCount(plain, 0) == 1 && effectPassCount(plain, 5) == 1);
    EffectInputs in;
    in.lightCount = 3;
    ChosenPass c = choosePass(bump, 0, in);
    CHECK(std::string(bump.passes[size_t(c.pass)].name) == "BasePass" && c.light == 0);
    in.lights[0].flag = true;
    c = choosePass(bump, 0, in);
    CHECK(std::string(bump.passes[size_t(c.pass)].name) == "ShadowPass" && c.light == 0);
    c = choosePass(bump, 2, in);
    CHECK(std::string(bump.passes[size_t(c.pass)].name) == "PerLightPass" && c.light == 2);
    // No shadow pass: the base pass whatever the flag.
    c = choosePass(*findEffect("planet_lava"), 0, in);
    CHECK(std::string(findEffect("planet_lava")->passes[size_t(c.pass)].name) == "BasePass");
    c = choosePass(plain, 0, in);
    CHECK(c.pass == 0 && c.light == -1);
}

void testStates() {
    GameStates game;
    const gfx::DrawState perLight = passState(findEffect("DiffuseBump")->passes[2], game);
    // Blending on with the destination One, the source the game's One.
    CHECK(perLight.src == gfx::Blend::kOne && perLight.dst == gfx::Blend::kOne && perLight.depthWrite);
    const gfx::DrawState nebula = passState(findEffect("NebulaPrelight")->passes[0], game);
    CHECK(!nebula.depthTest && !nebula.depthWrite && nebula.cull == gfx::Cull::kFront &&
          nebula.dst == gfx::Blend::kOneMinusSrcAlpha);
    const gfx::DrawState fixed = passState(findEffect("flatDiffuse")->passes[0], game);
    CHECK(fixed.src == gfx::Blend::kOne && fixed.dst == gfx::Blend::kZero && fixed.depthTest);
    game.blend = true;
    game.src = gfx::Blend::kSrcAlpha;
    game.dst = gfx::Blend::kOneMinusSrcAlpha;
    const gfx::DrawState blended = passState(findEffect("flatDiffuse")->passes[0], game);
    CHECK(blended.src == gfx::Blend::kSrcAlpha && blended.dst == gfx::Blend::kOneMinusSrcAlpha);
    const EffectPass &write = findEffect("StencilWriteScreenGeometry")->passes[0];
    CHECK(write.states.stencil.enabled && write.states.stencil.pass == gfx::StencilOp::kReplace &&
          write.states.alphaRef == 20);

    EffectInputs in;
    in.textures[size_t(EffectTexture::kDiffuse)] = 7;
    in.textures[size_t(EffectTexture::kNormal)] = 8;
    EffectPrograms programs{};
    programs[size_t(EffectProgram::kBumpDiffuse)] = 5;
    EffectUniforms u;
    gfx::DrawCall call;
    in.lightCount = 1;
    effectCall(*findEffect("DiffuseBump"), 0, in, programs, u, call);
    CHECK(call.program == 5 && call.texture == 7 && call.stages[0].texture == 8);
    CHECK(call.vertexUniforms.size() == sizeof(EffectVertexUniforms) &&
          call.fragmentUniforms.size() == sizeof(BumpDiffuseFragmentUniforms));
    CHECK(call.rgbSource == gfx::ColorSource::kLighting);
    effectCall(*findEffect("Glow"), 0, in, programs, u, call);
    CHECK(call.program == 0 && call.vertexUniforms.empty()); // not made: the built-in drawing
}

// The GPU, made once for the drawing tests.
struct Gpu {
    std::unique_ptr<SdlSystem> system;
    gfx::Renderer3D *r = nullptr;
    EffectPrograms programs{};
    gfx::MeshId quad = 0;
    gfx::MeshId screen = 0; // gfx::fullScreenQuad's
    std::vector<gfx::TextureId> textures;
};

// Pixels to clip space: x right, y down, z as given.
gfx::Mat4 pixels() {
    gfx::Mat4 m{};
    m[0] = 2.0f / kSize;
    m[5] = -2.0f / kSize;
    m[10] = 1;
    m[12] = -1;
    m[13] = 1;
    m[15] = 1;
    return m;
}

const V3 kEye{16, 16, -10000};
const V3 kNormal{0, 0, -1};
constexpr float kDepth = 0.5f;

bool open(Gpu &g) {
    if (!std::getenv("SDL_VIDEODRIVER"))
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    g.system = std::make_unique<SdlSystem>();
    Error err = g.system->init();
    if (!err)
        err = g.system->init3D(kSize, kSize, g.r);
    if (err) {
        std::printf("effects: no GPU here (%s); skipped\n", err.message.c_str());
        return false;
    }
    CHECK(g.r->hasPrograms() && g.r->hasRenderTargets());
    CHECK(!createEffectPrograms(*g.r, g.programs));
    // The whole frame, facing the camera, its vertex colour a grey and the
    // third texture coordinate halfway.
    const float xs[4] = {0, kSize, kSize, 0};
    const float ys[4] = {0, 0, kSize, kSize};
    std::vector<gfx::Vertex> v(4);
    for (size_t i = 0; i < 4; ++i)
        v[i] = {{xs[i], ys[i], kDepth},
                {(i == 1 || i == 2) ? 1.0f : 0.0f, i >= 2 ? 1.0f : 0.0f},
                {0.5f, 0},
                {kNormal[0], kNormal[1], kNormal[2]},
                {200, 100, 50, 128}};
    const std::vector<uint32_t> idx{0, 1, 2, 0, 2, 3};
    CHECK(!g.r->createMesh(v, idx, gfx::computeTangents(v, idx), g.quad));
    std::vector<gfx::Vertex> sv;
    std::vector<uint32_t> si;
    gfx::fullScreenQuad(sv, si);
    CHECK(!g.r->createMesh(sv, si, g.screen));
    return true;
}

void close(Gpu &g) {
    if (!g.r)
        return;
    for (gfx::TextureId t : g.textures)
        g.r->destroyTexture(t);
    g.r->destroyMesh(g.quad);
    g.r->destroyMesh(g.screen);
    destroyEffectPrograms(*g.r, g.programs);
}

gfx::TextureId solid(Gpu &g, const std::array<uint8_t, 4> &px, gfx::TextureType type = gfx::TextureType::k2D) {
    gfx::TextureDesc d;
    d.type = type;
    d.width = 1;
    d.height = 1;
    d.sampling.mipmaps = false;
    std::vector<const uint8_t *> levels(type == gfx::TextureType::kCube ? 6 : 1, px.data());
    gfx::TextureId id = 0;
    CHECK(!g.r->createTexture(d, levels, id));
    g.textures.push_back(id);
    return id;
}

Rgba unorm(const std::array<uint8_t, 4> &px) {
    return {px[0] / 255.0f, px[1] / 255.0f, px[2] / 255.0f, px[3] / 255.0f};
}

const Color kClear{40, 80, 120};

Rgba clearColor() {
    return {kClear.r / 255.0f, kClear.g / 255.0f, kClear.b / 255.0f, 1};
}

// What a pass's blending leaves over `dst`.
Rgba blended(const Rgba &src, const Rgba &dst, gfx::Blend sf, gfx::Blend df) {
    auto factor = [&](gfx::Blend b) {
        switch (b) {
        case gfx::Blend::kZero:
            return 0.0f;
        case gfx::Blend::kOne:
            return 1.0f;
        case gfx::Blend::kSrcAlpha:
            return src[3];
        case gfx::Blend::kOneMinusSrcAlpha:
            return 1 - src[3];
        default:
            return 0.0f;
        }
    };
    Rgba out{};
    for (int i = 0; i < 4; ++i)
        out[size_t(i)] = clamp01(clamp01(src[size_t(i)]) * factor(sf) + dst[size_t(i)] * factor(df));
    return out;
}

// One drawing test: an effect over the whole frame, the inputs, and what
// it computes at a pixel.
struct Case {
    const char *what;
    const char *effect;
    std::function<void(EffectInputs &)> inputs;
    std::function<Rgba(int x, int y)> expect;
    std::vector<std::array<int, 2>> at{{16, 16}};
    bool screen = false; // drawn with the identity view, as a full-screen pass
};

bool near(const Rgba &want, const uint8_t *got, const char *what, int x, int y) {
    int d = 0;
    for (size_t i = 0; i < 3; ++i)
        d = std::max(d, std::abs(int(got[i]) - int(std::lround(clamp01(want[i]) * 255))));
    if (d <= 3)
        return true;
    std::fprintf(stderr, "effects: %s at (%d, %d): got %d %d %d, want %.1f %.1f %.1f\n", what, x, y, got[0], got[1],
                 got[2], want[0] * 255, want[1] * 255, want[2] * 255);
    return false;
}

void run(Gpu &g, const Case &c) {
    const EffectInfo &effect = *findEffect(c.effect);
    EffectInputs in;
    c.inputs(in);
    g.r->captureNextFrame();
    g.r->beginFrame(pixels(), kEye, kClear);
    if (c.screen)
        g.r->setView(gfx::identity(), {0, 0, 0});
    const int passes = effectPassCount(effect, in.lightCount);
    CHECK(passes > 0 && passes <= 3);
    EffectUniforms u[3];
    for (int n = 0; n < passes && n < 3; ++n) {
        gfx::DrawCall call;
        effectCall(effect, n, in, g.programs, u[n], call);
        CHECK(call.program != 0);
        call.mesh = c.screen ? g.screen : g.quad;
        call.indexCount = 6;
        call.state.cull = gfx::Cull::kNone;
        g.r->draw(call);
    }
    g.r->endFrame(nullptr);
    std::vector<uint8_t> got;
    CHECK(g.r->takeCapture(got) && got.size() == size_t(kSize) * kSize * 4);
    if (got.size() != size_t(kSize) * kSize * 4)
        return;
    for (const auto &p : c.at)
        CHECK(near(c.expect(p[0], p[1]), &got[(size_t(p[1]) * kSize + size_t(p[0])) * 4], c.what, p[0], p[1]));
}

// A light straight in front of the frame's middle, so that every corner
// is as far from it and lit alike: what's worked out at a corner holds
// over the whole frame.
const V3 kLightAt{16, 16, -40};
const V3 kCorner{0, 0, kDepth};

struct Lit {
    float facing; // N . L
    float glint;  // N . H
    float distance;
};

Lit litCorner(const V3 &light) {
    const V3 l = unit(sub(light, kCorner));
    const V3 e = unit(sub(kEye, kCorner));
    const V3 h = unit({e[0] + l[0], e[1] + l[1], e[2] + l[2]});
    return {std::max(dot(kNormal, l), 0.0f), std::max(dot(kNormal, h), 0.0f), length(sub(light, kCorner))};
}

// The game's light: whole as far as it reaches, then fading.
float reaches(float distance, float reach, float fade) {
    return clamp01(1 - (distance - reach) / fade);
}

EffectLight light(const V3 &at, const V3 &color, float reach, float fade) {
    EffectLight l;
    l.position = {at[0], at[1], at[2]};
    l.color = {color[0], color[1], color[2]};
    l.reach = reach;
    l.fade = fade;
    return l;
}

std::vector<Case> cases(Gpu &g) {
    const std::array<uint8_t, 4> greyPx{180, 160, 140, 200};
    const gfx::TextureId grey = solid(g, greyPx);
    const Rgba tex = unorm(greyPx);
    const std::array<uint8_t, 4> specPx{255, 128, 64, 255};
    const gfx::TextureId spec = solid(g, specPx);
    const gfx::TextureId flat = solid(g, {128, 128, 255, 255});
    const std::array<uint8_t, 4> cloudPx{153, 102, 0, 255};
    const gfx::TextureId cloud = solid(g, cloudPx, gfx::TextureType::kVolume);
    const gfx::TextureId damage = solid(g, {0, 0, 0, 160}, gfx::TextureType::kVolume);
    const std::array<uint8_t, 4> noisePx{102, 0, 0, 255};
    const gfx::TextureId noise = solid(g, noisePx, gfx::TextureType::kCube);
    const gfx::TextureId black = solid(g, {0, 0, 0, 255});
    const std::array<uint8_t, 4> sparksPx{40, 20, 0, 255};
    const gfx::TextureId sparks = solid(g, sparksPx);
    const Rgba vertex{200 / 255.0f, 100 / 255.0f, 50 / 255.0f, 128 / 255.0f};
    const V3 lightColor{0.9f, 0.8f, 0.7f};
    const Rgba amb{0.2f, 0.1f, 0.05f, 1};
    const Rgba dif{0.8f, 0.9f, 1.0f, 0.6f};
    const Rgba spc{0.5f, 0.4f, 0.3f, 1};
    const float power = 4;
    const Lit at = litCorner(kLightAt);

    auto common = [=](EffectInputs &in) {
        in.textures[size_t(EffectTexture::kDiffuse)] = grey;
        in.ambient = amb;
        in.diffuse = dif;
        in.specular = spc;
        in.power = power;
    };
    std::vector<Case> out;

    // FixedDiffuse: the fixed function's attenuation, specular on.
    out.push_back({"the fixed function", "flatDiffuse",
                   [=](EffectInputs &in) {
                       common(in);
                       in.lights[0] = light(kLightAt, lightColor, 30, 20);
                       in.lightCount = 1;
                       in.useSpecular = true;
                   },
                   [=](int, int) {
                       const float range = 50;
                       const float a0 = 30 / range;
                       const float atten =
                           1 / (a0 + a0 / range * at.distance + a0 / range / range * at.distance * at.distance);
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i) {
                           const float lit = clamp01(amb[i] + dif[i] * lightColor[i] * at.facing * atten);
                           const float s = clamp01(spc[i] * lightColor[i] * maths::pow(at.glint, power) * atten);
                           o[i] = tex[i] * lit + s;
                       }
                       // Blending off, as the game's states leave it.
                       return o;
                   }});
    // Diffuse's: one light, faded, the texture's alpha unused.
    out.push_back({"lit per vertex", "Diffuse",
                   [=](EffectInputs &in) {
                       common(in);
                       in.lights[0] = light(kLightAt, lightColor, 35, 20);
                       in.lightCount = 1;
                   },
                   [=](int, int) {
                       const float i0 = reaches(at.distance, 35, 20);
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i) {
                           const float d = clamp01(lightColor[i] * i0 * at.facing * dif[i]);
                           const float s = clamp01(lightColor[i] * spc[i] * maths::pow(at.glint, power) * i0);
                           o[i] = tex[i] * (d + amb[i]) + s;
                       }
                       return o;
                   }});
    // VertexSpecular: a base pass by the first light, then one added by
    // the second.
    const V3 second{16, 16, -60};
    const Lit at2 = litCorner(second);
    out.push_back({"a base pass and a light's", "DiffuseSpecular",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kSpecular)] = spec;
                       in.lights[0] = light(kLightAt, {0.3f, 0.3f, 0.3f}, 100, 10);
                       in.lights[1] = light(second, {0.2f, 0.1f, 0.4f}, 100, 10);
                       in.lightCount = 2;
                   },
                   [=](int, int) {
                       const Rgba s = unorm(specPx);
                       const V3 c0{0.3f, 0.3f, 0.3f};
                       const V3 c1{0.2f, 0.1f, 0.4f};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i) {
                           const float base = clamp01(clamp01(c0[i] * at.facing) + amb[i]) * tex[i] +
                                              clamp01(spc[i] * maths::pow(at.glint, power)) * s[i];
                           const float more = clamp01(c1[i] * at2.facing) * tex[i] +
                                              clamp01(spc[i] * maths::pow(at2.glint, power)) * s[i];
                           o[i] = clamp01(base) + clamp01(more);
                       }
                       return o;
                   }});
    // PlanetCapture_Low: two lights, the ambient added before the clamp.
    out.push_back({"a planet's", "PlanetCapture",
                   [=](EffectInputs &in) {
                       common(in);
                       in.lights[0] = light(kLightAt, {0.3f, 0.2f, 0.1f}, 100, 10);
                       in.lights[1] = light(second, {0.3f, 0.4f, 0.5f}, 100, 10);
                       in.lightCount = 2;
                   },
                   [=](int, int) {
                       const V3 c0{0.3f, 0.2f, 0.1f};
                       const V3 c1{0.3f, 0.4f, 0.5f};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i) {
                           const float d = clamp01(amb[i] + (c0[i] * at.facing + c1[i] * at2.facing) * dif[i]);
                           const float s = clamp01(
                               spc[i] * (c0[i] * maths::pow(at.glint, power) + c1[i] * maths::pow(at2.glint, power)));
                           o[i] = tex[i] * d + s;
                       }
                       return o;
                   }});
    // DiffuseBump: the normal map straight out, lit by the base pass's
    // light; the per-light pass is drawn by the other light, added. The
    // way to the light is the corners' interpolated, not made unit length
    // again: at the middle, its part along the normal.
    out.push_back({"a normal map's", "DiffuseBumpSpecularDetail",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kNormal)] = flat;
                       in.lights[0] = light(kLightAt, {0.5f, 0.4f, 0.3f}, 100, 10);
                       in.lights[1] = light(second, {0.2f, 0.2f, 0.2f}, 100, 10);
                       in.lightCount = 2;
                   },
                   [=](int, int) {
                       // The corners' ways across cancel at the middle; the
                       // part along the normal stays.
                       auto facing = [&](const V3 &l) { return std::max(dot(kNormal, unit(sub(l, kCorner))), 0.0f); };
                       const V3 c0{0.5f, 0.4f, 0.3f};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i) {
                           const float base = clamp01(amb[i] + dif[i] * c0[i] * facing(kLightAt)) * tex[i];
                           const float more = clamp01(dif[i] * 0.2f * facing(second)) * tex[i];
                           o[i] = clamp01(base) + clamp01(more);
                       }
                       return o;
                   }});
    // The stars: the texture times the vertex colour twice over, added.
    out.push_back({"the stars'", "Starfield", [=](EffectInputs &in) { common(in); },
                   [=](int, int) {
                       Rgba src{};
                       for (size_t i = 0; i < 4; ++i)
                           src[i] = tex[i] * vertex[i] * 2;
                       return blended(src, clearColor(), gfx::Blend::kOne, gfx::Blend::kOne);
                   }});
    out.push_back({"self-illumination", "SelfIllumination", [=](EffectInputs &in) { common(in); },
                   [=](int, int) {
                       return blended({tex[0], tex[1], tex[2], tex[3] * dif[3]}, clearColor(), gfx::Blend::kSrcAlpha,
                                      gfx::Blend::kOneMinusSrcAlpha);
                   }});
    out.push_back({"a glow's", "Glow", [=](EffectInputs &in) { common(in); },
                   [=](int, int) { return Rgba{tex[0] * amb[0], tex[1] * amb[1], tex[2] * amb[2], 1}; }});
    // ZWrite: the depth over 10,000, nothing an 8-bit frame shows.
    out.push_back(
        {"the depth", "ZWrite", [=](EffectInputs &in) { common(in); }, [=](int, int) { return Rgba{0, 0, 0, 1}; }});
    // A nebula's sheet: the cloud's red weighs the diffuse, one less its
    // green the ambient; its green fades it.
    out.push_back({"a nebula's", "Nebula",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kVolume)] = cloud;
                       in.volumeScale = 64;
                   },
                   [=](int, int) {
                       const Rgba c0 = unorm(cloudPx);
                       Rgba src{};
                       for (size_t i = 0; i < 3; ++i)
                           src[i] = vertex[i] * tex[i] * (c0[0] * dif[i] + (1 - c0[1]) * amb[i]);
                       src[3] = vertex[3] * tex[3] * c0[1];
                       return blended(src, clearColor(), gfx::Blend::kOne, gfx::Blend::kOneMinusSrcAlpha);
                   }});
    out.push_back({"damage's", "Damaged",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kVolume)] = damage;
                   },
                   [=](int, int) {
                       return blended({0, 0, 0, 160 / 255.0f}, clearColor(), gfx::Blend::kSrcAlpha,
                                      gfx::Blend::kOneMinusSrcAlpha);
                   }});
    // The decal with its fires black: the lit texture darkened by the
    // opacity, then its sparks by it.
    out.push_back({"a decal's", "Decal",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kNormal)] = sparks;
                       in.textures[size_t(EffectTexture::kSpecular)] = black;
                       in.textures[size_t(EffectTexture::kDetail)] = black;
                       in.lights[0] = light(kLightAt, lightColor, 100, 10);
                       in.lights[1] = light(second, {0.1f, 0.1f, 0.1f}, 100, 10);
                       in.lightCount = 2;
                       in.opacity = 0.75f;
                       in.decalTiling = 2;
                   },
                   [=](int, int) {
                       const Rgba sp = unorm(sparksPx);
                       Rgba src{0, 0, 0, 1};
                       for (size_t i = 0; i < 3; ++i) {
                           const float lit = amb[i] + (lightColor[i] * at.facing + 0.1f * at2.facing) * dif[i];
                           src[i] = clamp01(tex[i] * lit - 0.25f) + sp[i] * 0.75f;
                       }
                       return src;
                   }});
    // A beam on a shield, hit at the middle: brightest there, fading out.
    const Rgba shieldColor{0.2f, 0.6f, 1.0f, 0.8f};
    const float coverage = 20;
    const V3 impact{16, 16, kDepth};
    out.push_back({"a beam on a shield",
                   "ShieldBeam",
                   [=](EffectInputs &in) {
                       in.textures[size_t(EffectTexture::kCube)] = noise;
                       in.impact = {impact[0], impact[1], impact[2]};
                       in.coverage = coverage;
                       in.shieldColor = shieldColor;
                       in.time = 0.3f;
                   },
                   [=](int x, int y) {
                       const V3 w{x + 0.5f, y + 0.5f, kDepth};
                       const float i = 1 - length(sub(w, impact)) / (2 * coverage);
                       const float nr = noisePx[0] / 255.0f;
                       float r = std::min(nr * nr * 4, 1.0f) + 0.3f;
                       r = r - std::floor(r / 1.4f) * 1.4f;
                       r = std::max(r, 0.6f);
                       if (r > 1)
                           r = 2 - r;
                       const float cube = i > 0 ? i * i * i : 0;
                       Rgba src{};
                       for (size_t k = 0; k < 3; ++k)
                           src[k] = r * shieldColor[k] * i + cube;
                       src[3] = i * r * shieldColor[3];
                       return blended(src, clearColor(), gfx::Blend::kSrcAlpha, gfx::Blend::kOneMinusSrcAlpha);
                   },
                   {{16, 16}, {4, 9}, {30, 2}}});
    out.push_back({"a bullet on a shield",
                   "ShieldBullet",
                   [=](EffectInputs &in) {
                       in.textures[size_t(EffectTexture::kCube)] = noise;
                       in.impact = {impact[0], impact[1], impact[2]};
                       in.coverage = coverage;
                       in.shieldColor = shieldColor;
                       in.shieldTime = 0.25f;
                   },
                   [=](int x, int y) {
                       const V3 w{x + 0.5f, y + 0.5f, kDepth};
                       const float t = 0.25f;
                       const float i = 1 - std::abs(length(sub(w, impact)) / coverage + 1 - t - 2 * t);
                       const float nr = noisePx[0] / 255.0f;
                       const float cube = i > 0 ? i * i * i : 0;
                       Rgba src{};
                       for (size_t k = 0; k < 3; ++k)
                           src[k] = shieldColor[k] * i + nr * i * 0.3f + cube * 0.5f;
                       src[3] = i * (1 - t) * shieldColor[3];
                       return blended(src, clearColor(), gfx::Blend::kSrcAlpha, gfx::Blend::kOneMinusSrcAlpha);
                   },
                   {{16, 16}, {6, 16}, {16, 30}}});
    // Warp's flash over a copy of the screen made up here.
    out.push_back({"warp's flash",
                   "Warp",
                   [=](EffectInputs &in) {
                       in.textures[size_t(EffectTexture::kScreenCopy)] = grey;
                       in.time = 0.25f;
                   },
                   [=](int, int) {
                       const float k = 1 + 0.25f * 1.7f;
                       return Rgba{tex[0] * k, tex[1] * k, tex[2] * k, 1};
                   },
                   {{16, 16}},
                   true});
    out.push_back({"the bright pass",
                   "ColorBrightPass",
                   [=](EffectInputs &in) {
                       in.textures[size_t(EffectTexture::kDiffuse)] = grey;
                       in.bloomThreshold = 0.05f;
                   },
                   [=](int, int) {
                       Rgba o{0, 0, 0, 1};
                       for (size_t i = 0; i < 3; ++i) {
                           float c = tex[i] * 0.18f / (0.05f + 0.001f);
                           c *= 1 + c / 0.64f;
                           c = std::max(c - 5, 0.0f);
                           o[i] = c / (10 + c);
                       }
                       return o;
                   },
                   {{16, 16}},
                   true});
    // A blur of a single colour: the weights' sum, scaled.
    out.push_back({"a glow's blur",
                   "ColorGlowH",
                   [=](EffectInputs &in) {
                       in.textures[size_t(EffectTexture::kDiffuse)] = grey;
                       in.glowFactor = 1.5f;
                       in.sourceWidth = kSize;
                       in.sourceHeight = kSize;
                   },
                   [=](int, int) {
                       const float sum = 0.01f + 0.03f + 0.07f + 0.15f + 0.3f + 0.15f + 0.07f + 0.03f + 0.01f;
                       return Rgba{tex[0] * sum * 1.5f, tex[1] * sum * 1.5f, tex[2] * sum * 1.5f, 1};
                   },
                   {{16, 16}},
                   true});
    return out;
}

void testDraw() {
    Gpu g;
    if (!open(g))
        return;
    const std::vector<Case> all = cases(g);
    std::set<EffectProgram> drawn;
    for (const Case &c : all) {
        run(g, c);
        for (size_t i = 0; i < findEffect(c.effect)->passCount; ++i)
            drawn.insert(findEffect(c.effect)->passes[i].program);
    }
    // Every program drawn at least once.
    CHECK(drawn.size() == kEffectProgramCount - 1);
    close(g);
}

// An image worked out here as the GPU draws it: 8-bit channels, sampled
// linearly with its edges clamped.
struct Image {
    int w = kSize;
    int h = kSize;
    std::vector<Rgba> px = std::vector<Rgba>(size_t(kSize) * kSize, Rgba{0, 0, 0, 1});

    Rgba &at(int x, int y) { return px[size_t(y) * size_t(w) + size_t(x)]; }
    Rgba texel(int x, int y) const {
        return px[size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1))];
    }
    Rgba sample(float u, float v) const {
        u = clamp01(u) * float(w) - 0.5f;
        v = clamp01(v) * float(h) - 0.5f;
        const int x = int(std::floor(u));
        const int y = int(std::floor(v));
        const float fx = u - float(x);
        const float fy = v - float(y);
        Rgba o{};
        for (size_t i = 0; i < 4; ++i)
            o[i] = (texel(x, y)[i] * (1 - fx) + texel(x + 1, y)[i] * fx) * (1 - fy) +
                   (texel(x, y + 1)[i] * (1 - fx) + texel(x + 1, y + 1)[i] * fx) * fy;
        return o;
    }
    void store(int x, int y, const Rgba &c) {
        Rgba q{};
        for (size_t i = 0; i < 4; ++i)
            q[i] = float(std::lround(clamp01(c[i]) * 255)) / 255.0f;
        at(x, y) = q;
    }
};

// A full-screen pass over a viewport of vw x vh, its texture coordinates
// 0 to uv, half a pixel up and left as Direct3D samples them.
void screenPass(Image &to, int vw, int vh, float uv, const std::function<Rgba(float u, float v)> &shade,
                gfx::Blend sf = gfx::Blend::kOne, gfx::Blend df = gfx::Blend::kZero) {
    for (int y = 0; y < vh; ++y)
        for (int x = 0; x < vw; ++x) {
            const float u = (float(x) + 0.5f) / float(vw) * uv - 0.5f * uv / float(vw);
            const float v = (float(y) + 0.5f) / float(vh) * uv - 0.5f * uv / float(vh);
            to.store(x, y, blended(shade(u, v), to.at(x, y), sf, df));
        }
}

std::function<Rgba(float, float)> blurOf(const Image &src, const BlurKernel &k, int vw, int vh, float scale) {
    return [&src, &k, vw, vh, scale](float u, float v) {
        Rgba sum{};
        const int half = k.taps / 2;
        for (int i = 0; i < k.taps; ++i) {
            float tu = u + (k.across ? float(i - half) / float(vw) : 0);
            float tv = v + (k.across ? 0 : float(i - half) / float(vh));
            const Rgba s = src.sample(tu, tv);
            for (size_t c = 0; c < 4; ++c)
                sum[c] += s[c] * k.weights[size_t(i)];
        }
        for (float &c : sum)
            c *= scale;
        return sum;
    };
}

// The chain over a scene of a bright square, with a glowing one drawn
// into the glows' list: its pixels against the passes run here.
void testChain() {
    Gpu g;
    if (!open(g))
        return;
    const std::array<uint8_t, 4> whitePx{255, 255, 255, 255};
    const std::array<uint8_t, 4> glowPx{40, 200, 120, 255};
    const gfx::TextureId white = solid(g, whitePx);
    const gfx::TextureId glowTex = solid(g, glowPx);
    gfx::MeshId square = 0;
    gfx::MeshId small = 0;
    auto rect = [&](float x0, float y0, float x1, float y1, gfx::MeshId &out) {
        const float xs[4] = {x0, x1, x1, x0};
        const float ys[4] = {y0, y0, y1, y1};
        std::vector<gfx::Vertex> v(4);
        for (size_t i = 0; i < 4; ++i)
            v[i] = {{xs[i], ys[i], kDepth}, {0, 0}, {0, 0}, {0, 0, -1}, {255, 255, 255, 255}};
        CHECK(!g.r->createMesh(v, {0, 1, 2, 0, 2, 3}, out));
    };
    rect(10, 10, 22, 22, square);
    rect(4, 4, 8, 8, small);
    PostSettings settings;
    settings.glowScale = 1.1f;
    // One of the bloom's blurs each way, not three: each rounds to 8 bits,
    // and the GPU's filtering rounds its own way, so that over three of
    // the faint values the bloom has they drift apart by a few levels.
    settings.bloomPasses = 1;
    PostChain chain;
    CHECK(!chain.create(*g.r, g.programs, kSize, kSize, settings));
    CHECK(chain.active());

    auto draw = [&](const char *effect, gfx::TextureId t, gfx::MeshId mesh) {
        EffectInputs in;
        in.textures[size_t(EffectTexture::kDiffuse)] = t;
        in.ambient = {1, 1, 1, 1};
        in.diffuse = {1, 1, 1, 1};
        EffectUniforms u;
        gfx::DrawCall call;
        effectCall(*findEffect(effect), 0, in, g.programs, u, call);
        call.mesh = mesh;
        call.indexCount = 6;
        call.state.cull = gfx::Cull::kNone;
        g.r->draw(call);
    };
    const Color black{0, 0, 0};
    g.r->captureNextFrame();
    g.r->beginFrame(pixels(), kEye, black);
    draw("SelfIllumination", white, square);
    chain.copyScene();
    chain.beginGlows();
    g.r->setView(pixels(), kEye);
    draw("Glow", glowTex, small);
    chain.endGlows();
    chain.bloom();
    g.r->endFrame(nullptr);
    std::vector<uint8_t> got;
    CHECK(g.r->takeCapture(got) && got.size() == size_t(kSize) * kSize * 4);

    // The same, here.
    Image frame;
    for (int y = 10; y < 22; ++y)
        for (int x = 10; x < 22; ++x)
            frame.store(x, y, {1, 1, 1, 1});
    const Image scene = frame;
    Image glow;
    for (int y = 4; y < 8; ++y)
        for (int x = 4; x < 8; ++x)
            glow.store(x, y, unorm(glowPx));
    Image bloomTarget;
    screenPass(bloomTarget, kSize, kSize, 1, blurOf(glow, *blurKernel(*findEffect("ColorGlowH")), kSize, kSize, 1.1f));
    glow = Image();
    screenPass(glow, kSize, kSize, 1, blurOf(bloomTarget, *blurKernel(*findEffect("ColorGlowV")), kSize, kSize, 1.1f));
    // The bloom target cleared transparent adds nothing; the glows added.
    screenPass(
        frame, kSize, kSize, 1, [&](float u, float v) { return glow.sample(u, v); }, gfx::Blend::kOne,
        gfx::Blend::kOne);
    const int half = kSize / 2;
    Image bright;
    screenPass(bright, half, half, 1, [&](float u, float v) {
        const Rgba s = scene.sample(u, v);
        Rgba o{0, 0, 0, 1};
        for (size_t i = 0; i < 3; ++i) {
            float c = s[i] * 0.18f / (0.08f + 0.001f);
            c *= 1 + c / 0.64f;
            c = std::max(c - 5, 0.0f);
            o[i] = c / (10 + c);
        }
        return o;
    });
    Image a = bright;
    for (int i = 0; i < settings.bloomPasses; ++i) {
        Image b;
        screenPass(b, half, half, 0.5f, blurOf(a, *blurKernel(*findEffect("ColorBloomV")), half, half, 1.1f));
        a = Image();
        screenPass(a, half, half, 0.5f, blurOf(b, *blurKernel(*findEffect("ColorBloomH")), half, half, 1.1f));
    }
    screenPass(
        frame, kSize, kSize, 0.5f, [&](float u, float v) { return a.sample(u, v); }, gfx::Blend::kOne,
        gfx::Blend::kOne);
    if (got.size() == size_t(kSize) * kSize * 4) {
        int bad = 0;
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const uint8_t *p = &got[(size_t(y) * kSize + size_t(x)) * 4];
                int d = 0;
                for (size_t i = 0; i < 3; ++i)
                    d = std::max(d, std::abs(int(p[i]) - int(std::lround(frame.at(x, y)[i] * 255))));
                if (d > 3 && bad++ < 4)
                    std::fprintf(stderr, "effects: the chain at (%d, %d): got %d %d %d, want %.1f %.1f %.1f\n", x, y,
                                 p[0], p[1], p[2], frame.at(x, y)[0] * 255, frame.at(x, y)[1] * 255,
                                 frame.at(x, y)[2] * 255);
            }
        CHECK(bad == 0);
        // The bloom reaches past the square, and the glow past its own.
        CHECK(frame.at(8, 16)[0] > 0.02f && frame.at(9, 6)[1] > 0.02f);
    }
    chain.destroy();
    g.r->destroyMesh(square);
    g.r->destroyMesh(small);
    close(g);
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.effects",
                                        {
                                            {"the table", [](const auto &) { testTable(); }},
                                            {"the passes chosen", [](const auto &) { testPasses(); }},
                                            {"their states and calls", [](const auto &) { testStates(); }},
                                            {"each program drawn", [](const auto &) { testDraw(); }},
                                            {"the post-process chain", [](const auto &) { testChain(); }},
                                        });

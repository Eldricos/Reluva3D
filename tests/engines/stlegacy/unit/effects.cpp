// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests of its effects (render/effects.h,
// render/post.h, render/lights.h): the table, the passes chosen and their
// states, from pass to pass and draw to draw, the lights a draw is given
// and the shadows' casters, then
// each program drawn by the SDL GPU backend on SDL's offscreen video
// driver over a scene made up here, its pixels against what the effect
// computes worked out here, and the post-process chain over a scene, run
// pass by pass here too. Without a GPU the drawing says so and passes.

#include "engines/stlegacy/render/map_gpu.h"
#include "engines/stlegacy/render/model_gpu.h"
#include "engines/stlegacy/render/effects.h"
#include "engines/stlegacy/render/lights.h"
#include "engines/stlegacy/render/post.h"
#include "engines/stlegacy/render/shadow.h"

#include "backends/platform/sdl3/sdl_system.h"
#include "common/maths.h"
#include "common/text.h"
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
#include <tuple>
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
    size_t held = 0;
    std::set<EffectProgram> used;
    for (const EffectInfo &e : all) {
        CHECK(findEffect(e.name) == &e);
        drawing += e.low().passCount > 0;
        post += e.postProcess;
        CHECK(e.heldCount >= 1 && e.heldCount <= e.held.size());
        for (size_t t = 0; t < e.heldCount; ++t) {
            const EffectTechnique &tech = e.held[t];
            ++held;
            for (size_t u = 0; u < t; ++u)
                CHECK(e.held[u].quality != tech.quality || e.held[u].only12 != tech.only12);
            CHECK(tech.passCount <= kMaxEffectPasses);
            for (size_t i = 0; i < tech.passCount; ++i) {
                used.insert(tech.passes[i].program);
                CHECK(tech.passes[i].program != EffectProgram::kNone);
                CHECK(tech.passes[i].textureCount <= e.mostTextures || e.mostTextures == 0);
            }
        }
    }
    CHECK(drawing == 34 && post == 5);
    CHECK(held == 59);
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
        fixed += std::string(e.low().name) == "FixedDiffuse";
    CHECK(fixed == 6);
    CHECK(blurKernel(*findEffect("ColorBloomH"))->taps == 13 && blurKernel(*findEffect("ColorGlowV"))->taps == 9 &&
          !blurKernel(*findEffect("Diffuse")));
}

std::string picked(const char *effect, GraphicsDetail detail, PixelShaders shaders = PixelShaders::kPs2b,
                   bool patched12 = false) {
    const EffectTechnique *t = chooseTechnique(*findEffect(effect), detail, shaders, patched12);
    return t ? text::format("%s %d", t->name, techniqueQuality(*t, patched12)) : "none";
}

// 0x567050's choice: the cap by level (0x567104), the card's validation,
// the first validated where none is within the cap, and 1.2's post-process
// techniques.
void testChoose() {
    CHECK(detailQuality(GraphicsDetail::kLow) == 2 && detailQuality(GraphicsDetail::kMedium) == 3 &&
          detailQuality(GraphicsDetail::kHigh) == 3 && detailQuality(GraphicsDetail::kVeryHigh) == 5);
    CHECK(std::string(graphicsDetailName(GraphicsDetail::kVeryHigh)) == "Very High");
    for (const EffectInfo &e : effects())
        CHECK(chooseTechnique(e, GraphicsDetail::kLow) == &e.low());
    CHECK(picked("Diffuse", GraphicsDetail::kMedium) == "RenderDiffuse 3");
    CHECK(picked("PlanetCapture", GraphicsDetail::kHigh) != picked("PlanetCapture", GraphicsDetail::kVeryHigh));
    CHECK(picked("PlanetCapture", GraphicsDetail::kVeryHigh) == "PlanetCapture 4");
    // ps_2_0: ps_2_b's techniques left out, the next best picked.
    CHECK(picked("DiffuseBumpSpecular", GraphicsDetail::kHigh) == "BumpSpecularFull 3");
    CHECK(picked("DiffuseBumpSpecular", GraphicsDetail::kHigh, PixelShaders::kPs20) == "DiffuseBump 2");
    CHECK(picked("Cloaking", GraphicsDetail::kMedium, PixelShaders::kPs20) == "FixedDiffuse 1");
    // Below ps_2_0: nothing drawn but the post-process effects, 1.0's with
    // no technique to pick and 1.2's with its empty one.
    CHECK(picked("Diffuse", GraphicsDetail::kLow, PixelShaders::kPs11) == "none");
    CHECK(picked("Glow", GraphicsDetail::kLow, PixelShaders::kPs11) == "none");
    CHECK(picked("ColorBloomH", GraphicsDetail::kLow, PixelShaders::kPs11) == "none");
    CHECK(picked("ColorBloomH", GraphicsDetail::kLow, PixelShaders::kPs11, true) == "PostProcess 0");
    CHECK(chooseTechnique(*findEffect("ColorBloomH"), GraphicsDetail::kLow, PixelShaders::kPs11, true)->passCount == 0);
    CHECK(picked("ColorBloomH", GraphicsDetail::kVeryHigh, PixelShaders::kPs20, true) == "PostProcess 1");
    CHECK(chooseTechnique(*findEffect("ColorBloomH"), GraphicsDetail::kLow, PixelShaders::kPs2b, true)->passCount == 1);
    CHECK(!validates(findEffect("DiffuseBumpSpecular")->held[1], PixelShaders::kPs20) &&
          validates(findEffect("DiffuseBumpSpecular")->held[1], PixelShaders::kPs2b));
}

// 0x567d40's count and 0x567bc0's choice: a technique with a shadow, a
// base and a per-light pass; one with none of them.
void testPasses() {
    const EffectTechnique &bump = findEffect("DiffuseBump")->low();
    const EffectTechnique &plain = findEffect("Diffuse")->low();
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
    const EffectTechnique &lava = findEffect("planet_lava")->low();
    c = choosePass(lava, 0, in);
    CHECK(std::string(lava.passes[size_t(c.pass)].name) == "BasePass");
    c = choosePass(plain, 0, in);
    CHECK(c.pass == 0 && c.light == -1);
    // Cloaking's: two plain passes, then the shadow or base pass and the
    // per-light passes.
    const EffectTechnique &cloak = *chooseTechnique(*findEffect("Cloaking"), GraphicsDetail::kHigh);
    CHECK(effectPassCount(cloak, 2) == 4);
    c = choosePass(cloak, 2, in);
    CHECK(std::string(cloak.passes[size_t(c.pass)].name) == "ShadowPass" && c.light == 0);
}

// A pass's states: its own over the game's, and those of the draw's
// earlier passes kept, as Begin with D3DXFX_DONOTSAVESTATE leaves them
// (0x568637).
void testStates() {
    GameStates game;
    const EffectTechnique &bump = findEffect("DiffuseBump")->low();
    const gfx::DrawState perLight = passState(bump.passes[2], game);
    // Blending on with the destination One, the source the game's One.
    CHECK(perLight.src == gfx::Blend::kOne && perLight.dst == gfx::Blend::kOne && perLight.depthWrite);
    const gfx::DrawState nebula = passState(findEffect("NebulaPrelight")->low().passes[0], game);
    CHECK(!nebula.depthTest && !nebula.depthWrite && nebula.cull == gfx::Cull::kFront &&
          nebula.dst == gfx::Blend::kOneMinusSrcAlpha);
    const gfx::DrawState fixed = passState(findEffect("flatDiffuse")->low().passes[0], game);
    CHECK(fixed.src == gfx::Blend::kOne && fixed.dst == gfx::Blend::kZero && fixed.depthTest);
    game.blend = true;
    game.src = gfx::Blend::kSrcAlpha;
    game.dst = gfx::Blend::kOneMinusSrcAlpha;
    const gfx::DrawState blended = passState(findEffect("flatDiffuse")->low().passes[0], game);
    CHECK(blended.src == gfx::Blend::kSrcAlpha && blended.dst == gfx::Blend::kOneMinusSrcAlpha);
    const EffectPass &write = findEffect("StencilWriteScreenGeometry")->low().passes[0];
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

    // Cloaking's diffuse pass sets no states of its own: it draws with the
    // distortion pass's blending and depth writes off, not the game's.
    const EffectInfo &cloaking = *findEffect("Cloaking");
    const EffectTechnique &cloak = *chooseTechnique(cloaking, GraphicsDetail::kHigh);
    in.lightCount = 1;
    effectCall(cloaking, cloak, 2, in, programs, u, call);
    const gfx::DrawState after = call.state;
    const gfx::DrawState alone = passState(cloak.passes[size_t(choosePass(cloak, 2, in).pass)], game);
    CHECK(!after.depthWrite && after.src == gfx::Blend::kSrcAlpha && after.dst == gfx::Blend::kOneMinusSrcAlpha);
    CHECK(alone.depthWrite);
}

// The device's states from draw to draw (EffectStates): the manager's
// eleven the game's again at each draw (0x566eb0), the stencil's others
// kept from the draws before until a pass sets them.
void testTracker() {
    GameStates game;
    EffectInputs in;
    in.lightCount = 1;
    EffectPrograms programs{};
    EffectUniforms u;
    gfx::DrawCall call;
    EffectStates states;
    const EffectInfo &cloaking = *findEffect("Cloaking");
    const EffectTechnique &cloak = *chooseTechnique(cloaking, GraphicsDetail::kHigh);
    // Within its draw, as without the tracker: the distortion pass's.
    gfx::DrawCall alone;
    effectCall(cloaking, cloak, 2, in, programs, u, alone);
    for (int n = 0; n <= 2; ++n)
        effectCall(cloaking, cloak, n, in, programs, u, call, &states);
    CHECK(call.state.depthWrite == alone.state.depthWrite && call.state.src == alone.state.src &&
          call.state.dst == alone.state.dst && !call.state.depthWrite);
    for (int n = 3; n < effectPassCount(cloak, in.lightCount); ++n)
        effectCall(cloaking, cloak, n, in, programs, u, call, &states);
    // The next draw: Diffuse's pass sets neither, so it draws with the
    // game's, the cloak's left behind.
    const EffectInfo &diffuse = *findEffect("Diffuse");
    const EffectTechnique &plain = *chooseTechnique(diffuse, GraphicsDetail::kHigh);
    effectCall(diffuse, plain, 0, in, programs, u, call, &states);
    const gfx::DrawState own = passState(plain.passes[0], game);
    CHECK(call.state.depthWrite && own.depthWrite && call.state.src == own.src && call.state.dst == own.dst);

    // The stencil: StencilWriteScreenGeometry sets all five, then a draw
    // whose pass turns the test on alone tests by the function, reference
    // and operation left, where the draw alone would have the defaults.
    states.reset();
    const EffectInfo &write = *findEffect("StencilWriteScreenGeometry");
    effectCall(write, write.low(), 0, in, programs, u, call, &states);
    const gfx::StencilFunc written = call.stencil;
    CHECK(written.enabled && written.pass == gfx::StencilOp::kReplace);
    PassStates on;
    on.stencil.enabled = true;
    on.stencilSets = kSetsStencilEnable;
    states.beginDraw();
    CHECK(!states.held().stencil.enabled && states.held().stencil.ref == written.ref);
    states.applyPass(on);
    const gfx::StencilFunc &kept = states.held().stencil;
    CHECK(kept.enabled && kept.compare == written.compare && kept.ref == written.ref &&
          kept.readMask == written.readMask && kept.pass == written.pass);
    EffectStates fresh;
    fresh.applyPass(on);
    CHECK(fresh.held().stencil.pass == gfx::StencilOp::kKeep && fresh.held().stencil.ref == 0);
    // A Diffuse draw next: the test off again (the manager's eleventh),
    // the rest still held for a later draw.
    effectCall(diffuse, plain, 0, in, programs, u, call, &states);
    CHECK(!call.stencil.enabled && states.held().stencil.ref == written.ref);
    // Both of the table's stencil effects set all five, as their files do.
    CHECK(write.low().passes[0].states.stencilSets == kSetsStencilAll &&
          findEffect("StencilTestScreenGeometry")->low().passes[0].states.stencilSets == kSetsStencilAll);
}

// The lights a draw is given (0x56a4f0): directed ones behind the object,
// point ones that reach it nearest the edge first, the shadow light
// first, at most three; the ambient summed, the material's added.
void testLights() {
    const gfx::Vec3 centre{100, 0, 0};
    std::vector<SceneLight> lights(6);
    lights[0].kind = SceneLightKind::kAmbient;
    lights[0].color = {0.1f, 0.2f, 0.3f};
    lights[1].kind = SceneLightKind::kPoint; // 200 away, reaching 250 + 50, the radius 10: ranked -110
    lights[1].position = {300, 0, 0};
    lights[1].start = 250;
    lights[1].range = 50;
    lights[1].color = {1, 0, 0};
    lights[2].kind = SceneLightKind::kPoint; // a range of 1 or less: three times the start, 300; -310
    lights[2].position = {100, 100, 0};
    lights[2].start = 100;
    lights[2].range = 1;
    lights[3].kind = SceneLightKind::kPoint; // 1,000 away, out of reach
    lights[3].position = {1100, 0, 0};
    lights[3].start = 500;
    lights[3].range = 400;
    lights[4].kind = SceneLightKind::kDirected;
    lights[4].forward = {0, 0, 1};
    lights[5].kind = SceneLightKind::kAmbient;
    lights[5].color = {0.2f, 0.2f, 0.2f};
    std::array<EffectLight, kMaxEffectLights> out{};
    CHECK(gatherLights(lights, -1, centre, 10, out) == 3);
    CHECK(out[0].position[2] == -10000 && out[0].position[0] == 100 && out[0].reach == 20000 && out[0].fade == 60000 &&
          !out[0].flag);
    CHECK(out[1].position[1] == 100 && out[1].reach == 100 && out[1].fade == 300);
    CHECK(out[2].position[0] == 300 && out[2].reach == 250 && out[2].fade == 50 && out[2].color[0] == 1);
    // The shadow light first and flagged, the cap below it.
    LightSettings two;
    two.maxLights = 2;
    CHECK(gatherLights(lights, 1, centre, 10, out, two) == 2);
    CHECK(out[0].flag && out[0].position[0] == 300 && out[1].position[2] == -10000 && !out[1].flag);
    // A tie keeps the order the lights came in.
    std::vector<SceneLight> both(2);
    both[0].kind = both[1].kind = SceneLightKind::kDirected;
    both[0].color = {1, 0, 0};
    both[1].color = {0, 1, 0};
    CHECK(gatherLights(both, -1, centre, 10, out) == 2 && out[0].color[0] == 1 && out[1].color[1] == 1);
    const gfx::Vec3 ambient = sceneAmbient(lights);
    CHECK(std::fabs(ambient[0] - 0.3f) < 1e-6f && std::fabs(ambient[2] - 0.5f) < 1e-6f);
    const std::array<float, 4> m = materialAmbient(ambient, {0.8f, 0.1f, 0.0f, 0.5f}, 2);
    CHECK(m[0] == 1 && std::fabs(m[1] - 0.9f) < 1e-6f && std::fabs(m[2] - 1.0f) < 1e-6f && m[3] == 0.5f);
}

// The casters a receiver's map is drawn with (0x580eb0): in the light's
// box, not the receiver, and on a small receiver only the strong.
void testCasters() {
    const ShadowView v = shadowView({0, 0, -1}, {0, 0, 0}, 10, {0, 1, 0});
    CHECK(castsInto(v, {0, 0, 0}, 1));
    CHECK(castsInto(v, {15, 0, -100}, 6) && !castsInto(v, {17, 0, -100}, 6)); // beside the box, by its radius
    CHECK(castsInto(v, {0, 0, -9000}, 1));                                    // between the light and the box
    CHECK(!castsInto(v, {0, 0, 20}, 5) && castsInto(v, {0, 0, 14}, 5));       // past the far side
    CHECK(!castsInto(v, {0, 0, -11000}, 1));                                  // behind the light's eye
    std::vector<ShadowObject> objects(5);
    objects[0] = {{0, 0, 0}, 10, true, false};    // the receiver
    objects[1] = {{3, 0, -50}, 2, true, false};   // in the box
    objects[2] = {{40, 0, -50}, 2, true, true};   // outside it
    objects[3] = {{-3, 3, -20}, 2, false, false}; // doesn't cast
    objects[4] = {{0, -4, -30}, 2, true, true};   // strong
    std::vector<size_t> got = shadowCasters(v, objects, 0, false);
    CHECK(got == std::vector<size_t>({1, 4}));
    got = shadowCasters(v, objects, 0, true);
    CHECK(got == std::vector<size_t>({4}));
    got = shadowCasters(v, objects, 1, false);
    CHECK(got == std::vector<size_t>({0, 4}));
}

// The viewer's card, by name and by its key, and a map object's place in
// the viewer's axes: as its points placed in the game's, then swapped.
void testViewer() {
    PixelShaders s = PixelShaders::kPs2b;
    CHECK(parsePixelShaders("ps20", s) && s == PixelShaders::kPs20);
    CHECK(parsePixelShaders("PS11", s) && s == PixelShaders::kPs11);
    CHECK(!parsePixelShaders("ps30", s) && s == PixelShaders::kPs11);
    CHECK(std::string(pixelShadersName(PixelShaders::kPs20, true)) == "ps_2_0");
    CHECK(nextShaders(PixelShaders::kPs2b) == PixelShaders::kPs20 &&
          nextShaders(PixelShaders::kPs20) == PixelShaders::kPs11 &&
          nextShaders(PixelShaders::kPs11) == PixelShaders::kPs2b);
    // Turned a quarter about y (the game's up), then moved.
    const float m[12] = {0, 0, -1, 0, 1, 0, 1, 0, 0, 10, 20, 30};
    Xform x;
    std::copy(std::begin(m), std::end(m), x.m.begin());
    const gfx::Mat4 w = viewerMatrix(m);
    for (const V3 &p : {V3{1, 2, 3}, V3{-4, 0.5f, 7}}) {
        const std::array<float, 3> game = x.apply(p.data());
        const gfx::Vec3 want = viewerAxes(game.data());
        const V3 q{p[0], p[2], p[1]};
        for (size_t r = 0; r < 3; ++r)
            CHECK(std::fabs(w[r] * q[0] + w[4 + r] * q[1] + w[8 + r] * q[2] + w[12 + r] - want[r]) < 1e-5f);
    }
    const gfx::Mat4 view =
        gfx::multiply(gfx::perspective(1, 1, 1, 100), gfx::lookAlong({0, 0, 0}, {0, 1, 0}, {0, 0, 1}));
    CHECK(sphereInView(view, {0, 50, 0}, 1) && !sphereInView(view, {0, -50, 0}, 1));
    CHECK(!sphereInView(view, {0, 150, 0}, 10) && sphereInView(view, {0, 150, 0}, 60));
    CHECK(!sphereInView(view, {80, 50, 0}, 1) && sphereInView(view, {80, 50, 0}, 60));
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
    bool screen = false;                          // drawn with the identity view, as a full-screen pass
    GraphicsDetail detail = GraphicsDetail::kLow; // whose technique is drawn
    PixelShaders shaders = PixelShaders::kPs2b;   // on a card with these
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
    const EffectTechnique *technique = chooseTechnique(effect, c.detail, c.shaders);
    CHECK(technique);
    if (!technique)
        return;
    const int passes = effectPassCount(*technique, in.lightCount);
    CHECK(passes > 0 && passes <= int(kMaxEffectPasses));
    EffectUniforms u[kMaxEffectPasses];
    for (int n = 0; n < passes && n < int(kMaxEffectPasses); ++n) {
        gfx::DrawCall call;
        effectCall(effect, *technique, n, in, g.programs, u[n], call);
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
    // Medium and above.
    const GraphicsDetail medium = GraphicsDetail::kMedium;
    // RenderDiffuse: up to eight lights summed, then clamped.
    const V3 third{16, 16, -80};
    const Lit at3 = litCorner(third);
    out.push_back({"eight lights' sum",
                   "Diffuse",
                   [=](EffectInputs &in) {
                       common(in);
                       in.lights[0] = light(kLightAt, {0.3f, 0.2f, 0.1f}, 100, 10);
                       in.lights[1] = light(second, {0.3f, 0.4f, 0.2f}, 100, 10);
                       in.lights[2] = light(third, {0.2f, 0.3f, 0.5f}, 100, 10);
                       in.lightCount = 3;
                   },
                   [=](int, int) {
                       const V3 c[3] = {{0.3f, 0.2f, 0.1f}, {0.3f, 0.4f, 0.2f}, {0.2f, 0.3f, 0.5f}};
                       const Lit l[3] = {at, at2, at3};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i) {
                           float d = 0;
                           float s = 0;
                           for (size_t k = 0; k < 3; ++k) {
                               d += c[k][i] * l[k].facing * dif[i];
                               s += c[k][i] * spc[i] * maths::pow(l[k].glint, power);
                           }
                           o[i] = tex[i] * (std::min(d, 1.0f) + amb[i]) + std::min(s, 1.0f);
                       }
                       return o;
                   },
                   {{16, 16}, {3, 28}},
                   false,
                   medium});
    // BumpSpecularFull: the normal map's light per pixel, the highlight
    // times the specular map and the material's.
    out.push_back({"a normal map's at Medium",
                   "DiffuseBumpSpecular",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kNormal)] = flat;
                       in.textures[size_t(EffectTexture::kSpecular)] = spec;
                       in.lights[0] = light(kLightAt, {0.5f, 0.4f, 0.3f}, 100, 10);
                       in.lightCount = 1;
                   },
                   [=](int, int) {
                       const Rgba s = unorm(specPx);
                       const V3 c0{0.5f, 0.4f, 0.3f};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i)
                           o[i] = clamp01(dif[i] * c0[i] * at.facing + amb[i]) * tex[i] +
                                  spc[i] * s[i] * c0[i] * maths::pow(at.glint, power);
                       return o;
                   },
                   {{16, 16}},
                   false,
                   medium});
    // On a ps_2_0 card High picks DiffuseBump's technique of it, not
    // BumpSpecularFull: the normal map's light, no highlight.
    out.push_back({"a normal map's on ps_2_0",
                   "DiffuseBumpSpecular",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kNormal)] = flat;
                       in.textures[size_t(EffectTexture::kSpecular)] = spec;
                       in.lights[0] = light(kLightAt, {0.5f, 0.4f, 0.3f}, 100, 10);
                       in.lightCount = 1;
                   },
                   [=](int, int) {
                       const float facing = std::max(dot(kNormal, unit(sub(kLightAt, kCorner))), 0.0f);
                       const V3 c0{0.5f, 0.4f, 0.3f};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i)
                           o[i] = clamp01(amb[i] + dif[i] * c0[i] * facing) * tex[i];
                       return o;
                   },
                   {{16, 16}},
                   false,
                   GraphicsDetail::kHigh,
                   PixelShaders::kPs20});
    // SpecularFull: the vertex's normal, the light and the half vector
    // packed into 0 to 1 and lit per pixel.
    out.push_back({"lit per pixel",
                   "DiffuseSpecular",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kSpecular)] = spec;
                       in.lights[0] = light(kLightAt, {0.4f, 0.5f, 0.3f}, 100, 10);
                       in.lightCount = 1;
                   },
                   [=](int, int) {
                       const Rgba s = unorm(specPx);
                       const V3 c0{0.4f, 0.5f, 0.3f};
                       Rgba o{};
                       for (size_t i = 0; i < 3; ++i)
                           o[i] = clamp01(dif[i] * c0[i] * at.facing + amb[i]) * tex[i] +
                                  s[i] * c0[i] * maths::pow(at.glint, power);
                       return o;
                   },
                   {{16, 16}},
                   false,
                   medium});
    // Render q3: the texture times the diffuse colour and the cloud's
    // green, blended over what's there by the pass's states.
    out.push_back({"a nebula's prelit",
                   "NebulaPrelight",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kVolume)] = cloud;
                   },
                   [=](int, int) {
                       const Rgba c = unorm(cloudPx);
                       Rgba src{};
                       for (size_t i = 0; i < 4; ++i)
                           src[i] = tex[i] * dif[i] * c[1];
                       const EffectTechnique &t = *chooseTechnique(*findEffect("NebulaPrelight"), medium);
                       const gfx::DrawState st = passState(t.passes[0], GameStates{});
                       return blended(src, clearColor(), st.src, st.dst);
                   },
                   {{16, 16}},
                   false,
                   medium});
    // The transwarp portal: the screen's copy read through the surface,
    // opaque below y 160.
    const std::array<uint8_t, 4> copyPx{30, 200, 90, 255};
    const gfx::TextureId copy = solid(g, copyPx);
    out.push_back({"the portal's",
                   "TranswarpPortal",
                   [=](EffectInputs &in) {
                       common(in);
                       in.textures[size_t(EffectTexture::kNormal)] = flat;
                       in.textures[size_t(EffectTexture::kScreenCopy)] = copy;
                       // Not the portal's: cloaking's would tint and fade.
                       in.cloakColor = {1, 0, 1, 0.5f};
                   },
                   [=](int, int) { return unorm(copyPx); },
                   {{16, 16}},
                   false,
                   medium});
    // The zoom's motion blur: eight reads of the copy averaged.
    out.push_back({"the zoom's blur",
                   "ScreenZoomMotionBlur",
                   [=](EffectInputs &in) {
                       in.textures[size_t(EffectTexture::kScreenCopy)] = copy;
                       in.time = 0.25f;
                   },
                   [=](int, int) { return unorm(copyPx); },
                   {{16, 16}, {2, 30}},
                   true,
                   medium});
    // BinkConversion: the three planes' reds by the rows given.
    const std::array<uint8_t, 4> lumPx{200, 0, 0, 255};
    const std::array<uint8_t, 4> crPx{100, 0, 0, 255};
    const std::array<uint8_t, 4> cbPx{50, 0, 0, 255};
    const gfx::TextureId lum = solid(g, lumPx);
    const gfx::TextureId cr = solid(g, crPx);
    const gfx::TextureId cb = solid(g, cbPx);
    static constexpr float kRows[4][4] = {
        {1.0f, 0.4f, 0, -0.2f}, {1.0f, -0.3f, -0.2f, 0.1f}, {1.0f, 0, 0.6f, -0.3f}, {1.0f, 0, 0, 1.0f}};
    out.push_back({"a movie's colours",
                   "BinkConversion",
                   [=](EffectInputs &in) {
                       // A base pass, drawn only with a light (0x567d40).
                       in.lightCount = 1;
                       in.textures[size_t(EffectTexture::kBinkLuminance)] = lum;
                       in.textures[size_t(EffectTexture::kBinkChrominanceR)] = cr;
                       in.textures[size_t(EffectTexture::kBinkChrominanceB)] = cb;
                       for (size_t r = 0; r < 4; ++r)
                           for (size_t k = 0; k < 4; ++k)
                               in.bink[r][k] = kRows[r][k];
                   },
                   [=](int, int) {
                       const float c[4] = {lumPx[0] / 255.0f, crPx[0] / 255.0f, cbPx[0] / 255.0f, kRows[3][0]};
                       Rgba o{0, 0, 0, kRows[3][3]};
                       for (size_t r = 0; r < 3; ++r)
                           for (size_t k = 0; k < 4; ++k)
                               o[r] += kRows[r][k] * c[k];
                       return o;
                   },
                   {{16, 16}},
                   false,
                   medium});
    return out;
}

// 0x580080's sizes, 0x5803d0's view and 0x581231's cutoff.
void testShadowView() {
    CHECK(shadowMapSize(GraphicsDetail::kLow, 5000) == 0);
    CHECK(shadowMapSize(GraphicsDetail::kMedium, 100) == 32 && shadowMapSize(GraphicsDetail::kMedium, 127.9f) == 32 &&
          shadowMapSize(GraphicsDetail::kMedium, 128) == 64 && shadowMapSize(GraphicsDetail::kMedium, 600) == 256 &&
          shadowMapSize(GraphicsDetail::kMedium, 63) == 0);
    CHECK(shadowMapSize(GraphicsDetail::kHigh, 32) == 32 && shadowMapSize(GraphicsDetail::kHigh, 512) == 512);
    CHECK(shadowMapSize(GraphicsDetail::kVeryHigh, 0) == 32 && shadowMapSize(GraphicsDetail::kVeryHigh, 31) == 32 &&
          shadowMapSize(GraphicsDetail::kVeryHigh, 1e6f) == 1024);
    CHECK(!receiverInMap(99.9f) && receiverInMap(100));
    CHECK(std::fabs(shadowScreenSize(10, 100, 2 * maths::atan(1.0f), 600) - 30) < 1e-3f);
    // The sphere fills the map; its depth from (10005 - 5) / 10020 on the
    // near side to 1 on the far: the light's eye camNear and camDist off
    // its near side, the far plane at its far side.
    const ShadowView v = shadowView({0, 0, -1}, {16, 16, 0}, 10, {0, 1, 0});
    auto clip = [&](const V3 &p) {
        const gfx::Mat4 &m = v.viewProj;
        V3 o{};
        for (size_t r = 0; r < 3; ++r)
            o[r] = m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r];
        return o;
    };
    const V3 near = clip({16, 16, -10});
    const V3 far = clip({16, 16, 10});
    const V3 edge = clip({26, 16, 0});
    CHECK(std::fabs(near[0]) < 1e-4f && std::fabs(near[1]) < 1e-4f);
    CHECK(std::fabs(near[2] - 10000.0f / 10020) < 1e-5f && std::fabs(far[2] - 1) < 1e-5f);
    CHECK(std::fabs(std::fabs(edge[0]) - 1) < 1e-4f && std::fabs(edge[1]) < 1e-4f);
    CHECK(std::fabs(v.eye[2] + (5 + 10000 + 10)) < 1e-2f);
    // Straight down an up of its own: still a view.
    const ShadowView down = shadowView({0, 1, 0}, {0, 0, 0}, 1, {0, 1, 0});
    const float across = std::sqrt(down.viewProj[0] * down.viewProj[0] + down.viewProj[4] * down.viewProj[4] +
                                   down.viewProj[8] * down.viewProj[8]);
    CHECK(std::fabs(across - 1) < 1e-4f);
}

// The shadow map on a scene made up here: a square over the frame's top
// left, between the light and the frame, drawn into the map by ZWrite,
// then the frame lit by RenderDiffuse with the map: the shadow's corner
// lit by the ambient alone, the rest as without.
void testShadow(Gpu &g) {
    const int size = 64;
    gfx::RenderTargetParams p;
    p.format = gfx::TextureFormat::kR32Float;
    p.nearest = true;
    gfx::TextureId map = 0;
    CHECK(!g.r->createRenderTarget(size, size, p, map));
    if (!map)
        return;
    std::vector<gfx::Vertex> v(4);
    const float xs[4] = {-8, 16, 16, -8};
    const float ys[4] = {-8, -8, 16, 16};
    for (size_t i = 0; i < 4; ++i)
        v[i] = {{xs[i], ys[i], -5}, {0, 0}, {0, 0}, {kNormal[0], kNormal[1], kNormal[2]}, {255, 255, 255, 255}};
    gfx::MeshId blocker = 0;
    CHECK(!g.r->createMesh(v, {0, 1, 2, 0, 2, 3}, blocker));
    const ShadowView lightView = shadowView({0, 0, -1}, {16, 16, 0}, 24, {0, 1, 0});
    const std::array<uint8_t, 4> greyPx{180, 160, 140, 255};
    const gfx::TextureId grey = solid(g, greyPx);
    const Rgba tex = unorm(greyPx);
    const Rgba amb{0.2f, 0.1f, 0.05f, 1};
    const Rgba dif{0.8f, 0.9f, 1.0f, 1};
    const V3 color{0.5f, 0.4f, 0.3f};
    const Lit at = litCorner(kLightAt);

    g.r->captureNextFrame();
    g.r->beginFrame(pixels(), kEye, kClear);
    const Color none{0, 0, 0};
    g.r->setRenderTarget(map, &none);
    g.r->setView(lightView.viewProj, lightView.eye);
    g.r->setViewport(0, 0, size, size);
    EffectInputs in;
    EffectUniforms zu;
    gfx::DrawCall call;
    effectCall(*findEffect("ZWrite"), 0, in, g.programs, zu, call);
    call.mesh = blocker;
    call.indexCount = 6;
    call.state.cull = gfx::Cull::kNone;
    g.r->draw(call);
    g.r->setRenderTarget(0);
    g.r->setView(pixels(), kEye);
    g.r->setViewport(0, 0, kSize, kSize);
    in.textures[size_t(EffectTexture::kDiffuse)] = grey;
    in.textures[size_t(EffectTexture::kShadow)] = map;
    in.ambient = amb;
    in.diffuse = dif;
    in.specular = {0, 0, 0, 1};
    in.power = 4;
    in.lights[0] = light(kLightAt, color, 100, 10);
    in.lightCount = 1;
    in.shadow = lightView.viewProj;
    in.shadowSize = size;
    const EffectInfo &diffuse = *findEffect("Diffuse");
    const EffectTechnique &t = *chooseTechnique(diffuse, GraphicsDetail::kHigh);
    EffectUniforms u;
    effectCall(diffuse, t, 0, in, g.programs, u, call);
    call.mesh = g.quad;
    call.indexCount = 6;
    call.state.cull = gfx::Cull::kNone;
    g.r->draw(call);
    g.r->endFrame(nullptr);
    std::vector<uint8_t> got;
    CHECK(g.r->takeCapture(got) && got.size() == size_t(kSize) * kSize * 4);
    if (got.size() == size_t(kSize) * kSize * 4) {
        Rgba dark{};
        Rgba lit{};
        for (size_t i = 0; i < 3; ++i) {
            dark[i] = tex[i] * amb[i];
            lit[i] = tex[i] * (std::min(color[i] * at.facing * dif[i], 1.0f) + amb[i]);
        }
        for (const auto &[x, y, shaded] : {std::tuple{4, 4, true}, std::tuple{12, 10, true}, std::tuple{24, 24, false},
                                           std::tuple{28, 4, false}, std::tuple{4, 28, false}})
            CHECK(near(shaded ? dark : lit, &got[(size_t(y) * kSize + size_t(x)) * 4],
                       shaded ? "the shadow map's shadow" : "the shadow map's light", x, y));
    }
    g.r->destroyMesh(blocker);
    g.r->destroyTexture(map);
}

// Two casters' shadows in one receiver's map, chosen by shadowCasters
// from three objects (the third beside the light's box), drawn by ZWrite
// with the states kept from draw to draw: each caster's square shaded,
// the rest lit.
void testShadowCasters(Gpu &g) {
    const int size = 64;
    gfx::RenderTargetParams p;
    p.format = gfx::TextureFormat::kR32Float;
    p.nearest = true;
    gfx::TextureId map = 0;
    CHECK(!g.r->createRenderTarget(size, size, p, map));
    if (!map)
        return;
    // Squares of 8 at z -5 over the frame, and one far off to the side.
    const float corners[3][2] = {{1, 1}, {21, 19}, {200, 0}};
    std::vector<gfx::MeshId> squares;
    std::vector<ShadowObject> objects;
    objects.push_back({{16, 16, kDepth}, 24, true, false}); // the frame, the receiver
    for (const auto &c : corners) {
        std::vector<gfx::Vertex> v(4);
        const float xs[4] = {c[0], c[0] + 8, c[0] + 8, c[0]};
        const float ys[4] = {c[1], c[1], c[1] + 8, c[1] + 8};
        for (size_t i = 0; i < 4; ++i)
            v[i] = {{xs[i], ys[i], -5}, {0, 0}, {0, 0}, {kNormal[0], kNormal[1], kNormal[2]}, {255, 255, 255, 255}};
        gfx::MeshId m = 0;
        CHECK(!g.r->createMesh(v, {0, 1, 2, 0, 2, 3}, m));
        squares.push_back(m);
        objects.push_back({{c[0] + 4, c[1] + 4, -5}, 5.7f, true, false});
    }
    const ShadowView lightView = shadowView({0, 0, -1}, {16, 16, kDepth}, 24, {0, 1, 0});
    const std::vector<size_t> casters = shadowCasters(lightView, objects, 0, false);
    CHECK(casters == std::vector<size_t>({1, 2}));
    const std::array<uint8_t, 4> greyPx{180, 160, 140, 255};
    const gfx::TextureId grey = solid(g, greyPx);
    const Rgba tex = unorm(greyPx);
    const Rgba amb{0.2f, 0.1f, 0.05f, 1};
    const Rgba dif{0.8f, 0.9f, 1.0f, 1};
    const V3 color{0.5f, 0.4f, 0.3f};
    const Lit at = litCorner(kLightAt);

    g.r->captureNextFrame();
    g.r->beginFrame(pixels(), kEye, kClear);
    const Color none{0, 0, 0};
    g.r->setRenderTarget(map, &none);
    g.r->setView(lightView.viewProj, lightView.eye);
    g.r->setViewport(0, 0, size, size);
    EffectStates states;
    EffectInputs in;
    EffectUniforms zu;
    gfx::DrawCall call;
    const EffectInfo &zwrite = *findEffect("ZWrite");
    for (const size_t c : casters) {
        effectCall(zwrite, zwrite.low(), 0, in, g.programs, zu, call, &states);
        call.mesh = squares[c - 1];
        call.indexCount = 6;
        call.state.cull = gfx::Cull::kNone;
        g.r->draw(call);
    }
    g.r->setRenderTarget(0);
    g.r->setView(pixels(), kEye);
    g.r->setViewport(0, 0, kSize, kSize);
    in.textures[size_t(EffectTexture::kDiffuse)] = grey;
    in.textures[size_t(EffectTexture::kShadow)] = map;
    in.ambient = amb;
    in.diffuse = dif;
    in.specular = {0, 0, 0, 1};
    in.power = 4;
    in.lights[0] = light(kLightAt, color, 100, 10);
    in.lightCount = 1;
    in.shadow = lightView.viewProj;
    in.shadowSize = size;
    const EffectInfo &diffuse = *findEffect("Diffuse");
    const EffectTechnique &t = *chooseTechnique(diffuse, GraphicsDetail::kHigh);
    EffectUniforms u;
    effectCall(diffuse, t, 0, in, g.programs, u, call, &states);
    call.mesh = g.quad;
    call.indexCount = 6;
    call.state.cull = gfx::Cull::kNone;
    g.r->draw(call);
    g.r->endFrame(nullptr);
    std::vector<uint8_t> got;
    CHECK(g.r->takeCapture(got) && got.size() == size_t(kSize) * kSize * 4);
    if (got.size() == size_t(kSize) * kSize * 4) {
        Rgba dark{};
        Rgba lit{};
        for (size_t i = 0; i < 3; ++i) {
            dark[i] = tex[i] * amb[i];
            lit[i] = tex[i] * (std::min(color[i] * at.facing * dif[i], 1.0f) + amb[i]);
        }
        // Under a square (by its middle, away from the map's texel edges)
        // or not.
        const auto under = [&](int x, int y) {
            for (const size_t c : casters) {
                const float *k = corners[c - 1];
                if (float(x) + 0.5f > k[0] + 1 && float(x) + 0.5f < k[0] + 7 && float(y) + 0.5f > k[1] + 1 &&
                    float(y) + 0.5f < k[1] + 7)
                    return true;
            }
            return false;
        };
        for (const auto &[x, y] : {std::pair{4, 4}, std::pair{24, 23}, std::pair{6, 6}, std::pair{26, 21},
                                   std::pair{24, 4}, std::pair{4, 24}, std::pair{14, 14}, std::pair{30, 30}}) {
            const bool shaded = under(x, y);
            CHECK(near(shaded ? dark : lit, &got[(size_t(y) * kSize + size_t(x)) * 4],
                       shaded ? "a caster's shadow" : "between the casters' shadows", x, y));
        }
    }
    for (const gfx::MeshId m : squares)
        g.r->destroyMesh(m);
    g.r->destroyTexture(map);
}

void testDraw() {
    Gpu g;
    if (!open(g))
        return;
    const std::vector<Case> all = cases(g);
    std::set<EffectProgram> drawn;
    for (const Case &c : all) {
        run(g, c);
        const EffectTechnique &t = *chooseTechnique(*findEffect(c.effect), c.detail);
        for (size_t i = 0; i < t.passCount; ++i)
            drawn.insert(t.passes[i].program);
    }
    testShadow(g);
    testShadowCasters(g);
    drawn.insert(EffectProgram::kDepth); // by testShadow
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

// Below ps_2_0, patch 1.2's post-process effects pick their empty
// technique: the blurs and the bright pass draw nothing; the copies to
// and from the screen are no effect's technique and still draw.
void testChainBelow20() {
    Gpu g;
    if (!open(g))
        return;
    PostSettings settings;
    PostSettings below = settings;
    below.shaders = PixelShaders::kPs11;
    below.patched12 = true;
    PostChain full;
    PostChain none;
    CHECK(!full.create(*g.r, g.programs, kSize, kSize, settings));
    CHECK(!none.create(*g.r, g.programs, kSize, kSize, below));
    g.r->beginFrame(pixels(), kEye, kClear);
    for (PostChain *c : {&full, &none}) {
        c->beginGlows();
        c->endGlows();
        c->bloom();
    }
    g.r->endFrame(nullptr);
    // Each blur once a way per bloom pass, the bright pass, the glow's two.
    CHECK(full.draws() == none.draws() + size_t(2 * settings.bloomPasses + 1 + 2));
    full.destroy();
    none.destroy();
    close(g);
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.effects",
                                        {
                                            {"the table", [](const auto &) { testTable(); }},
                                            {"the techniques chosen", [](const auto &) { testChoose(); }},
                                            {"the passes chosen", [](const auto &) { testPasses(); }},
                                            {"the shadow's view", [](const auto &) { testShadowView(); }},
                                            {"their states and calls", [](const auto &) { testStates(); }},
                                            {"the states from draw to draw", [](const auto &) { testTracker(); }},
                                            {"the lights a draw is given", [](const auto &) { testLights(); }},
                                            {"the shadows' casters", [](const auto &) { testCasters(); }},
                                            {"the viewer's card and places", [](const auto &) { testViewer(); }},
                                            {"each program drawn", [](const auto &) { testDraw(); }},
                                            {"the post-process chain", [](const auto &) { testChain(); }},
                                            {"the chain below ps_2_0", [](const auto &) { testChainBelow20(); }},
                                        });

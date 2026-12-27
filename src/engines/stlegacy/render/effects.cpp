// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/effects.h"

#include "engines/stlegacy/shaders/compiled.h"

#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace reluva::stlegacy {

namespace {

using gfx::Blend;
using gfx::Compare;
using gfx::Cull;
using T = EffectTexture;
using P = EffectProgram;

// A pass of the fixed function: FixedDiffuse's one, with blending on and
// depth tested LessEqual, the diffuse texture modulated by stage 0.
EffectPass fixedPass() {
    EffectPass p;
    p.name = "BasePass";
    p.program = P::kFixed;
    p.states.blend = true;
    p.states.depthTest = true;
    p.states.depthFunc = Compare::kLessEqual;
    p.textures = {T::kDiffuse};
    p.textureCount = 1;
    return p;
}

EffectPass shaderPass(const char *name, PassRole role, P program, const char *vs, const char *ps,
                      std::initializer_list<T> textures) {
    EffectPass p;
    p.name = name;
    p.role = role;
    p.program = program;
    p.vertexProfile = vs;
    p.pixelProfile = ps;
    std::copy(textures.begin(), textures.end(), p.textures.begin());
    p.textureCount = uint8_t(textures.size());
    return p;
}

EffectInfo effect(const char *name, uint8_t techniques, const char *technique, uint8_t quality, const char *format,
                  uint8_t most, std::initializer_list<EffectPass> passes, bool cloak = false) {
    EffectInfo e;
    e.name = name;
    e.techniques = techniques;
    e.technique = technique;
    e.quality = quality;
    e.vertexFormat = format;
    e.mostTextures = most;
    e.cloak = cloak;
    std::copy(passes.begin(), passes.end(), e.passes.begin());
    e.passCount = uint8_t(passes.size());
    return e;
}

EffectInfo fixedEffect(const char *name, uint8_t techniques, uint8_t most) {
    return effect(name, techniques, "FixedDiffuse", 1, "kPosNormTex1", most, {fixedPass()});
}

// The bump effects' DiffuseBump at quality 2: a shadow pass (in three of
// the five), a base pass and a per-light pass added over it.
EffectInfo bumpEffect(const char *name, uint8_t most, bool shadowPass) {
    auto pass = [](const char *n, PassRole role) {
        return shaderPass(n, role, P::kBumpDiffuse, "vs_1_1", "ps_1_1", {T::kDiffuse, T::kNormal});
    };
    EffectPass perLight = pass("PerLightPass", PassRole::kPerLight);
    perLight.states.blend = true;
    perLight.states.dst = Blend::kOne;
    EffectInfo e =
        shadowPass ? effect(name, 4, "DiffuseBump", 2, "kPosNormTex1ST", most,
                            {pass("ShadowPass", PassRole::kShadow), pass("BasePass", PassRole::kBase), perLight}, true)
                   : effect(name, 4, "DiffuseBump", 2, "kPosNormTex1ST", most,
                            {pass("BasePass", PassRole::kBase), perLight}, true);
    return e;
}

// The five post-process effects' PostProcess, at quality 0: no culling, no
// depth test, One and Zero (blending as the game left it).
EffectInfo postEffect(const char *name, P program) {
    EffectPass p = shaderPass("p0", PassRole::kPlain, program, "vs_1_1", "ps_2_0", {T::kDiffuse});
    p.states.cull = Cull::kNone;
    p.states.src = Blend::kOne;
    p.states.dst = Blend::kZero;
    p.states.depthTest = false;
    EffectInfo e = effect(name, 1, "PostProcess", 0, "kPosRHWColorTex1", 1, {p});
    e.postProcess = true;
    e.techniques12 = 2;
    e.quality12 = 1;
    return e;
}

std::vector<EffectInfo> makeEffects() {
    std::vector<EffectInfo> out;
    out.push_back(effect("BinkConversion", 2, "BinkConversionFallback", 0, "kPosRHWColorTex1", 3, {}));
    {
        EffectPass p = shaderPass("ZFillPass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {});
        p.states.blend = false;
        out.push_back(effect("blackZFill", 2, "RenderZFill", 1, "kPosNormTex1", 0, {p}, true));
    }
    out.push_back(fixedEffect("Cloaking", 4, 4));
    out.push_back(fixedEffect("Corona", 3, 1));
    {
        EffectPass p = shaderPass("DiffusePass1", PassRole::kPlain, P::kDamage, "vs_1_1", "ps_2_0", {T::kVolume});
        p.states.blend = true;
        p.states.depthFunc = Compare::kLessEqual;
        p.states.depthTest = true;
        p.states.depthWrite = false;
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("Damaged", 2, "RenderDiffuse", 2, "kPosUVW", 1, {p}));
    }
    {
        EffectPass p = shaderPass("BasePass", PassRole::kPlain, P::kDecal, "vs_1_1", "ps_2_0",
                                  {T::kDiffuse, T::kNormal, T::kSpecular, T::kDetail});
        p.states.blend = true;
        p.states.depthFunc = Compare::kLessEqual;
        p.states.depthTest = true;
        p.states.depthWrite = true;
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("Decal", 6, "BaseOnly", 1, "kPosNormTex1", 4, {p}));
    }
    out.push_back(effect("Diffuse", 4, "RenderDiffuse_noshadow", 2, "kPosNormTex1", 2,
                         {shaderPass("DiffusePass1", PassRole::kPlain, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse})},
                         true));
    out.push_back(bumpEffect("DiffuseBump", 3, true));
    out.push_back(bumpEffect("DiffuseBumpDetail", 4, true));
    out.push_back(bumpEffect("DiffuseBumpSpecular", 4, true));
    out.push_back(bumpEffect("DiffuseBumpSpecularDetail", 4, false));
    out.push_back(fixedEffect("DiffuseDetail", 3, 2));
    {
        EffectPass base =
            shaderPass("BasePass", PassRole::kBase, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse, T::kSpecular});
        base.states.blend = false;
        base.states.depthFunc = Compare::kLessEqual;
        base.states.depthTest = true;
        EffectPass perLight = base;
        perLight.name = "PerLightPass";
        perLight.role = PassRole::kPerLight;
        perLight.states.blend = true;
        perLight.states.src = Blend::kOne;
        perLight.states.dst = Blend::kOne;
        out.push_back(effect("DiffuseSpecular", 4, "VertexSpecular", 2, "kPosNormTex1", 2, {base, perLight}));
    }
    out.push_back(fixedEffect("DiffuseSpecularDetail", 3, 3));
    out.push_back(fixedEffect("flatDiffuse", 3, 1));
    out.push_back(effect("Glow", 2, "RenderGlow", 1, "kPosNormTex1", 1,
                         {shaderPass("DiffusePass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse})},
                         true));
    {
        EffectPass p =
            shaderPass("BasePass", PassRole::kPlain, P::kNebula, "vs_1_1", "ps_2_0", {T::kDiffuse, T::kVolume});
        p.states.blend = true;
        p.states.alphaTest = true;
        p.states.alphaFunc = Compare::kGreater;
        p.states.alphaRef = 0;
        p.states.depthFunc = Compare::kLessEqual;
        p.states.depthTest = true;
        p.states.depthWrite = false;
        p.states.src = Blend::kOne;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        p.states.cull = Cull::kFront;
        out.push_back(effect("Nebula", 3, "Render", 2, "kPosColorTex1", 2, {p}));
    }
    {
        EffectPass p = shaderPass("DiffusePass1", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.alphaTest = true;
        p.states.alphaFunc = Compare::kAlways;
        p.states.alphaRef = 0;
        p.states.blend = true;
        p.states.depthFunc = Compare::kAlways;
        p.states.depthTest = false;
        p.states.depthWrite = false;
        p.states.src = Blend::kOne;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        p.states.cull = Cull::kFront;
        out.push_back(effect("NebulaPrelight", 3, "Render", 2, "kPosNormTex1", 2, {p}));
    }
    out.push_back(bumpEffect("planet_lava", 4, false));
    out.push_back(effect("PlanetCapture", 4, "PlanetCapture_Low", 2, "kPosNormTex1", 1,
                         {shaderPass("DiffusePass", PassRole::kPlain, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse})}));
    out.push_back(
        effect("ScreenGeometry", 3, "RenderDiffuseTex", 1, "kPosRHWColorTex1", 1,
               {shaderPass("DiffuseTex", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse})}));
    out.push_back(effect("ScreenZoomMotionBlur", 2, "screenMotionBlur_not_supported", 0, "kPosRHWColorTex1", 1, {}));
    {
        EffectPass p = shaderPass("DiffusePass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.blend = true;
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("SelfIllumination", 3, "RenderLow", 2, "kPosNormTex1", 1, {p}, true));
    }
    for (const char *name : {"ShieldBeam", "ShieldBullet"}) {
        EffectPass p = shaderPass("BasePass", PassRole::kPlain, P::kShield, "vs_1_1", "ps_2_0", {T::kCube});
        p.states.blend = true;
        p.states.depthFunc = Compare::kLessEqual;
        p.states.depthTest = true;
        p.states.depthWrite = false;
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        p.states.cull = Cull::kFront;
        const bool beam = name[6] == 'B' && name[7] == 'e';
        out.push_back(effect(name, 3, beam ? "shieldBeam" : "shieldBullet", 2, "kPosNormTex1", 1, {p}));
    }
    {
        EffectPass p = shaderPass("p0", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.depthTest = false;
        p.states.depthWrite = false;
        p.states.cull = Cull::kNone;
        p.states.blend = true;
        p.states.dst = Blend::kOne;
        p.states.src = Blend::kOne;
        out.push_back(effect("Starfield", 1, "RenderStarfield", 1, "kPosColorTex1", 1, {p}));
    }
    {
        EffectPass p = shaderPass("DiffuseTex", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.stencil.enabled = true;
        p.states.stencil.compare = Compare::kEqual;
        p.states.stencil.ref = 1;
        p.states.stencil.readMask = 1;
        p.states.stencil.pass = gfx::StencilOp::kKeep;
        out.push_back(effect("StencilTestScreenGeometry", 2, "RenderDiffuseTex", 0, "kPosRHWColorTex1", 1, {p}));
    }
    {
        EffectPass p = shaderPass("DiffuseTex", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.src = Blend::kZero;
        p.states.dst = Blend::kOne;
        p.states.alphaTest = true;
        p.states.alphaRef = 20;
        p.states.alphaFunc = Compare::kGreaterEqual;
        p.states.stencil.enabled = true;
        p.states.stencil.compare = Compare::kLessEqual;
        p.states.stencil.ref = 1;
        p.states.stencil.readMask = 0;
        p.states.stencil.pass = gfx::StencilOp::kReplace;
        out.push_back(effect("StencilWriteScreenGeometry", 2, "RenderDiffuseTex", 0, "kPosRHWColorTex1", 1, {p}));
    }
    out.push_back(fixedEffect("TranswarpPortal", 3, 2));
    {
        EffectPass p = shaderPass("DiffuseTex", PassRole::kPlain, P::kWarp, "vs_1_1", "ps_2_0", {T::kScreenCopy});
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("Warp", 2, "RenderDiffuseTex", 2, "kPosRHWColorTex1", 1, {p}));
    }
    {
        EffectPass p = shaderPass("ZFillPass", PassRole::kPlain, P::kDepth, "vs_1_1", "ps_1_1", {});
        p.states.blend = false;
        p.states.depthTest = true;
        p.states.depthWrite = true;
        p.states.src = Blend::kOne;
        p.states.dst = Blend::kZero;
        p.states.cull = Cull::kBack;
        out.push_back(effect("ZWrite", 2, "RenderZFill", 1, "kPosNormTex1", 0, {p}));
    }
    out.push_back(postEffect("ColorBloomH", P::kBlur));
    out.push_back(postEffect("ColorBloomV", P::kBlur));
    out.push_back(postEffect("ColorBrightPass", P::kBright));
    out.push_back(postEffect("ColorGlowH", P::kBlur));
    out.push_back(postEffect("ColorGlowV", P::kBlur));
    return out;
}

// The bloom's weights, a Gaussian's of 13 taps, and the glow's of 9.
constexpr std::array<float, kMaxBlurTaps> kBloomWeights = {0.002216f, 0.008764f, 0.026995f, 0.064759f, 0.120985f,
                                                           0.176033f, 0.199471f, 0.176033f, 0.120985f, 0.064759f,
                                                           0.026995f, 0.008764f, 0.002216f};
constexpr std::array<float, kMaxBlurTaps> kGlowWeights = {0.01f, 0.03f, 0.07f, 0.15f, 0.3f, 0.15f, 0.07f, 0.03f, 0.01f};

void copy4(float *to, const std::array<float, 4> &from) {
    std::copy(from.begin(), from.end(), to);
}

void copy3(float *to, const gfx::Vec3 &from, float w) {
    std::copy(from.begin(), from.end(), to);
    to[3] = w;
}

template<typename U>
void setFragment(EffectUniforms &u, const U &block) {
    static_assert(sizeof(U) <= sizeof(EffectUniforms::fragment), "fits");
    std::memcpy(u.fragment.data(), &block, sizeof(U));
    u.fragmentSize = sizeof(U);
}

// The light an effect's pass is lit by in a slot of the arrays.
void setLight(EffectVertexUniforms &v, int slot, const EffectLight &l) {
    copy3(v.lightPosition[slot], l.position, l.fade);
    copy3(v.lightColor[slot], l.color, l.reach);
}

// The built-in lighting as near as it comes to a pass's: the ambient, and
// the first light as directed from the model's origin.
void fallbackLighting(const EffectInputs &in, int light, gfx::DrawCall &call) {
    call.rgbSource = gfx::ColorSource::kLighting;
    call.alphaSource = gfx::ColorSource::kConstant;
    call.ambientLight = {in.ambient[0], in.ambient[1], in.ambient[2]};
    call.color = {1, 1, 1, in.diffuse[3]};
    if (light < 0 || light >= in.lightCount)
        return;
    const EffectLight &l = in.lights[size_t(light)];
    const gfx::Vec3 origin = gfx::transformPoint(in.world, {0, 0, 0});
    gfx::Vec3 d{l.position[0] - origin[0], l.position[1] - origin[1], l.position[2] - origin[2]};
    const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len > 0)
        call.lightDirection = {d[0] / len, d[1] / len, d[2] / len};
    call.directedLight = {l.color[0] * in.diffuse[0], l.color[1] * in.diffuse[1], l.color[2] * in.diffuse[2]};
}

} // namespace

const char *effectProgramName(EffectProgram program) {
    static const char *const kNames[kEffectProgramCount] = {"none",  "fixed",  "lit",    "bump_diffuse", "modulate",
                                                            "depth", "nebula", "damage", "decal",        "shield",
                                                            "warp",  "bright", "blur"};
    return kNames[size_t(program)];
}

gfx::ProgramDesc effectProgramDesc(EffectProgram program) {
    namespace s = shaders;
    using TT = gfx::TextureType;
    gfx::ProgramDesc d;
    const gfx::ShaderCode plain{s::kPlainVertexSpirv, sizeof(s::kPlainVertexSpirv), s::kPlainVertexMsl};
    auto fragment = [&](const uint8_t *spirv, size_t size, const char *msl, uint32_t bytes,
                        std::initializer_list<TT> samplers) {
        d.vertex = plain;
        d.fragment = {spirv, size, msl};
        d.fragmentUniformBytes = bytes;
        d.samplers = samplers;
    };
    switch (program) {
    case EffectProgram::kNone:
        return d;
    case EffectProgram::kFixed:
        d.vertex = {s::kFixedVertexSpirv, sizeof(s::kFixedVertexSpirv), s::kFixedVertexMsl};
        d.fragment = {s::kFixedFragmentSpirv, sizeof(s::kFixedFragmentSpirv), s::kFixedFragmentMsl};
        d.samplers = {TT::k2D};
        break;
    case EffectProgram::kLit:
        d.vertex = {s::kLitVertexSpirv, sizeof(s::kLitVertexSpirv), s::kLitVertexMsl};
        d.fragment = {s::kLitFragmentSpirv, sizeof(s::kLitFragmentSpirv), s::kLitFragmentMsl};
        d.samplers = {TT::k2D, TT::k2D};
        d.fragmentUniformBytes = sizeof(LitFragmentUniforms);
        break;
    case EffectProgram::kBumpDiffuse:
        d.vertex = {s::kBumpDiffuseVertexSpirv, sizeof(s::kBumpDiffuseVertexSpirv), s::kBumpDiffuseVertexMsl};
        d.fragment = {s::kBumpDiffuseFragmentSpirv, sizeof(s::kBumpDiffuseFragmentSpirv), s::kBumpDiffuseFragmentMsl};
        d.samplers = {TT::k2D, TT::k2D};
        d.fragmentUniformBytes = sizeof(BumpDiffuseFragmentUniforms);
        d.tangents = true;
        break;
    case EffectProgram::kModulate:
        fragment(s::kModulateFragmentSpirv, sizeof(s::kModulateFragmentSpirv), s::kModulateFragmentMsl,
                 sizeof(ModulateFragmentUniforms), {TT::k2D});
        break;
    case EffectProgram::kDepth:
        fragment(s::kDepthFragmentSpirv, sizeof(s::kDepthFragmentSpirv), s::kDepthFragmentMsl, 0, {});
        break;
    case EffectProgram::kNebula:
        fragment(s::kNebulaFragmentSpirv, sizeof(s::kNebulaFragmentSpirv), s::kNebulaFragmentMsl,
                 sizeof(NebulaFragmentUniforms), {TT::k2D, TT::kVolume});
        break;
    case EffectProgram::kDamage:
        fragment(s::kDamageFragmentSpirv, sizeof(s::kDamageFragmentSpirv), s::kDamageFragmentMsl,
                 sizeof(DamageFragmentUniforms), {TT::kVolume});
        break;
    case EffectProgram::kDecal:
        d.vertex = {s::kDecalVertexSpirv, sizeof(s::kDecalVertexSpirv), s::kDecalVertexMsl};
        d.fragment = {s::kDecalFragmentSpirv, sizeof(s::kDecalFragmentSpirv), s::kDecalFragmentMsl};
        d.samplers = {TT::k2D, TT::k2D, TT::k2D, TT::k2D};
        d.fragmentUniformBytes = sizeof(DecalFragmentUniforms);
        break;
    case EffectProgram::kShield:
        fragment(s::kShieldFragmentSpirv, sizeof(s::kShieldFragmentSpirv), s::kShieldFragmentMsl,
                 sizeof(ShieldFragmentUniforms), {TT::kCube});
        break;
    case EffectProgram::kWarp:
        fragment(s::kWarpFragmentSpirv, sizeof(s::kWarpFragmentSpirv), s::kWarpFragmentMsl,
                 sizeof(WarpFragmentUniforms), {TT::k2D});
        break;
    case EffectProgram::kBright:
        fragment(s::kBrightFragmentSpirv, sizeof(s::kBrightFragmentSpirv), s::kBrightFragmentMsl,
                 sizeof(BrightFragmentUniforms), {TT::k2D});
        break;
    case EffectProgram::kBlur:
        fragment(s::kBlurFragmentSpirv, sizeof(s::kBlurFragmentSpirv), s::kBlurFragmentMsl,
                 sizeof(BlurFragmentUniforms), {TT::k2D});
        break;
    }
    d.vertexUniformBytes = sizeof(EffectVertexUniforms);
    return d;
}

std::span<const EffectInfo> effects() {
    static const std::vector<EffectInfo> kEffects = makeEffects();
    return kEffects;
}

const EffectInfo *findEffect(std::string_view name) {
    for (const EffectInfo &e : effects())
        if (text::equalsIgnoreCase(e.name, name))
            return &e;
    return nullptr;
}

const BlurKernel *blurKernel(const EffectInfo &effect) {
    static const BlurKernel kBloomH{13, kBloomWeights, true, true};
    static const BlurKernel kBloomV{13, kBloomWeights, false, true};
    static const BlurKernel kGlowH{9, kGlowWeights, true, false};
    static const BlurKernel kGlowV{9, kGlowWeights, false, false};
    const std::string_view n = effect.name;
    return n == "ColorBloomH"   ? &kBloomH
           : n == "ColorBloomV" ? &kBloomV
           : n == "ColorGlowH"  ? &kGlowH
           : n == "ColorGlowV"  ? &kGlowV
                                : nullptr;
}

Error createEffectPrograms(gfx::Renderer3D &renderer, EffectPrograms &out) {
    out.fill(0);
    if (!renderer.hasPrograms())
        return Error::success();
    for (size_t i = 1; i < kEffectProgramCount; ++i)
        if (Error err = renderer.createProgram(effectProgramDesc(EffectProgram(i)), out[i])) {
            destroyEffectPrograms(renderer, out);
            return Error::fail(std::string("The ") + effectProgramName(EffectProgram(i)) + " program: " + err.message);
        }
    return Error::success();
}

void destroyEffectPrograms(gfx::Renderer3D &renderer, EffectPrograms &programs) {
    for (gfx::ProgramId &id : programs) {
        if (id)
            renderer.destroyProgram(id);
        id = 0;
    }
}

namespace {

// How many of a technique's passes are its base, per-light and shadow
// passes (0x567000 takes them from the rest).
int annotatedPasses(const EffectInfo &e) {
    int n = 0;
    for (size_t i = 0; i < e.passCount; ++i)
        n += e.passes[i].role != PassRole::kPlain;
    return n;
}

int passOf(const EffectInfo &e, PassRole role) {
    for (size_t i = 0; i < e.passCount; ++i)
        if (e.passes[i].role == role)
            return int(i);
    return -1;
}

} // namespace

int effectPassCount(const EffectInfo &effect, int lights) {
    const int annotated = annotatedPasses(effect);
    if (annotated == 0)
        return effect.passCount;
    return effect.passCount - annotated + std::max(lights, 0);
}

ChosenPass choosePass(const EffectInfo &effect, int n, const EffectInputs &in) {
    const int annotated = annotatedPasses(effect);
    if (annotated == 0)
        return {n, -1};
    const int plain = effect.passCount - annotated;
    if (n < plain)
        return {n, -1};
    if (n == plain) {
        const int shadow = passOf(effect, PassRole::kShadow);
        if (in.lightCount > 0 && in.lights[0].flag && shadow >= 0)
            return {shadow, 0};
        return {passOf(effect, PassRole::kBase), 0};
    }
    return {passOf(effect, PassRole::kPerLight), n - plain};
}

gfx::DrawState passState(const EffectPass &pass, const GameStates &game) {
    const PassStates &s = pass.states;
    gfx::DrawState d;
    const bool blend = s.blend.value_or(game.blend);
    d.src = blend ? s.src.value_or(game.src) : Blend::kOne;
    d.dst = blend ? s.dst.value_or(game.dst) : Blend::kZero;
    d.depthTest = s.depthTest.value_or(game.depthTest);
    if (s.depthFunc == Compare::kAlways)
        d.depthTest = false;
    d.depthWrite = s.depthWrite.value_or(game.depthWrite) && s.depthTest.value_or(game.depthTest);
    d.cull = s.cull.value_or(game.cull);
    return d;
}

void effectCall(const EffectInfo &effect, int n, const EffectInputs &in, const EffectPrograms &programs,
                EffectUniforms &u, gfx::DrawCall &call) {
    u = EffectUniforms{};
    if (effect.passCount == 0) {
        call.indexCount = 0;
        return;
    }
    const ChosenPass chosen = choosePass(effect, n, in);
    const EffectPass &pass = effect.passes[size_t(std::clamp(chosen.pass, 0, int(effect.passCount) - 1))];
    call.model = in.world;
    call.time = in.time;
    call.state = passState(pass, in.game);
    call.stencil = pass.states.stencil;
    call.texture = in.textures[size_t(pass.textures[0])];
    for (size_t i = 1; i < gfx::kMaxTextures; ++i)
        call.stages[i - 1] = {i < pass.textureCount ? in.textures[size_t(pass.textures[i])] : 0};

    EffectVertexUniforms &v = u.vertex;
    copy4(v.ambient, in.ambient);
    copy4(v.diffuse, in.diffuse);
    copy4(v.specular, in.specular);
    v.specular[3] = in.power;
    copy4(v.globalAmbient, in.globalAmbient);
    v.offsets[2] = in.volumeScale;
    if (effect.cloak) {
        v.cloak[0] = in.cloakAmplitude;
        v.cloak[1] = in.cloakTime;
    }
    if (std::string_view(effect.vertexFormat).starts_with("kPosRHW")) {
        v.offsets[0] = in.pixelOffset[0];
        v.offsets[1] = in.pixelOffset[1];
    }
    // The lights: those of the arrays, or the pass's own in the first slot.
    const int arrays = std::min<int>(in.lightCount, 4);
    if (chosen.light < 0) {
        for (int i = 0; i < 4; ++i)
            if (i < arrays)
                setLight(v, i, in.lights[size_t(i)]);
    } else if (chosen.light < in.lightCount) {
        setLight(v, 0, in.lights[size_t(chosen.light)]);
    }

    call.rgbSource = gfx::ColorSource::kConstant;
    call.alphaSource = gfx::ColorSource::kConstant;
    call.color = {1, 1, 1, 1};
    // The built-in drawing has no volume or cube for these to sample by.
    bool untextured = false;
    switch (pass.program) {
    case EffectProgram::kNone:
        break;
    case EffectProgram::kFixed:
        v.counts[0] = arrays;
        v.counts[1] = in.useSpecular ? kLitFixedSpecular : 0;
        fallbackLighting(in, 0, call);
        call.materialLit = true;
        call.materialAmbient = {in.ambient[0], in.ambient[1], in.ambient[2]};
        call.materialEmissive = call.materialAmbient;
        call.ambientLight = {in.globalAmbient[0], in.globalAmbient[1], in.globalAmbient[2]};
        call.color = in.diffuse;
        if (in.lightCount > 0)
            call.directedLight = in.lights[0].color;
        break;
    case EffectProgram::kLit: {
        LitFragmentUniforms f;
        const std::string_view name = effect.name;
        if (name == "Diffuse") {
            v.counts[0] = std::min(arrays, 1);
            v.counts[1] = kLitTimesDiffuse | kLitSpecularColored;
            copy4(f.ambient, in.ambient);
            f.flags[1] = in.useTextureAlpha;
            v.offsets[0] = in.uvOffset[0];
            v.offsets[1] = in.uvOffset[1];
        } else if (name == "PlanetCapture") {
            v.counts[0] = std::min(arrays, 2);
            v.counts[1] = kLitTimesDiffuse | kLitSpecularColored | kLitAmbientInVertex;
            f.flags[1] = 1;
        } else {
            // VertexSpecular: the pass's light alone, unweighted by the
            // material's diffuse; the base pass's ambient.
            v.counts[0] = chosen.light >= 0 && chosen.light < in.lightCount ? 1 : 0;
            if (pass.role == PassRole::kBase)
                copy4(f.ambient, in.ambient);
            f.flags[0] = 1;
            f.flags[1] = 1;
        }
        setFragment(u, f);
        fallbackLighting(in, chosen.light < 0 ? 0 : chosen.light, call);
        break;
    }
    case EffectProgram::kBumpDiffuse: {
        BumpDiffuseFragmentUniforms f;
        if (pass.role != PassRole::kPerLight)
            copy4(f.ambient, in.ambient);
        copy4(f.diffuse, in.diffuse);
        if (chosen.light >= 0 && chosen.light < in.lightCount)
            copy3(f.light, in.lights[size_t(chosen.light)].color, 0);
        setFragment(u, f);
        fallbackLighting(in, chosen.light, call);
        if (pass.role == PassRole::kPerLight)
            call.ambientLight = {};
        break;
    }
    case EffectProgram::kModulate: {
        ModulateFragmentUniforms f;
        const std::string_view name = effect.name;
        if (name == "blackZFill") {
            copy4(f.color, {0, 0, 0, 1});
            f.flags[1] = 0;
        } else if (name == "Glow") {
            copy4(f.color, {in.ambient[0], in.ambient[1], in.ambient[2], 1});
            f.flags[1] = 0;
        } else if (name == "SelfIllumination") {
            copy4(f.color, {1, 1, 1, in.diffuse[3]});
            v.offsets[0] = in.uvOffset[0];
            v.offsets[1] = in.uvOffset[1];
        } else if (name == "NebulaPrelight") {
            copy4(f.color, in.diffuse);
        } else {
            // The screen's and the stars': times the vertex colour, the
            // stars' twice over.
            f.flags[0] = 1;
            f.params[0] = name == "Starfield" ? 2.0f : 1.0f;
        }
        if (pass.states.alphaTest.value_or(false)) {
            f.flags[2] = int32_t(pass.states.alphaFunc.value_or(Compare::kAlways));
            f.params[1] = float(pass.states.alphaRef.value_or(0)) / 255.0f;
        }
        setFragment(u, f);
        call.color = {f.color[0] * f.params[0], f.color[1] * f.params[0], f.color[2] * f.params[0],
                      f.color[3] * (f.flags[1] ? f.params[0] : 1.0f)};
        call.rgbSource = f.flags[0] ? gfx::ColorSource::kVertex : gfx::ColorSource::kConstant;
        call.alphaSource = call.rgbSource;
        if (f.flags[2] == int32_t(Compare::kGreaterEqual) || f.flags[2] == int32_t(Compare::kGreater)) {
            call.state.alphaTest = gfx::AlphaTest::kCompare;
            call.alphaFunc = Compare(f.flags[2]);
            call.alphaRef = f.params[1];
        }
        break;
    }
    case EffectProgram::kDepth:
        break;
    case EffectProgram::kNebula: {
        NebulaFragmentUniforms f;
        copy4(f.diffuse, in.diffuse);
        copy4(f.ambient, in.ambient);
        setFragment(u, f);
        call.rgbSource = gfx::ColorSource::kVertex;
        call.alphaSource = gfx::ColorSource::kVertex;
        call.state.alphaTest = gfx::AlphaTest::kGt0;
        break;
    }
    case EffectProgram::kDamage: {
        DamageFragmentUniforms f;
        copy3(f.planePosition, in.clipPoint, 0);
        copy3(f.planeNormal, in.clipNormal, 0);
        setFragment(u, f);
        untextured = true;
        call.color = {0, 0, 0, 0};
        break;
    }
    case EffectProgram::kDecal: {
        DecalFragmentUniforms f;
        f.params[0] = in.decalTiling;
        f.params[1] = in.opacity;
        setFragment(u, f);
        fallbackLighting(in, 0, call);
        call.color[3] = 1;
        break;
    }
    case EffectProgram::kShield: {
        ShieldFragmentUniforms f;
        copy3(f.impact, in.impact, in.coverage);
        copy4(f.color, in.shieldColor);
        f.times[0] = in.time;
        f.times[1] = in.shieldTime;
        f.kind[0] = std::string_view(effect.name) == "ShieldBullet";
        setFragment(u, f);
        untextured = true;
        call.color = in.shieldColor;
        call.color[3] *= 0.5f;
        break;
    }
    case EffectProgram::kWarp: {
        WarpFragmentUniforms f;
        f.time[0] = in.time;
        setFragment(u, f);
        const float k = 1 + in.time * 1.7f;
        call.color = {k, k, k, 1};
        break;
    }
    case EffectProgram::kBright: {
        BrightFragmentUniforms f;
        f.threshold[0] = in.bloomThreshold;
        setFragment(u, f);
        call.color = {0, 0, 0, 1};
        break;
    }
    case EffectProgram::kBlur: {
        BlurFragmentUniforms f;
        if (const BlurKernel *k = blurKernel(effect)) {
            // Each tap a texel along its line from the middle one: the
            // program divides the effect's offsets in pixels by the
            // source's size (0x568670).
            const int half = k->taps / 2;
            for (int i = 0; i < k->taps; ++i) {
                const float o = float(i - half);
                f.taps[i][0] = k->across ? o / float(std::max(in.sourceWidth, 1)) : 0;
                f.taps[i][1] = k->across ? 0 : o / float(std::max(in.sourceHeight, 1));
                f.taps[i][2] = k->weights[size_t(i)];
            }
            f.counts[0] = k->taps;
            f.counts[1] = k->clamped;
        }
        f.params[0] = in.glowFactor;
        setFragment(u, f);
        call.color = {in.glowFactor, in.glowFactor, in.glowFactor, in.glowFactor};
        break;
    }
    }
    const gfx::ProgramId id = programs[size_t(pass.program)];
    if (untextured && !id)
        call.texture = 0;
    call.program = id;
    call.vertexUniforms = id ? gfx::uniformBytes(u.vertex) : std::span<const uint8_t>{};
    call.fragmentUniforms =
        id && u.fragmentSize ? std::span<const uint8_t>(u.fragment.data(), u.fragmentSize) : std::span<const uint8_t>{};
}

} // namespace reluva::stlegacy

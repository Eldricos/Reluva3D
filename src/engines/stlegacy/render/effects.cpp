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

// A per-light pass: what it adds over the base pass's (blending on, One
// over what's there).
EffectPass perLight(EffectPass p) {
    p.name = "PerLightPass";
    p.role = PassRole::kPerLight;
    p.states.blend = true;
    p.states.dst = Blend::kOne;
    return p;
}

EffectTechnique technique(const char *name, uint8_t quality, const char *format,
                          std::initializer_list<EffectPass> passes, bool cloak = false) {
    EffectTechnique t;
    t.name = name;
    t.quality = quality;
    t.vertexFormat = format;
    t.cloak = cloak;
    std::copy(passes.begin(), passes.end(), t.passes.begin());
    t.passCount = uint8_t(passes.size());
    return t;
}

EffectInfo effect(const char *name, uint8_t techniques, uint8_t most, std::initializer_list<EffectTechnique> held) {
    EffectInfo e;
    e.name = name;
    e.techniques = techniques;
    e.mostTextures = most;
    std::copy(held.begin(), held.end(), e.held.begin());
    e.heldCount = uint8_t(held.size());
    return e;
}

EffectTechnique fixedTechnique() {
    return technique("FixedDiffuse", 1, "kPosNormTex1", {fixedPass()});
}

// The bump effects' DiffuseBump at quality 2: a shadow pass (in three of
// the five), a base pass and a per-light pass added over it.
EffectTechnique bumpTechnique(bool shadowPass) {
    auto pass = [](const char *n, PassRole role) {
        return shaderPass(n, role, P::kBumpDiffuse, "vs_1_1", "ps_1_1", {T::kDiffuse, T::kNormal});
    };
    const EffectPass base = pass("BasePass", PassRole::kBase);
    if (shadowPass)
        return technique("DiffuseBump", 2, "kPosNormTex1ST",
                         {pass("ShadowPass", PassRole::kShadow), base, perLight(base)}, true);
    return technique("DiffuseBump", 2, "kPosNormTex1ST", {base, perLight(base)}, true);
}

// The bump techniques of quality 3 lit per pixel: a base pass, a per-light
// pass, and a shadow pass first where `shadow` names its pixel shaders.
EffectTechnique bumpLitTechnique(const char *name, std::initializer_list<T> textures, bool cloak,
                                 const char *shadow = nullptr) {
    const EffectPass base = shaderPass("BasePass", PassRole::kBase, P::kBumpLit, "vs_1_1", "ps_2_0", textures);
    if (!shadow)
        return technique(name, 3, "kPosNormTex1ST", {base, perLight(base)}, cloak);
    EffectPass s = shaderPass("ShadowPass", PassRole::kShadow, P::kBumpLit, "vs_1_1", shadow, textures);
    s.textures[3] = T::kShadow;
    s.textureCount = 4;
    return technique(name, 3, "kPosNormTex1ST", {s, base, perLight(base)}, cloak);
}

// The five post-process effects' PostProcess: no culling, no depth test,
// One and Zero (blending as the game left it); quality 0, 1 in patch 1.2,
// which adds an empty technique of quality 0 after it.
EffectInfo postEffect(const char *name, P program) {
    EffectPass p = shaderPass("p0", PassRole::kPlain, program, "vs_1_1", "ps_2_0", {T::kDiffuse});
    p.states.cull = Cull::kNone;
    p.states.src = Blend::kOne;
    p.states.dst = Blend::kZero;
    p.states.depthTest = false;
    EffectTechnique t = technique("PostProcess", 0, "kPosRHWColorTex1", {p});
    t.quality12 = 1;
    EffectTechnique empty = technique("PostProcess", 0, "kPosRHWColorTex1", {});
    empty.only12 = true;
    EffectInfo e = effect(name, 1, 1, {t, empty});
    e.postProcess = true;
    e.techniques12 = 2;
    return e;
}

// The screen's copy, read through the surface (cloaking's and the
// transwarp portal's DistortPass): blended over what's there, depth tested
// LessEqual and not written.
EffectPass distortPass() {
    EffectPass p =
        shaderPass("DistortPass", PassRole::kPlain, P::kDistort, "vs_1_1", "ps_2_0", {T::kNormal, T::kScreenCopy});
    p.states.blend = true;
    p.states.depthFunc = Compare::kLessEqual;
    p.states.depthTest = true;
    p.states.depthWrite = false;
    p.states.src = Blend::kSrcAlpha;
    p.states.dst = Blend::kOneMinusSrcAlpha;
    return p;
}

EffectTechnique cloakingTechnique() {
    // ZPass lays the lit hull down opaque; the distortion over it; then
    // the lit passes, which blend the hull's opacity in.
    const std::initializer_list<T> lit = {T::kDiffuse, T::kNormal, T::kSpecular};
    EffectPass z = shaderPass("ZPass", PassRole::kPlain, P::kBumpLit, "vs_1_1", "ps_2_0", lit);
    z.states.blend = false;
    z.states.alphaTest = false;
    z.states.depthFunc = Compare::kLessEqual;
    z.states.depthTest = true;
    z.states.depthWrite = true;
    z.states.src = Blend::kZero;
    z.states.dst = Blend::kOne;
    EffectPass shadow = shaderPass("ShadowPass", PassRole::kShadow, P::kBumpLit, "vs_1_1", "ps_2_b",
                                   {T::kDiffuse, T::kNormal, T::kSpecular, T::kShadow});
    EffectPass base = shaderPass("DiffusePass", PassRole::kBase, P::kBumpLit, "vs_1_1", "ps_2_0", lit);
    return technique("cloaking", 3, "kPosNormTex1ST", {z, distortPass(), shadow, base, perLight(base)}, true);
}

std::vector<EffectInfo> makeEffects() {
    std::vector<EffectInfo> out;
    out.push_back(effect("BinkConversion", 2, 3,
                         {technique("BinkConversionFallback", 0, "kPosRHWColorTex1", {}),
                          technique("BinkConversion", 3, "kPosRHWColorTex1",
                                    {shaderPass("BasePass", PassRole::kBase, P::kBink, "vs_1_1", "ps_2_0",
                                                {T::kBinkLuminance, T::kBinkChrominanceR, T::kBinkChrominanceB})})}));
    {
        EffectPass p = shaderPass("ZFillPass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {});
        p.states.blend = false;
        out.push_back(effect("blackZFill", 2, 0, {technique("RenderZFill", 1, "kPosNormTex1", {p}, true)}));
    }
    out.push_back(effect("Cloaking", 4, 4, {fixedTechnique(), cloakingTechnique()}));
    {
        EffectPass p = shaderPass("DiffusePass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.blend = true;
        p.states.depthFunc = Compare::kLessEqual;
        p.states.depthTest = true;
        p.states.depthWrite = false;
        p.states.src = Blend::kOne;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("Corona", 3, 1, {fixedTechnique(), technique("RenderDiffuse", 3, "kPosNormTex1", {p})}));
    }
    {
        EffectPass p = shaderPass("DiffusePass1", PassRole::kPlain, P::kDamage, "vs_1_1", "ps_2_0", {T::kVolume});
        p.states.blend = true;
        p.states.depthFunc = Compare::kLessEqual;
        p.states.depthTest = true;
        p.states.depthWrite = false;
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("Damaged", 2, 1, {technique("RenderDiffuse", 2, "kPosUVW", {p})}));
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
        out.push_back(effect("Decal", 6, 4, {technique("BaseOnly", 1, "kPosNormTex1", {p})}));
    }
    out.push_back(effect(
        "Diffuse", 4, 2,
        {technique("RenderDiffuse_noshadow", 2, "kPosNormTex1",
                   {shaderPass("DiffusePass1", PassRole::kPlain, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse})}, true),
         technique(
             "RenderDiffuse", 3, "kPosNormTex1",
             {shaderPass("DiffusePass1", PassRole::kPlain, P::kLit, "vs_2_0", "ps_2_0", {T::kDiffuse, T::kShadow})},
             true)}));
    {
        // Quality 3's shadow pass adds the shadow map to quality 2's.
        EffectTechnique q3 = bumpTechnique(true);
        q3.quality = 3;
        q3.passes[0] = shaderPass("ShadowPass", PassRole::kShadow, P::kBumpDiffuse, "vs_1_1", "ps_2_0",
                                  {T::kDiffuse, T::kNormal, T::kShadow});
        out.push_back(effect("DiffuseBump", 4, 3, {bumpTechnique(true), q3}));
    }
    out.push_back(effect(
        "DiffuseBumpDetail", 4, 4,
        {bumpTechnique(true), bumpLitTechnique("RenderDiffuseNormalDetail",
                                               {T::kDiffuse, T::kNormal, T::kSpecularLookup, T::kDetail}, false)}));
    out.push_back(
        effect("DiffuseBumpSpecular", 4, 4,
               {bumpTechnique(true),
                bumpLitTechnique("BumpSpecularFull", {T::kDiffuse, T::kNormal, T::kSpecular}, true, "ps_2_b")}));
    out.push_back(
        effect("DiffuseBumpSpecularDetail", 4, 4,
               {bumpTechnique(false), bumpLitTechnique("DiffuseBumpSpecularDetail",
                                                       {T::kDiffuse, T::kNormal, T::kSpecular, T::kDetail}, false)}));
    {
        EffectPass base =
            shaderPass("BasePass", PassRole::kBase, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse, T::kDetail});
        out.push_back(
            effect("DiffuseDetail", 3, 2,
                   {fixedTechnique(), technique("RenderDiffuseDetail", 3, "kPosNormTex1", {base, perLight(base)})}));
    }
    {
        EffectPass base =
            shaderPass("BasePass", PassRole::kBase, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse, T::kSpecular});
        base.states.blend = false;
        base.states.depthFunc = Compare::kLessEqual;
        base.states.depthTest = true;
        EffectPass light = perLight(base);
        light.states.src = Blend::kOne;
        const EffectPass full =
            shaderPass("BasePass", PassRole::kBase, P::kPixelLit, "vs_1_1", "ps_2_0", {T::kDiffuse, T::kSpecular});
        out.push_back(effect("DiffuseSpecular", 4, 2,
                             {technique("VertexSpecular", 2, "kPosNormTex1", {base, light}),
                              technique("SpecularFull", 3, "kPosNormTex1", {full, perLight(full)})}));
    }
    {
        const EffectPass base = shaderPass("BasePass", PassRole::kBase, P::kPixelLit, "vs_1_1", "ps_2_0",
                                           {T::kDiffuse, T::kSpecular, T::kDetail});
        out.push_back(effect(
            "DiffuseSpecularDetail", 3, 3,
            {fixedTechnique(), technique("DiffuseBumpSpecularDetail", 3, "kPosNormTex1ST", {base, perLight(base)})}));
    }
    out.push_back(effect("flatDiffuse", 3, 1,
                         {fixedTechnique(), technique("RenderFlatDiffuse", 3, "kPosNormTex1",
                                                      {shaderPass("DiffusePass1", PassRole::kPlain, P::kModulate,
                                                                  "vs_1_1", "ps_1_1", {T::kDiffuse})})}));
    out.push_back(effect(
        "Glow", 2, 1,
        {technique("RenderGlow", 1, "kPosNormTex1",
                   {shaderPass("DiffusePass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse})},
                   true)}));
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
        out.push_back(effect("Nebula", 3, 2, {technique("Render", 2, "kPosColorTex1", {p})}));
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
        EffectPass q3 = p;
        q3.program = P::kPrelight;
        q3.textures = {T::kDiffuse, T::kVolume};
        q3.textureCount = 2;
        out.push_back(
            effect("NebulaPrelight", 3, 2,
                   {technique("Render", 2, "kPosNormTex1", {p}), technique("Render", 3, "kPosNormTex1", {q3})}));
    }
    {
        // The lava's base pass reads no detail map; the rocks' does.
        const EffectPass base = shaderPass("BasePass", PassRole::kBase, P::kBumpLit, "vs_1_1", "ps_2_0",
                                           {T::kDiffuse, T::kNormal, T::kSpecular});
        EffectPass rocks = perLight(base);
        rocks.textures[3] = T::kDetail;
        rocks.textureCount = 4;
        out.push_back(
            effect("planet_lava", 4, 4,
                   {bumpTechnique(false), technique("DiffuseBumpSpecularDetail", 3, "kPosNormTex1ST", {base, rocks})}));
    }
    out.push_back(
        effect("PlanetCapture", 4, 1,
               {technique("PlanetCapture_Low", 2, "kPosNormTex1",
                          {shaderPass("DiffusePass", PassRole::kPlain, P::kLit, "vs_1_1", "ps_1_1", {T::kDiffuse})}),
                technique("PlanetCapture", 4, "kPosNormTex1",
                          {shaderPass("DiffusePass", PassRole::kPlain, P::kLit, "vs_2_0", "ps_1_1", {T::kDiffuse})})}));
    out.push_back(effect(
        "ScreenGeometry", 3, 1,
        {technique("RenderDiffuseTex", 1, "kPosRHWColorTex1",
                   {shaderPass("DiffuseTex", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse})})}));
    out.push_back(effect(
        "ScreenZoomMotionBlur", 2, 1,
        {technique("screenMotionBlur_not_supported", 0, "kPosRHWColorTex1", {}),
         technique("screenMotionBlur", 3, "kPosRHWColorTex1",
                   {shaderPass("p0", PassRole::kPlain, P::kMotionBlur, "vs_1_1", "ps_2_0", {T::kScreenCopy})})}));
    {
        EffectPass p = shaderPass("DiffusePass", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.blend = true;
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        EffectPass q3 = p;
        q3.pixelProfile = "ps_2_0";
        out.push_back(effect("SelfIllumination", 3, 1,
                             {technique("RenderLow", 2, "kPosNormTex1", {p}, true),
                              technique("RenderDiffuse", 3, "kPosNormTex1", {q3}, true)}));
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
        out.push_back(effect(name, 3, 1, {technique(beam ? "shieldBeam" : "shieldBullet", 2, "kPosNormTex1", {p})}));
    }
    {
        EffectPass p = shaderPass("p0", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.depthTest = false;
        p.states.depthWrite = false;
        p.states.cull = Cull::kNone;
        p.states.blend = true;
        p.states.dst = Blend::kOne;
        p.states.src = Blend::kOne;
        out.push_back(effect("Starfield", 1, 1, {technique("RenderStarfield", 1, "kPosColorTex1", {p})}));
    }
    {
        EffectPass p = shaderPass("DiffuseTex", PassRole::kPlain, P::kModulate, "vs_1_1", "ps_1_1", {T::kDiffuse});
        p.states.stencil.enabled = true;
        p.states.stencil.compare = Compare::kEqual;
        p.states.stencil.ref = 1;
        p.states.stencil.readMask = 1;
        p.states.stencil.pass = gfx::StencilOp::kKeep;
        p.states.stencilSets = kSetsStencilAll;
        out.push_back(
            effect("StencilTestScreenGeometry", 2, 1, {technique("RenderDiffuseTex", 0, "kPosRHWColorTex1", {p})}));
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
        p.states.stencilSets = kSetsStencilAll;
        out.push_back(
            effect("StencilWriteScreenGeometry", 2, 1, {technique("RenderDiffuseTex", 0, "kPosRHWColorTex1", {p})}));
    }
    out.push_back(effect("TranswarpPortal", 3, 2,
                         {fixedTechnique(), technique("transwarpPortal", 3, "kPosNormTex1ST", {distortPass()})}));
    {
        EffectPass p = shaderPass("DiffuseTex", PassRole::kPlain, P::kWarp, "vs_1_1", "ps_2_0", {T::kScreenCopy});
        p.states.src = Blend::kSrcAlpha;
        p.states.dst = Blend::kOneMinusSrcAlpha;
        out.push_back(effect("Warp", 2, 1, {technique("RenderDiffuseTex", 2, "kPosRHWColorTex1", {p})}));
    }
    {
        EffectPass p = shaderPass("ZFillPass", PassRole::kPlain, P::kDepth, "vs_1_1", "ps_1_1", {});
        p.states.blend = false;
        p.states.depthTest = true;
        p.states.depthWrite = true;
        p.states.src = Blend::kOne;
        p.states.dst = Blend::kZero;
        p.states.cull = Cull::kBack;
        out.push_back(effect("ZWrite", 2, 0, {technique("RenderZFill", 1, "kPosNormTex1", {p})}));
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
    static const char *const kNames[kEffectProgramCount] = {
        "none", "fixed",  "lit",  "bump_diffuse", "modulate",  "depth",    "nebula",  "damage",      "decal", "shield",
        "warp", "bright", "blur", "bump_lit",     "pixel_lit", "prelight", "distort", "motion_blur", "bink"};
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
        d.samplers = {TT::k2D, TT::k2D, TT::k2D};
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
    case EffectProgram::kBumpLit:
        d.vertex = {s::kBumpLitVertexSpirv, sizeof(s::kBumpLitVertexSpirv), s::kBumpLitVertexMsl};
        d.fragment = {s::kBumpLitFragmentSpirv, sizeof(s::kBumpLitFragmentSpirv), s::kBumpLitFragmentMsl};
        d.samplers = {TT::k2D, TT::k2D, TT::k2D, TT::k2D};
        d.fragmentUniformBytes = sizeof(BumpLitFragmentUniforms);
        d.tangents = true;
        break;
    case EffectProgram::kPixelLit:
        d.vertex = {s::kPixelLitVertexSpirv, sizeof(s::kPixelLitVertexSpirv), s::kPixelLitVertexMsl};
        d.fragment = {s::kPixelLitFragmentSpirv, sizeof(s::kPixelLitFragmentSpirv), s::kPixelLitFragmentMsl};
        d.samplers = {TT::k2D, TT::k2D, TT::k2D};
        d.fragmentUniformBytes = sizeof(PixelLitFragmentUniforms);
        break;
    case EffectProgram::kPrelight:
        fragment(s::kPrelightFragmentSpirv, sizeof(s::kPrelightFragmentSpirv), s::kPrelightFragmentMsl,
                 sizeof(PrelightFragmentUniforms), {TT::k2D, TT::kVolume});
        break;
    case EffectProgram::kDistort:
        d.vertex = {s::kDistortVertexSpirv, sizeof(s::kDistortVertexSpirv), s::kDistortVertexMsl};
        d.fragment = {s::kDistortFragmentSpirv, sizeof(s::kDistortFragmentSpirv), s::kDistortFragmentMsl};
        d.samplers = {TT::k2D, TT::k2D};
        d.fragmentUniformBytes = sizeof(DistortFragmentUniforms);
        d.tangents = true;
        break;
    case EffectProgram::kMotionBlur:
        d.vertex = {s::kMotionBlurVertexSpirv, sizeof(s::kMotionBlurVertexSpirv), s::kMotionBlurVertexMsl};
        d.fragment = {s::kMotionBlurFragmentSpirv, sizeof(s::kMotionBlurFragmentSpirv), s::kMotionBlurFragmentMsl};
        d.samplers = {TT::k2D};
        break;
    case EffectProgram::kBink:
        fragment(s::kBinkFragmentSpirv, sizeof(s::kBinkFragmentSpirv), s::kBinkFragmentMsl,
                 sizeof(BinkFragmentUniforms), {TT::k2D, TT::k2D, TT::k2D});
        break;
    }
    d.vertexUniformBytes = sizeof(EffectVertexUniforms);
    return d;
}

const char *graphicsDetailName(GraphicsDetail detail) {
    static const char *const kNames[kGraphicsDetailCount] = {"Low", "Medium", "High", "Very High"};
    return kNames[size_t(detail)];
}

int detailQuality(GraphicsDetail detail) {
    static constexpr int kCaps[kGraphicsDetailCount] = {2, 3, 3, 5};
    return kCaps[size_t(detail)];
}

bool validates(const EffectTechnique &technique, PixelShaders shaders) {
    for (size_t i = 0; i < technique.passCount; ++i) {
        const std::string_view ps = technique.passes[i].pixelProfile;
        if ((ps == "ps_2_b" && shaders < PixelShaders::kPs2b) || (ps == "ps_2_0" && shaders < PixelShaders::kPs20))
            return false;
    }
    return true;
}

int techniqueQuality(const EffectTechnique &technique, bool patched12) {
    return patched12 && technique.quality12 >= 0 ? technique.quality12 : technique.quality;
}

const EffectTechnique *chooseTechnique(const EffectInfo &effect, GraphicsDetail detail, PixelShaders shaders,
                                       bool patched12) {
    // Below ps_2_0 the program would pick techniques the table doesn't
    // hold, but for the post-process effects', which hold all theirs.
    if (shaders < PixelShaders::kPs20 && !effect.postProcess)
        return nullptr;
    const int cap = detailQuality(detail);
    const EffectTechnique *first = nullptr;
    const EffectTechnique *best = nullptr;
    for (size_t i = 0; i < effect.heldCount; ++i) {
        const EffectTechnique &t = effect.held[i];
        if ((t.only12 && !patched12) || !validates(t, shaders))
            continue;
        if (!first)
            first = &t;
        const int q = techniqueQuality(t, patched12);
        if (q <= cap && (!best || q > techniqueQuality(*best, patched12)))
            best = &t;
    }
    return best ? best : first;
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
int annotatedPasses(const EffectTechnique &t) {
    int n = 0;
    for (size_t i = 0; i < t.passCount; ++i)
        n += t.passes[i].role != PassRole::kPlain;
    return n;
}

int passOf(const EffectTechnique &t, PassRole role) {
    for (size_t i = 0; i < t.passCount; ++i)
        if (t.passes[i].role == role)
            return int(i);
    return -1;
}

bool reads(const EffectPass &pass, EffectTexture texture) {
    for (size_t i = 0; i < pass.textureCount; ++i)
        if (pass.textures[i] == texture)
            return true;
    return false;
}

// Where a pass reads the shadow map and the receiver has one (0x583440
// sets the map's size to 0 otherwise, which the shaders take as none).
bool shadowing(const EffectPass &pass, const EffectInputs &in) {
    return reads(pass, EffectTexture::kShadow) && in.shadowSize > 0 && in.textures[size_t(EffectTexture::kShadow)];
}

void setShadow(const EffectInputs &in, EffectVertexUniforms &v, ShadowParams &f) {
    v.counts[1] |= kVertexShadow;
    std::copy(in.shadow.begin(), in.shadow.end(), v.matrix);
    // Mad3D_ShadowMapTexelSize, 1 over the size (0x583440).
    f.params[0] = 1.0f / float(in.shadowSize);
    f.params[1] = float(in.shadowSize);
}

// What a draw's pass `n` draws with of the passes' own states, the draw
// alone: each pass drawn before it in the draw, then its own.
PassStates drawnStates(const EffectTechnique &t, int n, const EffectInputs &in) {
    EffectStates states;
    for (int k = 0; k <= n; ++k)
        states.applyPass(t.passes[size_t(std::clamp(choosePass(t, k, in).pass, 0, int(t.passCount) - 1))].states);
    return states.held();
}

// The light a pass is lit by, the first for the passes before the base
// pass (the program sets the base pass's light only for it: inferred).
int passLight(const ChosenPass &chosen, const EffectInputs &in) {
    const int light = chosen.light < 0 ? 0 : chosen.light;
    return light < in.lightCount ? light : -1;
}

} // namespace

void EffectStates::beginDraw() {
    PassStates kept;
    kept.stencil = _held.stencil;
    kept.stencil.enabled = false;
    _held = kept;
}

void EffectStates::applyPass(const PassStates &s) {
    auto over = [](auto &to, const auto &from) {
        if (from)
            to = from;
    };
    over(_held.blend, s.blend);
    over(_held.src, s.src);
    over(_held.dst, s.dst);
    over(_held.depthTest, s.depthTest);
    over(_held.depthWrite, s.depthWrite);
    over(_held.depthFunc, s.depthFunc);
    over(_held.cull, s.cull);
    over(_held.alphaTest, s.alphaTest);
    over(_held.alphaFunc, s.alphaFunc);
    over(_held.alphaRef, s.alphaRef);
    gfx::StencilFunc &to = _held.stencil;
    if (s.stencilSets & kSetsStencilEnable)
        to.enabled = s.stencil.enabled;
    if (s.stencilSets & kSetsStencilFunc)
        to.compare = s.stencil.compare;
    if (s.stencilSets & kSetsStencilRef)
        to.ref = s.stencil.ref;
    if (s.stencilSets & kSetsStencilMask)
        to.readMask = s.stencil.readMask;
    if (s.stencilSets & kSetsStencilPass)
        to.pass = s.stencil.pass;
    _held.stencilSets |= s.stencilSets;
}

int effectPassCount(const EffectTechnique &technique, int lights) {
    const int annotated = annotatedPasses(technique);
    if (annotated == 0)
        return technique.passCount;
    return technique.passCount - annotated + std::max(lights, 0);
}

ChosenPass choosePass(const EffectTechnique &technique, int n, const EffectInputs &in) {
    const int annotated = annotatedPasses(technique);
    if (annotated == 0)
        return {n, -1};
    const int plain = technique.passCount - annotated;
    if (n < plain)
        return {n, -1};
    if (n == plain) {
        const int shadow = passOf(technique, PassRole::kShadow);
        if (in.lightCount > 0 && in.lights[0].flag && shadow >= 0)
            return {shadow, 0};
        return {passOf(technique, PassRole::kBase), 0};
    }
    return {passOf(technique, PassRole::kPerLight), n - plain};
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

void effectCall(const EffectInfo &effect, const EffectTechnique &technique, int n, const EffectInputs &in,
                const EffectPrograms &programs, EffectUniforms &u, gfx::DrawCall &call, EffectStates *states) {
    u = EffectUniforms{};
    if (technique.passCount == 0) {
        // The manager's states are set all the same (0x567d40).
        if (states && n == 0)
            states->beginDraw();
        call.indexCount = 0;
        return;
    }
    const ChosenPass chosen = choosePass(technique, n, in);
    const EffectPass &pass = technique.passes[size_t(std::clamp(chosen.pass, 0, int(technique.passCount) - 1))];
    const std::string_view name = effect.name;
    const bool high = technique.quality >= 3;
    EffectPass drawn = pass;
    if (states) {
        if (n == 0)
            states->beginDraw();
        states->applyPass(pass.states);
        drawn.states = states->held();
    } else {
        drawn.states = drawnStates(technique, n, in);
    }
    call.model = in.world;
    call.time = in.time;
    call.state = passState(drawn, in.game);
    call.stencil = drawn.states.stencil;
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
    v.offsets[3] = in.detailCoordScale;
    if (technique.cloak) {
        v.cloak[0] = in.cloakAmplitude;
        v.cloak[1] = in.cloakTime;
    }
    if (std::string_view(technique.vertexFormat).starts_with("kPosRHW")) {
        v.offsets[0] = in.pixelOffset[0];
        v.offsets[1] = in.pixelOffset[1];
    }
    // The lights: those of the arrays, or the pass's own in the first slot.
    const int arrays = std::min<int>(in.lightCount, int(kMaxEffectLights));
    if (chosen.light < 0) {
        for (int i = 0; i < arrays; ++i)
            setLight(v, i, in.lights[size_t(i)]);
    } else if (chosen.light < in.lightCount) {
        setLight(v, 0, in.lights[size_t(chosen.light)]);
    }
    const int light = passLight(chosen, in);
    const bool perLightPass = pass.role == PassRole::kPerLight;

    call.rgbSource = gfx::ColorSource::kConstant;
    call.alphaSource = gfx::ColorSource::kConstant;
    call.color = {1, 1, 1, 1};
    // The built-in drawing has no volume or cube for these to sample by.
    bool untextured = false;
    gfx::TextureId fallbackTexture = call.texture;
    switch (pass.program) {
    case EffectProgram::kNone:
        break;
    case EffectProgram::kFixed:
        // FixedDiffuse sets four of the lights (Direct3D's fixed function).
        v.counts[0] = std::min(arrays, 4);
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
        if (name == "Diffuse") {
            // Low's one light, RenderDiffuse's eight (its vs_2_0 loop).
            v.counts[0] = high ? arrays : std::min(arrays, 1);
            v.counts[1] = kLitTimesDiffuse | kLitSpecularColored;
            copy4(f.ambient, in.ambient);
            f.flags[1] = in.useTextureAlpha;
            v.offsets[0] = in.uvOffset[0];
            v.offsets[1] = in.uvOffset[1];
            if (high) {
                f.flags[2] = kLitSecondShadow;
                if (shadowing(pass, in))
                    setShadow(in, v, f.shadow);
            }
        } else if (name == "PlanetCapture") {
            v.counts[0] = technique.quality >= 4 ? arrays : std::min(arrays, 2);
            v.counts[1] = kLitTimesDiffuse | kLitSpecularColored | kLitAmbientInVertex;
            f.flags[1] = 1;
        } else if (name == "DiffuseDetail") {
            // RenderDiffuseDetail: the pass's light, the base pass's
            // ambient added in the vertex shader, the detail map scaling.
            v.counts[0] = chosen.light >= 0 && chosen.light < in.lightCount ? 1 : 0;
            v.counts[1] = kLitTimesDiffuse | kLitSpecularColored | kLitAmbientInVertex;
            if (perLightPass)
                std::fill(std::begin(v.ambient), std::begin(v.ambient) + 3, 0.0f);
            f.flags[2] = kLitSecondDetail;
            copy4(f.detailScalar, in.detailScalar);
            copy4(f.detailOffset, in.detailOffset);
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
        if (!perLightPass)
            copy4(f.ambient, in.ambient);
        copy4(f.diffuse, in.diffuse);
        if (chosen.light >= 0 && chosen.light < in.lightCount)
            copy3(f.light, in.lights[size_t(chosen.light)].color, 0);
        if (shadowing(pass, in))
            setShadow(in, v, f.shadow);
        setFragment(u, f);
        fallbackLighting(in, chosen.light, call);
        if (perLightPass)
            call.ambientLight = {};
        break;
    }
    case EffectProgram::kBumpLit: {
        BumpLitFragmentUniforms f;
        if (!perLightPass)
            copy4(f.ambient, in.ambient);
        copy4(f.diffuse, in.diffuse);
        copy4(f.specular, in.specular);
        f.specular[3] = in.power;
        if (light >= 0)
            copy3(f.light, in.lights[size_t(light)].color, 0);
        copy4(f.detailScalar, in.detailScalar);
        copy4(f.detailOffset, in.detailOffset);
        copy3(f.clipPoint, in.clipPoint, 0);
        copy3(f.clipNormal, in.clipNormal, 0);
        if (name == "Cloaking") {
            f.flags[0] = kBumpLitFull;
            f.params[0] = in.opacity;
            v.counts[1] |= kVertexClamped;
            // Its vertex shaders ripple whether the distortion is enabled
            // or not.
            v.cloak[0] = in.cloakAmplitude;
        } else if (name == "DiffuseBumpSpecular") {
            f.flags[0] = kBumpLitFull;
            f.flags[1] = kBumpLitWithClip;
            v.counts[1] |= kVertexClamped;
        } else if (name == "DiffuseBumpDetail") {
            f.flags[0] = kBumpLitLookup;
            f.flags[1] = kBumpLitWithDetail;
        } else if (name == "planet_lava") {
            f.flags[0] = perLightPass ? kBumpLitRocks : kBumpLitLava;
            f.flags[1] = perLightPass ? kBumpLitWithDetail : 0;
            v.counts[1] |= kVertexLava;
        } else {
            f.flags[0] = kBumpLitDetail;
            f.flags[1] = kBumpLitWithDetail;
        }
        if (shadowing(pass, in)) {
            f.flags[1] |= kBumpLitWithShadow;
            setShadow(in, v, f.shadow);
        }
        setFragment(u, f);
        fallbackLighting(in, light, call);
        if (perLightPass)
            call.ambientLight = {};
        break;
    }
    case EffectProgram::kPixelLit: {
        PixelLitFragmentUniforms f;
        if (!perLightPass)
            copy4(f.ambient, in.ambient);
        copy4(f.diffuse, in.diffuse);
        copy4(f.specular, in.specular);
        f.specular[3] = in.power;
        if (light >= 0)
            copy3(f.light, in.lights[size_t(light)].color, 0);
        copy4(f.detailScalar, in.detailScalar);
        copy4(f.detailOffset, in.detailOffset);
        f.flags[0] = name == "DiffuseSpecularDetail";
        v.counts[2] = f.flags[0];
        setFragment(u, f);
        fallbackLighting(in, light, call);
        if (perLightPass)
            call.ambientLight = {};
        break;
    }
    case EffectProgram::kModulate: {
        ModulateFragmentUniforms f;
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
            // RenderDiffuse clips by the plane; RenderLow doesn't.
            f.flags[3] = high;
            copy3(f.clipPoint, in.clipPoint, 0);
            copy3(f.clipNormal, in.clipNormal, 0);
        } else if (name == "NebulaPrelight") {
            copy4(f.color, in.diffuse);
        } else if (name == "Corona") {
            // The texture alone.
        } else if (name == "flatDiffuse") {
            // The material's diffuse and ambient summed, clamped as a
            // vs_1_1 colour output is.
            for (size_t i = 0; i < 4; ++i)
                f.color[i] = std::clamp(in.diffuse[i] + in.ambient[i], 0.0f, 1.0f);
        } else {
            // The screen's and the stars': times the vertex colour, the
            // stars' twice over.
            f.flags[0] = 1;
            f.params[0] = name == "Starfield" ? 2.0f : 1.0f;
        }
        if (drawn.states.alphaTest.value_or(false)) {
            f.flags[2] = int32_t(drawn.states.alphaFunc.value_or(Compare::kAlways));
            f.params[1] = float(drawn.states.alphaRef.value_or(0)) / 255.0f;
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
    case EffectProgram::kPrelight: {
        PrelightFragmentUniforms f;
        copy4(f.color, in.diffuse);
        setFragment(u, f);
        call.color = in.diffuse;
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
        f.kind[0] = name == "ShieldBullet";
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
    case EffectProgram::kDistort: {
        DistortFragmentUniforms f;
        copy4(f.color, in.cloakColor);
        f.kind[0] = name == "TranswarpPortal";
        v.counts[2] = f.kind[0];
        if (!f.kind[0])
            v.cloak[0] = in.cloakAmplitude;
        setFragment(u, f);
        // Built in: the cloak's colour, or the portal's copy unbent.
        fallbackTexture = in.textures[size_t(EffectTexture::kScreenCopy)];
        if (!f.kind[0]) {
            untextured = true;
            call.color = in.cloakColor;
        }
        break;
    }
    case EffectProgram::kMotionBlur:
        std::copy(in.projection.begin(), in.projection.end(), v.matrix);
        break;
    case EffectProgram::kBink: {
        BinkFragmentUniforms f;
        for (size_t r = 0; r < 4; ++r)
            copy4(f.rows[r], in.bink[r]);
        setFragment(u, f);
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
    if (!id)
        call.texture = untextured ? 0 : fallbackTexture;
    call.program = id;
    call.vertexUniforms = id ? gfx::uniformBytes(u.vertex) : std::span<const uint8_t>{};
    call.fragmentUniforms =
        id && u.fragmentSize ? std::span<const uint8_t>(u.fragment.data(), u.fragmentSize) : std::span<const uint8_t>{};
}

} // namespace reluva::stlegacy

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Legacy's 36 effects as the lowest Graphics Detail draws them
// (docs/engines/stlegacy/systems/effects.md): the technique 0x567050 picks
// of each, its passes' states as the files set them, the textures its
// shaders read, and the program of Reluva's own (shaders/) that draws each
// pass; the parameters the game sets into them, by the semantics of
// 0x566970's table; and draw calls made from them, through the programs or,
// on a renderer without programs, as near as the built-in drawing comes.

#include "graphics/gfx3d.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reluva::stlegacy {

/** The programs drawing Low's techniques (shaders/), and kNone for a technique with no passes. */
enum class EffectProgram : uint8_t {
    kNone,
    kFixed,       // Direct3D 9's fixed-function lighting: FixedDiffuse
    kLit,         // lit per vertex by the game's lights
    kBumpDiffuse, // a normal map lit by a pass's light
    kModulate,    // the texture times a colour
    kDepth,       // the depth as a colour
    kNebula,
    kDamage,
    kDecal,
    kShield,
    kWarp,
    kBright, // bloom's bright pass
    kBlur,   // bloom's and glow's blurs
};
/** How many there are, kNone among them. */
constexpr size_t kEffectProgramCount = 13;
/** A program's name, as shaders/ names its fragment shader ("none" for kNone). */
const char *effectProgramName(EffectProgram program);
/** A program's description, for gfx::Renderer3D::createProgram; kNone's is empty. */
gfx::ProgramDesc effectProgramDesc(EffectProgram program);

/**
 * A texture the game gives an effect, by its semantic (Mad3D_DiffuseTexture
 * and the rest), or one the effect names itself: the shields' cube by its
 * TextureName annotation.
 */
enum class EffectTexture : uint8_t {
    kNone,
    kDiffuse,
    kNormal,
    kSpecular,
    kDetail,
    kVolume,
    kCube,
    kScreenCopy, // Mad3D_BackBufferTexture: 3DSceneTextureSquare
};

/**
 * Which lights a pass is drawn with (0x567bc0): those of a technique with
 * no base, per-light or shadow pass all at once, in the light arrays; else
 * the first in the base pass (or the shadow pass, where the first light's
 * flag at +0x24 is set), then each other in a per-light pass of its own.
 */
enum class PassRole : uint8_t { kPlain, kBase, kPerLight, kShadow };

/**
 * A pass's states as its state block sets them, each left unset where
 * the block doesn't: the game's own then hold (EffectInputs::game).
 * Culling is in Reluva's terms: Direct3D's CW culls the faces Direct3D
 * takes as front ones, so gfx::Cull::kFront.
 */
struct PassStates {
    std::optional<bool> blend; // AlphaBlendEnable
    std::optional<gfx::Blend> src;
    std::optional<gfx::Blend> dst;
    std::optional<bool> depthTest;         // ZEnable
    std::optional<bool> depthWrite;        // ZWriteEnable
    std::optional<gfx::Compare> depthFunc; // ZFunc
    std::optional<gfx::Cull> cull;
    std::optional<bool> alphaTest;
    std::optional<gfx::Compare> alphaFunc;
    std::optional<uint8_t> alphaRef;
    gfx::StencilFunc stencil; // enabled where the block enables it
};

/** One pass of an effect's Low technique. */
struct EffectPass {
    const char *name = "";
    PassRole role = PassRole::kPlain;
    EffectProgram program = EffectProgram::kNone;
    const char *vertexProfile = ""; // "vs_1_1"; empty: the fixed function
    const char *pixelProfile = "";
    PassStates states;
    // The textures its shaders read, in the program's sampler order (the
    // fixed function's, its stage 0's).
    std::array<EffectTexture, gfx::kMaxTextures> textures{};
    uint8_t textureCount = 0;
};

/** An effect and the technique Low picks of it. */
struct EffectInfo {
    const char *name = "";      // its file's, without .fx
    bool postProcess = false;   // in Shaders\PostProcess\, not Shaders\.
    uint8_t techniques = 0;     // in the file, in 1.0 and 1.1
    const char *technique = ""; // Low's
    uint8_t quality = 0;        // its Quality annotation
    // Patch 1.2's, where it differs (0: the same): the post-process
    // effects gained an empty technique of quality 0, theirs becoming 1.
    uint8_t techniques12 = 0;
    uint8_t quality12 = 0;
    const char *vertexFormat = ""; // its Mad3D_VertexFormat annotation
    uint8_t passCount = 0;
    std::array<EffectPass, 3> passes{};
    // The most textures one pass of any of its techniques reads
    // (docs/engines/stlegacy/research/effects.md).
    uint8_t mostTextures = 0;
    bool cloak = false; // its vertex shaders take the cloaking ripple
};

/** The 36 effects, in the order of effects.md's table. */
std::span<const EffectInfo> effects();
/** An effect by name, ignoring case (the program folds names to one case, 0x58e330); null if none. */
const EffectInfo *findEffect(std::string_view name);

/**
 * A light as the game gives an effect one (0x567b30 copies 0x28-byte
 * records): where it is, its colour, how far it reaches whole and the
 * length it then fades over.
 */
struct EffectLight {
    gfx::Vec3 position{};
    gfx::Vec3 color{1, 1, 1};
    float reach = 0;   // set into the colour's w
    float fade = 0;    // set into the position's w
    bool flag = false; // +0x24: the shadow pass for the first light (casting shadows, inferred)
};
/** The most lights an effect takes (Mad3D_LightPositionArray's 8). */
constexpr size_t kMaxEffectLights = 8;

/**
 * The game's blending and depth states when a draw begins, which a pass
 * keeps where it doesn't set its own: for a face group drawn opaque,
 * blending off with Direct3D's defaults of One and Zero, depth tested and
 * written, back faces culled (inferred).
 */
struct GameStates {
    bool blend = false;
    gfx::Blend src = gfx::Blend::kOne;
    gfx::Blend dst = gfx::Blend::kZero;
    bool depthTest = true;
    bool depthWrite = true;
    gfx::Cull cull = gfx::Cull::kBack;
};

/**
 * What the game sets into an effect, by its semantics, as far as Low's
 * techniques read it; the defaults are the effects' own where they have
 * one (Mad3D_MaterialAmbientColor's 0.3, the glow factor's 1.9).
 */
struct EffectInputs {
    gfx::Mat4 world = gfx::identity(); // World and the matrices from it
    std::array<EffectLight, kMaxEffectLights> lights{};
    uint8_t lightCount = 0;
    std::array<float, 4> ambient{0.3f, 0.3f, 0.3f, 1}; // Mad3D_MaterialAmbientColor
    std::array<float, 4> diffuse{1, 1, 1, 1};
    std::array<float, 4> specular{1, 1, 1, 1};
    float power = 16;                // Mad3D_MaterialSpecularColorPower
    bool useSpecular = false;        // Mad3D_UseSpecular: the fixed function's specular
    bool useTextureAlpha = false;    // Mad3D_UseTextureAlpha
    std::array<float, 2> uvOffset{}; // Mad3D_DiffuseTextureUVOffset
    float time = 0;                  // Mad3D_ElapsedTime, seconds
    float cloakAmplitude = 0;        // Mad3D_DistortionWaveAmplitude, with Mad3D_EnableCloakDistortion
    float cloakTime = 0;             // Mad3D_CloakTime
    float opacity = 1;               // Mad3D_Opacity
    float decalTiling = 1;           // Mad3D_DecalTiling
    float volumeScale = 1;           // Mad3D_VolumeScale: a volume's size in the model
    gfx::Vec3 impact{};              // Mad3D_ShieldImpactPoint
    float coverage = 1;              // Mad3D_ShieldCoverage
    std::array<float, 4> shieldColor{1, 1, 1, 1};
    float shieldTime = 0;         // Mad3D_ShieldElapsedTime, 0 to 1
    gfx::Vec3 clipPoint{};        // Mad3D_ClipPlanePosition
    gfx::Vec3 clipNormal{};       // Mad3D_ClipPlaneNormal; zero: nothing clipped
    float glowFactor = 1.9f;      // Mad3D_GlowFactor
    float bloomThreshold = 0.08f; // Mad3D_BloomThreshold
    // The size a blur's offsets in pixels are divided by (0x568670 by the
    // pass's viewport, the screen over the fraction of it the pass takes).
    int sourceWidth = 1;
    int sourceHeight = 1;
    // Added to a screen pass's texture coordinates: half a pixel's worth
    // up and left, where Direct3D 9 centres pixels on whole coordinates.
    std::array<float, 2> pixelOffset{};
    std::array<float, 4> globalAmbient{};     // the fixed function's; the game never sets it (inferred)
    std::array<gfx::TextureId, 8> textures{}; // by EffectTexture
    GameStates game;
};

/** The vertex uniforms every program shares, shaders/effect.glsl's Effect block (std140). */
struct EffectVertexUniforms {
    float lightPosition[4][4] = {}; // xyz; w: the fade
    float lightColor[4][4] = {};    // rgb; w: the reach
    float ambient[4] = {};
    float diffuse[4] = {};
    float specular[4] = {}; // w: the power
    float globalAmbient[4] = {};
    float offsets[4] = {};  // xy: the texture coordinates' offset; z: the volume's size
    float cloak[4] = {};    // x: amplitude, y: time
    int32_t counts[4] = {}; // x: lights; y: kLit* flags
};
static_assert(sizeof(EffectVertexUniforms) == 240, "effect.glsl's Effect block");
/** EffectVertexUniforms::counts[1]'s flags. */
///@{
constexpr int32_t kLitTimesDiffuse = 1;    // the lit colour times the material's diffuse
constexpr int32_t kLitSpecularColored = 2; // the highlight times the light's colour
constexpr int32_t kLitAmbientInVertex = 4; // the ambient added before the clamp
constexpr int32_t kLitFixedSpecular = 8;   // the fixed function's specular on
///@}

/** lit.frag's Lit block. */
struct LitFragmentUniforms {
    float ambient[4] = {};
    int32_t flags[4] = {}; // x: clamped; y: the texture's alpha
};
static_assert(sizeof(LitFragmentUniforms) == 32, "lit.frag's block");
/** bump_diffuse.frag's block. */
struct BumpDiffuseFragmentUniforms {
    float ambient[4] = {};
    float diffuse[4] = {};
    float light[4] = {};
};
static_assert(sizeof(BumpDiffuseFragmentUniforms) == 48, "bump_diffuse.frag's block");
/** modulate.frag's block. */
struct ModulateFragmentUniforms {
    float color[4] = {1, 1, 1, 1};
    float params[4] = {1, 0, 0, 0};  // x: scale; y: alpha reference, 0 to 1
    int32_t flags[4] = {0, 1, 7, 0}; // x: vertex colour; y: texture alpha; z: alpha test (gfx::Compare)
};
static_assert(sizeof(ModulateFragmentUniforms) == 48, "modulate.frag's block");
/** nebula.frag's block. */
struct NebulaFragmentUniforms {
    float diffuse[4] = {};
    float ambient[4] = {};
};
static_assert(sizeof(NebulaFragmentUniforms) == 32, "nebula.frag's block");
/** damage.frag's block. */
struct DamageFragmentUniforms {
    float planePosition[4] = {};
    float planeNormal[4] = {};
};
static_assert(sizeof(DamageFragmentUniforms) == 32, "damage.frag's block");
/** decal.frag's block. */
struct DecalFragmentUniforms {
    float params[4] = {1, 1, 0, 0}; // x: tiling; y: opacity
};
static_assert(sizeof(DecalFragmentUniforms) == 16, "decal.frag's block");
/** shield.frag's block. */
struct ShieldFragmentUniforms {
    float impact[4] = {}; // w: the coverage
    float color[4] = {};
    float times[4] = {};  // x: the effects' time; y: the hit's
    int32_t kind[4] = {}; // x: 0 a beam's, 1 a bullet's
};
static_assert(sizeof(ShieldFragmentUniforms) == 64, "shield.frag's block");
/** warp.frag's block. */
struct WarpFragmentUniforms {
    float time[4] = {};
};
static_assert(sizeof(WarpFragmentUniforms) == 16, "warp.frag's block");
/** bright.frag's block. */
struct BrightFragmentUniforms {
    float threshold[4] = {};
};
static_assert(sizeof(BrightFragmentUniforms) == 16, "bright.frag's block");
/** The most taps of a blur (ColorBloomH's and ColorBloomV's 13; the glows have 9). */
constexpr int kMaxBlurTaps = 13;
/** blur.frag's block. */
struct BlurFragmentUniforms {
    float taps[kMaxBlurTaps][4] = {}; // xy: offset in texture coordinates; z: weight
    float params[4] = {};             // x: scale
    int32_t counts[4] = {};           // x: taps; y: clamped
};
static_assert(sizeof(BlurFragmentUniforms) == 240, "blur.frag's block");

/** A blur's taps along a line, as its effect has them (PixelKernel and BlurWeights). */
struct BlurKernel {
    int taps = 0;
    std::array<float, kMaxBlurTaps> weights{};
    bool across = true;   // along x; else y
    bool clamped = false; // each tap's coordinates clamped to 0 to 1
};
/** The kernel of a post-process blur effect (ColorBloomH and the rest); null for another. */
const BlurKernel *blurKernel(const EffectInfo &effect);

/** The uniforms of one draw, which must outlive it. */
struct EffectUniforms {
    EffectVertexUniforms vertex;
    alignas(16) std::array<uint8_t, sizeof(BlurFragmentUniforms)> fragment{};
    uint32_t fragmentSize = 0;
};

/** The programs made for drawing the effects, by EffectProgram (0: none made). */
using EffectPrograms = std::array<gfx::ProgramId, kEffectProgramCount>;
/** Makes every program on a renderer that has them; nothing (all 0) on one that hasn't. */
Error createEffectPrograms(gfx::Renderer3D &renderer, EffectPrograms &out);
/** Frees what createEffectPrograms made. */
void destroyEffectPrograms(gfx::Renderer3D &renderer, EffectPrograms &programs);

/**
 * How many passes a draw of an effect makes (0x567d40): the passes of a
 * technique without base, per-light or shadow passes; else its plain
 * passes, then one a light (none without lights).
 */
int effectPassCount(const EffectInfo &effect, int lights);
/** The technique's pass a draw's pass `n` is, and the light it's lit by (-1: the arrays), as 0x567bc0 chooses. */
struct ChosenPass {
    int pass = 0;
    int light = -1;
};
/** Chooses as 0x567bc0 does. */
ChosenPass choosePass(const EffectInfo &effect, int n, const EffectInputs &in);

/**
 * The states a pass draws with: the game's, then what the pass sets
 * (Always as the depth function: no depth test).
 */
gfx::DrawState passState(const EffectPass &pass, const GameStates &game);

/**
 * Fills `call` for a draw's pass `n` of an effect (choosePass picks which
 * of the technique's): its textures, states, stencil, program and
 * uniforms (stored in `u`), with `call.mesh`, the indices and the time left
 * as they are; and the built-in fields as near as they come, for a
 * renderer without programs. A program not made (programs[p] 0) leaves the
 * call to the built-in drawing.
 */
void effectCall(const EffectInfo &effect, int n, const EffectInputs &in, const EffectPrograms &programs,
                EffectUniforms &u, gfx::DrawCall &call);

} // namespace reluva::stlegacy

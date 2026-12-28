// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Legacy's 36 effects as each Graphics Detail draws them
// (docs/engines/stlegacy/systems/effects.md): the techniques 0x567050 picks
// of each, their passes' states as the files set them, the textures their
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

/** The programs drawing the techniques (shaders/), and kNone for a technique with no passes. */
enum class EffectProgram : uint8_t {
    kNone,
    kFixed,       // Direct3D 9's fixed-function lighting: FixedDiffuse
    kLit,         // lit per vertex by the game's lights
    kBumpDiffuse, // a normal map lit by a pass's light, its way packed per vertex
    kModulate,    // the texture times a colour
    kDepth,       // the depth as a colour
    kNebula,
    kDamage,
    kDecal,
    kShield,
    kWarp,
    kBright,     // bloom's bright pass
    kBlur,       // bloom's and glow's blurs
    kBumpLit,    // a normal map lit per pixel, diffuse and highlight, a pass a light
    kPixelLit,   // the vertex's normal lit per pixel, a pass a light
    kPrelight,   // NebulaPrelight's texture times a cloud's green
    kDistort,    // the screen's copy seen through a surface: cloaking's and the transwarp portal's
    kMotionBlur, // ScreenZoomMotionBlur's streaks of the screen's copy
    kBink,       // a movie's three planes to colours
};
/** How many there are, kNone among them. */
constexpr size_t kEffectProgramCount = 19;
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
    kScreenCopy,     // Mad3D_BackBufferTexture: 3DSceneTextureSquare
    kSpecularLookup, // Mad3D_SpecularLookupTexture: no place sets it (inferred)
    kShadow,         // Mad3D_Shadow1: the receiver's shadow map
    kBinkLuminance,
    kBinkChrominanceR,
    kBinkChrominanceB,
};
/** How many there are, kNone among them. */
constexpr size_t kEffectTextureCount = 13;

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
    gfx::StencilFunc stencil; // its fields that stencilSets names
    uint8_t stencilSets = 0;  // kSetsStencil* flags
};
/** PassStates::stencilSets' flags: which of the stencil's states a block sets. */
///@{
constexpr uint8_t kSetsStencilEnable = 1; // StencilEnable: stencil.enabled
constexpr uint8_t kSetsStencilFunc = 2;   // StencilFunc: stencil.compare
constexpr uint8_t kSetsStencilRef = 4;
constexpr uint8_t kSetsStencilMask = 8; // StencilMask: stencil.readMask
constexpr uint8_t kSetsStencilPass = 16;
constexpr uint8_t kSetsStencilAll = 31;
///@}

/** One pass of a technique. */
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

/** The most passes a technique has (Cloaking's cloaking). */
constexpr size_t kMaxEffectPasses = 5;

/** A technique of an effect, as its file has it. */
struct EffectTechnique {
    const char *name = "";
    uint8_t quality = 0; // its Quality annotation
    // Patch 1.2's, where it differs (-1: the same): the post-process
    // effects' PostProcess went from 0 to 1.
    int8_t quality12 = -1;
    bool only12 = false;           // in 1.2's file alone: the post-process effects' empty technique
    const char *vertexFormat = ""; // its Mad3D_VertexFormat annotation
    uint8_t passCount = 0;
    std::array<EffectPass, kMaxEffectPasses> passes{};
    bool cloak = false; // its vertex shaders take the cloaking ripple
};

/**
 * The game's Graphics Detail, as the program's settings hold it
 * ([0x79fe08]+0xf0, then +0x24): Low to Very High.
 */
enum class GraphicsDetail : uint8_t { kLow, kMedium, kHigh, kVeryHigh };
/** How many there are. */
constexpr size_t kGraphicsDetailCount = 4;
/** A level's name: "Low", "Medium", "High" or "Very High". */
const char *graphicsDetailName(GraphicsDetail detail);
/** The most quality a level's techniques may have (0x567104's table: 2, 3, 3 and 5). */
int detailQuality(GraphicsDetail detail);

/**
 * The newest pixel shaders a card takes. The program keeps only the
 * techniques D3DX validates on the card (ValidateTechnique, the effect's
 * slot 0xf0, at 0x568b97), so one without ps_2_b loses each technique with
 * a ps_2_b pass. Reluva's programs draw them all, as a card with ps_2_b.
 */
enum class PixelShaders : uint8_t {
    kPs11, // below ps_2_0
    kPs20, // ps_2_0, not ps_2_b
    kPs2b,
};

/** An effect and the techniques of it a level picks. */
struct EffectInfo {
    const char *name = "";    // its file's, without .fx
    bool postProcess = false; // in Shaders\PostProcess\, not Shaders\.
    uint8_t techniques = 0;   // in the file, in 1.0 and 1.1
    uint8_t techniques12 = 0; // in 1.2's, where it differs (0: the same)
    // The most textures one pass of any of its techniques reads
    // (docs/engines/stlegacy/research/effects.md).
    uint8_t mostTextures = 0;
    // Those some level picks on a card with ps_2_b or ps_2_0, Low's first,
    // none of the same quality; and 1.2's empty technique, which only a
    // card without ps_2_0 picks.
    std::array<EffectTechnique, 3> held{};
    uint8_t heldCount = 0;

    /** The technique Low picks on any card with ps_2_0. */
    const EffectTechnique &low() const { return held[0]; }
};

/** The 36 effects, in the order of effects.md's table. */
std::span<const EffectInfo> effects();
/** An effect by name, ignoring case (the program folds names to one case, 0x58e330); null if none. */
const EffectInfo *findEffect(std::string_view name);

/** Whether a card validates a technique: every pass's pixel shader within what it takes. */
bool validates(const EffectTechnique &technique, PixelShaders shaders);
/** A technique's quality, as 1.2's file has it where `patched12`. */
int techniqueQuality(const EffectTechnique &technique, bool patched12);
/**
 * The technique 0x567050 picks for a level: of those the card validates,
 * the one of the highest quality at most the level's, the first on a tie;
 * with none, the first validated. Null where none validates (1.0's and
 * 1.1's post-process effects without ps_2_0: the program would read past
 * its empty list), or where a card without ps_2_0 would pick one the table
 * doesn't hold (all but the post-process effects').
 * @param patched12 1.2's files, with the post-process effects' empty technique
 */
const EffectTechnique *chooseTechnique(const EffectInfo &effect, GraphicsDetail detail,
                                       PixelShaders shaders = PixelShaders::kPs2b, bool patched12 = false);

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
 * What the game sets into an effect, by its semantics, as far as the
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
    std::array<float, 4> cloakColor{0.25f, 0.25f, 0.25f, 1}; // Mad3D_CloakColor
    float opacity = 1;                                       // Mad3D_Opacity
    float decalTiling = 1;                                   // Mad3D_DecalTiling
    float volumeScale = 1;                                   // Mad3D_VolumeScale: a volume's size in the model
    gfx::Vec3 impact{};                                      // Mad3D_ShieldImpactPoint
    float coverage = 1;                                      // Mad3D_ShieldCoverage
    std::array<float, 4> shieldColor{1, 1, 1, 1};
    float shieldTime = 0;   // Mad3D_ShieldElapsedTime, 0 to 1
    gfx::Vec3 clipPoint{};  // Mad3D_ClipPlanePosition
    gfx::Vec3 clipNormal{}; // Mad3D_ClipPlaneNormal; zero: nothing clipped
    // Mad3D_DetailTexCoordScalar, Mad3D_DetailColorScalar and
    // Mad3D_DetailColorOffset: the detail map's coordinates and how it
    // scales the diffuse texture, the effects' own leaving it unchanged.
    float detailCoordScale = 2;
    std::array<float, 4> detailScalar{};
    std::array<float, 4> detailOffset{1, 1, 1, 1};
    float glowFactor = 1.9f;      // Mad3D_GlowFactor
    float bloomThreshold = 0.08f; // Mad3D_BloomThreshold
    // The size a blur's offsets in pixels are divided by (0x568670 by the
    // pass's viewport, the screen over the fraction of it the pass takes).
    int sourceWidth = 1;
    int sourceHeight = 1;
    // Added to a screen pass's texture coordinates: half a pixel's worth
    // up and left, where Direct3D 9 centres pixels on whole coordinates.
    std::array<float, 2> pixelOffset{};
    std::array<float, 4> globalAmbient{}; // the fixed function's; the game never sets it (inferred)
    // The receiver's shadow (0x583440): the world into the light's clip
    // space, ViewInverse's place, and Mad3D_ShadowMapSize, 0 without one.
    gfx::Mat4 shadow = gfx::identity();
    int shadowSize = 0;
    // Projection, as ScreenZoomMotionBlur takes it: Direct3D's, a camera
    // looking along +z, as the matrix applied to a column (M * v).
    gfx::Mat4 projection = gfx::identity();
    // Mad3D_BinkToR, ToG, ToB and Constants: a movie's planes to colours.
    std::array<std::array<float, 4>, 4> bink{};
    std::array<gfx::TextureId, kEffectTextureCount> textures{}; // by EffectTexture
    GameStates game;
};

/**
 * The device's states from one draw to the next, as the program leaves
 * them. Before a draw's technique begins, the effect manager sets the
 * eleven render states it keeps for the game (0x567d40 calls 0x566eb0,
 * from the table at +0x3d8 that 0x566ca0 fills): blending and its two
 * factors, the depth test, its writes and function, culling, the alpha
 * test, its function and reference, and the stencil, off. Begin is called
 * with D3DXFX_DONOTSAVESTATE (0x568637), so what a pass sets holds into
 * the draw's later passes; and what the manager doesn't set, the
 * stencil's function, reference, mask and operations, into later draws
 * too, until a pass sets it again. Passes must be applied in the order
 * they're drawn.
 */
class EffectStates {
public:
    /** A draw begins: the manager's eleven states the game's again (none held); the stencil's others kept. */
    void beginDraw();
    /** A pass is drawn: the states its block sets over those held. */
    void applyPass(const PassStates &states);
    /** What's held: the manager's eleven where the draw's passes set them, the stencil as every pass left it. */
    const PassStates &held() const { return _held; }
    /** Direct3D 9's defaults, as on a device just made: no pass's states held. */
    void reset() { _held = {}; }

private:
    PassStates _held;
};

/** The vertex uniforms every program shares, shaders/effect.glsl's Effect block (std140). */
struct EffectVertexUniforms {
    float lightPosition[kMaxEffectLights][4] = {}; // xyz; w: the fade
    float lightColor[kMaxEffectLights][4] = {};    // rgb; w: the reach
    float ambient[4] = {};
    float diffuse[4] = {};
    float specular[4] = {}; // w: the power
    float globalAmbient[4] = {};
    float offsets[4] = {};  // xy: the texture coordinates' offset; z: the volume's size; w: the detail map's scale
    float cloak[4] = {};    // x: amplitude, y: its time
    int32_t counts[4] = {}; // x: lights; y: kLit* and kVertex* flags; z: a kind of the shader's own
    float matrix[16] = {};  // the world into the shadow map's clip space; motion blur's projection
};
static_assert(sizeof(EffectVertexUniforms) == 432, "effect.glsl's Effect block");
/** EffectVertexUniforms::counts[1]'s flags. */
///@{
constexpr int32_t kLitTimesDiffuse = 1;    // the lit colour times the material's diffuse
constexpr int32_t kLitSpecularColored = 2; // the highlight times the light's colour
constexpr int32_t kLitAmbientInVertex = 4; // the ambient added before the clamp
constexpr int32_t kLitFixedSpecular = 8;   // the fixed function's specular on
constexpr int32_t kVertexShadow = 16;      // the point in the shadow map worked out
constexpr int32_t kVertexClamped = 32;     // the way to the light and the half vector clamped, as colours
constexpr int32_t kVertexLava = 64;        // planet_lava's pulsing glow
///@}

/** The shadow map's parameters a fragment block takes: x the texel's size, y the map's; 0: none. */
struct ShadowParams {
    float params[4] = {};
};

/** lit.frag's Lit block. */
struct LitFragmentUniforms {
    float ambient[4] = {};
    int32_t flags[4] = {}; // x: clamped; y: the texture's alpha; z: the second map's kind (kLitSecond*)
    ShadowParams shadow;
    float detailScalar[4] = {};
    float detailOffset[4] = {1, 1, 1, 1};
};
static_assert(sizeof(LitFragmentUniforms) == 80, "lit.frag's block");
/** What lit.frag's second map is. */
///@{
constexpr int32_t kLitSecondSpecular = 0; // the specular map, times the highlight
constexpr int32_t kLitSecondDetail = 1;   // the detail map, scaling the diffuse texture
constexpr int32_t kLitSecondShadow = 2;   // the shadow map, darkening the light and highlight
///@}
/** bump_diffuse.frag's block. */
struct BumpDiffuseFragmentUniforms {
    float ambient[4] = {};
    float diffuse[4] = {};
    float light[4] = {};
    ShadowParams shadow;
};
static_assert(sizeof(BumpDiffuseFragmentUniforms) == 64, "bump_diffuse.frag's block");
/** bump_lit.frag's block. */
struct BumpLitFragmentUniforms {
    float ambient[4] = {};
    float diffuse[4] = {};
    float specular[4] = {}; // rgb: the material's; w: the power
    float light[4] = {};    // rgb: the pass's light's colour
    float detailScalar[4] = {};
    float detailOffset[4] = {1, 1, 1, 1};
    ShadowParams shadow;
    float clipPoint[4] = {};
    float clipNormal[4] = {};
    float params[4] = {1, 0, 0, 0}; // x: the opacity
    int32_t flags[4] = {};          // x: kBumpLit* kind; y: kBumpLitWith* flags
};
static_assert(sizeof(BumpLitFragmentUniforms) == 176, "bump_lit.frag's block");
/** How bump_lit.frag lights: each technique's sums, by its pixel shader. */
///@{
constexpr int32_t kBumpLitFull = 0;   // BumpSpecularFull's and cloaking's: faded first, the material's highlight
constexpr int32_t kBumpLitDetail = 1; // DiffuseBumpSpecularDetail's: faded after, the specular map's highlight
constexpr int32_t kBumpLitLookup = 2; // RenderDiffuseNormalDetail's: the highlight from the lookup texture
constexpr int32_t kBumpLitLava = 3;   // planet_lava's base pass: the lava glowing where the alpha is
constexpr int32_t kBumpLitRocks = 4;  // planet_lava's per-light pass: the rocks where it isn't
constexpr int32_t kBumpLitWithDetail = 1;
constexpr int32_t kBumpLitWithShadow = 2;
constexpr int32_t kBumpLitWithClip = 4;
///@}
/** pixel_lit.frag's block. */
struct PixelLitFragmentUniforms {
    float ambient[4] = {};
    float diffuse[4] = {};
    float specular[4] = {}; // w: the power
    float light[4] = {};
    float detailScalar[4] = {};
    float detailOffset[4] = {1, 1, 1, 1};
    int32_t flags[4] = {}; // x: SpecularFull's (packed); else DiffuseBumpSpecularDetail's of DiffuseSpecularDetail
};
static_assert(sizeof(PixelLitFragmentUniforms) == 112, "pixel_lit.frag's block");
/** modulate.frag's block. */
struct ModulateFragmentUniforms {
    float color[4] = {1, 1, 1, 1};
    float params[4] = {1, 0, 0, 0};  // x: scale; y: alpha reference, 0 to 1
    int32_t flags[4] = {0, 1, 7, 0}; // x: vertex colour; y: texture alpha; z: alpha test (gfx::Compare); w: clipped
    float clipPoint[4] = {};
    float clipNormal[4] = {};
};
static_assert(sizeof(ModulateFragmentUniforms) == 80, "modulate.frag's block");
/** nebula.frag's block. */
struct NebulaFragmentUniforms {
    float diffuse[4] = {};
    float ambient[4] = {};
};
static_assert(sizeof(NebulaFragmentUniforms) == 32, "nebula.frag's block");
/** prelight.frag's block. */
struct PrelightFragmentUniforms {
    float color[4] = {};
};
static_assert(sizeof(PrelightFragmentUniforms) == 16, "prelight.frag's block");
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
/** distort.frag's block. */
struct DistortFragmentUniforms {
    float color[4] = {};  // cloaking's Mad3D_CloakColor
    int32_t kind[4] = {}; // x: 0 cloaking's, 1 the portal's
};
static_assert(sizeof(DistortFragmentUniforms) == 32, "distort.frag's block");
/** bink.frag's block: Mad3D_BinkToR, ToG, ToB and Constants. */
struct BinkFragmentUniforms {
    float rows[4][4] = {};
};
static_assert(sizeof(BinkFragmentUniforms) == 64, "bink.frag's block");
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
 * How many passes a draw of a technique makes (0x567d40): its passes where
 * it has no base, per-light or shadow pass; else its plain passes, then one
 * a light (none without lights).
 */
int effectPassCount(const EffectTechnique &technique, int lights);
/** The technique's pass a draw's pass `n` is, and the light it's lit by (-1: the arrays), as 0x567bc0 chooses. */
struct ChosenPass {
    int pass = 0;
    int light = -1;
};
/** Chooses as 0x567bc0 does. */
ChosenPass choosePass(const EffectTechnique &technique, int n, const EffectInputs &in);

/**
 * The states a pass draws with: the game's, then what the pass sets
 * (Always as the depth function: no depth test).
 */
gfx::DrawState passState(const EffectPass &pass, const GameStates &game);

/**
 * Fills `call` for a draw's pass `n` of an effect's technique (choosePass
 * picks which of its passes): its textures, states, stencil, program and
 * uniforms (stored in `u`), with `call.mesh`, the indices and the time left
 * as they are; and the built-in fields as near as they come, for a
 * renderer without programs. A program not made (programs[p] 0) leaves the
 * call to the built-in drawing.
 * @param states The device's states from the draws before, the draw begun
 *               at pass 0 and each pass applied; null: the draw's own
 *               passes before `n` alone, the stencil's others Direct3D's
 *               defaults
 */
void effectCall(const EffectInfo &effect, const EffectTechnique &technique, int n, const EffectInputs &in,
                const EffectPrograms &programs, EffectUniforms &u, gfx::DrawCall &call, EffectStates *states = nullptr);
/** The same for the technique Low picks. */
inline void effectCall(const EffectInfo &effect, int n, const EffectInputs &in, const EffectPrograms &programs,
                       EffectUniforms &u, gfx::DrawCall &call) {
    effectCall(effect, effect.low(), n, in, programs, u, call);
}

} // namespace reluva::stlegacy

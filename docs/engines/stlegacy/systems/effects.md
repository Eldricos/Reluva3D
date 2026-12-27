# Star Trek: Legacy: effects and the post-process chain

> **Status:** partial · **Code:** `src/engines/stlegacy/render/effects.h`, `render/post.h`, `shaders/`, `pages/model_gpu.h`, `src/engines/stlegacy/tools/effects.cpp` · **Checked against:** `Legacy.exe` 1.0; the English releases 1.0, 1.1 and 1.2, every effect file · **Confidence:** from the code unless marked

## Overview

The game draws everything through 36 D3DX effects, `.fx` files in
`Shaders\` and `Shaders\PostProcess\` compiled when the device is made.
Each effect has techniques for the Graphics Detail levels; the program
picks one, then draws a pass at a time, setting the effect's parameters
by their semantics. After the scene, five post-process effects add the
glows and the bloom through render targets of the program's own.

Reluva doesn't run the effects' text: each technique is written again as
a program of Reluva's own in GLSL (`shaders/`), from what the shipped
shaders compute, and the effects' table (`render/effects.h`) holds, for
each, the technique the lowest Graphics Detail picks, its passes' states
as the files set them, the textures its shaders read, and the program
drawing each pass. This page is how the program chooses and feeds them,
and what Reluva does in their place. Only the lowest Graphics Detail's
techniques are written so far; the others come in phase 7's slice 5
([PLAN.md](../PLAN.md#phases)).
[research/effects.md](../research/effects.md) surveyed every technique
of every level.

## How it works

### Choosing a technique

In `Legacy.exe` 1.0: `0x567050`, called by `0x567b30`.

A technique's annotations say what it is: `Quality` (0 to 5),
`Mad3D_VertexFormat` (the vertex layout it takes, by name: `kPosNormTex1`,
`kPosNormTex1ST` with a tangent frame, `kPosRHWColorTex1` for vertices
given on the screen, `kPosColorTex1`, `kPosUVW`), and the lights it
takes. The program picks, of the techniques at most the level's quality
(2 for Low, 0x567104), the one of the highest quality, the first on a
tie; with none, the first technique.

A pass may be annotated `bBasePass`, `bPerLightPass` or `bShadowPass`
(true). A technique with such passes is drawn a light at a time; one
without, with all its lights at once.

### The parameters

In `Legacy.exe` 1.0: the names `0x566970`, the handles `0x5684d0`, the
setter `0x568580`.

`0x566970` fills a table of 78 semantic names (at 0x79e838); when an
effect is loaded, `0x5684d0` asks it for the parameter of each
(`GetParameterBySemantic`, the effect's slot 0x28) and keeps the handles
in the effect's object from +0x10. Everything the game sets, it sets
through `0x568580` (index, data, bytes: `SetValue`, slot 0x50), from 120
places. The names, in the table's order:

| Indices | Semantics |
|---|---|
| 0 to 9 | `World`, `View`, `Projection`, `WorldInverse`, `WorldTranspose`, `WorldInverseTranspose`, `ViewInverse`, `ViewProjection`, `WorldViewProjection`, `CameraPosition` |
| 10 to 15 | `Mad3D_LightPositionArray`, `Mad3D_LightDiffuseColorArray`, `Mad3D_LightPositionBase`, `Mad3D_LightDiffuseColorBase`, `Mad3D_LightPositionPerPass`, `Mad3D_LightDiffuseColorPerPass` |
| 16 to 20 | `Mad3D_MaterialAmbientColor`, `Mad3D_MaterialDiffuseColor`, `Mad3D_MaterialSpecularColor`, `Mad3D_MaterialSpecularColorPower`, `Mad3D_UseSpecular` |
| 21 to 33 | `Mad3D_GlowFactor`, `Mad3D_ElapsedTime`, `Mad3D_CloakTime`, `Mad3D_EnableCloakDistortion`, `Mad3D_CloakColor`, `Mad3D_DistortionWaveAmplitude`, `Mad3D_ShieldImpactPoint`, `Mad3D_ShieldColor`, `Mad3D_ShieldCoverage`, `Mad3D_ShieldElapsedTime`, `Mad3D_DecalTiling`, `Mad3D_BloomThreshold`, `Mad3D_MaterialEmissiveColor` |
| 34 to 47 | `Mad3D_DiffuseTexture`, `Mad3D_DiffuseTextureUVOffset`, `Mad3D_NormalTexture`, `Mad3D_SpecularTexture`, `Mad3D_SpecularLookupTexture`, `Mad3D_DetailTexture`, `Mad3D_DetailTexCoordScalar`, `Mad3D_DetailColorOffset`, `Mad3D_DetailColorScalar`, `Mad3D_UseTextureAlpha`, `Mad3D_BackBufferTexture`, `Mad3D_VolumeScale`, `Mad3D_VolumeTexture`, `Mad3D_Opacity` |
| 48 to 54 | Bink's: `Mad3D_BinkLuminance`, `Mad3D_BinkChrominanceR`, `Mad3D_BinkChrominanceB`, `Mad3D_BinkToR`, `Mad3D_BinkToG`, `Mad3D_BinkToB`, `Mad3D_BinkConstants` |
| 55 to 68 | `Mad3D_MipFilter`, `Mad3D_MinFilter`, `Mad3D_MagFilter`, then the U and V addressing of the diffuse, normal, specular, detail and back-buffer textures (`Mad3D_DiffuseU` to `Mad3D_BackBufferV`), `Mad3D_GaussianFilter` |
| 69 to 77 | `Mad3D_Shadow1`, `Mad3D_Shadow2`, `Mad3D_ShadowMapTexelSize`, `Mad3D_ShadowMapSize`, `Mad3D_DamagedSpot`, `Mad3D_DamageStreakPos`, `Mad3D_DamageStreakDir`, `Mad3D_ClipPlanePosition`, `Mad3D_ClipPlaneNormal` |

Reluva's `EffectInputs` carries those Low's techniques read, by their
names.

### Lights and passes

In `Legacy.exe` 1.0: `0x567b30`, `0x567d40`, `0x567bc0`, `0x567490`.

`0x567b30` (light count, lights) copies up to 8 lights into the effect's
object (records of 0x28 bytes from +0x298: the position, the colour,
then a byte at +0x24, a flag on the first light that picks the shadow
pass, casting shadows *(inferred)*), picks the technique and sets it.
Each light's position goes with its fade length in w, its colour with
its reach in w: the game's light is whole as far as it reaches, then
fades to nothing over the fade length (what the effects compute of them).

- **How many passes** (`0x567d40`): a technique without annotated passes,
  its own count; else its plain passes, then one a light (none without
  lights).
- **Which pass** (`0x567bc0`), for the draw's pass *n*: below the plain
  passes' count, that pass; at it, the shadow pass where there are
  lights, the first light's flag is set and the technique has one, else
  the base pass; past it, the per-light pass, lit by light *n* less the
  plain passes'.
- **Which lights** (`0x567490`): the base and shadow passes are given the
  first light (`Mad3D_LightPositionBase` and its colour; zeros without
  one), a per-light pass its own (`…PerPass`); a technique without
  annotated passes the arrays of 8, the unused ones (0, 0, 0, 1).

No place sets Direct3D's global ambient (render state 0x8b), so the fixed
function's is Direct3D's default, none *(inferred)*.

### Low's techniques

Low picks 36 techniques; 34 draw. Reluva draws their passes with 12
programs (`shaders/`, one fragment shader each; four vertex shaders):

| Effect | Low's technique (quality) | Passes | States the passes set | Textures read | Program |
|---|---|---|---|---|---|
| `BinkConversion` | `BinkConversionFallback` (0) | none | | | |
| `blackZFill` | `RenderZFill` (1) | 1 | no blending | none | `modulate`, black |
| `Cloaking`, `Corona`, `DiffuseDetail`, `DiffuseSpecularDetail`, `flatDiffuse`, `TranswarpPortal` | `FixedDiffuse` (1) | 1, no shaders | blending on (the game's factors), depth `LessEqual` | the diffuse, by the fixed function | `fixed` |
| `Damaged` | `RenderDiffuse` (2) | 1 | `SrcAlpha, InvSrcAlpha`, no depth writes | the volume | `damage` |
| `Decal` | `BaseOnly` (1) | 1 | `SrcAlpha, InvSrcAlpha` | diffuse, normal, specular, detail | `decal` |
| `Diffuse` | `RenderDiffuse_noshadow` (2) | 1 | | diffuse | `lit` |
| `DiffuseBump`, `DiffuseBumpDetail`, `DiffuseBumpSpecular` | `DiffuseBump` (2) | shadow, base, per-light | per-light: blending on, destination `One` | diffuse, normal | `bump_diffuse` |
| `DiffuseBumpSpecularDetail`, `planet_lava` | `DiffuseBump` (2) | base, per-light | the same | diffuse, normal | `bump_diffuse` |
| `DiffuseSpecular` | `VertexSpecular` (2) | base, per-light | base: no blending; per-light: `One, One` | diffuse, specular | `lit` |
| `Glow` | `RenderGlow` (1) | 1 | | diffuse | `modulate` |
| `Nebula` | `Render` (2) | 1 | `One, InvSrcAlpha`, alpha test `Greater` 0, no depth writes, culling `CW` | diffuse, volume | `nebula` |
| `NebulaPrelight` | `Render` (2) | 1 | `One, InvSrcAlpha`, alpha test `Always`, no depth test, culling `CW` | diffuse | `modulate` |
| `PlanetCapture` | `PlanetCapture_Low` (2) | 1 | | diffuse | `lit` |
| `ScreenGeometry` | `RenderDiffuseTex` (1) | 1 | | diffuse | `modulate` |
| `ScreenZoomMotionBlur` | `screenMotionBlur_not_supported` (0) | none | | | |
| `SelfIllumination` | `RenderLow` (2) | 1 | `SrcAlpha, InvSrcAlpha` | diffuse | `modulate` |
| `ShieldBeam`, `ShieldBullet` | `shieldBeam`, `shieldBullet` (2) | 1 | `SrcAlpha, InvSrcAlpha`, no depth writes, culling `CW` | a cube | `shield` |
| `Starfield` | `RenderStarfield` (1) | 1 | `One, One`, no depth test, no culling | diffuse | `modulate` |
| `StencilTestScreenGeometry` | `RenderDiffuseTex` (0) | 1 | stencil `Equal` 1, mask 1 | diffuse | `modulate` |
| `StencilWriteScreenGeometry` | `RenderDiffuseTex` (0) | 1 | `Zero, One`, alpha test `GreaterEqual` 20, stencil `LessEqual` 1, mask 0, `Replace` | diffuse | `modulate` |
| `Warp` | `RenderDiffuseTex` (2) | 1 | `SrcAlpha, InvSrcAlpha` | the screen's copy | `warp` |
| `ZWrite` | `RenderZFill` (1) | 1 | `One, Zero`, culling `CCW` | none | `depth` |
| `ColorBrightPass` | `PostProcess` (0; 1.2: 1) | 1 | `One, Zero`, no depth test, no culling | the source | `bright` |
| `ColorBloomH`, `ColorBloomV`, `ColorGlowH`, `ColorGlowV` | `PostProcess` (0; 1.2: 1) | 1 | the same | the source | `blur` |

What they compute, as the programs do it:

- **`fixed`:** Direct3D 9's fixed-function lighting, by its published
  equations: up to four point lights, each with a range (the game's
  reach plus fade) and attenuation chosen to match the game's light
  where it ends, a material whose emissive is its ambient, the camera's
  place for the highlights, the normals made unit length, the highlight
  only with `UseSpecular`; then the texture times the lit colour
  (`Modulate`), the highlight added.
- **`lit`:** lit per vertex by the game's lights, each by how much the
  normal faces it and a highlight by the half vector's, none where the
  surface faces away. `Diffuse`'s: one light, the lit colour times the
  material's diffuse, the texture times that and the ambient, the
  texture's alpha only with `UseTextureAlpha`; `VertexSpecular`'s: the
  pass's light alone, its highlight times the specular map, clamped;
  `PlanetCapture_Low`'s: two lights, the ambient before the clamp.
- **`bump_diffuse`:** the way to the pass's light into the surface's
  tangent space per vertex; per pixel, how much the normal map's normal
  faces it, the material's diffuse by the light's colour, the base
  pass's ambient added and clamped, times the diffuse texture.
- **`modulate`:** the texture times a colour: black (`blackZFill`), the
  material's ambient (`Glow`), the material's diffuse alpha
  (`SelfIllumination`), the vertex colour (the screen's) or twice it
  (`Starfield`); and the alpha test a pass asks for.
- **`depth`:** the depth before the divide over 10,000, for a float target.
- **`nebula`:** nothing where the texture is black; else coloured by the
  cloud volume where the model lies in it.
- **`damage`:** black, as opaque as the damage volume where the
  coordinates are inside it, cut by the clip plane.
- **`decal`:** the lit diffuse darkened as the opacity falls, the two
  fires pulsing with time at each vertex's own phase, the sparks added.
- **`shield`:** brightest at the impact point and fading over the
  coverage, a beam's flickering by a noise cube, a bullet's a ring that
  spreads over the hit's time.
- **`warp`:** the screen's copy brightened with time.
- **`bright`:** the scene scaled so that the threshold becomes 0.18, the
  bright parts raised against a white of 0.8, what's above 5 squeezed
  into 0 to 1.
- **`blur`:** 13 taps a texel apart with a Gaussian's weights (the
  bloom's, each tap clamped to the texture), or 9 (the glow's: 0.01,
  0.03, 0.07, 0.15, 0.3 and back), times `GlowFactor`. The offsets are
  given in pixels and divided by the pass's size (`0x568670`, by the
  `ConvertPixelsToTexels` annotation, `SetVectorArray`).

### Render targets

In `Legacy.exe` 1.0: `0x565470`.

The back buffer and its depth are kept (+0x14c, +0x150). Only with the
new glows (`g_EnableGlows`) or the bloom (`g_bEnableBloom`) on, it makes
`3DSceneTexture` (the back buffer's size, +0x160), `3DSceneTextureSquare`
(512 x 512, +0x164), `GlowPassTexture` (the back buffer's, +0x178), with
the new glows `PostProcessDepthStencil` (+0x170), and
`BloomPassTexture` (+0x17c); then each texture's surface (the square's
at 0x5656bd, whatever the flags).

### The post-process chain

In `Legacy.exe` 1.0: setup `0x564110`, the frame's `0x564380` to
`0x564939`.

The five effects are loaded at `0x564110`: `ColorGlowH` and
`ColorGlowV` (sources the glow and the bloom targets, kernels by the
screen over `g_iGlowFractionOfMain`), `ColorBloomV` and `ColorBloomH`
(the same, over `g_iBloomFractionOfMain`) and `ColorBrightPass`
(`BloomThreshold`); the glows' `GlowFactor` is `g_fGlowScale`. A pass
(`0x563a70`) draws a quad over the viewport, clip-space −1 to 1 at depth
0.001, its texture coordinates 0 to a share given, every pass of the
effect; `0x563c00` sets a target, its depth and the viewport, and clears
where asked; `0x565940` returns to the back buffer.

After the scene, in order:

1. The back buffer is copied into `3DSceneTextureSquare` (`0x5659a0`,
   `StretchRect`, linear), the texture `Mad3D_BackBufferTexture` names
   (`0x5640c1`).
2. The old glows, a list of the scene's items (at +0x130 of the scene),
   each drawn into the glow target, blurred and added, `One, One`.
3. The new glows, when their flag is on and their list (+0x140) isn't
   empty: the glow target cleared and the list drawn into it, with
   `PostProcessDepthStencil` (black-filled objects in front hiding the
   glows behind); `0x563f00` blurs it once, `ColorGlowH` from the glow
   target into the bloom target, `ColorGlowV` back, each over a share
   `g_fGlowUV` (1); `0x564020` clears the bloom target to transparent
   black and draws another list (+0x120) into it with the screen's copy;
   then over the back buffer the bloom target by `SrcAlpha,
   InvSrcAlpha` and the glow target by `One, One` (destination `Zero`
   for each with `g_debugGlow`), without depth.
4. The bloom, with its flag: the bright pass from `3DSceneTexture` into
   the glow target over the screen over `g_iBloomFractionOfMain` (a
   quarter of it at 2); `0x563f80`, `g_BloomPassCount` times,
   `ColorBloomV` into the bloom target and `ColorBloomH` back, over the
   same viewport and a share `g_fBloomUV` (0.5), their `GlowFactor`
   `g_fBloomScale`; then the glow target added over the back buffer, `One,
   One`, depth off and its function `Always`, a share `g_fBloomUV`.

`3DSceneTexture` is filled from the back buffer only by `0x5658a0`, when
a flag (0x79e7a4) is set by a command that saves the scene to a file
(`0x562cfa`; saved at `0x564922`). So the bright pass reads a texture
not refreshed each frame, which is odd: read from the code, and the
first thing a frame of the original would settle.

The settings, registered from 0x69ffc0 to 0x6a02bb:

| Setting | Address | Default |
|---|---|---|
| `g_fBloomThreshold` | 0x7445e0 | 0.08 |
| `g_fGlowScale` | 0x7445e4 | 2.0 (the shipped `config.cfg` sets 1.1) |
| `g_fBloomScale` | 0x7445e8 | 1.1 |
| `g_BloomPassCount` | 0x7445ec | 3 |
| `g_EnableGlows` | 0x7445f0 | 1 |
| `g_bEnableBloom` | 0x7445f4 | 1 |
| `g_iBloomFractionOfMain` | 0x744670 | 2 |
| `g_fBloomUV` | 0x744674 | 0.5 |
| `g_iGlowFractionOfMain` | 0x744678 | 1 |
| `g_fGlowUV` | 0x74467c | 1.0 |
| `g_debugGlow` | 0x79e7a8 | 0 |

## In Reluva

- **The table** (`effects()`, `findEffect()`): the 36 effects, each with
  its techniques' count, Low's technique, its quality and vertex format,
  its passes (role, profiles, the states the file sets, the textures
  read) and the program of each. 1.2's post-process effects have a
  second technique, empty, of quality 0, theirs becoming 1: the table
  has both counts.
- **The passes:** `effectPassCount()` and `choosePass()` as `0x567d40`
  and `0x567bc0`; `passState()` the pass's states over the game's
  (`GameStates`: blending off, depth tested and written, back faces
  culled where the pass sets nothing *(inferred)*); `effectCall()` a draw
  call for a pass, its program, uniforms and textures, and the built-in
  drawing's nearest where the renderer has no programs.
- **The programs:** 12 (`createEffectPrograms()`): `fixed`, `lit`,
  `bump_diffuse`, `modulate`, `depth`, `nebula`, `damage`, `decal`,
  `shield`, `warp`, `bright`, `blur`, sharing one block of vertex
  uniforms (`shaders/effect.glsl`). The slice 3 bump program stays as it
  was.
- **The chain** (`PostChain`): the targets and steps 1, 3 and 4 above,
  for a scene drawn into the frame: `copyScene()`, `beginGlows()` and
  `endGlows()` around the glows' draws, `bloom()`.
- **The viewer's Models page** draws every model on the GPU through its
  effects where there's one ([viewer.md](viewer.md#in-reluva)).
- **The check of the table:** `reluva-tool stlegacy effects <game
  folder>` reads every effect with Reluva's reader of effect text
  (`_WIN32` defined, as the effects' PC branches take it *(inferred)*),
  picks Low's technique as `0x567050` does, and holds it against the
  table: the technique, its quality and vertex format, each pass's name,
  role, profiles and states, and the samplers its pixel shader reads (its
  functions followed, the branches its compile-time arguments rule out
  left out). All 36 of each release match: 34 with passes, 43 passes,
  611 states, 60 textures.

### Not as the game draws them

[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#effects) lists them: the
bloom's targets are full-size with the game's viewport and shares, as
the game's; the screen passes are drawn half a pixel up and left, as
Direct3D 9 samples them *(inferred)*; the old glows' list and the list
drawn into the bloom target aren't drawn; the bright pass reads a copy
of the scene made each frame.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's effect manager
  (0x566970 to 0x568670), its device's targets (0x565470) and the
  post-process chain (0x563a70 to 0x564939, 0x5658a0, 0x5659a0); the
  settings' registrations (0x69ffc0 to 0x6a02bb); and the effect files
  of 1.0, 1.1 and 1.2, read as data for what their techniques compute.
  D3DX's and Direct3D 9's methods by their published order; the fixed
  function's lighting from Microsoft's published Direct3D 9
  documentation.
- **How it was checked:** `stlegacy effects` on the three releases (the
  game-files test's `effects` step); `stlegacy.unit.effects`, each
  program drawn on Mesa's software Vulkan over a scene made up for it,
  its pixels against what the effect computes worked out in the test,
  and the chain over a scene, its passes run in the test too; every
  model of the three releases drawn on the GPU (the `gpu` step), and
  models looked at.

## Open questions

- **What the program sets the glow pass's colour to** (`Glow`'s
  material ambient): the viewer draws the glow texture whole.
- **Whether `3DSceneTexture` is refreshed** some other way than the save
  command's: the bright pass reads it.
- **The old glows' list** and the list `0x564020` draws: which of the
  scene's items they hold.
- **The lights' fade and reach** as the game sets them for a scene's
  lights: the viewer chooses its own.

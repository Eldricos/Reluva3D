# Star Trek: Legacy: the effects, surveyed for the renderer

> **Working note**, kept as it was written; not a reference page. See
> [README.md](README.md).

What each of the 36 effects asks of a renderer, for phase 7
([PLAN.md](../PLAN.md#phases)) and the shared design it led to
([renderer3d-plan.md](../../../renderer3d-plan.md)). Counts and facts
only: no effect text is kept here or anywhere in the repository.

Read from the `.fx` and `.fxh` files of `Shaders\` and
`Shaders\PostProcess\` of 1.0, 1.1 and 1.2 by a script written for this
survey, run with `python3 -I` on the files as data: it preprocesses them as
the PC program has D3DX compile them (`_WIN32` defined, `_XBOX` not, the
includes found ignoring case; [graphics.md](graphics.md#effects)), then
reads each technique's annotations and passes, each pass's states and
shader profiles, the samplers its shaders read (followed through the
functions they call, with the `if` blocks a compile-time `true` or
`false` argument rules out left out), the textures and semantics behind
them, and the vertex shaders' inputs. The counts it gives agree with
[graphics.md](graphics.md#effects) and with Reluva's effect reader
(99 techniques, 113 passes; 104 techniques in 1.2). Confidence:
*confirmed* in the sense of [README.md](README.md) for what the files
say; what the program sets into them is *from the code* where an address
is given, else *inferred*. What the shaders compute was read to write the
effects again; it isn't described here.

## Headline numbers (1.0)

- **36 effects, 99 techniques, 113 passes.** 32 passes have no shaders
  (the fixed-function `FixedDiffuse` and `OneLightFixedDiffuse` of 16
  effects); 81 have shaders: `vs_1_1` 79, `vs_2_0` 2; `ps_1_1` 39,
  `ps_2_0` 40, `ps_2_b` 2. Ten techniques have no passes and draw nothing.
- **Textures a pass:** none 34 (the 32 fixed-function passes, which take
  the diffuse texture by a sampler stage, and the two depth fills), 1 in
  31, 2 in 26, 3 in 10, 4 in 12. None reads more than four, and no vertex
  shader reads a texture. 156 reads are of 2D textures, 3 of volumes
  (`Damaged`, `Nebula`, `NebulaPrelight`), 2 of cubes (`ShieldBeam`,
  `ShieldBullet`).
- **Tangent frames:** 32 passes, in 9 effects, take a `TANGENT` and a
  `BINORMAL` (`Mad3D_VertexFormat` `kPosNormTex1ST`): the bump effects,
  `Cloaking`, `TranswarpPortal`, `planet_lava`, `ShieldBullet`.
- **Pretransformed vertices** (`kPosRHW*`, positions already on the
  screen): 15 passes in 11 effects, the interface, `Warp`,
  `ScreenZoomMotionBlur`, `BinkConversion` and the five post-process
  effects.
- **A copy of the screen** (`Mad3D_BackBufferTexture`): 5 passes, in
  `Cloaking`, `TranswarpPortal`, `ScreenZoomMotionBlur` and `Warp`;
  `Warp` needs it at Low.
- **The shadow map** (`Mad3D_Shadow1`): 4 passes, of `Diffuse`'s,
  `DiffuseBump`'s and `DiffuseBumpSpecular`'s quality 3 techniques and
  `Cloaking`'s, none of them picked at Low. Its texel size is annotated
  1/512, so the map is 512 a side *(inferred)*.
- **Full-screen passes into render targets:** the five post-process
  effects, a threshold then blurs across and down, each 13 samples of
  one source in the diffuse texture's place, drawn with no depth test and
  blending `One, Zero`. 1.0 has them at quality 0, so at every Graphics
  Detail; 1.2 moves them to quality 1, with an empty quality-0 technique
  that only a card without `ps_2_0` picks.
- **Stencil:** 4 passes, the two `Stencil*ScreenGeometry` effects: write
  with `Replace` (reference 1) or `Incr` (reference 0, where equal), test
  `Equal` or `LessEqual` against 1, the stencil kept.
- **Blending** (the passes that set it): `SrcAlpha, InvSrcAlpha` 14,
  `One, Zero` 6, `One, InvSrcAlpha` 5, `Zero, One` 3 (depth or stencil
  only), `One, One` 3, `SrcAlpha, One` 1; and the per-light passes'
  `DestBlend = One` over the default source, 14. Depth is `LessEqual` (51
  passes) or `Always` (2); culling `None` 6, `CW` 6, `CCW` 1; alpha tests
  `Greater` 2, `GreaterEqual` 1, `Always` 2. Every factor and comparison
  is one `gfx::Blend` and `gfx::Compare` have.
- **1.1** has the same effects as 1.0 (the same survey, line for line).
  **1.2** replaces only the five post-process effects, whose shaders and
  states are unchanged: only their techniques' list differs (the move to
  quality 1 and the empty technique). Every level picks the same
  technique in all three releases.

## The program's render targets

0x565470 (`Mad3D_Device_win32.cpp`) makes them when the device is made,
each with `CreateTexture` (the device's slot 0x5c, by `IDirect3DDevice9`'s
published method order) as a render target (usage 1) of one level in the
default pool, in the back buffer's format, its size read from the
framework's device settings (a `D3DPRESENT_PARAMETERS` at +0x10):

| Name given | Size | When |
|---|---|---|
| `3DSceneTexture` | the back buffer's | always |
| `3DSceneTextureSquare` | 512 x 512 | always |
| `GlowPassTexture` | the back buffer's | always |
| `PostProcessDepthStencil` | the back buffer's, `CreateDepthStencilSurface` (slot 0x74) in its depth format | the "new glows" flag (0x7445f0, toggled at 0x562c70) |
| `BloomPassTexture` | the back buffer's | bloom on (0x7445f4, toggled at 0x562ca0) |

`g_iBloomFractionOfMain` is registered with 2 (0x6a0220), so the bloom
chain may run at a fraction of the screen *(inferred, not traced)*.

Slice 4 traced the targets again and corrects this table: the first
three and `BloomPassTexture` are all made when the glows or the bloom
are on, none of them otherwise; and of the blurs above, the glow's take
9 samples, the bloom's 13. The bloom does run at that fraction, as its
viewport. [systems/effects.md](../systems/effects.md#render-targets) has
the targets and the chain through them.

## Textures the effects are given

The effects take textures by semantic, set by the program. The formats of
those it loads for models, by the face groups' five slots (every model's
groups listed by `reluva-tool stlegacy models`, each name's DDS header
read; unique names per slot):

| Slot | Names | Formats |
|---|---|---|
| diffuse | 374 | DXT5 332, DXT1 33, DXT3 7, X8R8G8B8 1, not a `.dds` 1 |
| normal | 300 | DXT1 210, X8R8G8B8 42, DXT5 40, A8R8G8B8 6, not a `.dds` 2 |
| specular | 305 | DXT1 296, DXT5 6, X8R8G8B8 2, not a `.dds` 1 |
| glow | 202 | DXT1 172, DXT5 9, X8R8G8B8 9, not a `.dds` 12 |

Volumes and cubes are the 35 of `Procedural\` ([graphics.md](graphics.md#textures)):
the volumes DXT5 (24) and A8R8G8B8 (5), the cubes DXT5 (3) and A8R8G8B8
(1). The specular lookup, detail, Gaussian filter and Bink planes are
named by the program or the effects' defaults, not traced. Which effect a
face group draws with (its slots, its `default`, `alpha` or `additive`)
isn't traced either.

## What each Graphics Detail picks

By the chooser (0x567050, the cap at 0x567104: Low 2, Medium and High 3,
Very High 5), every technique taken to validate, as on a card with
`ps_2_b` ([graphics.md](graphics.md#what-each-graphics-detail-picks)).
"Textures" are those the passes' shaders read, the most in one pass in
brackets; "Needs" are what a renderer needs beyond textures and blending.

| Effect | Techniques (passes; with no shaders) | Shaders | Textures (most a pass) | Needs | Low | Medium, High | Very High |
|---|---|---|---|---|---|---|---|
| `BinkConversion` | 2 (1; 0) | vs_1_1, ps_2_0 | Bink Y, Bink Cr, Bink Cb (3) | screen vertices | `BinkConversionFallback` (q0) | `BinkConversion` (q3) | as Medium |
| `blackZFill` | 2 (1; 0) | vs_1_1, ps_1_1 | none (0) | | `RenderZFill` (q1) | as Low | as Medium |
| `Cloaking` | 4 (7; 2) | vs_1_1, ps_2_0, ps_2_b | diffuse, normal, specular, shadow map, screen copy (4) | tangents | `FixedDiffuse` (q1) | `cloaking` (q3) | as Medium |
| `Corona` | 3 (3; 2) | vs_1_1, ps_1_1 | diffuse (1) | | `FixedDiffuse` (q1) | `RenderDiffuse` (q3) | as Medium |
| `Damaged` | 2 (1; 0) | vs_1_1, ps_2_0 | volume (1) | | `RenderDiffuse` (q2) | as Low | as Medium |
| `Decal` | 6 (8; 0) | vs_1_1, ps_1_1, ps_2_0 | diffuse, normal, specular, detail (4) | | `BaseOnly` (q1) | as Low | as Medium |
| `Diffuse` | 4 (4; 2) | vs_1_1, vs_2_0, ps_1_1, ps_2_0 | diffuse, shadow map (2) | | `RenderDiffuse_noshadow` (q2) | `RenderDiffuse` (q3) | as Medium |
| `DiffuseBump` | 4 (8; 2) | vs_1_1, ps_1_1, ps_2_0 | diffuse, normal, shadow map (3) | tangents | `DiffuseBump` (q2) | `DiffuseBump` (q3) | as Medium |
| `DiffuseBumpDetail` | 4 (7; 2) | vs_1_1, ps_1_1, ps_2_0 | diffuse, normal, detail, specular lookup (4) | tangents | `DiffuseBump` (q2) | `RenderDiffuseNormalDetail` (q3) | as Medium |
| `DiffuseBumpSpecular` | 4 (8; 2) | vs_1_1, ps_1_1, ps_2_0, ps_2_b | diffuse, normal, specular, shadow map (4) | tangents | `DiffuseBump` (q2) | `BumpSpecularFull` (q3) | as Medium |
| `DiffuseBumpSpecularDetail` | 4 (6; 2) | vs_1_1, ps_1_1, ps_2_0 | diffuse, normal, specular, detail (4) | tangents | `DiffuseBump` (q2) | `DiffuseBumpSpecularDetail` (q3) | as Medium |
| `DiffuseDetail` | 3 (4; 2) | vs_1_1, ps_1_1 | diffuse, detail (2) | | `FixedDiffuse` (q1) | `RenderDiffuseDetail` (q3) | as Medium |
| `DiffuseSpecular` | 4 (6; 2) | vs_1_1, ps_1_1, ps_2_0 | diffuse, specular (2) | | `VertexSpecular` (q2) | `SpecularFull` (q3) | as Medium |
| `DiffuseSpecularDetail` | 3 (4; 2) | vs_1_1, ps_2_0 | diffuse, specular, detail (3) | | `FixedDiffuse` (q1) | `DiffuseBumpSpecularDetail` (q3) | as Medium |
| `flatDiffuse` | 3 (3; 2) | vs_1_1, ps_1_1 | diffuse (1) | | `FixedDiffuse` (q1) | `RenderFlatDiffuse` (q3) | as Medium |
| `Glow` | 2 (1; 0) | vs_1_1, ps_1_1 | diffuse (1) | | `RenderGlow` (q1) | as Low | as Medium |
| `Nebula` | 3 (2; 0) | vs_1_1, ps_1_1, ps_2_0 | diffuse, volume (2) | | `Render` (q2) | as Low | as Medium |
| `NebulaPrelight` | 3 (2; 0) | vs_1_1, ps_1_1 | diffuse, volume (2) | | `Render` (q2) | `Render` (q3) | as Medium |
| `planet_lava` | 4 (6; 2) | vs_1_1, ps_1_1, ps_2_0 | diffuse, normal, specular, detail (4) | tangents | `DiffuseBump` (q2) | `DiffuseBumpSpecularDetail` (q3) | as Medium |
| `PlanetCapture` | 4 (4; 2) | vs_1_1, vs_2_0, ps_1_1 | diffuse (1) | | `PlanetCapture_Low` (q2) | as Low | `PlanetCapture` (q4) |
| `ScreenGeometry` | 3 (2; 0) | vs_1_1, ps_1_1 | diffuse (1) | screen vertices | `RenderDiffuseTex` (q1) | as Low | as Medium |
| `ScreenZoomMotionBlur` | 2 (1; 0) | vs_1_1, ps_2_0 | screen copy (1) | screen vertices | `screenMotionBlur_not_supported` (q0) | `screenMotionBlur` (q3) | as Medium |
| `SelfIllumination` | 3 (2; 0) | vs_1_1, ps_1_1, ps_2_0 | diffuse (1) | | `RenderLow` (q2) | `RenderDiffuse` (q3) | as Medium |
| `ShieldBeam` | 3 (3; 2) | vs_1_1, ps_2_0 | cube (1) | | `shieldBeam` (q2) | as Low | as Medium |
| `ShieldBullet` | 3 (3; 2) | vs_1_1, ps_2_0 | cube (1) | tangents | `shieldBullet` (q2) | as Low | as Medium |
| `Starfield` | 1 (1; 0) | vs_1_1, ps_1_1 | diffuse (1) | | `RenderStarfield` (q1) | as Low | as Medium |
| `StencilTestScreenGeometry` | 2 (2; 0) | vs_1_1, ps_1_1 | diffuse (1) | screen vertices, stencil | `RenderDiffuseTex` (q0) | as Low | as Medium |
| `StencilWriteScreenGeometry` | 2 (2; 0) | vs_1_1, ps_1_1 | diffuse (1) | screen vertices, stencil | `RenderDiffuseTex` (q0) | as Low | as Medium |
| `TranswarpPortal` | 3 (3; 2) | vs_1_1, ps_2_0 | normal, screen copy (2) | tangents | `FixedDiffuse` (q1) | `transwarpPortal` (q3) | as Medium |
| `Warp` | 2 (2; 0) | vs_1_1, ps_2_0 | screen copy (1) | screen vertices | `RenderDiffuseTex` (q2) | as Low | as Medium |
| `ZWrite` | 2 (1; 0) | vs_1_1, ps_1_1 | none (0) | | `RenderZFill` (q1) | as Low | as Medium |
| `ColorBloomH` | 1 (1; 0) | vs_1_1, ps_2_0 | a render target (1) | screen vertices | `PostProcess` (q0) | as Low | as Medium |
| `ColorBloomV` | 1 (1; 0) | vs_1_1, ps_2_0 | a render target (1) | screen vertices | `PostProcess` (q0) | as Low | as Medium |
| `ColorBrightPass` | 1 (1; 0) | vs_1_1, ps_2_0 | a render target (1) | screen vertices | `PostProcess` (q0) | as Low | as Medium |
| `ColorGlowH` | 1 (1; 0) | vs_1_1, ps_2_0 | a render target (1) | screen vertices | `PostProcess` (q0) | as Low | as Medium |
| `ColorGlowV` | 1 (1; 0) | vs_1_1, ps_2_0 | a render target (1) | screen vertices | `PostProcess` (q0) | as Low | as Medium |

Two techniques of `DiffuseBump` share the name, at qualities 2 and 3;
the qualities tell them apart. The `FixedDiffuse` technique, which 6
effects draw with at Low, lights by Direct3D's fixed function: up to four
point lights with range and attenuation, a material, the diffuse texture
by `Modulate`, and specular when asked.

## What Low needs

Low picks 36 techniques, two of them empty. The 34 that draw are 6 with
no shaders (`FixedDiffuse`), 17 with shaders no higher than `ps_1_1` and
11 with `ps_2_0` (`Damaged`, `Decal`, `Nebula`, the two shields, `Warp`
and the five post-process effects), so shader programs of an engine's own
are needed at Low already. All together they need: textures in 2D,
volume and cube, up to four a pass (`Decal`'s `BaseOnly`); tangent frames
(6 effects); the fixed-function lighting (6); pretransformed vertices
(9); the stencil (2); the copy of the screen (`Warp`); and render targets
with full-screen passes (the five post-process effects; in 1.2 the same,
at quality 1).

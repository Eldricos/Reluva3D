# Star Trek: Legacy: effects and the post-process chain

> **Status:** partial · **Code:** `src/engines/stlegacy/render/effects.h`, `render/post.h`, `render/lights.h`, `shaders/`, `render/model_gpu.h`, `src/engines/stlegacy/tools/effects.cpp` · **Checked against:** `Legacy.exe` 1.0; the English releases 1.0, 1.1 and 1.2, every effect file · **Confidence:** from the code unless marked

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
each, every technique some Graphics Detail picks, its passes' states as
the files set them, the textures its shaders read, and the program
drawing each pass. This page is how the program chooses and feeds them,
the shadow maps it makes for them, and what Reluva does in their place.
[research/effects.md](../research/effects.md) surveyed every technique
of every level.

## How it works

### Choosing a technique

In `Legacy.exe` 1.0: `0x567050`, called by `0x567b30`.

A technique's annotations say what it is: `Quality` (0 to 5),
`Mad3D_VertexFormat` (the vertex layout it takes, by name: `kPosNormTex1`,
`kPosNormTex1ST` with a tangent frame, `kPosRHWColorTex1` for vertices
given on the screen, `kPosColorTex1`, `kPosUVW`), and the lights it
takes (always 0 to 8 in the shipped files). When an effect is loaded,
the program lists its techniques that the card validates (`0x568b80` to
`0x568f62`: `ValidateTechnique`, the effect's slot 0xf0, at `0x568b97`).
`0x567050` caps the quality by Graphics Detail (`[[0x79fe08]+0xf0]+0x24`,
by the jump table at `0x567104`) and picks, of the listed techniques at
most the cap, the one of the highest quality, the first on a tie; with
none, the list's first. An empty list is read past (index 0 of
nothing): what that does isn't known.

| Graphics Detail | Low | Medium | High | Very High |
|---|---|---|---|---|
| The most quality | 2 | 3 | 3 | 5 |

So Medium and High pick the same everywhere; Very High differs only in
`PlanetCapture` (its quality 4 technique). On a card with `ps_2_0` but not
`ps_2_b`, the techniques with `ps_2_b` passes fail validation: `Cloaking`
then picks `FixedDiffuse` and `DiffuseBumpSpecular` picks `DiffuseBump`
at every level, both in the table. Below `ps_2_0` the effects with
pixel shaders fail too: 1.0's and 1.1's post-process effects have no
technique left, and 1.2's pick their second, empty, technique (quality
0, its first raised to 1 in 1.2), which draws nothing. Which cards fail
what is D3DX's, by the profiles' published limits; that the game runs on
the cards below `ps_2_0` at all isn't checked.

`0x5685e0` (index) sets the technique (`SetTechnique`) and begins it
with `Begin(&passes, D3DXFX_DONOTSAVESTATE)` (the flag, 1, pushed at
`0x568637`): the states a pass sets aren't put back after it, so they
hold into the draw's later passes, and into later draws, until something
sets them again.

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
| 21 to 33 | `Mad3D_BloomThreshold`, `Mad3D_GlowFactor`, `Mad3D_ElapsedTime`, `Mad3D_CloakTime`, `Mad3D_EnableCloakDistortion`, `Mad3D_CloakColor`, `Mad3D_DistortionWaveAmplitude`, `Mad3D_ShieldImpactPoint`, `Mad3D_ShieldColor`, `Mad3D_ShieldCoverage`, `Mad3D_ShieldElapsedTime`, `Mad3D_DecalTiling`, `Mad3D_MaterialEmissiveColor` |
| 34 to 45 | `Mad3D_DiffuseTexture`, `Mad3D_DiffuseTextureUVOffset`, `Mad3D_NormalTexture`, `Mad3D_SpecularTexture`, `Mad3D_SpecularLookupTexture`, `Mad3D_DetailTexture`, `Mad3D_DetailColorOffset`, `Mad3D_DetailColorScalar`, `Mad3D_DetailTexCoordScalar`, `Mad3D_UseTextureAlpha`, `Mad3D_BackBufferTexture`, `Mad3D_GaussianFilter` |
| 46 to 52 | Bink's: `Mad3D_BinkLuminance`, `Mad3D_BinkChrominanceR`, `Mad3D_BinkChrominanceB`, `Mad3D_BinkToR`, `Mad3D_BinkToG`, `Mad3D_BinkToB`, `Mad3D_BinkConstants` |
| 53 to 59 | `Mad3D_VolumeScale`, `Mad3D_VolumeTexture`, `Mad3D_Opacity`, `Mad3D_Shadow1`, `Mad3D_Shadow2`, `Mad3D_ShadowMapTexelSize`, `Mad3D_ShadowMapSize` |
| 60 to 64 | `Mad3D_DamagedSpot`, `Mad3D_DamageStreakPos`, `Mad3D_DamageStreakDir`, `Mad3D_ClipPlanePosition`, `Mad3D_ClipPlaneNormal` |
| 65 to 77 | `Mad3D_MipFilter`, `Mad3D_MinFilter`, `Mad3D_MagFilter`, then the U and V addressing of the diffuse, normal, specular, detail and back-buffer textures (`Mad3D_DiffuseU` to `Mad3D_BackBufferV`) |

The order is the stores' in `0x566970`, read again for this slice: the
table here before had the same names in a wrong order from index 21 on.
The texture setter `0x569ec0` is called with 38
(`Mad3D_SpecularLookupTexture`) at `0x56a2e5`, for each draw's material:
the texture is from a table (0x79ed94) by the material's +0x44, filled by
name through `0x591a70`. Which texture that is isn't traced; the one
technique that reads it is `DiffuseBumpDetail`'s at Medium and up. (A
search of the setter's calls by their pushed indices missed it: its
index is put in a register first.)

Reluva's `EffectInputs` carries those the techniques read, by their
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
function's is Direct3D's default, none *(inferred)*. Which of the scene's
lights a draw is given, their reach and fade, and the scene's ambient in
the material's, are in [scene.md](scene.md#a-draws-lights).

### The states from draw to draw

In `Legacy.exe` 1.0: `0x567d40`, `0x566eb0`, `0x566ca0`, `0x566de0`,
`0x5685e0`.

Before each draw's technique begins (`0x567d40` calls `0x567490`, then
`0x566eb0`, then `0x5685e0`), the effect manager sets eleven render
states from a table of its own (the states at +0x3d8, their values at
+0x404) by `SetRenderState` (slot 0xe4). `Begin` is then called with
`D3DXFX_DONOTSAVESTATE` (0x568637), so the states a pass sets stay set:
into the draw's later passes, and, for any state not among the eleven,
into the draws after it until a pass sets it again.

| State | The table's own (`0x566de0`) |
|---|---|
| `ALPHABLENDENABLE` (27) | 1 |
| `SRCBLEND` (19) | `ONE` |
| `DESTBLEND` (20) | `ZERO` |
| `ZWRITEENABLE` (14) | 1 |
| `ZFUNC` (23) | `ALWAYS` |
| `ZENABLE` (7) | 1 |
| `CULLMODE` (22) | `NONE` |
| `ALPHATESTENABLE` (15) | 0 |
| `ALPHAFUNC` (25) | `ALWAYS` |
| `ALPHAREF` (24) | 0 |
| `STENCILENABLE` (52) | 0 |

The game changes the table through `0x566ca0` (state, value; its jump
table at 0x566da0): depth, its writes and function, the two blend
factors and culling each to its own place; a source other than `ONE` or
a destination other than `ZERO` turns blending on; an alpha reference
above 0 turns the alpha test on with `GREATER`; any other state is
passed over. Its callers set them for each draw: `0x5696b0` the depth's,
`0x569710` the blending from the material (+0x1c, +0x20) and its alpha
reference (+0x34), `0x569cc0` the culling of each mesh; the post-process
chain its own. So every state the effects' passes set but the stencil's
function, reference, mask and operation, and the fixed function's
`Lighting`, starts each draw as the game's. Every pass that sets
`Lighting` sets it on, Direct3D's default, so it never differs. Both effects that set the
stencil (`StencilWriteScreenGeometry` and `StencilTestScreenGeometry`)
set all five of its states, so of the shipped effects no draw is drawn
otherwise for what an earlier draw left; a draw that turned the stencil
on alone would test by them.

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

### Medium to Very High's techniques

Medium and High pick 17 other techniques than Low's, Very High those
and `PlanetCapture`'s of quality 4: 18 in all, every one drawing; with
the rest, each level draws 36 effects in 50 passes. Reluva draws them
with six programs more (18 in all):

| Effect | Technique (quality) | Passes | States the passes set | Textures read | Program |
|---|---|---|---|---|---|
| `BinkConversion` | `BinkConversion` (3) | base | | the three planes | `bink` |
| `Cloaking` | `cloaking` (3) | z, distortion, shadow (`ps_2_b`), diffuse (base), per-light | z: no blending, depth `LessEqual` and written, alpha test off; distortion: `SrcAlpha, InvSrcAlpha`, depth `LessEqual`, not written | diffuse, normal, specular; distortion: normal, the screen's copy; shadow: and the shadow map | `bump_lit`, `distort` |
| `Corona` | `RenderDiffuse` (3) | 1 | `One, InvSrcAlpha`, depth `LessEqual`, not written | diffuse | `modulate` |
| `Diffuse` | `RenderDiffuse` (3) | 1 | | diffuse, the shadow map | `lit` |
| `DiffuseBump` | `DiffuseBump` (3) | shadow (`ps_2_0`), base, per-light | as Low's | diffuse, normal; shadow: the shadow map | `bump_diffuse` |
| `DiffuseBumpDetail` | `RenderDiffuseNormalDetail` (3) | base, per-light | per-light: blending on, `One` | diffuse, normal, the specular lookup, detail | `bump_lit` |
| `DiffuseBumpSpecular` | `BumpSpecularFull` (3) | shadow (`ps_2_b`), base, per-light | the same | diffuse, normal, specular; shadow: the shadow map | `bump_lit` |
| `DiffuseBumpSpecularDetail` | `DiffuseBumpSpecularDetail` (3) | base, per-light | the same | diffuse, normal, specular, detail | `bump_lit` |
| `DiffuseDetail` | `RenderDiffuseDetail` (3) | base, per-light | the same | diffuse, detail | `lit` |
| `DiffuseSpecular` | `SpecularFull` (3) | base, per-light | the same | diffuse, specular | `pixel_lit` |
| `DiffuseSpecularDetail` | `DiffuseBumpSpecularDetail` (3) | base, per-light | the same | diffuse, specular, detail | `pixel_lit` |
| `flatDiffuse` | `RenderFlatDiffuse` (3) | 1 | | diffuse | `modulate` |
| `NebulaPrelight` | `Render` (3) | 1 | as Low's | diffuse, the cloud volume | `prelight` |
| `planet_lava` | `DiffuseBumpSpecularDetail` (3) | base, per-light | the same | diffuse, normal, specular; per-light: and detail | `bump_lit` |
| `PlanetCapture` (Very High) | `PlanetCapture` (4) | 1, `vs_2_0` | | diffuse | `lit` |
| `ScreenZoomMotionBlur` | `screenMotionBlur` (3) | 1 | | the screen's copy | `motion_blur` |
| `SelfIllumination` | `RenderDiffuse` (3) | 1, `ps_2_0` | as Low's | diffuse | `modulate` |
| `TranswarpPortal` | `transwarpPortal` (3) | 1 | as cloaking's distortion | normal, the screen's copy | `distort` |

What the new ones compute, as the programs do it (read from the files'
shaders; Reluva's own sums):

- **`lit`, eight lights:** `RenderDiffuse` and `PlanetCapture` loop over
  the eight lights in their `vs_2_0` shaders (the diffuse and the
  highlight each summed, then clamped; the ambient added after the
  clamp); `RenderDiffuse` darkens both by the shadow map's lookup.
  `RenderDiffuseDetail` is lit by the pass's light, the base pass's
  ambient in the vertex shader, times the detail map.
- **The detail map:** the diffuse times the detail map scaled
  (`DetailColorScalar`) and offset (`DetailColorOffset`), all four
  channels, read at the coordinates times `DetailTexCoordScalar` (the
  files' default 2).
- **`bump_lit`:** the bump techniques lit per pixel. The way to the light
  and the half vector (made from the unit ways to the eye and the light)
  go into tangent space per vertex; `BumpSpecularFull` and cloaking's
  hand them on as colours, which `vs_1_1` clamps to 0 to 1, losing their
  negative parts (Reluva clamps them too). The light by how much the
  normal map's normal faces it, the highlight by the half vector's power
  times the specular map and the material's; `RenderDiffuseNormalDetail`
  looks the highlight up in the specular lookup texture at (the facing,
  the half vector's) and squares its alpha; `planet_lava`'s base pass
  adds the lava, pulsing at each vertex by the sum of its coordinates,
  where the diffuse's alpha is, and its per-light pass the rock alone.
  `BumpSpecularFull` and cloaking's diffuse pass darken by the shadow map
  in their shadow pass.
- **`pixel_lit`:** `SpecularFull` packs the vertex's normal, the way to
  the light (its reach in w, packed too, which its pixel shader then
  takes as it is: a quirk) and the half vector into 0 to 1 and lights per
  pixel; `DiffuseSpecularDetail`'s technique passes them unpacked, each
  made unit length again per pixel, times the detail map.
- **`distort`:** the screen's copy seen through the surface, bent by how
  much the normal map's normal (its alpha a fourth part when made unit
  length) turns from the way the camera looks; read mirrored past its
  edges. Cloaking's reads it where the point falls on the screen,
  tinted by `CloakColor` (the files' default 0.25 grey, alpha 1) as the
  surface turns away; the transwarp portal's at its own coordinates,
  twisted by height and scrolled with time, faded out above height 160.
  Cloaking's vertex shaders all ripple the screen position whatever
  `EnableCloakDistortion` says.
- **`motion_blur`:** a fan over the screen from its middle, eight reads
  of the screen's copy along each point's streak averaged, the streak
  growing over the first half second.
- **`bink`:** the movie's three planes, each read from its red, turned
  to a colour by the rows the program sets (`BinkToR`, `ToG`, `ToB`,
  `Constants`).
- **`prelight`:** the texture times the diffuse colour and the cloud
  volume's green.
- **`modulate`:** also `RenderFlatDiffuse`'s colour (the diffuse plus
  the ambient, clamped), `Corona`'s texture alone, and
  `SelfIllumination`'s clip plane at quality 3.

### The shadow map

In `Legacy.exe` 1.0: the size `0x580080`, the target `0x580320`, the
light's view `0x5803d0`, the drawing `0x5809b0`, the parameters
`0x583440`; the shadow's object made at `0x580fa0`.

Each object that casts or takes shadows has a shadow object with a map
of its own, sized by how big it is on the screen (its radius times half
the screen's height over its distance times the tangent of half the
field of view, read from `0x581193` to `0x5811eb`, partly *inferred*):

| Graphics Detail | under 32 | 32 | 64 | 128 | 256 | 512 and up |
|---|---|---|---|---|---|---|
| Low | none | none | none | none | none | none |
| Medium | none | none | 32 | 64 | 128 | 256 |
| High | none | 32 | 64 | 128 | 256 | 512 |
| Very High | 32 | 64 | 128 | 256 | 512 | 1024 |

(the bounds at 0x6d8800, 0x6c9a20, 0x6cbb2c, 0x6cbed8 and 0x6d87fc).

- **The target** (`0x580320`): `CreateTexture(size, size, 1,
  D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT)`, kept on a free
  list (0x7a0bb4, its count 0x7a0bb8) under the name
  `ShadowMapTexture` (0x6d8804).
- **The light's view** (`0x5803d0`): towards the light, the light's way
  reversed for a directed light, else from the object's centre to the
  light ([light]+0x100 not 1); the eye that far out from the centre:
  `g_fCamNear + g_fCamDist + radius`; `D3DXMatrixLookAtLH(eye, centre, (0,
  1, 0))` and `D3DXMatrixOrthoLH(2r, 2r, g_fCamNear, g_fCamNear + 2r +
  g_fCamDist)` (the import thunks at 0x67ebb4 and 0x67eb9c). The
  receiver's depth runs from about (10,005 − 5) / 10,020 to 1.
- **The casters** (`0x581100`, `0x580eb0`): each object in the light's
  view offered to each receiver's map
  ([scene.md](scene.md#the-shadows-casters-and-receivers)).
- **The drawing** (`0x5809b0`): the target set with the depth surface
  at 0x7a0b58 by `0x563c00` and cleared to 0, the casters drawn with
  `ZWrite` (made at `0x58e0e0`, cached at 0x7a0cc4) through `0x5733e0`
  and the visitor at vtable 0x6d87f4, then back to the back buffer
  (`0x565930`). The receiver is drawn into its own map only when it is
  `g_fShadowReceiverCutoff` pixels or more on the screen (compared at
  `0x581231`); with no casters, no map is drawn.
- **The lookup** (`0x583440`, each draw): `ViewInverse` (index 6) set to
  the light's view and projection, `Shadow1` the map,
  `ShadowMapTexelSize` 1 over its size, `ShadowMapSize` its size; with
  no map, the size 0 and no texture. The effects' shaders take the point
  into the map by that matrix, its depth over 10,000 as `ZWrite` stores
  it, the map's coordinates (0.5x + 0.5, 0.5 − 0.5y) with no divide by
  w, and four texels a texel apart, each lit unless what's stored, plus
  0.00000002, is less than the point's depth (0, as cleared, counting as
  1), blended by where the point falls between them.

The settings, registered from 0x6a0b30 to 0x6a0bae:

| Setting | Address | Default |
|---|---|---|
| `g_fShadowSizeScale` | 0x744cf0 | 0.5 (read nowhere found) |
| `g_fCamDist` | 0x744cf4 | 10000 |
| `g_fCamNear` | 0x744cf8 | 5 |
| `g_fShadowReceiverCutoff` | 0x744cfc | 100 |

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
  its techniques' count and every technique some level picks on a card
  with `ps_2_b` or `ps_2_0` (59 in all: Low's first), with its quality
  and vertex format, its passes (role, profiles, the states the file
  sets, the textures read) and the program of each. 1.2's post-process
  effects have a second technique, empty, of quality 0, theirs becoming
  1: the table has both counts and both techniques.
- **The choice:** `chooseTechnique()` as `0x567050` with `validates()`
  for the card (`PixelShaders`: `ps_2_b`, `ps_2_0` or less) and
  `detailQuality()`'s caps; null where nothing validates, which the
  callers draw as nothing.
- **The passes:** `effectPassCount()` and `choosePass()` as `0x567d40`
  and `0x567bc0`; `passState()` the pass's states over the game's
  (`GameStates`: blending off, depth tested and written, back faces
  culled where the pass sets nothing *(inferred)*); `effectCall()` a draw
  call for a pass, its program, uniforms and textures, and the built-in
  drawing's nearest where the renderer has no programs.
- **The states from draw to draw** (`EffectStates`): given to
  `effectCall()`, the eleven the manager's again at each draw's first
  pass (`beginDraw()`), each pass's own over what's held
  (`applyPass()`), the stencil's other four kept from draw to draw
  (`PassStates::stencilSets` says which a pass sets). Without one, a
  draw's own passes alone.
- **The programs:** 18 (`createEffectPrograms()`): `fixed`, `lit`,
  `bump_diffuse`, `bump_lit`, `pixel_lit`, `modulate`, `prelight`,
  `depth`, `nebula`, `damage`, `decal`, `shield`, `warp`, `distort`,
  `motion_blur`, `bink`, `bright`, `blur`, sharing one block of vertex
  uniforms (`shaders/effect.glsl`) and the shadow map's lookup
  (`shaders/shadow.glsl`). The slice 3 bump program stays as it was.
- **The shadow map** (`render/shadow.h`): `shadowMapSize()`,
  `shadowScreenSize()`, `shadowView()` and `receiverInMap()` as above;
  `EffectInputs::shadow` and `shadowSize`, and the map as
  `EffectTexture::kShadow`, set the lookup; `castsInto()` and
  `shadowCasters()` the casters ([scene.md](scene.md#in-reluva)).
- **The lights** (`render/lights.h`): `gatherLights()` and
  `materialAmbient()` ([scene.md](scene.md#in-reluva)).
- **The chain** (`PostChain`): the targets and steps 1, 3 and 4 above,
  for a scene drawn into the frame: `copyScene()`, `beginGlows()` and
  `endGlows()` around the glows' draws, `bloom()`; its passes by the
  technique the card picks (`PostSettings::shaders`, `patched12`), none
  drawn for 1.2's empty one.
- **The viewer's Models, Chunks and Maps pages** draw on the GPU through
  the effects at the Graphics Detail chosen (G), on a card of the pixel
  shaders chosen (P, or `-shaders`: `ps_2_b`, `ps_2_0` or less), each
  model with a shadow map of its own; a map's objects each in its place,
  lit by the map's lights and shadowed by the others
  ([viewer.md](viewer.md#in-reluva)).
- **The check of the table:** `reluva-tool stlegacy effects <game
  folder>` reads every effect with Reluva's reader of effect text
  (`_WIN32` defined, as the effects' PC branches take it *(inferred)*),
  picks each level's technique as `0x567050` does on cards with
  `ps_2_b`, `ps_2_0` and less (each technique's passes validated by
  their pixel shaders' profiles), and holds each held technique against
  the table: the technique, its quality and vertex format, each pass's
  name, role, profiles and states, and the samplers its pixel shader
  reads (its functions followed, the branches its compile-time arguments
  rule out left out). All 36 of each release match. On `ps_2_b`: Low's
  34 with passes, 43 passes, 611 states, 60 textures read; Medium's,
  High's and Very High's each 36 with passes, 50 passes, 242 states, 103
  textures. On `ps_2_0`, 2 effects pick otherwise at some level; below
  it, 1.0's and 1.1's five post-process effects have none to pick and
  1.2's pick their empty one. 1.0 and 1.1: 99 techniques; 1.2: 104.

### Not as the game draws them

[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#effects) lists them: the
bloom's targets are full-size with the game's viewport and shares, as
the game's; the screen passes are drawn half a pixel up and left, as
Direct3D 9 samples them *(inferred)*; the old glows' list and the list
drawn into the bloom target aren't drawn; the bright pass reads a copy
of the scene made each frame; the shadow map's view takes another up
where the light lies along the world's; the specular lookup is white;
and the map's scene's stand-ins ([scene.md](scene.md#not-as-the-game-does-it)).

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's effect manager
  (0x566970 to 0x568670), the technique list and its validation
  (0x568b80 to 0x568f62), its device's targets (0x565470), the shadow
  maps (0x580080 to 0x583440) and the post-process chain (0x563a70 to
  0x564939, 0x5658a0, 0x5659a0); the settings' registrations (0x69ffc0
  to 0x6a02bb, 0x6a0b30 to 0x6a0bae); and the effect files
  of 1.0, 1.1 and 1.2, read as data for what their techniques compute.
  D3DX's and Direct3D 9's methods by their published order; the fixed
  function's lighting from Microsoft's published Direct3D 9
  documentation.
- **How it was checked:** `stlegacy effects` on the three releases (the
  game-files test's `effects` step); `stlegacy.unit.effects`, each
  program drawn on Mesa's software Vulkan over a scene made up for it,
  its pixels against what the effect computes worked out in the test,
  and the chain over a scene, its passes run in the test too; each
  level's choice, a `ps_2_0` card's among them; the states from draw to
  draw on draws made up (cloaking's left behind for the next draw, the
  stencil's kept); and the shadow map over a scene made up (a square
  between the light and a lit frame, its shadow only the ambient; then
  two casters chosen of three);
  every model of the three releases drawn on the GPU at Low and Very
  High, every chunk file at Very High on `ps_2_b` and `ps_2_0` cards,
  and every map at Very High (the `gpu` step), and models and maps
  looked at. Each new check was broken once and seen to fail.
- **How fast:** `reluva-tool stlegacy bench <game folder> [page]` draws
  a page's items on the GPU at each level and says what a frame draws
  (counts, the same each run) and how long frames take (not the same).
  On Mesa's lavapipe (llvmpipe, LLVM 20, 256 bits), the first 20 models,
  2 frames each: Low 439 draws, 179 passes, no shadow maps, 4 targets;
  Medium to Very High 509 draws, 179 passes, 70 of them into 20 shadow
  maps, 5 targets; median frames of about 105 ms at Low and Medium, 114
  ms at High and 109 ms at Very High, each frame read back to the
  viewer (one run, a measure of the machine as much as the drawing).

## Open questions

- **What the program sets the glow pass's colour to** (`Glow`'s
  material ambient): the viewer draws the glow texture whole.
- **Whether `3DSceneTexture` is refreshed** some other way than the save
  command's: the bright pass reads it.
- **The old glows' list** and the list `0x564020` draws: which of the
  scene's items they hold.
- **The first light's shadow flag** (+0x24): set on the scene's shadow
  light (`0x56a4f0`), which of the lights that is isn't traced; the
  Models page sets it on its key light where it drew a shadow map.
- **What `BinkConversion`'s base pass is given** as lights: a base pass
  is drawn only with one (`0x567d40`), and where the movies are drawn
  through it isn't traced.
- **The specular lookup texture**: which texture the table at 0x79ed94
  gives a material (`0x56a2e5`).
- **The shadow map's screen size** (`0x581193` to `0x5811eb`), read in
  part.

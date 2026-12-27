# Star Trek: Legacy: graphics

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, layouts and counts were read from the files of release 1.0
by readers written for this look, each run over every file of its kind:
confirmed in the sense of [README.md](README.md). Addresses are in
`Legacy.exe` 1.0, and what the code at them does is from the code. Nothing
was drawn: how any of it looks is unknown.

## The files

| Folder | Files |
|---|---|
| `M3D/` | 308 models (262 `.M3D`, 46 `.m3d`) |
| `M3D/chunks/` | 895 `.m3d`: 297 material and 598 geometry files, the pieces of ships breaking apart |
| `Textures/DDS/`, `Procedural/` | 3,257 `.dds` and one `.tga`; 35 `.dds` (29 volume, 4 cube, 2 flat) |
| `Textures/RGB/`, `campaign/Legacy/` | 53 `.tga` (48 cursor pictures, 5 glow maps); 15 `.dds` snapshots |
| `Shaders/`, `Shaders/PostProcess/` | 31 and 5 effects (`.fx`), 6 and 1 headers (`.fxh`); all 36 `.fxo` in `Shaders/` |
| `Sprites/`, `cursors/` | 49 sprite tables (`.spr`, 202,451 bytes); 3 Windows cursors |
| `ui/`, `ui/hud/` | 30 and 17 interface layouts (XML, 2,322,619 bytes) |
| `misc/`, the root | `light.dat`, `stars.dat`, `moon.*`, two `.stb`; `legacy.bmp`, the splash |

`animations/` holds only Bink movies ([sound-and-movies.md](sound-and-movies.md)).

## Models

Mad3D, read by the code of `Mad3D_Stream.cpp`: little-endian, strings a
u16 length and Latin-1 bytes. Armada's SOD is the same family: a 10-byte
`Storm3D_SW`, a float version, u16-length strings, 3 x 4 transforms, u16
node types (https://github.com/elenterius/stau, MIT;
[public-sources.md](public-sources.md)) *(published)*.

### Magics and versions

A 10-byte magic and an f32 version. 0x58e5a0 takes the three magics and
versions 1.4 to 2.06 (as f32), noting below 1.93 the oldest loaded
(0x744e48). 0x58e730 writes a `Mad3D_SW` header.

| Magic | Versions (files) | Files |
|---|---|---|
| `StarTrekDB` | 1.0 (1), 1.2 (7), 1.4 (7) | 15 |
| `Storm3D_SW` | 1.6 (18), 1.8 (10), 1.92 (2), 1.93 (3) | 33 |
| `Mad3D_SW` and two zeros | 1.93 (2), 1.95 (1), 1.96 (7), 1.98 (10), 1.991 (1), 1.993 (1), 2.0 (1), 2.02 (13), 2.03 (36), 2.04 (67), 2.05 (251), 2.06 (765) | 1,155 |

Chunk files are 2.04 (52), 2.05 (79) and 2.06 (764). The game refuses the
8 below 1.4 (`Mgalaxy`, `Mgate`, `Mplasma`, `Mstars`, `Wshldinv`,
`Wtetrion`, `Wuitrbm`, `Wviracod`). 33 models are one 1,004-byte file
(2.03, a root and one mesh, `Box01`), `placeholder.M3D` among them.

### Top level

| Field | When |
|---|---|
| magic, f32 version | always |
| u16 n, n old texture materials: name, file, u32, three u8 | before 1.7 |
| u16 n, n lighting materials (0x58e820): name, f32 ambient[3], diffuse[3], specular[3], power; model (u8 to 1.98, else u32), flags (u32 from 1.99, u8 from 1.9), neither traced | always |
| u16 n, n nodes (0x58f3d0); u16 n, n animation channels (0x58fa30) | always |
| u32 next free node id | from 1.96 |
| u16 n, n animation references (0x58ea60) | from 1.6 |

### Nodes

From 1.96: name, u32 id, u16 type, u32 parent id (0 for none); before:
u16 type, name, parent's name. Then 12 f32, three axis rows and the
position (0x58f0f0 normalises axes that aren't orthonormal), and the
type's body (0x58f7dc):

| Type | Class | Body | Nodes |
|---|---|---|---|
| 1 | `Mad3D_Mesh` (0x587420) | a mesh | 1,690 |
| 2 | a point (sub-type 2), directional or ambient light | u8 sub-type, f32 colour[3], two f32 | none |
| 3 | `Mad3D_SpriteNode` (0x58b560) | parameters, after 1.99 | 2,069 |
| 12 | a particle emitter (0x58e7a0) | an emitter's name in `Sprites/emitter.spr` | 385 |
| 0, 4 to 11 | `Mad3D_Node`; one named `geometry` is a `Mad3D_LODControlNode` (0x576370) | none | 7,662 |

SOD gives LOD nodes type 11; Legacy finds them by name. The code also
looks for `break` (the parent of break-apart emitters), `hardpoints`,
`damage` and `lights`. Commonest empty nodes: `hp##` 4,129, `break` 348,
`orientation` 310. 133 models have no `geometry/lod#`, 137 one level, 3
two, 24 three. Sprite nodes are `@sprite_node` entries of
`Sprites/lights.spr`; 1,258 have empty parameters. A typical ship,
`F_Akira.M3D` (88 nodes): `scene root > root >` `lights`, `hardpoints`
(`hp01` to `hp33`), `damage` (`borg`, `shield`, `sensors`, `target`,
`engines`, `crew`) and `geometry > lod0 >` parts holding meshes, interior
meshes `in_*`, logos, `lights`, `glowtrail`, `orientation` and `break`.

### Meshes and face groups

| Mesh field | When |
|---|---|
| a texture name; u32 flags (from 1.93); a texture list (count u32 from 1.93, else 1; each a name from 1.7, u32 from 1.93); a string (from 1.92) | before 1.94 |
| u32 flags | from 1.94 |
| u16 0 (from 1.91); u16 positions, normals (from 2.02, else as positions), texture coordinates, groups | always |
| f32[3] positions; f32[3] normals if flags & 0x10 (negated before 2.03); f32[2] coordinates; the groups; u8 cull (0 in 76 meshes) | always |
| u16 n and n u16 | before 2.01 |

Flags: 0x12 in 789 meshes, 0x10 in 712, 0 in 175, 0x04 in 14. 0x10 is
normals, 0x02 a tangent frame a vertex; 0x04 is `self_illuminating` in the
code before 1.94 (0x5879b3).

| Face group field (0x56c9f0) | When |
|---|---|
| u16 faces; the material's name (not in chunk geometry) | always |
| u32 n and n texture references (before 1.99); 4, or 5 from 2.0 (from 1.99) | from 1.94 |
| the effect's name; a string, always empty (from 2.05) | from 1.94 |
| faces x 3 x (u16 position, u16 coordinate) | before 1.97 |
| faces x 3 indices; u32 vertices; each (u16 position, u16 coordinate) before 2.02, else (position, normal, coordinate) indices; indices u32 from 2.06 | from 1.97 |
| f32[6] a vertex, the tangent frame, if mesh flags & 2 (before 1.97 computed, 0x593c50) | from 1.97 |
| a BSP (0x553520): f32 min[3], max[3]; u32 n, n 8-byte nodes (else two u32 lists, before 1.993); u32 n, n u16 faces; i16 root | after 1.991 |

In all 1,662 groups from 2.02, a vertex's indices are below the positions,
the normals and the coordinates, in that order. A texture reference
(0x56aa40) is a name without extension and u32 flags, in slots diffuse,
normal, specular, detail, glow (as the writer at 0x56aad0 orders them); no
model fills the detail slot. Without a glow the loader tries
`<diffuse>_Glow` (0x6d7734) if it exists. Group effects: `default` 1,660,
none (before 1.94) 200, `alpha` 69, `additive` 5, `alphathreshold` 1. Up
to 4 groups a mesh, 21,982 vertices a group, 40,110 triangles a model
(`F_DS9.M3D`; median 3,742); 13 models have none.

0x592e60 picks an effect from the textures, the flags and whether there
are tangents (a normal map needs them): in the glow pass (flags & 4),
`glow`, or `blackzfill` with no glow texture; else `diffuse` plus `bump`,
`specular`, `detail` for those maps, in that order
(`diffusebumpspecular`). A group's `default` means this choice *(inferred)*.

### Animation

A channel: a name, a u32 id (from 1.96), u16 keys, f32 seconds, u8 kind,
u8 has-times, the keys and any times. Kinds (0x550b40): 0 a 3 x 4 matrix,
3 a Vector2, 4 a Vector3, 5 a float; 1 to 3 and above 5 become 0
(0x58fae5). All 217 channels, in 33 models, are matrices without times, up
to 360 keys. All 43 references (u8 type, node, channel, u32 from 1.8) are
type 4, a texture's UV moved by a sprite table's animation: the only kind
the loader takes (0x6d9588).

### The chunk database

`Mad3D_ChunkDatabase.cpp`'s code. A material file (0x557580): u32 n, n
materials (a name, 4 or 5 texture references, an effect, a string from
2.05), a u32 of 1, 2 or 3 (not traced). Effects: `damageburn` 945,
`default` 800, `damagemelt` 77, `alpha` 9, `alphathreshold` 5. 154 of
their 9,180 references, all in 2.04, have flags 0x400 or 0x402; the
models' 8,588 are all 0. A geometry file (0x558ea0): 32 bytes not traced,
u32 n, n chunks (10,067 in all), each a u32 flag (1 in 287), a mesh with
no names in its groups, and a u32 material index a group. Variants are
chosen at random (0x62eaf0); by which generator, which matters to
lockstep, isn't traced.

### What a reader reads

A reader written for this look reads 1,192 of the 1,203 files to their
end:

| Set | Files | Read to their end | The rest |
|---|---|---|---|
| `M3D/` | 308 | 297 | 8 older than 1.4; 3 copies of `Master.M3D` |
| `M3D/chunks/` | 895 | 895 | none |

`Master.M3D`, `Master8.M3D` and `asteroid02.M3D` are one file (1.96,
SHA-256 75faabd14d03f524...). After a group's texture list, four bytes (an
f32 of 0.3) that the loader doesn't read: it takes 0x999a as the effect
name's length. `Master.M3D` is in the table at 0x6bb4f8, used for asteroid
fields (0x49d7d9), so the game fails on it or never loads it *(inferred)*.
Both, and versions past 2.06, are unsupported cases to document and test.

### Texture names

The references spell 1,215 names, 1,181 ignoring case: lookups ignore
case. 1,160 are only `.dds`, 4 both `.dds` and `.tga`, and 17 nowhere (12
glow maps). With the names of the layouts before 1.94, 26 are missing,
`metal` and `mplanet` among them. The program holds `.dds .mip .tga .bmp
.jpg .png .dib`; their order, and which wins for two files, isn't traced.

## Textures

All 3,307 DDS files have the 124-byte header (3,292 in `Textures/`, 15 in
`campaign/`, 1,001,584,424 bytes). Reluva's shared
[DDS reader](../../../common/graphics/dds.md) reads every one and
decodes its top level (`reluva-tool dds`), and a survey of the headers
of its own gives the same counts: each cube has all six faces, each
file with mipmaps has its whole chain (3 to 12 levels), and none has
bytes after its pictures or a header out of the ordinary
*(confirmed)*. 1.1 and 1.2 bring no new ones.

| Format | 2D | Volume | Cube | All |
|---|---|---|---|---|
| DXT5 | 1,710 | 24 | 3 | 1,737 |
| DXT1 | 1,311 | | | 1,311 |
| A8R8G8B8 | 109 | 5 | 1 | 115 |
| X8R8G8B8 | 109 | | | 109 |
| DXT3 | 35 | | | 35 |

- 280 have no mipmaps. As RGBA8 with mipmaps all take 4,863 MiB, so they
  had better stay compressed on the GPU *(inferred)*.
- 512 a side is commonest (1,197), then 256, 1024, 64; 14 interface
  pictures reach 2048. 12 aren't powers of two: 11 interface pictures
  (such as 100 x 184 and 1400 x 48) and `Snapshot034` (1024 x 576).
- Volumes, all in `Procedural/`: 23 nebulae of 64^3, 4 of 128 x 128 x 32,
  `gaussian3D` and `DamageSpot` of 64^3. Cubes: `ShieldBeam` (2),
  `BeamDamage`, `ShieldBullet`, 128 a side. Their names' digits match the
  parameters annotated in `ShieldBeam.fx` (format, size, depth, octaves),
  and the program imports D3DX's fill functions and
  `D3DXSaveTextureToFileA`: it can make and save them *(inferred)*, so a
  missing one would need that generator.
- TGA, all uncompressed (type 2): 48 cursors of 32 bits (`C_*_WxH.tga`, 12
  cursors at 4 screen sizes) and 6 glow maps of 24. `legacy.bmp`: 800 x
  512, 24 bits, for the window `LegacySplash` (0x4677e5).

## Effects

0x5688b0 (`Mad3D_Effect_win32.cpp`) opens `<name>.fxo` and drops it
(0x5688da), opens the `.fx` and passes it to `D3DXCreateEffect` (import
0x6aa7e8) with `_WIN32` defined and its own include handler: the PC game
compiles the HLSL as it loads. The `.fxo` files start `a3 d7 01 41` and
two big-endian sizes, and hold `vs_3_0`, `ps_3_0` and compiler 2.0.4314.0:
Xbox 360 binaries *(inferred)*. Includes differ in case from the files
(`diffusebump.fxh`), so the handler ignores case.

As the PC compiles them, with `_WIN32` defined and the includes followed
(a preprocessor written for this look), the 36 effects hold 99 techniques
and 113 passes. Each technique is annotated `Mad3D_VertexFormat`,
`Quality`, `SupportedLightsMin` and `SupportedLightsMax` (0 and 8 in all);
some `bBasePass`, `bPerLightPass` or `bShadowPass` (6). `Effect_common.fxh`
names qualities 0 (last resort) to 5; those used are 0 (35 techniques), 1
(31), 2 (15), 3 (17) and 4 (1, `PlanetCapture`). Pass profiles: vs_1_1 79,
vs_2_0 2; ps_1_1 39, ps_2_0 40, ps_2_b 2; 32 passes with no shaders. The
`vs_3_0` and `ps_3_0` code in `DiffuseBumpSpecular` and `Nebula` is under
`#ifdef _XBOX`, so the PC never compiles it. No effect takes blend
weights: nothing is skinned on the GPU.

| The lowest technique that draws | Effects | Which |
|---|---|---|
| No shaders (`FixedDiffuse`, from `FixedPipelineDiffuse.fxh`, and a one-light form) | 16 | `Cloaking`, `Corona`, `Diffuse`, the bump, specular and detail effects, `PlanetCapture`, `planet_lava`, `flatDiffuse`, `ShieldBeam`, `ShieldBullet`, `TranswarpPortal` |
| ps_1_1 | 11 | `Glow`, `Nebula`, `NebulaPrelight`, `ScreenGeometry`, `SelfIllumination`, `ZWrite`, `blackZFill`, `Decal`, `Starfield`, the two stencil effects |
| ps_2_0 | 9 | `BinkConversion`, `Damaged`, `ScreenZoomMotionBlur`, `Warp`, the five post-process effects |

Ten effects end in a technique with no passes, which draws nothing
(`RenderFallback`, `Rendernothing`, `screenMotionBlur_not_supported` and
the like). Patch 1.2 ships six effects: `Warp.fx` as 1.0's (SHA-1
206255e10be6...), and the five post-process effects each with such an
empty technique at quality 0, the ps_2_0 one moved to 1
([disc-and-install.md](disc-and-install.md#the-patches)).

How the program chooses *(from the code)*:

- 0x568ad0 loads an effect, or `diffuse` if it is missing (0x568af5), and
  keeps each technique the device validates, with its annotations
  (0x30-byte records).
- 0x567050 picks, among those kept whose light range holds the lights
  asked for and whose quality is at most a cap, the highest quality,
  the first in the file on a tie; with none, the first kept. The cap is
  from Graphics Detail (0x567104): Low 2, Medium and High 3, Very High
  5; that the levels run in that order is inferred
  (`ui/graphicsSettings.xml`, 0x60b1b7).
- Each draw picks again with its light count (0x567b30), and every effect
  is chosen again when the settings change (0x56edc3). `Decal` asks for its
  techniques by name, by which kinds of damage a hull shows (0x562110).
- Every `.fx` and `.fxo` in `shaders` and `shaders\PostProcess` is made an
  effect when the device is made, names folded to one case (0x58e330).

What each is for is read from its parameters and names *(inferred)*.

| Effects | Vertex format | For |
|---|---|---|
| `Diffuse`, `DiffuseBump`, `DiffuseSpecular`, `DiffuseBumpSpecular`, four `*Detail` | `kPosNormTex1`; `kPosNormTex1ST` with normal maps | hulls, a pass a light; shadows in `Diffuse` and the bump effects |
| `Glow`, `SelfIllumination`, `flatDiffuse`; `blackZFill`, `ZWrite` | `kPosNormTex1` | the glow pass, self-lit and flat; depth only |
| `Cloaking`, `TranswarpPortal`, `Warp` | `kPosNormTex1(ST)`, `kPosRHW*` | distorting the background |
| `ShieldBeam`, `ShieldBullet`; `Damaged`, `Decal` | `kPosNormTex1`; `kPosUVW` | shield impacts; hull damage, decals, sparks, fire |
| `Nebula`, `NebulaPrelight`, `PlanetCapture`, `planet_lava`, `Corona`, `Starfield` | `kPosColorTex1`, `kPosNormTex1(ST)` | nebulae, planets, a sun's corona, stars |
| `ScreenGeometry` and the two `Stencil*ScreenGeometry` | `kPosRHWColorTex1`, `kPosRHWColor2Tex1` | the interface, stencil masks |
| `ScreenZoomMotionBlur`, `BinkConversion` | `kPosRHWColorTex1` | a zoom blur; movies' YUV to RGB |
| `ColorBrightPass`, `ColorBloomH`, `ColorBloomV`, `ColorGlowH`, `ColorGlowV` | `kPosRHWColorTex1` | bloom and glow: a threshold, then blurs across and down |

They need several textures a draw (diffuse, normal, specular, detail,
glow, a specular lookup, a shadow map: `StandardParameters.fxh`), tangent
frames, cube and volume textures, render targets (the bloom chain, with
the program's `BloomPassTexture` and `g_bEnableBloom`; the shadow map), a
copy of the background (`Mad3D_BackBufferTexture`: `Cloaking`,
`ScreenZoomMotionBlur`, `TranswarpPortal`, `Warp`), stencil,
pretransformed vertices and fixed-function stages.

### What each Graphics Detail picks

The chooser (0x567050, the cap at 0x567104) applied to each effect as the
PC preprocesses it, by a script written for this look *(inferred)*: it
takes every technique to validate, as on a card with `ps_2_b`. A card
without it falls lower for `Cloaking` and `DiffuseBumpSpecular` at every
level *(inferred)*.

| Change | Effects |
|---|---|
| Low against Medium (17) | `Diffuse` (`RenderDiffuse_noshadow`, ps_1_1, against `RenderDiffuse`, ps_2_0 with shadows); `DiffuseBump`, `DiffuseBumpDetail`, `DiffuseBumpSpecular` (`DiffuseBump` ps_1_1 against ps_2_0 or ps_2_b), `DiffuseBumpSpecularDetail`, `DiffuseDetail`, `DiffuseSpecular`, `DiffuseSpecularDetail`, `flatDiffuse`; `Cloaking` (`FixedDiffuse` against `cloaking`, ps_2_b); `Corona`; `NebulaPrelight`; `planet_lava`; `SelfIllumination`; `TranswarpPortal`; `BinkConversion` and `ScreenZoomMotionBlur`, which pick a technique with no passes at Low |
| Medium against High | none: the two differ elsewhere *(inferred)* |
| High against Very High | `PlanetCapture` alone (`PlanetCapture`, quality 4, against `PlanetCapture_Low`, 2) |
| The same at every level (18) | `blackZFill`, `Damaged`, `Decal`, `Glow`, `Nebula`, `ScreenGeometry`, `ShieldBeam`, `ShieldBullet` (quality 2, ps_2_0), `Starfield`, the two stencil effects, `Warp` (quality 2), `ZWrite`, and the five post-process effects |

1.2's post-process effects pick their ps_2_0 technique, now quality 1, at
every level; the empty one it adds at 0 matters only where ps_2_0 fails
to validate. Effects are chosen again when the settings change
(0x56edc3), so a change shows at once *(from the code)*. What to record
of each is in [to-record.md](to-record.md#2-the-effects); what each pass
asks of a renderer is surveyed in [effects.md](effects.md).

## Sprites, cursors and layouts

A `.spr` starts `sprite_table`; `#` starts a comment *(inferred)*.
Directives starting a line: `@sprite_node` 230, `@animation` 183, `@keyframes` 181,
`@tmaterial` 136, `@reference` 120 (and `@referenceWidth`,
`@referenceHeight`, the size U V W H are measured in), `@auto` 49, `@skip`
34, `@emitter` and `@end_emitter` 32, `@include` 18, `@decalmaterial` 5,
`@noloop` 5, `@end` 5, three more once each. In lines: `@anim` 234,
`@overbright` 120, `@cursor` 44, `@origin` 44, `@tile_u` 42,
`@snap_to_pixel` 13, `@chromakey` 2. Mixed-case spellings
(`@overbrighT`) mean case is ignored *(inferred)*. A sprite is a name, a
file, U V W H and options; materials `additive` 66, `font` 31, `interface`
18 and 5 more. Animations key a channel (`offset`, `color`, `width` and
others), interpolated `step`, `linear`, `blend`, `tiled_linear` or
`exponential`. The 23 fonts (`Font%s%d.spr`) are a page and two 224-key
animations: each glyph's place and width, characters 32 to 255.

The 3 cursors are 32 x 32 in 256 colours. In the game cursors are sprites
(`Sprites/cursor.spr`, `@cursor`), a picture a screen size *(inferred)*.

The 47 layouts parse as XML: 28,803 elements of 993 tags. Widgets:
`StandardPureText` 1,096, `StandardSprite` 846, `StandardContainer` 725,
`StandardButton` 357, `StandardScrollList` 42, `StandardInputText` 34,
`StandardMultiIcon` 15, `StandardBink` 14, `StandardScrollRegion` 11,
`StandardModel` 2, `StandardPopup` 2, and 122 of those names with trailing
underscores. `Region` places them; `image=` (1,004) names a sprite or
texture; actions include `UI_SEND` 2,770 and `UI_SET_VISIBLE` 1,007
([data-files.md](data-files.md)).

## Other files

| File | Layout | Confidence |
|---|---|---|
| `misc/light.dat` (440 bytes) | u32 12, u32 3, 12 records of a 16-byte name and 5 f32 (0x57f43d) | seen, not traced |
| `misc/stars.dat` (2,274,220 bytes) | 113,711 records of 20 bytes (0x5ef440), first an f32 position (0x5ef535) | from the code |
| `misc/moon.*`, `sprite8.stb`, `spritea.stb` | a 256-colour palette, 256 x 256 byte tables, 32-byte name records; none named by the program | inferred |

### Read by Reluva's effect reader

Reluva's D3DX9 effect reader ([d3dx9.md](../../../common/x86/d3dx9.md#effects)),
run over every `.fx` of `Shaders\` and `Shaders\PostProcess\` with
`_WIN32` defined and the includes found ignoring case, as the program's
handler does, reads all 36 in each release *(confirmed)*:

| | 1.0 | 1.1 | 1.2 |
|---|---|---|---|
| Parameters | 1,232 | 1,232 | 1,232 |
| Of them, starting values not read | 7 | 7 | 7 |
| Techniques | 99 | 99 | 104 |
| Passes (with no shaders) | 113 (32) | 113 (32) | 113 (32) |
| Functions, skipped | 542 | 542 | 542 |

The profiles are the counts above: vs_1_1 79, vs_2_0 2, ps_1_1 39, ps_2_0
40, ps_2_b 2. 1.2's five techniques more are the post-process effects'
empty ones. The seven values not read are each `g_TexelSize :
Mad3D_ShadowMapTexelSize = 1/512`, an expression, which the reader
leaves 0; the program sets the parameter by its semantic before drawing
*(inferred, not traced)*. In the hosted start, all 36 are made and none
fails ([running.md](../systems/running.md#d3dx9s-23)).

## What Reluva has and lacks

Reluva has Bink f to i (`src/video/bink.h`), BMP (`src/image/bmp.h`), TGA
by stb_image (`src/common/stb_image.cpp`) and cursors (`src/image/icon.h`).
The x86 emulator's Direct3D 8 has DXT1 to DXT5, cube textures, vertex
shaders 1.1 and pixel shaders to 1.4, no volume textures
([directx.md](../../../common/x86/directx.md#direct3d-8)). Its Direct3D
9 ([direct3d9.md](../../../common/x86/direct3d9.md)) is a recording
device, drawing nothing, and D3DX9's effects aren't compiled: drawing is
phase 7's.

`gfx::Renderer3D` (`src/graphics/gfx3d.h`) has a fixed vertex (position,
two coordinates, normal, RGBA8 colour), one texture a draw, RGBA8
textures only, one shader for every engine
(`src/backends/graphics/sdl3/shaders/draw.frag`), and no render targets
for engines. For Legacy it lacks:

| Lacks | For |
|---|---|
| An XML reader (`src/common/portmap.h` only finds a value) | the layouts |
| Several textures a draw, tangent frames | normal, specular, detail, glow maps |
| Compressed, cube and volume textures | 1 GB of DXT; shields, nebulae, damage |
| Render targets, full-screen passes, a copy of the background | bloom, glow, shadows, blur, cloak, warp |
| Shader programs an engine provides | the 36 effects, written anew ([PLAN.md](../PLAN.md#phases), phase 7) |

[graphics-audio-plan.md](../../../graphics-audio-plan.md)'s decisions
still stop at DirectX 7, though the emulator has Direct3D 8: Direct3D 9
needs a decision of its own.

## A first model viewer

1. The M3D reader (1.4 to 2.06, both node-id styles, the chunk files),
   tested on files made in the tests; the old files, the `Master.M3D`
   copies and versions past 2.06 refused with a reason.
2. The DDS reader, decoding to RGBA8 for `Renderer3D` as it is (the
   reader is there: [dds.md](../../../common/graphics/dds.md)).
3. A page: models, node tree, meshes with the diffuse texture alone; LOD
   and `in_*` switches; hardpoints, damage nodes, lights and emitters as
   markers; the glow map as an additive second draw.
4. With `Renderer3D` extended: normal and specular maps, glow and bloom,
   matrix animations, UV animations from sprite tables.

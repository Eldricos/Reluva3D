# id Tech 3: shader scripts (`scripts/*.shader`, `shaders/*.shader`)

> **Status:** decoded · **Code:** `src/engines/idtech3/formats/shader.cpp`, `world_renderer.cpp` · **Checked on:** generated test maps and the retail Elite Force maps; `reluva-tool idtech3 shader-check` on Elite Force's shaders: 1872 in 1.0, 1891 in 1.2, 2059 with the Expansion Pack, and Jedi Outcast's 1187 in 1.02a (November 2026) · **Confidence:** confirmed unless marked

## Overview

Shader scripts say how each surface is drawn: a file is a list of shaders, each with its stages, drawn as passes.

## Layout

Quake III and Elite Force read the scripts in `scripts/`; Jedi Outcast
reads them in `shaders/` (its paks have none in `scripts/`, which holds
its ICARUS scripts) *(inferred)*. Reluva reads each game's folder
(`GameInfo::shaderDir`).

Tokens as in [text.md](text.md). A file is a list of shaders:

```
textures/borg/floor          // the name: an image path without extension
{
    surfaceparm metalsteps   // shader-level directives, one per line
    {                        // a stage: one rendering pass
        map $lightmap
    }
    {
        map textures/borg/floor.tga
        blendFunc filter
    }
}
```

When several files define a name, the first one read wins. Reluva reads
the files in name order. Names are looked up without their extension, as
the original does: a model surface naming `models/x/y.tga` uses the script
`models/x/y` if there is one, and only otherwise the image.

A surface whose shader name has no definition is drawn with the image of
that name (`.tga`, else `.jpg`) multiplied by its lightmap.

### Interpreted

| Where | Directive | Meaning |
|---|---|---|
| shader | `surfaceparm <name>` | a flag for the compiler and game; `nodraw` surfaces aren't drawn |
| shader | `skyParms <farbox> <cloudheight> <nearbox>` | the shader is a sky; `-` for none |
| shader | `fogParms ( r g b ) <distance>` | a fog volume |
| shader | `cull front\|back\|none` | which side is hidden (`disable`, `twosided` = none) |
| shader | `deformVertexes wave <div> <func> <base> <amp> <phase> <freq>` | along the normals, phase offset by (x + y + z) / div |
| shader | `deformVertexes bulge <width> <height> <speed>` | along the normals by height * sin(s * width + time * speed) |
| shader | `deformVertexes move <x> <y> <z> <func> ...` | the whole surface by the vector times the wave |
| shader | `deformVertexes normal <amplitude> <frequency>` | the positions stay; each normal gets amplitude × noise added on each axis, the noise a 4D value noise (random values from −1 to 1 at whole-numbered points, blended in straight lines) of the position × 0.98 (x offset by 0, 100, 200 for the three axes) and the shader's time × frequency; then made unit length. It changes only lighting and environment mapping: a shimmer |
| shader | `sort`, `polygonOffset`, `nomipmaps`, `nopicmip`, `portal` | see above |
| stage | `map <image>` / `clampMap <image>` | the stage's texture; `$lightmap` is special, and `$whiteimage` and `*white` both name a plain white image |
| stage | `animMap <fps> <image>...` | frames played at `fps` |
| stage | `clampAnimMap`, `oneshotAnimMap` (Raven's, Jedi Outcast on) | as `animMap`, its images clamped; or played once from the shader's time, then held on the last |
| stage | `blendFunc add\|filter\|blend` or `<src> <dst>` | `GL_ONE GL_ONE`, `GL_DST_COLOR GL_ZERO`, `GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA`, or explicit factors |
| stage | `rgbGen identity\|identityLighting\|vertex\|exactVertex\|oneMinusVertex\|wave ...\|const ( r g b )\|entity\|oneMinusEntity` | the colour (`lightingDiffuse`: a model's light, [md3.md](md3.md); on the level's surfaces, their vertex colours) |
| stage | `alphaGen vertex\|oneMinusVertex\|wave ...\|const <a>\|lightingSpecular` | the alpha (`entity`: the entity's colour's alpha; `portal`: see Portals and mirrors below). `lightingSpecular`, per vertex: the light reflected off the normal, dotted with the direction to the eye, to the 4th power, times 255 (cut to a whole number, at most 255; 0 when facing away); the light a model's own light direction, and for the level's surfaces from the point (-960, 1980, 96). So a stage added with `GL_SRC_ALPHA GL_ONE` is a highlight, not a coat over the whole model (jk2sp.exe 0x47ba00, jk2mp.exe 0x48b9a3) *(from the code)*; Galak's mech then bronze as in a recording of the original, not washed out grey *(confirmed)*. Quake III's, by the GPL source, always takes the point *(published)*; Elite Force's isn't traced, and is drawn as Jedi Outcast's |
| stage | `tcGen base\|lightmap\|environment\|vector ( ) ( )` | where texture coordinates come from |
| stage | `tcMod scroll\|scale\|rotate\|stretch\|transform\|turb\|entityTranslate` | texture coordinate animation, in order |
| stage | `alphaFunc GT0\|LT128\|GE128\|GE192`, `depthFunc`, `depthWrite`, `detail` | see above; `GE192` is Raven's (Jedi Outcast's grass sprites use it): alpha at least 0.75 (both programs parse it; jk2sp.exe 0x47da90 and 0x45c3ed) *(confirmed)* |

Waves are `<func> <base> <amplitude> <phase> <frequency>`, func one of
`sin`, `triangle`, `square`, `sawtooth`, `inversesawtooth`, `noise`.

## Behaviour

### How the renderer draws a shader

Read from the GPL Quake III Arena renderer (`tr_shader.c`,
`tr_shade_calc.c`, `tr_sky.c`, `tr_bsp.c`) for behaviour; Reluva's code
(`src/engines/idtech3/render/world_renderer.cpp`) is written from this description.

- **Stages** are drawn in order, each a pass over the surface.
- **Depth:** a stage writes depth unless it blends (anything but
  `GL_ONE GL_ZERO`), or unless it says `depthWrite`. `depthFunc equal`
  draws only where the depth matches.
- **Colour:** without `rgbGen`, white. Without `alphaGen`, opaque, but
  `rgbGen vertex` takes the vertices' alpha too unless an `alphaGen` came
  before it (the GPL Quake III and Jedi Outcast renderers both do; Jedi
  Outcast's `white`, blended with only `rgbGen vertex`, is how its menus
  draw their see-through highlights).
- **Texture coordinates:** without `tcGen`, the lightmap coordinates for a
  `$lightmap` stage and the texture coordinates otherwise. `tcMod`s apply
  in the order written.
- **Lightmaps:** `$lightmap` on a surface without a lightmap is white.
  Lightmaps and vertex colours are stored at half brightness: on loading,
  each colour is doubled, and a component over 255 scales the whole colour
  down to keep its hue. (The original doubles or quadruples, depending on
  its gamma mode; doubling matches its windowed look. Jedi Outcast's
  engine doubles only by its fullscreen gamma ramp:
  [rbsp.md](rbsp.md#in-reluva).)
- **Surfaces without a script** get implicit shaders: with a lightmap, the
  lightmap then the image of the shader's name with `blendFunc filter`;
  without one, the image times the vertex colours. Triangle soups always
  use their vertex colours. Any negative or out-of-range lightmap number
  means vertex colours.
- **Sort order** (lower draws first): `sort` if given (portal 1, sky 2,
  opaque 3, decal 4, seeThrough 5, banner 6, underwater 8, additive 10,
  nearest 16, or a number). Otherwise portal 1, `polygonOffset` 4, and
  if the first stage blends and some stage does, 5 when that stage writes
  depth or 9 when it doesn't; everything else 3.
- **Sky:** the far box is drawn on a box around the camera, the images
  `<name>_rt _bk _lf _ft _up _dn` on its sides. Jedi Outcast's engines
  load them in the order rt, lf, bk, ft, up, dn, and an image that can't
  be found is the one before it, the first the missing-image box
  (jk2sp.exe 0x47f09e, jk2mp.exe 0x48f26e) *(confirmed)*:
  `textures/skies/stars` has only `_rt`, so ffa_ns_streets' sky is its
  stars on every side, dark in a recording of the original where the
  grey box showed in Reluva's. The sky shader's stages
  are the cloud layers, drawn over every side but the bottom. Their
  texture coordinates come from where each direction meets a dome
  `cloudHeight` (default 512) above the camera on a world of radius 4096:
  the arc cosines of the normalized hit point's x and y.
- **Fog:** a surface in a fog volume gets a last pass of the volume's
  `fogParms` colour, more opaque with depth along the view, fully at its
  distance. As the original's, when the eye is outside the volume the fog
  thins towards the volume's surface (its plane). Jedi Outcast's engines
  choose which shaders get the pass by their sort (jk2sp.exe 0x47f9ea,
  jk2mp.exe 0x48fe03): one sorting as opaque or before, drawn where the
  surface is (depth equal); else one with `surfaceparm fog`, drawn over
  it; any other (glass, glows, most effects) none *(confirmed)*. Elite
  Force's engines choose the same way, when a shader is made
  (`stvoyHM.exe` 0x468361, `stvoy.exe` 0x4591c0) *(from the code)*.
- **Pictures** (menus, the HUD): the two calls differ only for a name
  without a script. Registered with `R_RegisterShader`, its image keeps
  its mipmaps and texture detail and repeats; with
  `R_RegisterShaderNoMip`, it has neither and is clamped. A name with a
  script takes its mipmaps and texture detail from the script's
  `nomipmaps` and `nopicmip` whichever call registered it: jk2sp.exe's
  R_FindShader reads the flag only once no script is found (0x47a8d6)
  *(confirmed)*. So the datapad's Force bar (`gfx/hud/background_f`),
  whose `static4` stages have neither keyword, is drawn halved and
  shrinking through mipmaps, softly. A name's first registration
  decides, as the renderer keeps the shader it made then *(inferred,
  from Quake III's GPL source)*.
- **Autosprites:** `autosprite` surfaces are rebuilt as they're drawn,
  each quad facing the camera round its middle; `autosprite2` quads turn
  about their long axis (the fire shaders). They work in mirrors too. On
  a model the view's axes are first taken into the model's own, against
  its axes as placed *(inferred, from Quake III's GPL source; no shipped
  model uses one)*.
- **Text** (`deformVertexes text0` to `text7`): the surface is replaced
  by a line of letters standing on the quad its first four vertices make
  (jk2mp.exe 0x48a670) *(from the code)*. Each letter is half the quad's
  height high and three quarters of that wide either side of its middle
  (so 1.5 times as wide as high, end to end), the line centred on the
  quad's middle and running along the first normal crossed with down;
  each is a 1/16 cell of the stage's image, 16 rows of 16 characters by
  character code, its vertices white, its normal facing back along the
  view; a space only moves on. The fifth letter picks the string: `0`
  to `7`, anything else 0 (0x48ef75). Which strings differ by program:
  - Jedi Outcast's multiplayer takes them from the view: its `refdef_t`
    goes on past the 112 bytes with eight strings of 32 characters, which
    `R_RenderScene` copies (0x487f84) and the deform reads (0x48a8d9). An
    empty one draws nothing. What the shipped client game puts there
    isn't known; no shipped shader shows it.
  - Elite Force (every release: stvoyHM.exe 0x47c018, stvoy.exe
    0x46a016, the Expansion's 0x464da6) and Jedi Outcast's single player
    (jk2sp.exe 0x47a8dc, 1.03 0x478d6c) write "Raven Software" for all
    eight; their views have no strings.
- **`GL_SRC_ALPHA_SATURATE`** (min(source alpha, 1 − the frame's alpha))
  is read only as a stage's source factor; as its destination's, as any
  name not known, it's `GL_ONE` (jk2mp.exe 0x48dd6a, 0x48de80)
  *(from the code)*. No shipped shader uses it, nor text.
- **Portals and mirrors:** as the original's renderer. The view from a
  mirror's reflection, or a portal's camera, is drawn first inside the
  surface's shape (marked in the stencil) and clipped at its plane; then
  the surface and the main view. A stage's `alphaGen portal <range>`
  makes it see-through near and solid from that far off, and the view
  through it is drawn only within that range *(published, the GPL
  Quake III source)*. See [idtech3.md](../README.md) (Renderer).

## In Reluva

Autosprites and text are rebuilt on the CPU each frame
(`render/facing_quads.cpp`), for the level and for models. The original
lays text over each run of surfaces it draws together (one shader, one
entity, one fog) as one, so only the first surface of a run gets its
letters; Reluva gives each surface its own *(inferred, from Quake III's
GPL source's batching)*.
`projectionShadow`, the shadow mode 3 shader, is drawn for Jedi Outcast:
each opaque surface of a model flagged with a shadow plane (render flag
0x100, its height at 24 in single player's `refEntity_t`, 120 in
multiplayer's) and not in the level's fog is drawn again in it,
flattened along the model's light onto the plane, in the model's own
space with the world's up as the ground's normal and the light bent up
to at least 0.5 along it (jk2sp.exe 0x4747b4, 0x46759a, 0x45b64e; the
deform 0x480860; jk2mp.exe 0x477f38, 0x4840b8, the deform 0x490d80)
*(confirmed)*. The light is the entity's direction from the light grid,
turned into the model's space: once the grid has given it (0x470e04),
the entity's lighting normalizes it and keeps its dot product with each
of the entity's axes in its place (jk2sp.exe 0x470631, jk2mp.exe
0x480823), so a shadow falls the same way in the world whichever way the
model faces *(from the code; seen against the original's screenshots in
kejim_post, December 2026, where reading it unturned had turned the
player's shadow about half a turn)*. Side by side with the original
(December 2026), Jedi Outcast's modes 2 and 3 fall the same way and in
the same shape in single player's `kejim_post`, and in multiplayer;
in first person, holding a gun, both games show only mode 1's blob
under the player, neither a volume nor a flattened body *(seen; why
the body casts none there isn't traced)*. That includes the player's own body in first person, which
isn't drawn but whose shadow is: only mode 2 leaves it out (0x474768,
0x477ebf) *(from the code)*.
Reluva does it with one matrix before the model's placement rather than
moving each point.

Shadow mode 2's stencil volumes are drawn for Jedi Outcast too, as
`jk2sp.exe` builds them. A model flagged with a shadow plane (0x100),
not in the level's fog, and neither 0x40 (no shadow) nor 0x8 (depth
hack), has each opaque (sort 3) surface of fewer than 500 points added
again with the stencil shadow shader, sort 19 (0x474770, 0x467533; the
shader 0x4802a9); the player's own first-person body casts none.
Multiplayer's renderer does the same (0x477ecc, 0x484082; the shader
0x490763; the volumes 0x490940 on) but, as Quake III's, needs no shadow
plane: every model casts. Its renderer reads `cg_shadows` itself
(registered at 0x47f696, default 1), and at each view puts 2 back to 1
unless `developer` is set (0x46d57e), so volumes are a developer's
setting there. Each triangle
faces the light when its normal, (b−a)×(c−a), points the light's way;
each edge of a facing triangle that no other facing triangle has the
other way round (each point keeps at most 32 edges) is drawn out 512
units away from the light as a quad, with no caps (0x480470, 0x480300,
0x480340). The light is mode 3's, in the model's own space. The quads are drawn into the stencil, adding
where their faces towards the eye pass the depth test and taking away
where their back faces do (the culling swapped in a mirror); then, once
the view's surfaces are drawn, where the stencil isn't 0 the picture is
multiplied by 0.6 (0x480750, called at 0x45c9f3, the stencil cleared
each view at 0x45c5cc). A mirror's or portal's view has them too: the
player's own body, left out in first person, casts where a mirror shows
it, as the original leaves out only its "personal" model, which a
portal's view has none of (0x474768) *(from the code)*. Reluva counts
in the stencil's low six bits (up to 63, where the original's goes to
255), its mirror and sky marks above them, clears the count itself
before the volumes, and in a mirror's view darkens only inside its
mark *(seen running in reluva-viewer: yavin_final's mirror shows the
player shadowed; not compared with the original)*.

Elite Force's renderers have Quake III's shadows, both modes drawn
likewise. They read `cg_shadows` themselves (`stvoyHM.exe` 0x45402a,
`stvoy.exe` 0x44495f; default 1), with no reset to 1. An MD3 or MDR
model with no fog adds each surface whose shader sorts 3 again: in mode
2, unless it's the player's own "personal" model or flagged 0x48 (no
shadow, depth hack), with no shadow plane needed; in mode 3, when it's
flagged 0x100 (`stvoyHM.exe` 0x478619 on, the MDR's 0x477b10 on;
`stvoy.exe` 0x465e88 on). The volumes are built as above (0x479380:
under 500 points, 32 edges a point, 512 units), their marker shader
sorting 14 (0x468892; `stvoy.exe` 0x459604), and darkened by 0.6
(0x4796d0). The deform is Quake III's, as Jedi Outcast's (0x4797e0)
*(from the code)*; not compared with the original.

`reluva-tool idtech3 shader-check <game folder>` lists
what a game's scripts use that isn't handled, including directives the
parser doesn't know (game additions).

Surface sprites (`render/surface_sprites.cpp`, used by the world
renderer) are placed once as the level loads, on the level's own
surfaces (not doors' and lifts'), and each frame those within reach of
the eye are turned, swayed and faded. Where they differ from the
original's:

- Each sprite's place, size, flip, lean and fade point come from the
  original's table of 256 random numbers (jk2mp.exe, 0x4ead20), walked as
  it walks it: from a place in the table (the low byte of the sum of the
  triangle's corners' x and y) by a step (the low byte of corner 1's x,
  corner 2's y and corner 3's z, made odd and at least 3), each sprite's
  cell on a grid spaced by the density over Quake III's fast inverse
  square root of the triangle's area (`Q_rsqrt`, 0x4339e0, whose small
  error sets how many cells there are). As the GPL source has it,
  vertical sprites draw both their cell's draws before checking them,
  oriented ones check each as drawn and step once more after the fade's
  draw, and effects find a new spot each life from the time. jk2mp.exe's
  three routines read the same table, make the step odd (0x496615,
  0x49738f, 0x497c51), cut floats to bytes with `_ftol` and space by
  `Q_rsqrt`; the order of their draws wasn't traced. So sprites stand where the
  original's do, save where the original's sums, in the x87's longer
  floats, round otherwise (a point right on a triangle's edge), and on
  curves, which Reluva cuts into triangles its own way.
- On curves, sprites are placed on the original's triangles: the grid
  turned on its side when taller than wide, each row reversed
  (`R_SubdividePatchToGrid`'s flip), each square's two triangles with
  their corners in the original's order (`RB_SurfaceGrid`). Far off,
  the original leaves out rows and columns of a curve, and the sprites
  stand on what's left, so they move as the eye does; Reluva's do the
  same, as Reluva draws the curve itself ([bsp.md](bsp.md), "Curves'
  detail by distance"). Each row and column keeps the error the original's subdivision
  gives it (jk2mp.exe 0x472a60: 1 over how far the curve strayed from
  straight where it was cut, set where the run's middle is, or where a
  cut's middle goes, and never moved along as columns are added, so a
  middle cut again is left at 0 and always drawn); stitching gives an
  added one the error of the other patch's row or column through its
  point. Each view keeps those whose error is no more than
  `r_lodCurveError` (250, kept between runs; `jk2mp.exe` takes one
  under 0 as 0) over how far the curve's
  group is in front of the eye past its radius, at least 1
  (`LodErrorForVolume`, 0x4942e0; RB_SurfaceGrid, 0x493f50), and the
  sprites for that set are placed the first time a view needs them. No
  shipped level has sprites on a curve (they're all on flat surfaces of
  four Yavin levels), so this matters only for mods' levels.
- The wind is Jedi Outcast's renderer settings', as its
  `R_SurfaceSpriteFrameUpdate` works it out once for each frame's time:
  `r_windSpeed` blowing towards `r_windAngle`, damped towards each change
  by `r_windDampFactor` per 50 ms, gusting every `r_windGust` seconds or
  more (the gaps and strengths random: the engine's `flrand`, jk2mp.exe's
  `Q_flrand` on the seed its weather shares, 0x495dab, and jk2sp.exe's
  over `rand()`, 0x488412; `raven/random.h`), and
  `r_windPointForce` pushing grass within 750 units of `r_windPointX`,
  `r_windPointY` away and down. Grass leans with it and bobs; effects
  drift along it over their lives. Weather sprites show as much as
  `r_surfaceWeather` says (their density divided by it), none at 0.
  jk2sp.exe and jk2mp.exe register all of these with no wind and no
  weather (`r_windDampFactor` 0.1), as Reluva does. Rain and snow set them
  while they fall, in both programs
  ([../games/jk2/systems/weather.md](../games/jk2/systems/weather.md)).
- With a field of view narrower than the first ordinary one drawn
  (between 50 and 135 degrees), sprites reach farther: their fade
  distances times the tangent of half the first's over the tangent of
  half this one's.

## Sources and checks

Every Quake III directive is parsed and drawn, except those listed at the
end. The retail Elite Force maps look as in the original, and
`shader-check` finds **no directive outside Quake III's set** in Elite
Force's shaders: 1872 in 1.0, 1891 in 1.2, 2059 with the Expansion Pack.
All are drawn but `deformVertexes projectionShadow` (1, the original's
shader for r_shadows 3's projected shadows); autosprites (in 1.2, 2:
`textures/scavenger/fire1` and `fire2`; the Expansion Pack adds
`textures/singularity/flare_red` and `flare_blue`), all on the level's
surfaces; `deformVertexes normal` (2, the CTF flags) as below.

Jedi Outcast's 1187 shaders (1.02a) use 18 directives Quake III doesn't
have, as the GPL Jedi Outcast renderer reads and draws them:

- **Drawn:** `oneshotAnimMap` (31) and `clampAnimMap` (1), animMaps
  whose frames play once and then hold the last, or are clamped as
  `clampMap`'s. In single player an entity can pick any animMap's frame
  itself: with render flag 0x20000 its skin number is the frame (a
  one-shot's held at its last), not the time (jk2sp.exe 0x4781f3 in
  1.02a, 0x476683 in 1.03) *(confirmed)*. The test reads the entity
  being drawn, whatever its model. The client game sets it on
  kejim_post's coolant pipes (`*43`, a `func_usable` with `endframe 1`;
  `textures/kejim/pipe3`, `animMap 2` between the coolant and black),
  which stay lit on their first frame in a recording of the original
  where the time would blink them. It sets it too on the ammo and shield
  floor units' MD3s (ns_starpad by -478 -718 -657): their glows
  (`models/items/a_pwr_converter`, `a_shield`: `animMap 2` between the
  glow and black, under an `rgbGen wave`) blink at the wave's own rate
  in a recording of the original, 0.5 s for the ammo unit and 0.67 s
  for the shield's, with no black half second.
  Multiplayer's renderer has no such flag (jk2mp.exe 0x48c1e5); Reluva
  reads it on brush entities, MD3s and Ghoul2 models; surface sprites (`surfaceSprites` and its `ss*` options,
  41 shaders; next section); `videoMap` (13), a stage showing a RoQ video
  (`video/<name>.roq`, [roq.md](../../../common/video/roq.md)) on a loop,
  silent, from when it's first drawn. Without its video, the stage and
  every stage after it are left out, as the original's: its cinematic
  player can't open the file (`CIN_PlayCinematic` gives −1), so the stage
  has no image and is made inactive, and the finished shader keeps only
  the stages before the first inactive one (`GeneratePermanentShader`);
  nothing left, nothing is drawn. 9 of 1.02a's 13 name videos the release
  doesn't have at all (lightspeed, Kyle rummaging, Morgan's four, a CTF
  test), each its shader's only stage, so neither the original nor Reluva
  draws those shaders; the other 4 (the opening logos, Mon Mothma's
  three) play.
- **Read, nothing to draw:** `notc` (12) keeps the shader's textures from
  being compressed, which Reluva never does; `lightColor` (2) only the map
  compiler reads; `sun` (11, sky shaders) sets the direction light falls
  on models from in a level without a light grid, which none of Jedi
  Outcast's levels lacks.

The rest are Quake III's, drawn as above: `deformVertexes autosprite` (4,
flares), `projectionShadow` (1, not drawn).

### Raven's surface sprites

A stage with `surfaceSprites <type> <width> <height> <density>
<fadedist>` isn't drawn over its surface: its image is drawn as small
quads scattered over the surface's triangles (grass, ferns and vines on
Yavin's levels, bubbles, rain splashes), after the shader's other stages.
Only a shader's second stage on can be one. The options, each on a line
of its own in the stage (a value out of range is ignored):

| Option | Meaning |
|---|---|
| `surfaceSprites vertical\|oriented\|effect w h density fadedist` | the type; size in units; about how far apart; where they begin to fade (at least 32). Resets the options below |
| `ssFademax d` | where they're gone (past fadedist; default fadedist × 1.33) |
| `ssFadescale s` | how much wider they grow as they fade |
| `ssVariance w h` | up to this much bigger (1 = double), each its own, width and height by the same draw |
| `ssHangdown`, `ssFaceup`, `ssAnyangle` | which way: hanging under a ceiling (vertical), lying flat a unit above the surface (oriented, effect); only the first given counts |
| `ssWind s`, `ssWindidle s` | how far they lean in the wind, how far they sway with none (`ssWind` sets both unless `ssWindidle` came first) |
| `ssVertskew s` | a lean of its own each, up to s × its height |
| `ssFXDuration ms`, `ssFXGrow w h`, `ssFXAlphaRange a b` | an effect's life, how much it grows over it, its alpha from start to end |
| `ssFXWeather` | an effect shown only while it rains or snows |

- **Where they stand.** On triangles whose corners all face up (normal's
  z at least 0.5; for flat ones 0.99; for hanging ones down, z at most
  -0.5). Each triangle is cut into a grid of cells, `density` divided by
  the square root of its area seen from above; a sprite stands somewhere
  in each cell, dropped if that's outside the triangle.
- **Vertical** sprites stand `height` up from the point (or hang down),
  turned about their height to face the camera, each a little off it in
  one of four ways in turn (10 and 30 degrees either side), the far top
  corner pushed a fifth of the width back; their tops sway in a small
  circle, `height × windIdle × 0.075` across, at `(x + y) × 0.02 + time ×
  0.0015` radians (time in milliseconds). **Oriented** ones face the
  camera wholly. **Effects** are oriented ones that live `ssFXDuration`
  each, starting at their own times, standing somewhere else in their
  cell each life, growing by `ssFXGrow` and fading through
  `ssFXAlphaRange` (in then out, when they fade to nothing from a size of
  their own).
- **Fading.** Each corner's nearness is 1 at fadedist and 0 at fademax,
  by its squared distance from the eye; a sprite's, its corners' by its
  place; each fades out from its own point in the last part of the range
  (250 units' share of it, or all of it if the range is shorter), so a
  field thins out rather than ending in a line.
- **Light.** Grey, the surface's vertex colour's blue at the point; half
  as strong around a mid-grey when the stage adds its light (`GL_ONE
  GL_ONE`), which then fades by brightness instead of alpha. Half are
  drawn mirrored; both sides show.

Sources: the Quake III Arena shader manual id Software published for map
makers, and the GPL Quake III Arena source (`code/renderer/tr_shader.c`)
for how the engine reads it; Raven's directives as the GPL Jedi Outcast
renderer reads and draws them (`tr_shader.cpp`, `tr_shade.cpp`,
`tr_surfacesprites.cpp`, `tr_image.cpp` for `noTC`, `tr_light.cpp` for
the sun). Surface sprites: a unit test places and draws them on a made-up
floor; Yavin's levels were looked at in `reluva-viewer`, not yet against
the original.

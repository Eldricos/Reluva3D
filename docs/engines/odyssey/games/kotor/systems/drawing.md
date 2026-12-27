# Knights of the Old Republic: drawing

> **Status:** partial · **Code:** `src/engines/odyssey/render/scene.cpp`, `src/graphics/gfx3d.h` · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

The game draws with OpenGL 1.x and its extensions of the time. Rooms are
lightmapped; characters are skinned; shiny surfaces reflect a cube map,
some through a normal map; shadows are stencil volumes; fog is by distance
from the eye. Much of the vertex work is done by GPU programs that
`swkotor.exe` carries as text, which say what each kind of mesh does at
its vertices.

## How it works

### The OpenGL extensions

The program tests 29 extensions at start-up
([OpenGL's extensions](../REVERSE_ENGINEERING.md#opengls-extensions)),
among them the vertex programs of ARB and NVIDIA; NVIDIA's register
combiners and texture shaders and ATI's fragment shaders, for how
textures combine on each maker's cards; cube maps; the DXT textures;
two-sided stencil, for shadow volumes; and fog coordinates. How it picks
among them isn't traced.

### The GPU programs

45 programs lie as text in `swkotor.exe`'s `.data`, from `0x784998` to
`0x7988ab`, each ended by a NUL ([the vertex
programs](../REVERSE_ENGINEERING.md#the-vertex-programs)): one fragment
program (`!!ARBfp1.0`), 18 vertex programs for `GL_ARB_vertex_program`
(`!!ARBvp1.0`) and 26 for `GL_NV_vertex_program` (`!!VP1.0`), each of
those 26 with a comment naming its kind. The ARB programs do the same
work as NV ones, with the matrices from OpenGL's state instead of the
constants, step for step *(inferred)*. The NV programs use these
constants:

| Constants | What they hold |
|---|---|
| `c[0]` to `c[3]` | The model, view and projection matrix, a row each |
| `c[8]` to `c[11]` | The model and view matrix (to eye space) |
| `c[12]` to `c[15]`, `c[17]` | Each program's own: a light's place, the eye's, attenuation, a constant colour |
| `c[16]` | `z`: what a bone number is scaled by; `w`: 1 |
| `c[18]` on | The bones: three rows each (the ARB programs take 51 rows, 17 bones) |
| `c[20]` to `c[22]` | The shadow and fog programs': a light, lengths, a plane |
| `c[90]` to `c[92]` | Rows turning a direction in eye space to the cube map's |

What the programs do, by the kind each names:

- **Skinned animations** (10 NV programs, and the 8 ARB ones with bones): each vertex has four weights and
  four bone numbers, the numbers in its secondary colour, each times
  `c[16].z` to give its first row. The place, and where a mesh is
  bump-mapped its tangent, bitangent and normal (texture coordinates 4 to
  6), are each the weights' sum of the bones' rows times them. Skins are
  done on the card, not by the processor.
- **Bumpy-shiny** (`0x78fc40`): the tangent, bitangent and normal are
  taken to eye space, then by `c[90]` to `c[92]`, as three rows of
  texture coordinates 1 to 3, with the vector from the eye in their
  fourth parts. That's the form `GL_NV_texture_shader`'s reflection into a
  cube map through a normal map takes, so the cube map is reflected off
  the normal map's normal, turned by `c[90]` to `c[92]` *(inferred)*. The
  colour is the constant `c[15].x`.
- **Light and half-angle vectors in tangent space** (4 programs,
  `0x790d40` to `0x7918e8`): the direction to a point light (`c[12]`) and
  the half-angle vector with the eye (`c[13]`), each in the vertex's
  tangent frame, for a per-pixel light on a normal map; the light fades as
  1 / (`c[14]` . (1, d, d²)), d the distance.
- **Standard** (8 programs, two of them skinned as above): the place
  and the texture coordinates, passed on; some with fog factors of their own, linear between
  `c[17].x` and `c[17].y`, or a light's coordinates in a projected texture
  (`0x797cb0`).
- **Fog output** (`0x7922d0`): a colour `c[21]` by how far along the fog
  is, linear between `c[20].x` and `c[20].y` and clamped by `c[22]`, for
  a pass of fog drawn over what's there.
- **Shadow** (`0x791f20`, and the directional one at `0x797fa8`): the
  vertices of a shadow volume, those marked in their first texture
  coordinate pushed away from a light (`c[20]`) by the lengths in `c[21]`,
  and stopped at a plane (`c[22]`).
- **Bumped out** (`0x797a88`, and the ARB one at `0x78e400`): the place
  pushed out along the normal by `c[12].x`, in one colour, `c[12].w`: a
  shell over a mesh *(inferred)*.

Every program but those for shadows gives the fog coordinate as the
distance from the eye, not the depth along the view, so fog is round the
eye.

The fragment program (`0x784998`) reads a rectangle texture and looks
each of its red, green and blue up in a 1D texture of its own, adding the
three: a remapping of each colour, for the whole frame *(inferred)*.

### Cube maps

In `swkotor.exe`: `0x423f57`. A compressed cube map's faces go to
OpenGL as they're stored, the first to `GL_TEXTURE_CUBE_MAP_POSITIVE_X`
and each after to the next target (`0x4241a0`): +x, −x, +y, −y, +z, −z,
each face's rows from its first texture coordinate t of 0, as OpenGL
takes them. All 189 of the game's are DXT5
([cube maps](../formats/tpc.md#cube-maps)). An uncompressed one's first
two faces swap (the table at `0x784b50`: 1, 0, 2, 3, 4, 5), but the game
has none. Which way up the world is in a cube map's faces, before
`c[90]` to `c[92]` turn it, isn't traced: the game's cube maps are near
alike all round, and don't show it.

### A reflection's share

In a screenshot of the original (US 1.0, the Endar Spire's bunk room
`end_m01aa` as the player first has control, taken by a person, not
kept), the floor is smooth and nearly matte. Its texture, `lhr_flr01`,
names the cube map `CM_Endar` and has an alpha of 0.89 on average
*(seen, not traced)*. Reflected by the texture's alpha, the same view in
the data viewer takes bright, cloudy patches the screenshot hasn't, so
the share isn't the alpha. By one minus the alpha, about a tenth on this
floor, and with no reflection, the two views look alike.

Four more screenshots (1280 by 960, shadows on, soft shadows, frame
buffer effects and anti-aliasing off) settle it for metal. A Sith
soldier's armour, `N_SithSoldier03` with `CM_BareMetal`, is near black
in them: about 20 to 30 of 255 on the helmet and chest. Its texture's
colour is a dark grey and its alpha 0.55 on average; the cube map's
colour is about (41, 36, 28). Added over the texture by one minus the
alpha, the viewer's armour is silver; mixed in by it, the texture by
its alpha and the cube map by the rest, it's black with a dull gold
sheen, as in the screenshots. On the corridor's floor too the mix comes
nearer: its mean is (58, 71, 89) in the screenshot, (71, 81, 95) mixed
and (78, 89, 105) added *(seen, not traced)*. How the card combines
them isn't traced.

### What lights a door

The program imports `glLightfv`, `glLightModelfv` and `glMaterialfv`
from OpenGL, but no instruction reads their import slots
(`0x99a798` to `0x99a914` hold OpenGL's; the first read is `0x99a918`),
and no `push` hands them `GL_AMBIENT`, `GL_DIFFUSE`, `GL_POSITION` or an
attenuation: how it reaches them, or whether it lights on its own, isn't
traced *(from the code)*.

In the same screenshot, the door `dor_lhr01`, whose texture `lhr_dor01`
is a dark grey (83 of 255 on average, its light panels about 110 to
134), shows its light panels at about 112: lit nearly to white. The
rooms' lights near it are white, of radius 2 to 12, and every object in
the module is within the radius of one to four of them *(seen, not
traced)*. None of those lights is marked as affecting dynamic objects
([mdl.md](../formats/mdl.md#lights)), so that mark isn't what lets a
light reach a door *(seen, not traced)*.

## In Reluva

The data viewer (`src/engines/odyssey/render/scene.cpp`) draws rooms
lightmapped and skins on the processor, from the same bones and weights.
A texture whose TXI names a cube map, by `envmaptexture` or
`bumpyshinytexture`, is drawn opaque and then reflects it in a pass
added over it, through the normal map its `bumpmaptexture` names for
bumpy-shiny (`SceneModel::reflect`, with the shared renderer's
`Renderer3D::createCubeTexture` and `gfx::Shading::reflection`). The
cube map's faces go to the renderer as the game gives them to OpenGL,
its directions taken as the world's *(guessed: `c[90]` to `c[92]` aren't
traced)*. The reflection is mixed in by one minus the texture's alpha,
over a texture drawn whole, as [the screenshots](#a-reflections-share)
show *(seen, not traced)*: the pass carries the texture's alpha, and
what was drawn is kept by it. Over a blended texture, whose alpha is
how much of it shows, it's added by one minus the alpha *(guessed)*. M
on the model and area pages changes it to added by one minus the
alpha, added by the alpha, or none, to compare. A normal map's
green is turned over, as the viewer's texture v runs the other way from
the game's *(guessed)*.

The area page starts where the player comes in, at module.ifo's
`Mod_Entry_X` to `Mod_Entry_Z` facing `Mod_Entry_Dir_X` and `_Y`, at a
person's eyes, 1.7 above *(guessed)*; B looks down from above.

Doors, placeables and creatures, which have no lightmaps, are lit by
the area: the ARE's `DynAmbientColor`, red in its low byte as in
Neverwinter Nights' areas *(published)*, and the four of the rooms'
lights that light most a point a metre above where each stands, by
colour times multiplier and by `1 - (d / radius)²`; an ambient-only
light adds to the ambient instead (`Area::lightingAt`) *(guessed)*. A
light hardly fades inside its radius: so drawn, the
[door](#what-lights-a-door) comes to about 100 where the screenshot has
112, against 45 by the renderer's plain fall-off *(guessed)*. The
door's grey comes out a little blue where the screenshot's is neutral,
by either byte order for the ambient, so the colour stays open.

The fog is the ARE's: `SunFogOn`, then `SunFogNear`, `SunFogFar` and
`SunFogColor`, or the `MoonFog` fields where `IsNight` is set
*(guessed)*: no area of the game sets `IsNight`. 65 of its 117 areas have the fog on, such as Korriban's tombs
(far 33 to 55), Kashyyyk's forest floors and Manaan (near 60, far 550).
A colour's low byte is read as red, as for `DynAmbientColor`
*(published)*; the colours don't settle it, Manaan's `0xFCD7C5` coming
out a sky blue so but Dantooine's `0xA9AAD6` a pink. Lightmapped meshes are drawn in one
pass with their lightmap (the shared renderer's `kLightmap`), so the
fog comes after it, and what's past the rooms is cleared to the fog's
colour *(guessed)*. The renderer's fog goes by the depth along the view
where the game's programs [go by the distance](#the-gpu-programs), so
the sides of the view are a little less fogged than the game's. F on
the area page turns the fog off.

Grass grows in the 16 areas whose ARE names a `Grass_TexName`, such as
Dantooine's plains, Kashyyyk's forest floor and Manaan's sea bed: on
each walkmesh face whose `surfacemat.2da` row has `grass` 1,
`Grass_Density` upright squares a square metre, `Grass_QuadSize` across
and high, each turned at random and showing a quarter of the texture,
picked by `Grass_Prob_LL`, `_LR`, `_UL` and `_UR` (`Area::growGrass`)
*(guessed)*. It's lit by the area's ambient doubled, as `Grass_Ambient`
and `Grass_Diffuse` are 0 in every area *(guessed)*, and G turns it off.

Water is a reflecting texture over a moving bump map. 14 of the TGAs in
`textures.bif`, such as `lma_water01b` and `lma_oceanbmp`, are 256 by
256 grey height maps whose TXI says `isbumpmap 1`, a `bumpmapscaling`
from 0.1 to 1.5, and `proceduretype cycle` in 8 by 8 frames at 30 a
second *(seen, not traced)*. The water textures name them: Manaan's sea
`LMA_ocean` by `bumpmaptexture` beside `envmaptexture CM_mansea`, the
others beside `bumpyshinytexture`, most with a `wateralpha` of 0.2 to 1.
The viewer makes each height map's frames into normal maps, by their
slopes within the frame times `bumpmapscaling` *(guessed)*, plays them
at their `fps`, left to right then down *(guessed)*, under the
reflection, and draws water whose `wateralpha` is under 1 seen through
by it *(guessed)*. Every animated sheet's frames are textures of their
own, as a mesh's coordinates past 1 would otherwise run on into the
next frame; the plain sheets, 121 in the packs, are played the same
way.

Emitters are drawn from their controllers, whose names are the
program's ([mdl.md](../formats/mdl.md#controllers)), the animation
playing's over the model's, as with a node's place. How the game moves
and draws its particles isn't traced, so this is the viewer's reading
of the names *(guessed)*:

- **Birth:** a `fountain` gives birth at `birthrate` a second, each
  particle living `lifeExp` seconds, from a square `xsize` by `ysize`
  centimetres; a `single` keeps one particle where it is; `explosion`
  and `lightning` aren't drawn yet.
- **Motion:** a particle leaves along the emitter's z, within half of
  `spread` radians of it, at `velocity` and up to `randvel` more, in
  metres a second, pulled down by `grav` and slowed by `drag`.
- **Look:** a square facing the camera, `sizeStart` to `sizeEnd` across
  (`_y` up, or the same), its colour and alpha from start to end, through
  the mid values at `percentMid` where there are any; its frame of the
  texture's grid (the header's x and y grid) from `frameStart` to
  `frameEnd` at `fps`, round again. `lighten` adds it, `punch-through`
  cuts it out, `normal` blends it; one with no texture isn't drawn.
- **Limits:** at most 200 particles an emitter, seeded by its node, and
  a model's particles are shared by every place it stands.

So drawn, `plc_firepit` burns and `plc_smoke` drifts. Two emitters' textures,
`fx_lsabre01` and `lkofx_ripple2`, are in none of the game's archives,
so those emitters in four areas aren't drawn *(seen, not traced)*.

A lightsaber's blade is drawn from its saber meshes' first two columns
in each half, three quads from the centre line out to an edge, with
their own texture coordinates
([mdl.md](../formats/mdl.md#lightsaber-meshes)); the file's faces
aren't used. Its trail isn't drawn: the game's moving of the other
columns isn't traced *(guessed)*. The blade texture, such as
`w_lsabreblue01`, is a round glow and adds, so the planes make the
blade's halo and its rounded ends.

Dangly meshes are drawn at rest. In Neverwinter Nights they swing as the
model moves *(published)*, and a creature standing still is at rest, so
their sway waits for characters that move. The fragment program's
remapping isn't drawn yet.

Shadows are drawn as stencil volumes, the game's way, though how it
builds and draws its own isn't traced. What the game's files say:

- **Which meshes cast:** a mesh's shadow flag (offset 311). Characters'
  models have many flagged meshes that aren't drawn: in a sample of 180
  models, 825 of the creatures' 1,079 flagged meshes are hidden, so
  likely made only to cast *(seen, not traced)*.
- **Which lights:** a light's shadow flag (offset 80), set in 67 of a
  sample's 109 room lights *(seen, not traced)*.
- **The sun and moon:** no area turns on `SunShadows` or `MoonShadows`;
  `ShadowOpacity` is 205 in 91 areas and 50 in the other 26
  *(seen, not traced)*.

So the viewer *(guessed)*:

- **Casts from creatures only,** from the strongest of their lights
  with the shadow flag. Doors cast onto themselves, and nothing says
  they or placeables cast at all. Where a model has hidden casting
  meshes, only those cast: they're coarser, and the shadows look the
  same from a third of the triangles.
- **Builds the volume on the processor:** a closed prism for each
  triangle of a casting mesh that faces the light, from 2 cm behind the
  triangle away from the light to 5 cm under the creature's feet (the
  shadow program stops its vertices at a plane), at most 20 m long.
- **Counts the prisms in the stencil** (`StencilMode::kVolume`) after
  the rooms, doors and placeables but before the creatures, so that
  creatures don't darken themselves or each other.
- **Keeps `ShadowOpacity` of 255 of what they cover** (`kShadowed`), as
  the screenshots below show.

Lit 2.2 m above the floor, end_m01aa's soldiers cast long shadows
across it. In the person's screenshots of the first US 1.0 they had, no
creature casts one, and the setting changed nothing they could see. In
two of the Steam release, of the corridor with shadows on and off, the
player casts one: long, sharp-edged, from the boots away from the
corridor's lights, the floor in it about 87 of 255 against 108 beside,
some four fifths, as `ShadowOpacity` 205 of 255 keeps. Trask, a step
ahead, casts one the same way *(seen, not traced)*. So the shadow keeps
that share of what's under it, and creatures other than the player
cast too, as the viewer has them. Why the first install drew none is
open. H turns the shadows off. The volumes run to 130,000 to 270,000 vertices a frame
in the areas tried; the nearest creatures cast first, up to 300,000, as
some 800,000 crashed Mesa's software Vulkan driver.

### Compared with the original

The Endar Spire's first rooms, `end_m01aa`'s bunk room, the corridor
past its door and the room beyond, drawn by the area page and set
beside the person's five screenshots: the rooms, their lightmaps,
doors, the fallen panels, the droids and the creatures' models and
textures match. What doesn't:

- **The steam** by the corridor's droid is a wide cloud in the
  original and a faint wisp in the viewer: the emitters' sizes and
  counts are guessed.
- **Where creatures stand:** the Republic soldiers start on their feet
  in the third room, and a cut-scene, before the player has control
  there, brings Sith soldiers through its far door to kill them. The
  viewer places them as the GIT does, which waits for the script
  machine (phase 6).

## Sources and checks

- **Where the facts come from:** `swkotor.exe` of US 1.0: its GPU
  programs' text at the addresses given, and the cube map upload at
  `0x423f57` to `0x4241aa`.
- **How it was checked:** read only, but for a reflection's share, a
  door's light, the shadows and the first rooms, which were compared
  with a person's screenshots of the original.

## Open questions

- Which programs and combiners the game picks on each card, and how a
  texture's TXI chooses them.
- How the reflection and the texture combine on the card, which the
  screenshots show as a mix by the alpha; and over a blended texture.
- What `c[90]` to `c[92]` hold: which way the cube map turns with the
  view.
- How the program lights doors, placeables and creatures: through which
  calls, by which of the rooms' lights, and fading how with distance;
  which byte of the ARE's colours is red.
- Whether a night area takes its `MoonFog` fields, and what the game
  draws past the rooms in fog.
- How a saber's trail is drawn, and what its two numbers do.
- Whether every creature casts a shadow, or which; why one install
  drew none; how the game builds the volumes,
  which meshes and lights cast them, how far they reach, and how
  `ShadowOpacity` darkens.
- How the game moves, sizes and draws its particles; what `explosion`
  and `lightning` emitters, `detonate` and the control points do.
- How the game makes a normal map of a height map, and what
  `bumpmapscaling` and `wateralpha` do; whether `bumpmaptexture` beside
  `envmaptexture` bends the reflection as bumpy-shiny's does.
- Where the game puts its grass, how many squares, which way each faces
  and how it lights them; and how a dangly mesh's constraints,
  displacement, tightness and period make it swing.

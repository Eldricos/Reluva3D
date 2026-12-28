# Star Trek: Legacy: the data viewer

> **Status:** done · **Code:** `src/engines/stlegacy/pages/`, `src/engines/stlegacy/tools/pages.cpp` · **Checked against:** the English releases 1.0, 1.1 and 1.2, every file each page shows; the program's loaders in `Legacy.exe` 1.0 · **Confidence:** from the code unless marked

## Overview

`reluva-viewer` shows the game's files as Reluva's readers see them, a
page for each kind: the models, the chunk database's pieces, the
textures, the sprites, the fonts, the sounds, the music, the movies, the
object definitions and the maps. It isn't part of the game: the game
never shows its files this way, and nothing in it is the game's own
drawing. What each page shows is what the readers know of a file, and a
file they can't read, or one the program would refuse, is listed with
the reason rather than left out.

## How it works

What the pages follow of the program, each from its loaders:

### Models

- **The node tree.** A node's transform is three axis rows, then its
  position ([m3d.md](../formats/m3d.md#layout)); a mesh's vertices are
  in its node's space, and a node's place is its own transform, then its
  parent's, up to the root. Taken from the models themselves: the
  nacelles of a ship are placed by nodes with axes of −1, and only
  drawn through the tree do they sit either side of the hull
  *(inferred)*.
- **The axes.** The program sets its views up with Direct3D's
  left-handed matrices (D3DX's `LookAtLH` and `PerspectiveFovLH`,
  [running.md](running.md)), y up. A ship's name painted on its hull
  reads the right way round drawn so *(inferred)*.
- **The levels of detail** are the children of the node `geometry` named
  `lod<n>`, and the hardpoints the children of `hardpoints` (0x6d9848).
- **Texture coordinates** are used as the file has them, not flipped
  (0x58794e–0x587965); the normals of models before 2.03 are negated as
  they load (0x587861–0x587889).
- **A face group's texture** is its diffuse slot's, or, before 1.94, its
  mesh's first ([m3d.md](../formats/m3d.md#face-groups)), found as the
  program finds a texture
  ([game-files.md](game-files.md#reading-the-games-data)).
- **A chunk geometry file `<name><n>.m3d`** takes its materials from
  `<name>.m3d` (0x558f44): the viewer takes off the fewest digits from
  the end that leave the name of a file that exists.

### Fonts

A font is a sprite table `Font*.spr` whose sprite `pagea` names the
page's texture and its height, with two animations: an offset channel
`<x>_uv`, a key a character's place on the page, and a width channel
`<x>_w`, its width. Key *k* is character 32 + *k*, as the files' own
comments name them ([spr.md](../formats/spr.md)). Each character is
taken to advance the pen by its width *(guessed)*.

### Sounds and music

The sound effects are the `.wav` files, 16-bit PCM; the music the `.ogg`
files, Ogg Vorbis. Each is shown with the rows of `dbsound.csv` or
`dbmusic.csv` whose `FILENAME` is its name, in any case
([database.md](../formats/database.md)).

## In Reluva

`reluva-viewer <its name in the launcher>`, or `reluva-viewer <the
install>`. Tab moves between the pages, Esc leaves; on each, Left/Right
step through the files (PageUp/PageDown by ten, Home/End to the ends).
The status line says what the readers make of the file:

- **Models:** every `.m3d` but the chunk database's, drawn in 3D through
  its node tree. Where there's a GPU (Mesa's software Vulkan will do),
  each face group is drawn through the effect the program would pick for
  it, by the technique the Graphics Detail chosen picks (G steps from
  Low to Very High; [effects.md](effects.md#choosing-a-technique)):
  `diffuse` with `bump`,
  `specular` and `detail` for the maps it has (0x592e60), its lighting
  material's colours, lit by two lights of the viewer's (one where the
  software view's comes from, a dimmer one opposite), culled by its
  mesh's cull byte as its node's place turns it (0x569cc0); then the glow
  pass, `glow` where the group has a glow texture (its own, or its
  diffuse's `_Glow`) and `blackzfill` where it hasn't, and the bloom, by
  the game's post-process chain ([effects.md](effects.md#the-post-process-chain)).
  From Medium, the model casts its shadow on itself by a shadow map of
  its own, sized as the program sizes one by how big the model is on
  the screen and the level, drawn when its radius is 100 pixels or more
  (`g_fShadowReceiverCutoff`; [effects.md](effects.md#the-shadow-map)),
  by the brighter light. The status says the level, which effects drew,
  how many groups each, and the shadow map's size. Without
  a GPU, each face group with its diffuse texture and one light, in
  software. Either way `alpha` groups are blended (cut out in software),
  `additive` ones added. A/D and W/S turn about
  it, `+` and `-` go nearer and further. L steps through the levels of
  detail, then all of them; H shows the hardpoints (yellow), sprite
  nodes (cyan) and emitters (orange); N the node tree, Up/Down a node in
  it, ringed; T the textures or not. The status gives the version, the
  counts, the triangles drawn and the textures not found.
- **Chunks:** every chunk geometry file in `M3D/chunks/`, with its
  material file: its chunks, each group with its material's texture, and
  the materials listed. Groups of the program's default material, or of
  an index past the file's, are counted and drawn untextured. Where
  there's a GPU, each group goes through the effects as a model's does,
  by its material's textures and effect, at the Graphics Detail chosen
  (G), with the glows, the bloom and the shadow map.
- **Textures:** every `.dds`, `.tga`, `.bmp`, `.jpg` and `.png`. M steps
  through the mip levels, F the faces of a cube or the slices of a
  volume, A the picture blended over a checkerboard, its colours alone, or its
  alpha alone.
- **Sprites:** every sprite of every table, its texture with the
  sprite's rectangle marked and the sprite enlarged; T jumps to the next
  table.
- **Fonts:** each font's page, its characters in rows, and a line of
  sample text; `+` and `-` its size.
- **Sounds** and **Music:** each file's waveform and table rows. Space
  plays or stops it, A plays each as it's picked.
- **Movies:** every `.bik`, by Reluva's own Bink decoder
  ([bink.md](../../../common/video/bink.md)). Space plays or stops it with its
  sound, `.` steps a frame, R goes back to the first.
- **ODFs:** every object definition by its name, from `db.pak` and the
  loose files, as the program opens one: the files read, the includes
  not found, then the keys, the first winning. P shows the loose files
  alone; Up/Down scroll.
- **Maps:** every `.sol`: its objects placed from above (x across, z up),
  coloured by team, and the start slots numbered; beside it the
  description, the slots, the world's settings, the objects by team and
  how many of their definitions are found. O lists the objects instead;
  Up/Down scroll. Where there's a GPU, each object's model is drawn in
  its place through the effects, lit by the map's lights and shadowed by
  the others ([scene.md](scene.md)): the whole map, or with O the object
  at the list's top; A/D and W/S turn, +/- nearer, T textures, G the
  Graphics Detail, P the card. The status line adds the objects placed,
  the models, those in sight, the lights by kind, the shadow maps and
  their casters, and the frame's draws and passes.
- **The card:** on the Models, Chunks and Maps pages P steps through the
  card's pixel shaders, `ps_2_b`, `ps_2_0` and less, the techniques
  picked as on such a card; the status line names a card below `ps_2_b`
  and how many groups have no technique it validates, which aren't
  drawn.

`reluva-tool stlegacy pages <game folder> [page...]` steps every page,
or those named, through every file, a line each of what it shows, then
the counts; the game-files test's `viewer` step runs it
([TESTING.md](../TESTING.md#the-game-files-test)). `reluva-tool stlegacy
page <game folder> <page> [keys...] <out.png>` draws one page after the
keys given, without a window (`#<n>` picks the *n*th file). With `-gpu`,
each draws the Models, Chunks and Maps pages on the GPU, by SDL's
offscreen driver where there's no display, at the Graphics Detail
`-detail` names (`low`, `medium`, `high` or `veryhigh`; Low without), on
the card `-shaders` names (`ps2b`, `ps20` or `ps11`; `ps2b` without);
the `gpu` step runs `pages models -gpu`, the same at `veryhigh`, `pages
chunks -gpu -detail veryhigh`, the same with `-shaders ps20`, `pages
maps -gpu -detail veryhigh`, and one map among its objects (`page maps
#27 o down`, the camera nearer). `reluva-tool stlegacy bench <game folder> [page]`
draws a page's items at each level and says what a frame of them draws
and how long frames take ([effects.md](effects.md#sources-and-checks)).

### What each page shows of the game

The same in the three releases:

| Page | Files | Shown | Not shown |
|---|---|---|---|
| Models | 308 | 297 | 11: the 8 older than 1.4 and the 3 cut short ([m3d.md](../formats/m3d.md#unsupported)) |
| Chunks | 598 | 598 | 0; 10,500 groups are of the default material or another file's |
| Textures | 3,362 | 3,362 | 0 |
| Sprites | 836 | 834 | 2: `AsteroidChunk` and `FontTrekGen4_30`'s page, whose textures aren't in the install; the program drops such a sprite |
| Fonts | 23 | 22 | 1: `FontTrekGen4_30`, its page not found |
| Sounds | 7,794 | 7,794 | 0 |
| Music | 40 | 40 | 0 |
| Movies | 37 | 37 | 0 |
| ODFs | 1,681 | 1,681 | 0 |
| Maps | 66 | 66 | 0 |

10 of the models shown name a texture that isn't found, drawn without it.

### Not as the game draws them

- The models and chunks on the GPU are drawn with lights of the
  viewer's own rather than a scene's, each its own shadow map's only
  caster; the glow pass
  draws each glow texture whole, as what the program sets its colour to
  isn't traced ([effects.md](effects.md#open-questions)). A chunk's
  group takes its effect as a model's would by its material's textures
  and effect *(inferred)*; groups of the default material or past their
  file's take the default effect. Without a GPU, they are drawn by
  Reluva's software rasteriser, with their diffuse textures and a light
  of its own. The BSP trees aren't used.
- The sprites' animations aren't run, nor the emitters.
- The maps' objects are drawn as points without a GPU; on it, by
  stand-ins where the program's choices aren't traced: the shadow light,
  a point light's colour, which objects cast and receive, and the level
  of detail ([scene.md](scene.md#not-as-the-game-does-it)). Objects
  whose definition's model isn't found aren't drawn, nor the starfield
  and the background.

## Sources and checks

- **Where the facts come from:** the M3D loader in `Legacy.exe` 1.0
  (0x587861–0x587965), the hardpoints' node (0x6d9848), the chunk
  material file's name (0x558f44), a face group's effect (0x592e60) and
  a mesh's culling (0x569cc0); the fonts' own files; and the game's
  files drawn.
- **How it was checked:** every page stepped through every file of 1.0,
  1.1 and 1.2 (`stlegacy pages`), and the Models, Chunks and Maps pages
  on the GPU (`stlegacy pages models -gpu`, at Low and Very High, `chunks
  -gpu -detail veryhigh` on `ps_2_b` and `ps_2_0` cards, and `maps -gpu
  -detail veryhigh`, on Mesa's software Vulkan); on 1.0, models, chunks, sprites,
  fonts, movies, maps and object definitions drawn and looked at; and
  `stlegacy.engine`, on files made up for it.

## Open questions

- **How the program advances the pen** past a character: its width is
  taken. Settled by the text drawer's code.

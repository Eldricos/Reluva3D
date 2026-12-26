# Knights of the Old Republic: textures (`.tpc`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 11,527 TPC files (the four texture packs' 11,452 and `Override/`'s 75) and all 5,601 TGA pictures · **Confidence:** confirmed unless marked

## Overview

A TPC is a texture: a 128-byte header, the pixels, DXT1, DXT5 or raw,
with their mipmaps, and often a [TXI](txi.md) text at the end saying how
it's drawn. 11,527 are in the install:

| Where | Textures | What |
|---|---|---|
| `TexturePacks/swpc_tex_gui.erf` | 1,570 | The interface's: menus, portraits, fonts, loading screens |
| `TexturePacks/swpc_tex_tpa.erf` | 3,294 | The world's, at full size |
| `TexturePacks/swpc_tex_tpb.erf` | 3,294 | The same, most at half size |
| `TexturePacks/swpc_tex_tpc.erf` | 3,294 | The same, most at a quarter |
| `Override/` | 75 | `PFH*`: the player's female heads, as loose `.tpc` files |

The packs are [ERF archives](erf.md); `texpacks.2da` says which world
pack goes with which amount of video memory
([The three world packs](#the-three-world-packs)).

The rooms' lightmaps aren't TPC: they're TGA pictures in the lightmaps'
BIFs ([Lightmaps and other TGA pictures](#lightmaps-and-other-tga-pictures)).

## Layout

### The header

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | Bytes of compressed pixels: see [Pixel formats](#pixel-formats); 0 for raw pixels |
| 4 | f32 | 1.0 in 7,062; in the rest, close to the mean alpha ([Open questions](#open-questions)) *(inferred)* |
| 8 | u16 | Width |
| 10 | u16 | Height: six faces' for a cube map |
| 12 | u8 | Encoding: 1, 2 or 4 |
| 13 | u8 | Levels: 1 to 12 |
| 14 | 114 | NULs, in all |

Widths and heights (a cube's face's) are all powers of two, from 2 to
2,048; 287 textures aren't square. The commonest are 64 x 64 (2,661),
128 x 128 (2,596), 256 x 256 (2,222), 32 x 32 (1,444) and 512 x 512
(1,157); the largest, 2,048 x 1,024, are eight of the interface's
backgrounds at 1,600 x 1,200 (`1600x1200load`, `mainmenu16x12`...). The
largest file is
`V_EHawk01b`, 5,592,566 bytes, RGBA at 1,024 x 1,024 with its levels.

### Pixel formats

The size field and the encoding together give the format:

| Size field | Encoding | Format | Bytes | Interface | Each world pack | `Override/` | All |
|---|---|---|---|---|---|---|---|
| Not 0 | 2 | DXT1 | 8 a block of 4 x 4 | 0 | 1,743 | 75 | 5,304 |
| Not 0 | 4 | DXT5 | 16 a block of 4 x 4 | 627 | 1,294 | 0 | 4,509 |
| 0 | 4 | Raw R, G, B, A | 4 a pixel | 763 | 244 | 0 | 1,495 |
| 0 | 2 | Raw R, G, B | 3 a pixel | 180 | 9 | 0 | 207 |
| 0 | 1 | Raw grey | 1 a pixel | 0 | 4 | 0 | 12 |

- A DXT level smaller than a block still takes one block: a 2 x 2 DXT1
  level is 8 bytes.
- In DXT textures the size field is the top level's bytes: in all 9,503
  plain ones but 23, and in all 189 cube maps, where it's one face's top
  level. In the 121 animated sheets it's all the frames' bytes
  ([Animated sheets](#animated-sheets)).
- The 23 are DXT1 at 4 x 4 or 2 x 2, all in the world packs: their size
  field says 16, where their top level is one block of 8 bytes. The file
  holds 8-byte blocks, ending with the last.
- Raw pixels are R, G, B (and A) in that order *(inferred)*. `redfill`
  starts 190, 27, 0, 255 and `greenfill` 72, 235, 28, 255.
- Rows run from the bottom up *(inferred)*. Read top first, the portrait
  `PO_pcarth` (raw RGB) and the font `dialogfont16x16` (raw RGBA) come
  out upside down, and the font's TXI puts its first character's top at
  y = 1. A DXT5 loading screen, `800x600load`, comes out upside down too
  *(inferred)*.

### Levels

The top level comes first, then each level at half the width and height
(not below 1), to the end, with nothing between them. A texture has
either one level or the whole chain down to 1 x 1 on its longer side:

| Levels | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Textures | 2,963 | 22 | 24 | 89 | 329 | 822 | 1,771 | 2,408 | 2,095 | 976 | 27 | 1 |

Of the 11,217 plain textures, 8,375 have the whole chain and 2,842 one
level; every cube map has the whole chain; every animated sheet says 1.
Every texture whose TXI says `mipmap 0` has one level
([TXI](txi.md#what-the-keywords-match)).

### Cube maps

189 textures, all DXT5, whose height is six times their width: six
square faces, from 2 to 256 pixels a side, stored one after another,
each with its own chain of levels. The header's levels count one face's.
Their TXI is `cube 1` and nothing else, in all 189.

That each face's levels follow it, rather than all six top levels
coming first, shows in the pixels: each level is its face's previous
level halved, in all 171 with faces of 16 pixels or more and in 6 of the
16 with 8-pixel faces. In the other 10, all in tpc, the faces are too
small for the test to tell, and two have faces smaller still. Which face
is which is open.

### Animated sheets

121 textures whose TXI says `proceduretype cycle`, with an `fps` and a
`numx` and `numy` whose product is more than 1: 40 in each world pack
and one in the interface's. The header gives the whole sheet's size and
one level, but the pixels are `numx` x `numy` frames, each a texture of the sheet's
width / `numx` by its height / `numy` with its whole chain of levels, one
frame after another:

| Frames (`numx` x `numy`) | Sheets |
|---|---|
| 2 x 2 | 54 |
| 1 x 16 | 36 |
| 4 x 4 | 28 |
| 1 x 4 | 3 |

- 105 are DXT1, 16 DXT5. Frames run from 2 x 2 to 256 x 256.
- The size field is the bytes of all the frames, chains and all.
- That the frames come one by one, each with its chain, rather than the
  sheet's levels whole, shows in the pixels: reading them frame by frame,
  each level is the last halved, in 119 of the 121. The other two,
  `LMG_strobe` in tpb and tpc, are too small to test. A sheet's levels
  read whole wouldn't even fill the file: `lbl_static`'s data is 87,808
  bytes, where its whole chain would be 87,408.

### The text after the pixels

6,198 textures have text after their last level: 5,888 plain ones, all
the cube maps and all the animated sheets; 5,329 plain ones have none.
It's a [TXI](txi.md) and runs to the end of the file: printable ASCII
and 63 tabs, its lines separated by CR LF. 864 have no line ending after their last
line.

### The three world packs

The world packs hold the same 3,294 names, spelt alike, none of them in
the interface's pack. Each name has the same format and the same TXI in
all three; only the size differs:

| Sizes, tpa : tpb : tpc | Textures | TXI |
|---|---|---|
| 1 : 1/2 : 1/4 | 2,712 | No `downsamplemax 0` |
| The same in all three | 570 | `downsamplemax 0`, in all 570 |
| 4 : 2 : 2 pixels | 12 | No `downsamplemax 0` |

- Heights shrink with widths. A side doesn't go below 2 pixels
  *(inferred)*. The 12 stop there.
- A texture with a chain has one level fewer in tpb and two fewer in tpc,
  in 2,649; the 637 of the same size or with one level keep their count;
  8 lose one in each.
- The packs' textures come to 399,537,154 bytes in tpa, 115,928,562 in
  tpb and 45,026,482 in tpc; the interface's to 111,548,231.

`texpacks.2da` (in `2da.bif`) has a row for each world pack:

| Row | `desc` | `texture` | `gui` | `strrefname` | `dynmemratio` | `mem` |
|---|---|---|---|---|---|---|
| 0 | `32MB_32BIT` | `swpc_tex_tpc` | `swpc_tex_gui` | 48003, "Low" | 0.750 | 31,457,280 |
| 1 | `64MB_32BIT` | `swpc_tex_tpb` | `swpc_tex_gui` | 48004, "Medium" | 0.750 | 62,900,000 |
| 2 | `128MB_32BIT` | `swpc_tex_tpa` | `swpc_tex_gui` | 48005, "High" | 0.750 | 134,217,728 |

`mem` is 30, 60 and 128 MiB, but for row 1, which is 62,900,000 rather
than 62,914,560. The install's `swkotor.ini` has `Texture Quality=2` in
`[Graphics Options]`, and "Texture Quality" is an option's name in
`dialog.tlk` (47964). The setting picks a row
([resources](resources.md#texture-packs)) *(from the code)*. The program
holds `TEXTUREPACKS:`, `Mem`, `DynMemRatio`, `Gui`, `Texture` and
`texpacks` together (0x7462e8 to 0x746314) *(from the code)*.

### `Override/`

75 textures named `PFH*`, each 256 x 256 DXT1 with 9 levels and no TXI.
tpa has each name too: 60 with the same pixels, 15 with others. tpa's
copies end in `clamp 3` (70 with one line ending after it, 5 with two),
so no file is the same as tpa's.

### Lightmaps and other TGA pictures

The game's other pictures are TGA files in the key's BIFs, 5,601 of
them. Each header is 18 bytes, with no image id, no colour map and
an origin of (0, 0); the pixels are uncompressed, B, G, R (and A) as in
Truevision's TGA format *(published)*.

| Where | Pictures | TGA type | Bits | Descriptor | After the pixels | Its TXI |
|---|---|---|---|---|---|---|
| The lightmaps' 13 BIFs | 5,474 | 2 (colour) | 32 | 0 | Nothing | `islightmap 1`, `compresstexture 0`, `mipmap 0`, `downsamplemax 0` |
| The lightmaps' BIFs: `m09zz_01a` and `m09zz_01b`'s | 107 | 2 | 32 | 8 | 521 bytes: the TGA 2.0 extension area and footer | `mipmap 0`, `downsamplemax 0` |
| The lightmaps' BIFs: `m17mg_01c_a0001l` to `_a0001p` | 5 | 2 | 32 | 8 | 26 bytes: the TGA 2.0 footer | `mipmap 0`, `downsamplemax 0` |
| `textures.bif`: the water and acid bump maps | 14 | 3 (grey) | 8 | 8 | 26 bytes: the footer | `isbumpmap 1`, a `bumpmapscaling`, `proceduretype cycle`, `numx 8`, `numy 8`, `fps 30`; one also `compresstexture 0` |
| `legacy.bif`: `chrome1` | 1 | 2 | 24 | 0 | 26 bytes: the footer | None |

- Bit 5 of the descriptor is clear in all, which in Truevision's format
  puts the first row at the bottom *(published)*. The low bits, the alpha
  bits, are 0 in the 5,474 lightmaps, yet their fourth bytes aren't all
  255 in 2,360 of them; in the other 3,114 they are.
- All are square, from 2 to 512 pixels: 64 (1,355), 32 (1,247), 16
  (1,122), 128 (718), 8 (675), 4 (293), 256 (118), 2 (63), 512 (10).
- Each of the 5,586 in the lightmaps' BIFs has a TXI of its name in the
  same BIF.
- The 13 BIFs are `lightmaps.bif` and `lightmaps2.bif` to
  `lightmaps13.bif`; they also hold the [VIS](vis.md) files.

The lightmaps are named `<room>_lm<n>`, 5,581 of them; the other five are
`m17mg_01c_a0001l` to `p`, named by the model `m17mg_01c`. The numbers
run from 0 with no gaps in each of the 1,052 rooms: one digit in 5,331,
two in 143, and three in the 107 of `m09zz_01a` (89, the most) and
`m09zz_01b` (18), whose layout has no module. The room part is a room
in some [layout](lyt.md) in 5,545; the other 36 are of six rooms that
aren't in a layout but have models of their own (`m41ad_02e`,
`m25aa_15a`, `m22ab_13a`...). A [model's](mdl.md#the-mesh-header) meshes
name a lightmap as their second texture: 5,505 of the 5,586 are named by
some mesh.

## In Reluva

- `TPC` (`src/engines/odyssey/formats/tpc.h`) reads a texture and keeps
  its bytes: its format, its layers (one; a cube map's six faces; an
  animated sheet's frames, from its TXI) each with its chain of levels,
  the header's float, and the text after the pixels as a [TXI](txi.md).
  `decode()` gives a level as RGBA with its top row first, the file's rows
  running from the bottom up. DXT1 and DXT5 go through the shared decoder
  (`src/image/dxt.h`), which the Direct3D 8 emulation's textures use too.
- It rejects, saying why: a format this page doesn't list, a size not a
  power of two, a layer's levels running past the pixels' end.
- `reluva-tool odyssey texture <file.tpc> [<out.png> [<layer> <level>]]`
  prints a texture's format, size, layers and TXI, and writes a level as
  a PNG.
- `reluva-tool odyssey formats <game folder> [-hash]` decodes every level
  of every texture of an install: 11,527 textures (5,304 DXT1, 4,509
  DXT5, 207 RGB, 1,495 RGBA, 12 grey), 189 cube maps, 121 animated
  sheets, 83,209 levels, 6,198 with a TXI, and 5,601 TGA pictures; `-hash`
  adds an MD5 of every level's pixels, which the game-files test records.
- The data viewer's texture page shows every TPC and TGA, each layer and
  level ([the engine's README](../../../README.md)).
- `odyssey.unit.textures` (`tests/engines/odyssey/unit/textures.cpp`)
  builds textures of each format, a cube map and a sheet, and checks
  their pixels and each reject; `common.unit` checks the DXT decoder.

## Sources and checks

- **Where the facts come from:** the files alone. TGA's own fields are
  as Truevision's TGA specification has them *(published)*. No published
  description of TPC was used. The string references and `Texture
  Quality` were read in `dialog.tlk` and `swkotor.ini`; the strings in
  `swkotor.exe` at the addresses given.
- **How it was checked:** throwaway readers over all 11,527 TPC files and
  5,601 TGA pictures: every header field and its 114 NULs; each
  texture's bytes worked out from its format, size and levels, and
  matched to where its text starts or the file ends; DXT5 and raw alpha
  decoded to compare with the header's float; cube faces and animated
  frames decoded and each level compared with the one before halved, both
  ways; the three world packs compared name by name; `Override/` against
  tpa. Four colour-named raw textures, a portrait, a font and a loading
  screen were looked at as pictures.

## Open questions

- **The header's float.** 1.0 in every DXT1, raw RGB and grey texture, and
  in 826 DXT5 (the 189 cube maps among them) and 713 RGBA. In the other 4,465, all
  DXT5 or RGBA, it's within 0.01 of the top level's mean alpha (out of
  255) in 4,449 of the 4,450 plain ones, a 2 x 2 texture's block read for
  its 4 pixels only; not in tpa's `LTA_wall00b`, off by 0.0101. The 15
  animated ones weren't compared. Yet 226 textures whose alpha isn't all
  255 have 1.0: 214 RGBA and 12 DXT5, 108 of them in tpb. What sets it,
  and what the game does with it, is open.
- **The raw channel order** is from two textures named for their
  colours, `redfill` and `greenfill`, and the **row order** from three
  pictures; neither has been traced in the program.
- **The small DXT1 textures' size field**: 16 where the level is 8 bytes,
  in 23. Whether the program reads the field at all is open.
- **The cube maps' face order.**
- **What `mem` and `dynmemratio` do.**
- **The 81 lightmaps no mesh names**: whether anything uses them.

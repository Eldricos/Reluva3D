# James Bond 007: Nightfire: the BSP version 42 maps

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From the 53 maps in the archive (425,230,964 bytes), each checked whole
with `bsp_survey.py`, and from `engine.dll`'s map loader, read in its
disassembly. Addresses are `engine.dll`'s unless another module is named.
*Confirmed* here means checked on all 53 maps.

The maps: 35 single-player (`m1_`…`m9_`; there is no `m6_escape02`), 8
capture-the-flag (`ctf_`) and 10 deathmatch (`dm_`).

## Header and lumps

A u32 version, 42, then 18 pairs of u32 offset and length: 148 bytes. The
loader reads exactly 0x94 bytes (0x4304ca8f) and rejects any other version
(0x4304cad5); the version also appears at 0x430469c3. Its messages name it
`Mod_LoadBrushModel` (0x430ea780) and each lump's loader after its lump
(0x430ea560–0x430ea754) *(from the code)*.

In every map the lumps lie in this order, back to back from byte 148:
4, 5, 6, 0, 2, 3, 17, 10, 1, 9, 16, 15, 12, 13, 7, 11, 8, 14. The only gaps
are 1 to 3 bytes after the entities (41 maps) and after the lighting (38),
to the next multiple of 4; nothing follows the last lump *(confirmed)*. The
loader reads them in the same order, leaving out lump 5 (0x4304cb12–0x4304cd15).

| # | Lump | Record | Per map | Read at |
|---|---|---|---|---|
| 0 | entities | text, one NUL at the end | 39,621–479,499 bytes | copied (0x4304cb3e) |
| 1 | planes | 20: normal (3 f32), distance (f32), type (i32, 0–5) | 3,590–44,464 | 0x4304c700 |
| 2 | textures | 64: a name | 43–227 | 0x4304b4b0 |
| 3 | materials | 64: a name | 2–11 | 0x4304b590 |
| 4 | vertices | 12: 3 f32 | 7,844–99,264 | 0x4304b7f0 |
| 5 | (unread) | 12, one per vertex | as lump 4 | never |
| 6 | indices | 4: i32, from the face's first vertex | 11,589–152,238 | 0x4304b8b0 |
| 7 | visibility | rows of bits (below) | 60,544–5,929,632 bytes | copied (0x4304cc83) |
| 8 | nodes | 36: plane, two children (i32), bounds (6 f32) | 687–6,862 | 0x4304c230 |
| 9 | faces | 48 (below) | 6,613–65,432 | 0x4304bf90 |
| 10 | lighting | RGB bytes | 292,071–4,526,940 bytes | copied (0x4304cbb3) |
| 11 | leaves | 48 (below) | 753–7,085 | 0x4304c3d0 |
| 12 | leaf faces | 4: a face | 2,804–32,977 | 0x4304c560 |
| 13 | leaf brushes | 4: a brush | 1,869–20,932 | 0x4304c630 |
| 14 | models | 56 (below) | 17–462 | 0x4304b940 |
| 15 | brushes | 12: contents, first side, side count | 791–7,155 | 0x4304bb70 |
| 16 | brush sides | 8: face, then plane | as faces | 0x4304baa0 |
| 17 | projections | 32: s (3 f32), s offset, t (3 f32), t offset | 1,520–20,387 | 0x4304b610 |

Record sizes are from each loader's size check *(from the code)*; every lump
is whole records, and every index from one lump into another is in range
*(confirmed)*. Lump 5 is all zero bytes in every map *(confirmed)*; what it
was meant for is *guessed* (vertex normals).

Names in lumps 2 and 3 are NUL-padded, at most 45 bytes, with no
backslashes. A texture takes 72 bytes in memory (0x4304b4ee).

## Faces

Read at 0x4304c030–0x4304c1d7 *(from the code)*:

| Offset | Field |
|---|---|
| +0 | plane |
| +4, +8 | first vertex, vertex count |
| +12, +16 | first index, index count (a multiple of 3) |
| +20 | flags |
| +24 | texture |
| +28 | material |
| +32 | texture projection |
| +36 | lightmap projection |
| +40 | 4 light styles, u8, 255 unused |
| +44 | lightmap offset into lump 10, −1 for none |

- The engine makes a surface only for a face with none of the flags 0x137
  (0x4304c0a3, 0x4304c0fb), and no lightmap for one with any of 0x77
  (0x4304bcf9) *(from the code)*. Exactly the faces it draws have
  vertices, indices and a lightmap *(confirmed)*.

  | Flags | Faces | Drawn |
  |---|---:|---|
  | 0 | 591,572 | yes |
  | 0x400 | 279 | yes |
  | 0x40000 | 397 | yes |
  | 0x20, 0x220, 0x320, 0x420, 0x620 | 1,180,659 | no |
  | 0x40020, 0x40220 | 150 | no |
  | 0x60004, 0x60224 | 7,694 | no |

  What each bit means is *inferred* from the textures on such faces: 0x20
  on the tool textures and hidden sides, 0x60004 on sky.
- A drawn face's vertices are a run of its own; its indices count from the
  run's start and stay inside it *(confirmed)*. In 25 maps every vertex and
  index belongs to a face; the rest have a few spare ones.
- **Every face is a brush side:** lumps 9 and 16 have the same count, and
  each side's plane is its face's *(confirmed)*. The loader points each face
  back at its brush (0x4304bc4b).

## Leaves, nodes, planes and models

**Leaves** (read at 0x4304c464–0x4304c53e): contents (i32), visibility
offset (i32, −1 for none), bounds (6 f32), first leaf face and count, first
leaf brush and count. Faces come before brushes: +0x20 feeds the face list
(filled at 0x4304c5ca) and +0x28 the brush list (0x4304c69a) *(from the
code)*. Only contents 1 (89,315 leaves) and 2 (110,697) occur; 2 is solid
and 1 empty *(inferred: the 2s have no faces)*. Leaf 0 is a shared solid
leaf; the world's leaves start at 1 *(confirmed)*.

**Nodes:** a child at 0 or above is a node, below 0 the leaf −(c + 1)
(0x4304c344–0x4304c36c). Every map has one node fewer than its world has
leaves *(confirmed)*.

**Planes** come in pairs, each odd one the even one flipped, with the same
type *(confirmed)*. That the types are the axes and then the nearest axis is
*inferred*.

**Models** (read at 0x4304b9e0–0x4304ba71): bounds (6 f32, each widened by
1 when loaded), an origin (3 f32), a head node (i32), first leaf and count,
first face and count. Origin and head node are 0 in all 9,217 models
*(confirmed)*. The 9,164 submodels have one leaf each, of their own
*(confirmed)*, and the engine uses that leaf and the model's faces, not the
head node (0x4304cec1) *(from the code)*. So the world is a tree and each
brush entity a single leaf of brushes.

**Collision** is by brushes and their planes; there are no clip hulls
*(inferred)*. Brush contents and how many: 0x102 107,952; 0x202 90,048;
0x902 1,270; 0xb02 1; 0x10201 2,091; 0x20201 239; 0x40201 1; 0x70201 5,329;
0x70202 49; 0x100102 23; 0x100202 3; 0x200201 1,477; 0x300201 83. From the
tool textures on their sides the low bits are *inferred* to mean: 2 solid, 1
not solid, 0x800 sky, 0x10000, 0x20000 and 0x40000 three kinds of clip, and
0x200000 trigger. What tells 0x100 from 0x200 is *guessed* (structure and
detail).

## Lightmaps

8-bit RGB. A face's block is width × height × 3 bytes for each style in
use; the blocks lie back to back, and the last ends at the lump's end
*(confirmed)*.

**The size rule,** from 0x4304bce0 *(from the code; confirmed on all
592,248 lit faces)*:

1. For each vertex, u is the dot product of the vertex with the lightmap
   projection's s, and t likewise with its t. The projection's offsets are
   not added (they are 0 on every lit face anyway). The engine sums z, then
   y, then x on the x87, and stores the result as a float.
2. Width is ⌈max u⌉ − ⌊min u⌋ + 1; height likewise from t.

Worked in double precision in that order and then rounded to a float, the
rule gives every face's stored size. Rounding each product and sum to a
float, as single precision would, gets 998 faces wrong *(confirmed)*.

- **Luxel size** is 1 / |s| (0x4304bf15–0x4304bf52), and varies by face: 16
  units on 532,044 faces, then 32, 64, 96, 128, 48, 192, 80, 112 and 160.
- **Texture coordinates' minimum** is rounded half away from zero
  (0x4304bc70), from the texture projection with its offset.
- **Styles:** 585,321 faces use style 0 alone; the rest add one to three
  more, from 1, 3, 9 and 32 to 44 (three faces use all four slots). That 32
  and up are switchable lights is *inferred*.
- The engine packs lightmaps into pages 256 wide (0x430537a7; its message
  at 0x430eaaa8) *(from the code, read in part)*.

## Visibility

*(Confirmed; the engine's reader wasn't followed.)* No run-length
compression. One row for each world leaf 1 to n, each ⌈n/64⌉ × 8 bytes
(864 at most), and nothing else in the lump. Bit j − 1 of a row is set when
leaf j can be seen. Every world leaf's offset is its own row, solid leaves
included, and every row has its own bit set. Leaf 0's offset is 0 and
means nothing. In a sample of 2,000 pairs a map, 25 pairs in 15 maps see
one way only; the rest are symmetric.

## The entity lump

Text blocks of quoted key and value pairs, with LF line ends and one NUL
at the end, in every map *(confirmed)*: 51,274 entities of 175 classes.

- **Classes and game.dll:** 174 of the 175 are among `game.dll`'s exports;
  the other, `env_fog`, is among the classes `client.dll` reads itself
  (0x41084808–0x41084848) *(from the code, by its strings)*. 150 of the
  exports' plain names are placed in no map.
- **Keys' case is mixed:** the spawn-flags and effects keys appear with a
  capital 15,441 and 6,039 times, but `engine.dll` and `game.dll` hold only
  the lower-case names (0x430ea100; `game.dll` 0x421162c0). Whether their
  matching ignores case is open.
- **Who reads the world's keys** *(from the code, by their strings)*:
  `game.dll` the mission's name, intro movie, CTF and start-dark keys
  (0x4212cf18–0x4212cf78); `client.dll` the sky, fog, far-plane and
  overbright keys (0x4108498c–0x41084abc).

## What the maps name

Looked up, ignoring case, in the extracted archive *(confirmed)*:

- **Textures** are `textures/<name>.png` (format at 0x430ea550, used by the
  texture loader at 0x4304b531). 1,946 names: 1,925 found as `.png`, 18 as
  `.PNG`, 3 not at all: `special/bevel` (on all 53 maps, on hidden faces
  only), `temp/roof01` (`dm_casino`) and `temp/black` (`m7_island05`).
- **Materials:** 17 names. Each is an empty `materials/<name>.rmt` and its
  techniques `<name>_m<N>.rma` (see [formats.md](formats.md)), but for
  `wld_fullbright`, which has neither and which only the hidden bevel faces
  use.
- **Sky models** (`models/sky/<name>.mdl`): 137 named, 3 missing, in
  `m2_airfield01`, `m8_missile04` and `m9_space01`.
- **Models:** 13,604 model values and 1,432 gib-model values, all found.
- **Ambient sounds:** 1,385 ambient entities name a sound; 33 of the names
  are in neither the archive nor the install's loose `bond/sound/`, which
  holds only music. Those must stay silent.
- **Node graphs** (`maps/graphs/<map>.nod`): 34, version 16, each with a
  node count at +28 equal to its map's `info_node` count. Every
  single-player map has one but `m4_infiltrate07`, which has no
  `info_node`.
- **Other files:** a `.tit` for each single-player map, a `.wpt` for each
  multiplayer one, and a `.tex` for 10 maps.

**Single-player and multiplayer** differ in every one of these, on all 53
maps: the mission-name key (one value for all 18 multiplayer maps, the
mission's area otherwise), a `.tit`, a `.nod` (all but one single-player
map), a `.wpt`, and `info_node` entities.

## Sources

- The loader in `engine.dll`, read in its disassembly, and the 53 maps.
- Published, as names only, each seen in December 2026: the Valve
  Developer Community's
  ["BSP (GoldSrc)"](https://developer.valvesoftware.com/wiki/BSP_(GoldSrc))
  page, seen only in a search engine's extract of it, calls the format
  version 42 and a changed version 30; Wikipedia's "BSP (file format)",
  in its
  [last revision as an article](https://en.wikipedia.org/w/index.php?title=BSP_(file_format)&oldid=740814162)
  (23 September 2016, CC BY-SA 3.0), gives version 42 with 18 lumps
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#sources)).
- Other write-ups of the format were seen only as summaries, so nothing of
  them is recorded here.

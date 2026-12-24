# Star Trek: New Worlds: map tiles fitted by hand (history)

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

What the map page said about tiles, placed objects and ground textures
before STNW.exe's tables were read (October and November 2026), kept as it
was. It's superseded by the exe: the model of each tile slot comes from the
per-terrain tile tables (0x65c054), the decor word's bits from the decor
draw (0x4fae90), the textures from the model descriptions' material lists,
and the tile flags from the tile reader (0x4f3440). Where the two differ, the exe's
reading is on [gmf.md](../formats/gmf.md): bits 16-17 of the fourth value
below are the tile's count of node layers, and bit 24 is the pad flag,
set on every `concrete` tile (not on `hole_02`). The `gmf-fit` command still
checks a numbering this way.

## Placed objects

The lists are the objects placed on the map (trees, rocks and the like):
each grid cell's list holds the objects in that block. Each entry is a u32:

| Bits | Meaning |
|---|---|
| 0-3 | x within the block, on a 16 x 16 grid (1024 units a square), from the west |
| 4-7 | y, from the south |
| 8-13 | unknown; evenly spread over 0-63 (a finer position?) |
| 14-15 | unknown variant: 1-3 for types 0 and 2, 0 or 3 for type 1 |
| 16-18 | type |
| 19-22 | evenly spread over 0-15: presumably a turn in sixteenths |
| 23 | always set |

The position was checked by continuity: trees grow in groves, and only this
reading (x low, y high, in map orientation) carries the groves across block
edges (correlation of neighbouring squares 0.21 across an edge, against
0.01-0.03 for the other readings, 0.32 inside a block). Trees are planted on
alternate squares, so they don't overlap (a tree is 2200 units across).
Oddly, no object in any `icewrld` map has x < 8 and y >= 8: one quarter of
every block is always empty, even in `kurt64`'s plain field, so those bits
may mean something else.

Types in `icewrld` (`f1`): 1 x25472 (trees, by their planting and size), 0
x9411 (scattered evenly: probably `rock`), 2 x1083 (probably `bush`), 4 x3
(probably `frn_spec`). Only the trees are sure. `tree_s` is a flat soft
shadow, probably drawn under trees. The scenery textures' alpha layers are
their outlines (transparency), not light maps.

## Tiles and ground models

Checked on all 31 maps of the six planet archives (`icewrld`, `deswrld`,
`alpwrld`, `alnwrld`, `redwrld`, `vlcwrld`):

- A tile's type-20 header's third value is the number of its ground model.
  The numbers don't follow the archive's order (which differs per planet:
  `deswrld` stores its bridges first) but one list of fixed places, the same
  on every planet, a missing model leaving its place empty (`<base>`: `ice`,
  `alpin`, `des`, `vol`, `red`, `alien`):

  | Numbers | Models |
  |---|---|
  | 0-15 | `<base>_01`-`16` |
  | 16 | `hole_01` (a plateau at the top level) |
  | 17, 18, 19, 20 | `<base>_21` (17 isn't used by any map), `<base>_22`, `<base>_20`, `<base>_18` |
  | 21-26 | `crack_03`, `04`, `05`, `06`, (none: there's no `crack_07`), `crack_08`: `crack_0N` at 18 + N |
  | 27-33 | `brid_01`, `brid_02`, `ramp`, `concrete`, `hole_03`, `hole_02`, `concact` |
  | 34 | `<base>_19` |
  | 35-38 | `<base>_23`-`26` |
  | 39, 40 | `<base>_17`; 40 is flat ground whose model isn't known |
  | 41-43 | `ball_01`-`03` (`alnwrld`) |
  | 44-47 | `water_01`-`04` (`alpwrld`); `alien_27`-`29` at 45-47 (`alnwrld`, order not sure) |
  | 48, 49 | `mount_01`, `mount_02` (`alpwrld`) |
  | 50, 51 | `arche_01`, `needle_0` (`deswrld`) |
  | 52, 53 | `icecave1`, `icecave2` (`icewrld`); `lavafall` at 52 (`vlcwrld`) |
  | 54 | `finger_1` (`redwrld`) |
  | after the places | the `lod/` models, in archive order (no map uses them) |

  Found by fitting every map: each tile's terrain layers give its heights
  (see [Terrain codes](../formats/gmf.md#terrain-codes)), and neighbouring tiles' edges must
  meet (heights at 5 points within 80 units). `reluva-tool newworlds gmf-fit
  <planet.cat>` checks a numbering both ways, `-m` for a summary, `-o file`
  to try another, `-h` per number by heights. With this table 98-99.6 % of
  tile edges meet on every planet (the earlier table, with `alpwrld`'s own
  variant: 89-94 %) and 87 % of cells match the layers (65-74 %); the rest is
  mostly the layers' coarse steps on slopes. The shaped pieces are sure
  (base 0-16, 18, cracks, bridges, ramp, holes, the planets' own models);
  the flat ones (`<base>_17`-`20`, `_23`-`26`, `concrete`, `hole_02`) look
  alike to both checks, so which flat place each takes is the earlier
  table's guess where it still fits. Still unplaced: 40 (flat), 44 on
  `alnwrld`, 48-49 on `alnwrld` (top-level plateaus), 52-53 on `alpwrld`
  (a slope like `alpin_01` and a top-level plateau), 54 on `icewrld` (a
  middle-level plateau), each used by a few tiles.
- **Rotation:** bits 14-15 of the fourth value turn the model anticlockwise
  by that many quarter turns about the tile's centre. Bits 16-17 are one
  value per model number, the same on all 31 maps (`reluva-tool newworlds gmf-dump`
  and a count): 2 for the shaped pieces 0-5, 9, 11, 12, 15, `crack_03`,
  `05`, `06` and `brid_02`; 1 for the flat ones (6-8, 10, 13, 14, 18-20,
  34-40), `crack_04`, `ramp`, `hole_02`, `concact`, water, balls, `needle_0`
  and `icecave2`; 0 for `hole_01`, `concrete`, `hole_03`, `water_01`,
  `mount_01`-`02`, `arche_01`, `icecave1`/`lavafall` and `finger_1`; 3 for
  `crack_08` and `brid_01`. The 0s are the places nothing crosses (holes,
  rock formations), so perhaps a movement class (the Tricorder reads
  IMPASSABLE over some ground); not confirmed. They aren't a mirror or a
  height offset (tested). Each model appears in groups of 4
  records per rotation (`f1`: most models 16 times), which differ in their
  terrain codes. A few `ramp` tiles with bits 16-17 = 1 would fit better
  turned a further half turn; not enough to be sure.
- **Layout:** a block's four tiles go round the square in record order, at
  (0, 0), (1, 0), (1, 1), (0, 1) tiles from its corner. With rotation, 88.5 %
  of neighbouring tile edges in `f1` meet exactly (heights at 5 points within
  80 units); the next best layout scores 72 % and no rotation 46 %.
- Ground models span -4096..4096 in x and y (a tile is 8192 units, a block
  16384). Heights come in levels built into the models: 0, 3264 and 7360
  (`ice_08` is a plateau at 3264, `ice_09` at 7360; cliffs and ramps join
  them). The "flat `ice_19` tiles at 0 beside `ice_09` plateaus" that
  were most of the mismatches with the earlier table are number 18, which
  is `ice_22`, a corner slope down from the plateau.
- **Bit 24** of the fourth value is set only on `hole_02` tiles (in every
  `icewrld` map). `hole_02` is a bowl whose texture (`hole02`) is transparent
  round the hole, so ground must show through there: presumably the bit
  says so. Drawn that way, with the lowland ice texture underneath, the
  tiles look like the frozen-water pits in screenshots of `f1`: blue ice at
  the bottom of smooth, steep sides.
- In each type-21 record, the first four items count 0-3 starting at
  (rotation + 2) mod 4: the tile's sides, numbered in its own frame.

## Textures

Neither the map nor the ground models name their textures. Each face numbers
a texture among its model's own (0-6, as for other models; see
[geo.md](../formats/geo.md#textures)). Findings so far:

- The 26 numbered tiles have the same geometry on every planet (`ice_01`,
  `alpin_01` and `des_01` are identical), and mostly the same texture
  numbering; where it differs (`ice_01`'s slope is texture 0, `alpin_01`'s
  texture 1), that fits textures numbered in name order, as for other
  models, with different names per planet.
- The planets' textures are named by role: `alpwrld` and `deswrld` have
  `low01`-`07`, `med01`-`02`, `top01`, `cliff01`-`05`, `ramp01`, and four
  plain variants (`green01`-`04`, `sand01`-`04`); `icewrld` has `ice01`-`08`,
  `blue01`-`04`, `snow01`-`02`, `rock01`-`03`, `cliff01`-`06`. Some carry a
  tile's number: `low07` is plain flat ground, like tile 07.
- The pictures are drawn for the tiles' texture coordinates: `alpin_01`'s
  low edge, slope and top faces fall on `cliff01`'s grass strip, rock and
  snow; `alpin_10`'s top and slope on `med02`'s snow and rock.
- Matching textures to faces by colour (across seams, or by the colour
  expected for snow, rock and grass) gave no consistent answer.

So the exact assignment is probably in the game itself. The viewer gives
each texture number a texture by the shape of its faces (high, middle or
low flat ground, or slope: `top`/`snow`, `med`/`rock`, `low`/`ice` or a
plain variant, `cliff`), preferring one numbered like the tile; holes,
cracks, ramps, bridges, water and concrete use their own
(`reluva-tool newworlds ground-textures <planet.cat>` lists the choices). Each
planet's `concrete` texture (`lbp/txr/map/<planet>/concrete`; the ice
world's is in `glblgame.cat`, not `icewrld.cat`) is square panels, blue-grey
on ice and tan on desert: the colonies' pads in the recordings.
`glblgame.cat`'s `conc_rng` model and texture (16 frames of a ring of
flames) are something else, an effect.
`cliff07`, which no model's name matches, may be the texture for the walls
between levels.

A ground model's own 8 x 8 grid (after its faces) lists, per cell, the faces
over it; cells overlap, so it's a lookup for heights or collisions, not
textures.

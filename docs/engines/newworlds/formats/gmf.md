# Star Trek: New Worlds: maps (`.gmf`)

> **Status:** partial · **Code:** `src/engines/newworlds/formats/gmf.cpp` · **Checked on:** all 31 maps of the six planet archives, and STNW.exe's map reader · **Confidence:** from the code unless marked

## Overview

A planet's map: its ground tiles, laid out in 2 × 2 blocks, the decor
placed on them (trees, rocks, bushes, specimens), its resource deposits,
and the nodes units move on. Stored in the planet archives (`alnwrld`,
`alpwrld`, `deswrld`, `icewrld`, `redwrld`, `vlcwrld`) with chunk tag
`0x11` ([cat.md](cat.md)), 3 to 7 per archive, mostly 380–470 KB
(`kurt64.gmf` in `icewrld` is 166 KB). Each archive also holds that
planet's ground tiles (`geo/map/alp/alpin_01.geo` …, 93 in `alpwrld`) and
terrain textures. A mission names its map by resource id
([exe-tables.md](exe-tables.md#levels)).

## Layout

All values little-endian.

```text
0x00   u16 count of type-21 records   376 in coverd2, 12 in kurt64
0x02   u16 count of type-20 records   376, 12
0x04   u16 count of type-19 records   749, 6
0x06   u16 grid width, u16 height     64 x 64, 32 x 32 (in blocks)
0x0a   the records, in that order: u16 type, u16 length, u16 ? (0 so far),
       then length bytes
then   u32 N, N × u32 decor lists (each ended by ff ff ff ff)
       grid w × h × 10 bytes, one entry per block (below)
       1024 bytes: a colour table, u32 entries B, G, R, 0, ending with a
       zero entry (the terrain codes' colours)
```

| Type | Length | What it is |
|---|---|---|
| 21 | 148–155 | one per tile: its links (small items `00 00 00 k 00 80 00`, many `02 ff ff ff ff ff`); in each, the first four items count 0-3 starting at (rotation + 2) mod 4: the tile's sides, numbered in its own frame *(seen, not traced)* |
| 20 | 338–362 | one per tile: [the tile record](#map-tiles-and-decor-words) |
| 19 | 22 | a 2 × 2 block of tiles: 6 bytes (0), then four u32 tile numbers, e.g. (0, 1, 3, 2); the block's four tiles go round the square in that order, at (0, 0), (1, 0), (1, 1), (0, 1) tiles from its corner |

So the type-21 and type-20 counts are the number of distinct tiles, type
19 builds 2 × 2 blocks from them, and the header's grid is in blocks:
`kurt64` is 32 × 32 blocks = 64 × 64 tiles, as its name says. Ground models
span −4096..4096 in x and y (a tile is 8192 units, a block 16384). Heights
come in levels built into the models: 0, 3264 and 7360.

**A grid entry** (10 bytes, row by row; the lists are stored column by
column: cell (0, 1) starts at 47, cell (1, 0) at 1380 in `kurt64`):

```text
u16 block number (0-5 in kurt64)
u16 bits 12-15: resource deposit kind (1-6, 0 none); bits 0-11: 50-300
u16 bits 12-15 repeat the kind; rest 0
u32 where the cell's decor list starts in the N u32s
```

### Map tiles and decor words

**The tile record** (type 20), as the tile reader (0x4f3440) takes it:

| Offset | Size | Meaning |
|---|---|---|
| +0 | u32 | the record's index |
| +4 | u32 | read and unused (0 in every record) |
| +8 | u32 | the model slot |
| +12 | u16 | its angle, 65536 a turn (0x515fc0 builds its matrix); only quarter turns occur |
| +14 | byte | the count of node layers (0–3), one 8-byte node-row block read for each |
| +15 | byte | pad ground (also: the first block whose four tiles are all pad is kept, map +0x3c) |
| +16 | byte | building ground |
| +17 | byte | open ground |
| +18 | 5 × 64 bytes | the terrain-code layers; no reader found |

The pad flag is set on every concrete tile and on nothing else. hole_02 has none: its rim and the ground in it are two materials of its own model.

**The decor word:**
- Bits 0–2 and 4–6 are the node; bits 3 and 7 the tile.
- Bits 8–11 index 16 matrices (map +0x60) that the load sets to identity (0x4f4ea0) and nothing changes, so they have no effect.
- Bits 12–16 are the slot; knock-down rewrites just those.
- Bits 14–15 are never read on their own.
- Bits 17–18 are the node layer; 19–22 the size.
- Bit 23 is "present": clear, the object is neither drawn (0x4faf54) nor solid (0x4fa31c). It's always set.

**Faces' layers:** a face's node layer is its texture slot's entry in the tile model description's last block (`[[tile+0x28]+0x64]`, by the face's slot, +0x10).
- **The block:** u32 count, u32 1, then count values: 0–2, or −1 for none (the loader 0x509a30, its last read at 0x509eea).
- **Its use:** GetLocalHeightAndGradient (0x4f4060) masks a face by bit (layer + 1) of the table 0x65d8ac (1, 2, 4, 8).
- **Checks:** in every ground tile used on a map, the highest value + 1 is the tile record's node-layer count. Example, brid_01: −1 0 1 2 −1 −1 1 (cliffs, riverbed, banks, deck, …).
- **Decor:** sits at the highest of its own layer's node heights (its word bits 17–18; 3 for none), with its slope always the top surface's. Reluva does both (`mdlSlotLayers`, `geoLayerHeight`).

**The tile slot's model.** The tile record's model slot is an index into
the exe's tile table for the planet's terrain (0x65c054: pointers by terrain
1–6, each to 60 model description ids by slot): the shared slots and the
terrain's own (19, 20, 25 and 41–54) as the release has them; no table
uses `concact`. How these were first fitted by hand, and the readings the
exe superseded, are kept in
[research/map-tile-fit.md](../research/map-tile-fit.md).

### Map positions in the game

The game gives map positions (the Tricorder's "TERRAIN AT <a:b>", and
messages such as a mine running out "at a, b") as **eighths of a block,
row first**: the first number divided by 8 is the grid row (as the file
stores rows), the second divided by 8 the column; so they run 0-511 on a
64 × 64 block map. Found from the mines reported exhausted in nine
recorded missions (F1, K1, K2, J1, J2, J3, J4, K7; see the play-*.md
pages): read this way all 15 lie on or beside a deposit block (all but one on one,
mean distance 0.1 blocks, against about 10 for random points), and every
mine position is 8n + 4, a block's centre. Read as 16 per block, or column
first, they fall nowhere near deposits. Which compass direction row 0 faces
isn't known.

### Resource deposits

Bits 12-15 of a grid cell's second value mark a resource deposit, kinds 1
to 6, and the third value's bits 12-15 always repeat it (every `icewrld`
map). They're the six raw ores the colony mines: the Tricorder names the
ore under the cursor ("<ore> AT <a:b>") when the cursor is over its relief
inset (over the main view it reads TERRAIN), and every such reading in the
Romulan recordings lies on a block of one kind:

| Kind | Ore | Readings |
|---|---|---|
| 1 | dilithium | R1, R12, J9R ([play-r12.md](../research/play-r12.md), [play-j9r.md](../research/play-j9r.md)) |
| 2 | talgonite | ten in J3R ([play-j3r.md](../research/play-j3r.md)) |
| 3 | silicon | six in J4R ([play-j4r.md](../research/play-j4r.md)) |
| 4 | kelbonite | R1, J4R, R9 |
| 5 | magnesite | two in C11, the column cut off by the box but only kind 5 fits ([play-c11.md](../research/play-c11.md)) |
| 6 | dolamide | R9 ([play-r9.md](../research/play-r9.md)) |

The tutorials name the six raw ores ([play-tutorials.md](../research/play-tutorials.md)).
The colony's six materials (Dilithium, Polycomp, Thermoconc, Transalumin,
Nitrium, Duranium; [play-f1.md](../research/play-f1.md)) are what a resource processor
makes of them, each ore the material in the same place (STNW.exe 0x5bb2b0;
[economy.md](../systems/economy.md#the-economy)). The deposits are hand-painted patches: `j1` (a
multiplayer arena) is covered in large ones of every kind, `f1` (the first
Federation mission) has one cluster of all six plus two small patches, `r12`
only kind 1, `k12` kinds 1-3, and `kurt64` none.

The low 12 bits run 50-300 in steps of 12.5. Inside deposits they vary
(perhaps the amount); elsewhere they are mostly one value per map (50 in
`f1`, 250 in most others) with other values tracing the terrain. Unknown.

### Terrain codes

A type-20 record's five 8 x 8 grids are **not** textures, as first thought,
but a **height map**: how many of the five layers a cell has (non-zero
codes) is the ground's level there, 1 at height 0, 3 at 3264, 5 at 7360, 2
and 4 on slopes (about 1 + height / 1840). That holds for the model the
tile's number gives with the table above, at the tile's rotation, for 87 %
of cells on every planet; the layers' slopes are coarser than the models'
(a slope tile can match its mirror image as well), so slopes are told
apart by their edges instead. (Under the earlier, wrong numbering `hole_03`,
`ramp` and `concrete` tiles seemed to share grids.)
Each cell holds a code from 1 to 18, or 0 for none. Codes 1, 2, 4, 7, 10,
13, 15 and 18 appear only in a grid's first row and column, the others only
inside it, and they come in pairs (border 15 with inner 9, 2 with 11, 13
with 8, 4 with 12, 18 with 6, 1 with 17, 10 with 5).

The codes index the colour table at the end of the file (the same 18 colours
in every `icewrld` map; entry 0 is magenta). Coloured that way, plateaus are
light blue and lowland dark blue, and the first row and column draw a grid:
a minimap or terrain-type map. Cells are in map orientation (row 0 at the
south, column 0 at the west, after the tile's rotation). Higher layers cover
parts of a tile in staircase shapes; the 8 bytes after the grids are bit
masks of rows (`ff ff fc f0 f0 e0 c0 c0`) matching those shapes: the
levels, for the game's own use (movement, placing buildings).

STNW.exe's tile reader skips the five layers (no reader of them found), so
what the game uses them for isn't known; the heights above are what they
match, not what the game reads *(inferred)*.

## Behaviour

- **Textures.** Neither the map nor the ground models name their
  textures: each face numbers a texture slot of its model, and the tile's
  model description's material list gives the texture set for each
  ([mdl.md](mdl.md#material-lists)). All 279 tile models take their
  textures from their lists (four alpine ones, water and the cracks, use
  the fixed environment map record, kind 0x0f). Each planet's `concrete`
  texture (`lbp/txr/map/<planet>/concrete`; the ice world's in
  `glblgame.cat`) is square panels: the pads the colonies stand on, which
  are the map's own concrete tiles (the tile record's pad flag). A
  `hole_02` bowl's rim and the ground in it are two materials of its own
  model.
- **Decor** is drawn by slot, at its size, on its node, with its shadow,
  and as a sprite far off ([rendering.md](../systems/rendering.md#decor-sprites-and-sizes)).
  Decor in slots 16–31 is solid: it closes its node of the movement grid
  ([movement.md](../systems/movement.md#movement-nodes)).
- **Nodes.** Each tile is 8 × 8 movement nodes on up to three layers; the
  game moves units on them ([movement.md](../systems/movement.md#movement-nodes)).

### What isn't in the map

Every part of the file is accounted for: the tile, link and block records,
the decor, the grid (blocks and deposits) and the colour table. Units,
buildings and starting colonies aren't stored here: they come from
STNW.exe's own tables of each mission
([exe-tables.md](exe-tables.md#levels)) and the mission scripts
([mission-scripts.md](../systems/mission-scripts.md)).

## In Reluva

`src/engines/newworlds/formats/gmf.cpp` reads the records, the grid, the
decor words (`decorScale`, `decorBillboard`) and the deposits; the ground's
heights and slopes by layer (`geoLayerHeight`, `geoGroundNormal`) are in
`src/engines/newworlds/game/ground.cpp`, and the textures from the material
lists in `src/engines/newworlds/render/ground_textures.cpp`. The data
viewer's maps page shows each map (its keys: **O** decor, **G** colouring
by the models' textures, the terrain codes, or the deposits; see
`src/engines/newworlds/pages/viewers.h`). Commands:

- `reluva-tool newworlds gmf-info <file.gmf>` walks the layout;
- `reluva-tool newworlds gmf-fit <planet.cat>` checks the tile numbering
  by how neighbouring tiles' edges meet (`-m` a summary);
- `reluva-tool newworlds gmf-dump <planet.cat> <dir>` writes each map's
  tiles, grid and decor as CSV files;
- `reluva-tool newworlds ground-textures <planet.cat>` lists each ground
  model's textures.

## Sources and checks

- **Where the facts come from:** the files (October 2026, from the start
  of `coverd2.gmf`, then all 31 maps); the tile record, decor word and
  layers from STNW.exe's tile reader (0x4f3440) and decor draw (0x4fae90);
  the map positions and deposits from recordings of play (see
  [Map positions in the game](#map-positions-in-the-game)).
- **How it was checked:** the tile numbering fitted by hand (98-99.6 % of
  tile edges meeting on every planet) agrees with the exe's tile tables
  but for the slots it had wrong, which `gmf-fit` no longer flags; in every ground tile used on a
  map, the highest slot layer + 1 is the tile's node-layer count.

## Open questions

- What the terrain codes' values mean, beyond the layers giving heights.
- The rest of the type-21 records; the grid entries' second value's low
  12 bits.
- A full magnesite reading (kind 5).

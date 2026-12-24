# Star Trek: New Worlds: models (`.geo`)

> **Status:** partial · **Code:** `src/engines/newworlds/formats/geo.cpp` · **Checked on:** five small models dumped whole, then the retail archives' models through `geo-survey` · **Confidence:** confirmed unless marked

## Overview

The models of everything the game draws: units, buildings and their
pieces, the ground tiles, decor, weapon effects, star systems and the
galaxy. Stored in the `.cat` archives with chunk tag `0x17`
([cat.md](cat.md)); the size in the archive's copied metadata never
matches, so these were presumably converted as they were packed
*(inferred)*. The same geometry is embedded in the model descriptions
(`.mdl`), a copy per state, and it is those the game draws from
([mdl.md](mdl.md)).

## Layout

All values little-endian; floats are IEEE 32-bit.

```text
faces          face count × face; face 0's header is the file header:
                 u32 ?        file header: 952 / 416 / 1072 / 328 (fs_s, rb_mid, kwb_s, terrain)
                              other faces: the previous face's part
                 u32 ?        file header: the face count; other faces: up to
                              49 seen
                 u32 corners
                 u32 part     which part the face belongs to (see Parts)
                 corners × 32 bytes: u32 vertex, f32 u, f32 v (both × 65536),
                 5 × u32 extra: extra[0] is the corner's normal, an index into
                 the part's second normal list (smooth shading); in the last
                 corner, extra[4] is the face's texture slot
bounds         u32 last face's part, u32 ?, u32 part count,
               u32 attachment count (2 in rb_mid, 4 in fcarb, 6 in rms_d)
               f32 centre x, f32 centre y, f32 radius
attachments    u32 node count, u32 place count (the .mdl's first and third
               name lists), u32 ? (1 when there are attachments), then per
               attachment 58 bytes: 9 x f32 orientation and f32 scale, u16
               0x1c, u32 12, 3 x f32 position (mdl.md). 58 isn't a
               multiple of 4, so what follows is often not 4-byte aligned
part data      u32 size, u32 1, u32 part count, then per part, in part order:
  (parts > 0)    u32 0        end of the previous part
  vertices       u32 ? (0; 1 in ptank_l's part 1), u32 count,
                 count × (f32 x, y, z)
  normal lists   repeated while present: u32 1, u32 count, count × unit vector
  edges          u32 0 = none (terrain tiles), or u32 1, u32 group count, then
                 per group: u32 count, count × (u32 part, v0, v1, faceA, faceB)
u32 0, then    the faces' BSP tree, and in a deconstructed model its
               construction sections (below)
...            ground tiles: u32 1, u32 64, then per cell of an 8 × 8 grid a
               count and that many face indices; then u32 8, 8, ?, bounds,
               and the faces again
trailer        names ("main", "terminate", "muzzle_flash", "front_lock",
               "pickup"); its layout not studied
```

### Parts

Some models are built from separate pieces, each with its own part number
(0, 1, …) in its faces' headers: `mn_s` has 2 parts, `fcarb` 3, `rms_d` 9.
Faces are grouped by part, though not in part order (`rms_d` goes 0, 6, 7,
5, 8, 4, 3, 2, 1). Each part numbers its vertices from 0, and has its own
vertices, normal lists and edges, stored one part after another; each edge
record starts with its part's number, and its faces (numbered across the
whole model) belong to that part. In the corners of a part above 0, the
last u32 of the 20 trailing bytes holds the part number, but in the face's
last corner, where it is the texture slot. Part vertices are in model
coordinates. Each part belongs to one of its model description's nodes,
which is what moves ([mdl.md](mdl.md#moving-parts)).

### The BSP tree and the construction sections

In STNW.exe: `0x50a7a0` places a face, `0x5d6f50` builds a cell of it.

After the parts comes a u32 0 and the faces' BSP tree, in pre-order:

- tag 2: a plane (a point, a normal × 4096, a u32), then its two children;
- tag 3: a leaf (u32 n, n face indices);
- tag 5: a deconstructed model's leaf (the same, then n pairs of u32: the
  face's order in its section, and its section);
- tag 7: an empty leaf (one u32).

After the tree, a u32 section count, a u32 1, then per section a u32 n and
n face indices in build order. Built models have none; deconstructed ones
(`<stem>_d`, the `deconstructed` state of a building's description) have
four, covering every face once (`fcy_d`: 6, 9, 13, 7). How the bees build
them is in [construction.md](../systems/construction.md#construction).

### Textures

Each face picks a texture slot with the last value of its last corner. No
`.geo` names its textures: the model description's material list gives the
material for each slot ([mdl.md](mdl.md#material-lists)), by the texture
set's resource id, and that is how the game finds them (its state loader,
0x509a30 → 0x509660). For `k_bop` slot 0 is the body (`k_bop_a`), 1 both
wings (`k_bop_b`) and 2 three spots on the body (`k_bop_g`).

The textures' names follow their models', which is how they were matched
before the lists were read, and how Reluva still textures a model whose
description doesn't cover every slot: a model's own textures in name
order, `_g` included; a door slot (one or two faces showing a whole
texture, not facing up) takes the side's door; an apron slot (one or two
up-facing faces) the Federation's `pad`; weapon effects their side's beam
or muzzle texture by name (`mb_mid` with `m_beam`, `mmuzzle` with
`mbmuzzle`, `fshield` with `fripple`); a shortened name the texture it
abbreviates (`landpd_d` with `landpad`). The shared building textures
(`pad`, `door2`, `door3`, `pdoor`, `f_in2`-`f_in4`, `deckanim`, `webspark`;
the Klingons' `kcdoor`, `kdoor_h`…) are only reached through the lists.
Variants share textures: `frps_a`, `frps_b`, `frps_c` and their damaged
`frps_ad`, `frps_bd`, `frps_cd` all use `frps` and `frps_g`.

### Star systems

`glblgame.cat`'s `geo/solsys/` holds 23 systems (`alfadir`, `ap173`,
`bezouk`, `bursai`, `cadimus`, `durac`, `fico`, `fthorc`, `gestas`,
`hrimfrax`, `ixion`, `jeddart`, `jotunhei`, `karazin`, `lupercal`,
`mazikaan`, `pellion`, `sakuntul`, `taal`, `tancred`, `taphet`, `tarikon`,
`tybalt`), and `tabras` is the galaxy of the briefings' STELLAR
CARTOGRAPHY step. Each system is one part:

- **a starfield:** a sixteen-sided cylinder round everything (about 7800
  units across, 3100 high), its walls numbering four textures in order and
  its ends one;
- **the star:** a stack of seven square slices (`karazin`'s at the middle,
  about 150 units across);
- **planets:** stacks of seven square slices like the star, about 120-370
  units across, each slice a quad with the planet's texture and two
  triangles over it, its back. A ringed planet has six slices and a ring.

The pictures (`lbp/txr/solsys/`, 32 × 32, rings 64 × 64) are discs whose
alpha is 0 outside the circle, most lit on one half: a stack of them
turned to face the eye is a ball. Which picture each texture number takes
is the system's own model description's material list
(`mdl/solsys/<stem>.mdl`, the one the planet record names, one plain lit
texture set a number): `karazin`'s 0 `ice` (the body at the origin), 1
`sun`, 2-5 `stars1`-`4`. Which number is the star differs by system (0 in
`pellion`, 1 in `karazin`), and the body at the origin isn't always the
mission's world (`jotunhei`'s is desert, on a red world). `gestas`'s
starfield names a seventh material its list doesn't have (STNW.exe's face
draw, 0x50a7a0, indexes the list unchecked); no mission's planet is
`gestas`. `tabras` is a flat slab round three flat layers, `tabras01`-`04`
(a star field, a blue arm of stars, a red ribbon, a scatter of stars),
their alpha layers their brightness.

### Whose models, and their names

`forbuild.cat` (folder `bad`) holds the native races' buildings, named by
their descriptions in `misc.cat` (`mdl/bad/`): `h…` the Hubrin (`hcp`
containment pillar, `hf` fortress), `m…` the Metar (`mch` colony hub,
`mport` portal; units `mb`, `md`, `mj`, `mn`, `mr`, `my` and the starship
`mss`), `t…` the Taubat (`th` house, `tt` temple, `tw` workshop, `tsg`
static gun), and one Orion tank (`odv`). Which model each object type
uses is STNW.exe's table of model descriptions by type (0x65b51c;
[exe-tables.md](exe-tables.md#object-types)). The suffixes:

| Suffix | Meaning |
|---|---|
| `_l` | a lower-detail version (`phtart_l`, `ptank_l`), a description's `low detail` state, loaded and never drawn |
| `_s` | a flat outline at z ≈ 0: the shadow |
| `_p` | a separate piece: the empires' building portals (`fhf_p`, the hangar's bay), the natives' interiors |
| `_d` | the `deconstructed` state, the building's construction sections |
| `_a`, `_b`, `_c` | a building and its upgrades' pieces; `_ad`, `_bd` their deconstructed states |

### Facing and winding

At rest every model faces −y: the bird of prey's nose gun is at −y, and a
gun points along −y ([mdl.md](mdl.md#moving-parts)). STNW.exe's object
matrix has the columns −right, −forward, up (0x516d80), so with yaw 0 a
model's −y faces north. Drawn with x, y, z as a right-handed, z-up space, a face's corners run
clockwise seen from outside the model: hiding the faces that appear
anticlockwise on screen leaves solid models such as `k_bop` whole.

## In Reluva

`GeoModel` (`src/engines/newworlds/formats/geo.cpp`) reads the faces,
corners, parts, vertices, normals, edges and attachments, and a
deconstructed model's construction sections (`GeoModel::sections`), past
its BSP tree. The textures come from the
model description's material list where it covers every slot, else by the
name rule above (`src/engines/newworlds/render/model_textures.cpp`); a
star system's from its own list (`src/engines/newworlds/render/star_system.cpp`).
The data viewer's models page shows every model, textured, with its parts,
points and animations (its keys: [README.md](../README.md#using-it)).
Commands:

- `reluva-tool newworlds geo-info <file.geo> [out.obj]` decodes a model,
  and can export it as OBJ;
- `reluva-tool newworlds geo-faces <file.geo>` walks its faces, and dumps
  the bytes where the walk stops;
- `reluva-tool newworlds geo-slots <file.geo>...` lists each texture slot's
  faces, area, facing and texture coordinates;
- `reluva-tool newworlds geo-textures [-a] <file.cat>...` shows which
  textures each model gets;
- `reluva-tool newworlds geo-sheet [-l|-t] <out.ppm> <name filter> <file.cat>...`
  draws models to a contact sheet (how the recordings' models were
  matched);
- `reluva-tool newworlds geo-survey <file.cat>...` decodes every model and
  groups the failures by reason.

## Sources and checks

- **Where the facts come from:** complete byte dumps of `rb_mid` (980
  bytes, a two-sided rectangle), `fs_s` (1268, a flat outline), `kwb_s`
  (1440, two flat pieces), `concrete` and `alien_14` (ground tiles), October
  2026; the construction table and the texture slots from STNW.exe at the
  addresses given.
- **How it was checked:** see [Evidence](#evidence).

### Evidence

- **Face 0 is in the file header.** In `concrete` the header's `2, 3` are 2
  faces and 3 corners, and the first 3 records form a triangle (1, 3, 0)
  with the second triangle (2, 0, 3) after it. Read that way, `rb_mid` is a
  rectangle (3, 1, 0, 2) and its back (3, 2, 0, 1), and `fs_s` a hexagon
  and the four triangles of its other side.
- **Corners** carry their own texture coordinates; in `rb_mid` they form a
  consistent planar mapping only if the first field is the vertex index.
- **Edges** name two vertices and the two faces either side, 0-based.
  Every edge in all five models passes the reader's check that both
  vertices lie on both faces.
- **Edge groups:** `kwb_s` has two groups of 5 edges, one per piece, which
  shows that each record starts with the 0 rather than ending with it.
- **Unaligned blocks:** in `fsb_b` the attachment data ends at an odd
  offset, so the reader finds the vertex block byte by byte.
- **Radius** is the farthest vertex from the centre: 488.2 in `fs_s`.
- **The construction sections** cover every face of each deconstructed
  model once.

## Open questions

- The file header's first value, the faces' second header value, and the
  20 bytes after each corner's texture coordinates.
- The ground tiles' trailing grid and second copy of the faces; the
  trailer.
- The first normal list: one entry per distinct face direction (`hole_01`:
  13 for 16 faces), but no face field is known to index it.

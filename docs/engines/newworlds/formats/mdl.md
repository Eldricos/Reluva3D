# Star Trek: New Worlds: model descriptions (`.mdl`)

> **Status:** partial · **Code:** `src/engines/newworlds/formats/mdl.cpp` · **Checked on:** all 522 in `misc.cat` (`mdl-info`) · **Confidence:** layout confirmed; what the game does with it from the code unless marked

## Overview

A model description names a model's parts and points, lists its states,
and holds each state's geometry (as in the `.geo` files) with the
materials its texture slots use. Stored only in `misc.cat`, chunk tag
`0x2c` (522 files): ships, vehicles, crew and buildings
(`mdl/kln/k_bop.mdl`, `mdl/fed/fss_a.mdl`), the planets' ground tiles
(`mdl/ice/ice07.mdl`), skies and star systems (`mdl/sky`, `mdl/solsys`)
and a few others. STNW.exe loads every model it draws through one
(its loader 0x509a30), naming it by resource id: the type-to-model table
([exe-tables.md](exe-tables.md#object-types)), the tile, sky and decor
tables ([exe-tables.md](exe-tables.md#global-tables)) and the planet
records.

## Layout

All values little-endian.

```text
char[32]  title, the model's name and a fixed suffix, e.g. "klnbirdofprey…", "tileice07…"
4 name lists, each:
    u32 count (can be larger than the entries written; see below)
    entries: char[32] name, u32 value
    an entry named "terminate" (value -1) ends the list
u32 0       (absent in crewman and conbee)
u32 state count
states: char[32] name, u32 value, up to "terminate" or the count
            (karazi has no "terminate" after its one state)
the states' data (below)
```

When the first list's count is larger than the entries written (`k_bop`:
12 and 10; `fss_a`: 15 and 1), 36-260 bytes of what look like saved memory
addresses (`0x0099xxxx`) follow it before the second list; a reader skips
to the next count followed by a name. Unused bytes of name fields hold
other leftovers ("ariantary", "ice07geo").

### The lists

| List | Holds | `k_bop` | `fss_a` (science station) | `crewman` |
|---|---|---|---|---|
| 0 parts | nodes of the model: name → node number | `main`=0, `turret_1`=1, `gun_1`=2, … `gun_3`=6, `muzzle_flash_1`=2 (on its gun) | `main` | 13 body parts: `head`, `main`, `pelvis`, `left_thigh`, … |
| 1 points | the model's attachments, by number in the `.geo` | `turret_axis_1..3`, `gun_elevate_1..3`, `gun_muzzle_1..3` (9) | `BAY_0..5_LOCK`, `VEHICLE_DOCK_CAPTURE`, `_LOCK`, `_ARRIVAL`, `_RELEASE`, `_DEPARTURE`, `PORTAL` (12) | none |
| 2 places | named places (effects, docking bays) | `muzzle_flash_1..3` | `BAY_0..5`, `VEHICLE_DOCK` | none |
| 3 animated | parts that animations move | none | none | the same 13 parts |

The node numbers in list 0 aren't `.geo` part numbers (`k_bop.geo` has 3
parts, its list 0 numbers up to 6): each `.geo` part says which node it
belongs to, and several parts can share one. `ptank.geo`'s two parts are
nodes 0 (`main`) and 1 (`turret`); `kmdb.geo`'s seven are five of `main`,
one `turret` and one `gun`. A node with no part (`k_bop`'s turrets) moves
nothing. A `muzzle_flash` entry carries the number of the node it sits on.
`conbee` (the Klingon construction bee) has parts `main`, `arm`, `boom`,
`grabber`, the point `polygon_grab`, and animated `arm`, `boom`,
`grabber`. The dock points (`VEHICLE_DOCK_*`, `BAY_n_LOCK`) are where
vehicles dock ([bees.md](../systems/bees.md#docking)).

### States

| States | Files |
|---|---|
| `normal`, `low detail` | 292 (ships, vehicles, ground tiles) |
| `constructed`, `deconstructed` | 87 (buildings) |
| one unnamed state | 130 (interiors `*_p`, effects, …) |
| `reference`, `stand`, `walk` | 3 (crew) |
| `reference`, `manipulate` | 3 (construction bees) |
| `mid_section`, `mid_tail_section`, `mid_head_section`, `mid_head_tail_section` | 3 (beam pieces) |
| `normal`, `low_detail` / `normal` | 4 |

The game draws only the `normal` (or `constructed`) state (0x5d6783,
0x5d7315); `low detail` is loaded and never drawn. A building's
`deconstructed` state holds its construction sections
([geo.md](geo.md#the-bsp-tree-and-the-construction-sections)).

### The states' data

After the states: u32 values (`0, 0, 0, 2` in `ice07` and `k_bop`), then
for each state (STNW.exe's state loader, 0x509a30 → 0x509660) a copy of
its model's geometry, the same bytes as its `.geo` without the `.geo`'s
final name lists, a flag and its shadow model, then its material list. In
`k_bop.mdl`, `k_bop.geo` starts at `0x4a4`, `k_bop_s.geo` (its shadow) at
`0x1868e`, and a second copy of `k_bop.geo` (its `low detail` state) at
`0x1b36a`. The copied geometry ends on a 2-byte boundary, so in about half
the descriptions (26 of 45 vehicles', 37 of 74 buildings') the `normal`
state's material list lies 2 past a multiple of 4.

### Material lists

A model description's first state ends with a material per texture slot: a count,
then one entry per slot. Reluva reads them in `mdl.cpp` (`mdlMaterials`).

| Entry | Bytes | Contents |
|---|---|---|
| texture | 16 | kind, 0, 0, texture set id |
| colour | 16 | kind 8 or 9, then red, green, blue as floats |
| environment map | 28 | 0x10, 0, 0, first set, 0x8000, 0x2000, second set |
| animated sheet | 40 | 0x13, 0, 0, set, columns, rows, frame width and height (floats, 0.5 and 0.25), 0x8000, 0x4000 |
| layered | 8 + layers | a type (1, 2, or 0x16 for the flat ground tiles') and the number of layers after the first, then the layers |
| sheet | 4 + 40 | a lone 3, then an animated sheet |

The kinds seen are:

- 0x0e: plain, lit (loader 0x510d12, draw 0x5132a0).
- 0x0a: unlit (loader 0x510c5b, draw 0x5127c0: the vertex colour forced to white). It is also the sky's kind.
- 0x11 and 0x15: decor.

How a layered material draws (types 1, 2 and 0x16; loader 0x5109b0, type
1's draw 0x512370): its first layer, then the second one depth step nearer
(0x4eb3d0). The loader turns off the first layer's texture alpha (the
texture's flag +0xf, cleared at 0x510a4a and 0x510b6a; "has alpha",
0x569ed0, needs it), so that layer is opaque. In 292 of misc.cat's 293
layered materials the second layer is a 0x0a record of the same texture:
it draws at full light, alpha-tested (ALPHAREF 1, GREATER, 0x567ca0) and
blended by the texture's alpha (SRCALPHA, INVSRCALPHA), so the texels its
alpha marks glow: lamps, windows, the Metar hub's spikes, the volcanic
cracks. With T the texture's colour, A its alpha and L the light (at most
1), a pixel is T(L + A(1 − L)). A format-6 texture (palette and alpha) is
uploaded as ARGB4444 (0x4eb800; else ARGB1555, 0x4eb8c0) with straight
alpha, so A is held to 4 bits (1 where the device lacks 4444). The game's
light (0x513c40) is a camera's ambient (+0x140) plus its diffuse (+0x134)
× max(0, −n·L). Reluva draws so (MdlMaterial::glowSet), in play and in
the briefings' model views.

A plain 0x0e slot alone keeps its texture's alpha flag, so it is blended
by its alpha and its clear texels dropped; Reluva's play view does so.
A recording of fms (2026-11-13) shows it solid from every side, and so
does Reluva's either way: its alpha is clear on its deck plates, which
are its layered slot's (opaque), and its plain slot is all but opaque. A
recording of a Federation colony (2026-11-13 19:17) confirms the rule:
its yards' aprons (plain slots of the `pad` texture, about half of them
clear) show only their black and yellow hazard stripes, the concrete
round them, not a yellow slab. The glow layers too: recordings of an ice
world's crack (its water, crack01, half its texels glowing) and a
volcanic world's lava (2026-11-13 19:25, 19:27) match Reluva's, the
lava's mean colour (220, 67, 26) against Reluva's (213, 71, 35), so
bright on a volcanic world's dim light only by its glow.

For a slot whose layers include the environment map, Reluva draws the map
through the texture where the texture's alpha is clear (a canopy's glass,
a building's windows). Read from the renderer since (kind 0x10: case
0x510dc7, vtable 0x61d7b8, draw 0x513a50, UVs 0x514660 / 0x514940; kind
0x0f: 0x5114a0, vtable 0x61d828, draw 0x513810, UVs 0x5143f0): the map is
drawn first, unlit (vertex colour 1), then the texture over it by its
alpha, as Reluva had it. Its UVs (16.16, so 0x8000 the map's middle and
0x2000 a quarter's radius): the eye's ray reflected in the corner's
normal, r, into world axes; the planet's pair chosen per face by the sum
of rz^2 over corners looking up against those looking down (.eb0 up,
.eb1 down, r flipped); then a paraboloid map, k = 2 x 0x2000 / (|r| + rz),
u = 0.5 - k rx, v = 0.5 - k ry, a ray off the disc held at its edge, all
as Reluva's. A fixed map (0x0f) reflects in the normal (0, 0, -1) in the
tile's own axes, before the tile's turn (so it turns with the tile; Reluva
had taken world axes), then turns about z by 4 of 65536 a tick, no half
chosen. Its teal (2, 32, 26) near the camera is a fog blend on faces the
ordinary fog doesn't take (0x513810), left out: a recording shows none.

The tile descriptions end with one more block, each texture slot's node
layer: u32 count, u32 1, then count values, 0-2 or −1 for none (read at
0x509eea; [gmf.md](gmf.md#map-tiles-and-decor-words)).

### Reference pose and animation

In models with animated parts, after the states: u32 the animated count, a
u32 1, a pair of numbers per animated part (conbee: (0, 1), (1, 2), (2,
3); crewman: (0, 0) … (12, 12)), four more u32 (conbee 1, 2, 1, 3; crewman
1, 3, 1, 13), then one 58-byte transform per animated part (as in
[arf.md](arf.md)): the pose the geometry is stored in. conbee's arm pivots
at (−73, −299, 16), the end of its arm's geometry. How a bee plays its
`manipulate` frames as it builds:
[construction.md](../systems/construction.md#construction).

### Attachments in the geometry

The points' positions are in the geometry's attachment block
([geo.md](geo.md#layout)):

```text
u32 node count       the number of entries in list 0 (k_bop 10, crewman 13)
u32 place count      the number of entries in list 2 (k_bop 3)
u32 ?                1 when there are attachments
attachment count × 58 bytes, the record .arf frames use (arf.md):
    9 × f32          the point's orientation, row by row
    f32              scale (1)
    u16 0x1c, u32 12, 3 × f32 position
```

So the block is 12 + 58 × the attachment count bytes (true for all 304
`.geo` files checked), the attachment count list 1's. In `k_bop` the wing
guns' points are at (±4022, −3180, −3327) and the nose gun's at (0, −4206,
−401); each gun's axis, elevation and muzzle points share one position.

### Moving parts

Across `misc.cat` only three kinds of part move:

- **Turrets and guns** (40 descriptions: tanks, artillery, defences, the
  natives' guns, the birds of prey): parts `turret` and `gun`, or
  `turret_1`/`gun_1` … `turret_5`/`gun_5`, with points `turret_axis[_n]`
  and `gun_elevate[_n]` (looked up by name: `kln/photart` lists them in
  another order). A turret turns about the upright through its axis
  point; its gun turns with it and is raised about the line across it
  through its elevation point. At rest every gun points along −y, the
  models' front ([geo.md](geo.md#facing-and-winding)). How fast they turn:
  [combat.md](../systems/combat.md#sides-and-combat).
- **Animated parts** (the crewmen and the construction bees): the `.arf`
  frames and the `manipulate` block ([arf.md](arf.md)).
- **Rotors** (`demo/plheli`, a demo helicopter): `rotor`, `tail_rotor`
  with axis points.

Other names in list 0 (`garage`, `entry`, `pad`, `dummy`, `left_plate`,
`right_plate`, `planet`) all have node 0, the body: nothing moves them.

## In Reluva

`src/engines/newworlds/formats/mdl.cpp` reads the names, states, the
geometry's place, the material lists (`mdlMaterials`, stepping by 2 bytes
as the copies' ends need) and a tile's slot layers (`mdlSlotLayers`);
`ModelDescriptions` finds a model's description by name. The materials
draw as described ([rendering.md](../systems/rendering.md#environment-maps),
`MdlMaterial::glowSet`); turrets, guns and animated parts are posed by
`src/engines/newworlds/game/model_pose.cpp`. The models page's **M** shows
a model's points. `reluva-tool newworlds mdl-info <file.mdl | file.cat>`
shows one description's names and states, or surveys every one in an
archive.

## Sources and checks

- **Where the facts come from:** the files themselves (October 2026), and
  STNW.exe's loaders at the addresses given for the material lists, the
  states drawn and the animation block.
- **How it was checked:** `mdl-info` decodes all 522; the attachment block's
  size holds for all 304 `.geo` files checked; the material lists' textures
  were checked against recordings (an apron, an ice world's crack, a
  volcanic world's lava; [Material lists](#material-lists)).

## Open questions

- The values before the first state's geometry, the numbers before the
  reference pose and the transforms after it (conbee: 18 more).
- The short records after each state's geometry (`0, 1, 14, 0, 0,
  0x0500007f` in `ice07`), where they aren't the material list.

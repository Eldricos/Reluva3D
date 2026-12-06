# id Tech 3: compiled maps (`maps/*.bsp`)

> **Status:** decoded · **Code:** `src/engines/idtech3/formats/bsp.cpp` · **Checked on:** all 67 retail Elite Force maps (`reluva-tool idtech3 bsp-check`, October 2026) · **Confidence:** confirmed unless marked

## Overview

A compiled map: its 17 lumps hold the level's entities, geometry, lightmaps, light grid and visibility. Raven's version, with light styles (Jedi Outcast's), is in [rbsp.md](rbsp.md).

## Layout

All values are little-endian. Integers are 32-bit signed, floats IEEE
single precision.

### Header

| Offset | Type | Meaning |
|---|---|---|
| 0 | char[4] | `IBSP` |
| 4 | i32 | version, 46 |
| 8 | 17 × (i32 offset, i32 length) | the lumps, in the order below |

### Lumps

| # | Lump | Record size | Record |
|---|---|---|---|
| 0 | entities | text | `{ "key" "value" ... }` blocks, see [text.md](text.md); usually NUL-terminated |
| 1 | shaders | 72 | char[64] name, i32 surface flags, i32 content flags |
| 2 | planes | 16 | f32[3] normal, f32 distance |
| 3 | nodes | 36 | i32 plane, i32[2] children (negative = −(leaf+1)), i32[3] mins, i32[3] maxs |
| 4 | leafs | 48 | i32 cluster (−1 = outside), i32 area, i32[3] mins, i32[3] maxs, i32 first/count leaf surface, i32 first/count leaf brush |
| 5 | leaf surfaces | 4 | i32 surface |
| 6 | leaf brushes | 4 | i32 brush |
| 7 | models | 40 | f32[3] mins, f32[3] maxs, i32 first/count surface, i32 first/count brush. Model 0 is the world; entities use the others as `"model" "*n"` |
| 8 | brushes | 12 | i32 first side, i32 side count, i32 shader |
| 9 | brush sides | 8 | i32 plane, i32 shader |
| 10 | vertices | 44 | f32[3] position, f32[2] texture st, f32[2] lightmap st, f32[3] normal, u8[4] RGBA colour |
| 11 | indices | 4 | i32, relative to the surface's first vertex |
| 12 | fogs | 72 | char[64] shader, i32 brush, i32 visible side (−1 = none) |
| 13 | surfaces | 104 | see below |
| 14 | lightmaps | 49152 | 128×128 RGB |
| 15 | light grid | 8 | u8[3] ambient, u8[3] directed colour, u8 longitude, u8 latitude of the direction towards the light; see below |
| 16 | visibility | — | i32 cluster count, i32 bytes per cluster, then one bit per cluster pair: bit `to` of row `from` set when `to` can be seen from `from` |

#### Surfaces

| Offset | Type | Meaning |
|---|---|---|
| 0 | i32 | shader |
| 4 | i32 | fog (−1 = none) |
| 8 | i32 | type: 1 polygon, 2 patch, 3 triangle soup (models), 4 flare |
| 12 | i32 × 2 | first vertex, vertex count |
| 20 | i32 × 2 | first index, index count |
| 28 | i32 | lightmap (negative = none) |
| 32 | i32 × 2 | position in the lightmap |
| 40 | i32 × 2 | size in the lightmap |
| 48 | f32[3] | lightmap origin in the world |
| 60 | f32[3][3] | lightmap s and t vectors and the surface normal; for patches, [0] and [1] are the patch's bounds instead |
| 96 | i32 × 2 | patch width and height in control points |

Patches are grids of quadratic Bézier patches: width × height control
points (both odd), each 3×3 block one patch, sharing edges. The engine
tessellates them; the file holds only the control points. For a patch,
the bounds in the lightmap vectors are those of its *group*: the patches
q3map wants cut alike so they meet. Patches with the same group bounds
are stitched together (below).

### The light grid

Light sampled on a regular grid, for lighting models. Cells are 64 × 64 ×
128 units unless the worldspawn entity's `gridsize` key says otherwise.
Grid points lie on multiples of the cell size inside the world model's
bounds: from ceil(mins / size) × size to floor(maxs / size) × size on each
axis, X fastest, then Y, then Z. If the lump's size doesn't match, the
original ignores the grid.

Colours are stored at half brightness like lightmaps (doubled, keeping the
hue). The direction is two angles × 2π/256: longitude (byte 6) from +Z,
latitude (byte 7) around it, giving (cos lat · sin lng, sin lat · sin lng,
cos lng).

To light a point the original blends the eight surrounding grid points by
distance, skipping any that are all black (inside walls) and rescaling
the rest, normalizes the blended direction, then adds 32 to the ambient
light (capped at 255). `src/engines/idtech3/render/light_grid.cpp`; read from the
GPL renderer's `tr_bsp.c` and `tr_light.c`.

## Behaviour

### Cutting patches for drawing

As the original's renderer, and Reluva's (`patch.cpp`, `subdividePatch`):

1. **Across.** For each run of three control points across the grid
   (columns 0-2, 2-4...), the curve's midpoint, (a + 2b + c) / 4, is
   measured against the line from a to c, on every row; the worst
   decides. Under 0.1 units, the run is straight. Over `r_subdivisions`
   (4 by default), every row's run is halved at the middle (a, b, c
   become a, (a+b)/2, middle, (b+c)/2, c) and both halves are looked at
   again. Never more than 65 points across.
2. **Down.** The same for the columns, on the grid step 1 made.
3. **Onto the curve.** Each point between two others (odd positions)
   becomes half itself plus a quarter of each neighbour, down the
   columns first, then along the rows.
4. **Straight runs** found in steps 1 and 2 lose their middle column or
   row.
5. **Normals** come from the grid's shape: at each point, the directions
   to its eight neighbours (the next one that isn't on top of it, up to
   three away; across the seam of a grid whose first and last columns or
   rows meet), the cross products of each two neighbouring directions
   averaged.
6. **Stitching.** Where a patch's edge has a point that the matching
   edge of another patch in its group lacks (both ends of that edge's
   piece the same within 0.1 units), the other gets a column or row
   through it: halfway between its neighbours on every row, at the point
   on the edge. Without this, the two edges wouldn't meet: a hairline
   crack.

### Curves' detail by distance

As it draws, the original leaves out rows and columns of a patch, the
more the farther it is *(from the code)*:

- Each column and row keeps an error from the cutting, 1 over how far
  the curve strayed from straight where it was cut, or 0 for those it
  never leaves out ([shader.md](shader.md), In Reluva, gives the rule).
- A view keeps the first and last row and column, and those whose error
  is no more than `r_lodCurveError` (250 by default, kept between runs)
  over how far the group's centre (the patch's bounds in the map) lies
  in front of the eye along the way it looks, less the group's radius,
  at least 1 (`stvoyHM.exe` 0x4767f0, with the distance inline from
  0x47681a; `stvoy.exe` 0x464fd2; `jk2sp.exe` 1.03's 0x482de0;
  `jk2mp.exe`'s 0x4942e0). Every patch of a group is at the same
  distance, and stitching gives the columns added to meet a neighbour
  the neighbour's errors, so the group's patches still meet.
- A grid taller than wide is turned on its side first, each row
  reversed; the squares left are each drawn as two triangles, top left,
  below it, right of it; then right of it, below it, diagonally
  (`RB_SurfaceGrid`).
- A setting under 0 gives the least detail (the edges alone) in
  `jk2sp.exe` and both Elite Force programs, which divide it all the
  same; `jk2mp.exe` alone takes it as 0.
- A brush entity's curve has its centre moved with the entity before
  the distance is measured.

Reluva does the same for the level's own curves, each time a view's
list of surfaces is made (`WorldRenderer::appendCurve`), winding the
triangles the way the map's normals face as it does at full detail.
The curves of brush entities (doors, lifts) are always drawn whole, and
dynamic lights and the stencil shape of a mirror or portal use the
whole curve; Jedi Outcast's surface sprites on a curve stand on the
rows and columns kept ([shader.md](shader.md), In Reluva).

### Fog volumes

A fog's box is its brush's first six sides, the axial ones (Quake III's
`R_LoadFogs`; Raven's maps do the same, [rbsp.md](rbsp.md)). A level
surface's fog is its own fog field. As Elite Force's renderers pick it
(`stvoyHM.exe` 1.2, `stvoy.exe` 1.2; the routines are Quake III's), for
everything else the fogs are tried in the file's order, and the first
whose box overlaps it is taken; none if none does, or if the view has no
level (`RDF_NOWORLDMODEL`):

- **a model**, by the sphere of its frame: the frame's centre moved by
  the entity's origin, not turned, and the frame's radius (MD3
  0x4781d0, MDR 0x47799e; `stvoy.exe` 0x465d1e). Overlapping is strict:
  a sphere's box only touching a fog's is out of it;
- **every other entity** (sprites, beams, lines, rails, lightning,
  cylinders, electricity...; all of types 1-14 but the portal surface,
  8), by the sphere at its origin with its radius field (0x456631;
  `stvoy.exe` 0x446c50), the same way;
- **a polygon** the client game adds, by its points' bounds, where
  touching counts (0x46b9e1; `stvoy.exe` 0x45c441).

Which shaders a fog covers is the same in both engines' and Jedi
Outcast's ([shader.md](shader.md), Fog).

## In Reluva

### Collision

How Reluva moves things through a map (`collision.cpp`; the behaviour is
Quake III's, the code Reluva's own). Brushes are convex volumes, each the
intersection of the half-spaces behind its sides' planes, with the
contents of its shader (`solid`, `playerclip`, `water`...); the compiler
adds bevel planes so boxes slide along edges properly. A trace sweeps an
axis-aligned box from a start to an end: the box is made symmetric about
its centre, and each plane is pushed out by how far the box reaches along
its normal (the sum of `|normal[i]| * halfSize[i]`), which turns the box
into a point. Through the BSP tree, the swept box goes down whichever
sides of each node's plane it touches, to the leaves, and is clipped
against the leaves' brushes (each brush once per trace) whose contents
share a bit with the mask: the line is inside a brush between the last
plane it enters and the first it leaves. The move stops 1/8 unit short
of what it hits, so the next move doesn't start inside it. A trace that
starts inside a brush reports `startSolid`, and `allSolid` when it ends
inside too. Brush models (`*1`, `*2`... for doors and lifts) have no tree
of their own: their brushes are tested directly, in the model's own
coordinates.

A brush model that stands somewhere else and is turned (an entity's
origin and angles: pitch, yaw, roll) is traced as the original's
`CM_TransformedBoxTrace` does (`CollisionWorld::transformedTrace`):

1. The moving box is made even about its middle, and the move shifted by
   that middle, then by the model's origin.
2. If the model is turned, the move's two ends are turned into the
   model's own axes: each the dot products with its forward, left and up
   (Quake III's angle vectors, right negated). The box itself isn't
   turned, as the original's (turning it would spoil the brushes'
   bevels), so a turned model's collision with a box is approximate,
   exactly as in the original.
3. A hit plane's normal is turned back by the same axes, and the end is
   worked out again along the move in the world.

Points are tested the same way (`CM_TransformedPointContents`): moved by
the origin, then turned into the model's axes. The temporary box model
is never turned. Both games' servers, their client games and the game's
entity-contact test all go through these.

Capsules (Jedi Outcast's engine, as Quake III 1.32's): a trace can take
its box as an upright capsule, and an entity flagged `SVF_CAPSULE` is
one. A box's capsule is as wide as the box's narrower half-size (across
or up), its two end spheres' centres that far in from the top and the
bottom. Against a plane, a capsule reaches its radius plus `|normal.z|`
times the spheres' distance from the middle. A box moving against a
capsule is turned round: the capsule's reach against the planes of a box
the mover's size where the capsule stands, so its ends are flat to a
box. A capsule moving against a capsule is a point against one of the
two radii added and the two spheres' distances added: the side, an
upright cylinder, and the two end spheres, solved exactly. Against a
turned brush model a capsule's axis turns with the model, as a box
does. Jedi Outcast 1.02a's own code never asks for one: its game and
client game call the capsule traces nowhere, and set `SVF_CAPSULE` on
nothing.

#### Curved surfaces

Curved surfaces (patches) collide too, when their shader's contents
share a bit with the mask. They are found through the leaves' surface
lists, or a brush model's surfaces. Reluva builds and traces them as
jk2sp.exe does (`patch_collision.cpp`), which is Quake III's later
method *(from the code)*:

1. **The grid.** When the map loads, a patch of 3 to 129 control points
   each way (both odd) becomes a grid of points on the curve (0x40dca0).
   Its columns first: a column whose first and last points are within a
   tenth of a unit of each other in every row wraps round (0x40e090).
   Each run of three, a point on the curve, a control point and a point
   on the curve, is looked at in every row: where the curve's midpoint
   is less than 16 units from the chord's in every row, the control
   column is dropped; otherwise every row's curve is halved there (its
   midpoint and the two new control points put in) and the first half
   looked at again (0x40e130). Then a column the same as the one before
   (within a tenth) is dropped (0x40e450). The grid is turned over
   (0x40df20) and the same done to the rows. It stays turned over.
2. **Planes.** Each grid cell is two triangles, (i,j), (i+1,j),
   (i+1,j+1) and (i+1,j+1), (i,j+1), (i,j), each with its plane: normal
   (c − a) × (b − a). One already made is used again when it faces the
   same half of the way and the three points are within a tenth of it,
   so neighbours in one plane share it (0x40e5b0).
3. **Facets.** A cell whose triangles share a plane is one facet;
   otherwise each triangle is one, bounded on the diagonal by the
   other's plane. A facet's sides are bounded by the neighbouring
   triangles' planes (across a wrapped edge too); where there's no
   neighbour, or it's in the same plane, by an edge plane: through the
   edge and a point 4 units out along the triangle's normal. A border
   faces away from the facet unless the facet's points are all in front
   of it (by a tenth); a border the facet lies flat in is dropped, and
   so is the facet.
4. **Checks and bevels.** A huge square on the facet's plane, cut by its
   borders, must leave something inside the map's bounds (65535), or the
   facet is dropped. From what's left: the axial planes of its bounds,
   and planes along its slanting edges square to an axis that have the
   whole facet behind them (by a tenth), are added as borders unless one
   like it is there already (normals within 0.0001, distances within
   0.02); and last, the facet's own plane turned round.

A box or capsule is traced against each facet as against a thin brush
(0x40f8f0): its plane and borders, each pushed out by the shape, and the
same rules for entering and leaving (0x40f7b0) as a brush's, an eighth
of a unit short. Unlike a brush, a facet doesn't hold what starts inside
it, and one entered through its last border, the back of its plane,
isn't hit: a patch stops only what comes at its front. A point (no box)
is traced differently (0x40f4e0): it hits a facet where it crosses the
facet's plane from the front while behind, or level with, every border.
A trace that doesn't move (start and end the same) is in a facet when
the box straddles the facet's plane and is on the facet's side of, or
across, each border (0x40fdf0); then it is stuck (`startsolid` and
`allsolid`), with the patch's contents. A trace that hits a patch takes
its shader's surface flags and contents (0x412770).

What this means in a game: the grid is only as fine as 16 units off
the curve, so on a bump something stands up to that far below the drawn
surface, and a small round patch can collide as a diamond; and a curve
seen from behind lets everything through.

Reluva keeps a patch's facets in runs of 16 (in grid order) under one
box, and runs of 16 runs under another, so a trace skips most of a big
curve at once; the original tests every facet of a patch whose bounds
the trace reaches. The result is the same.

Distances to planes, for brushes and patches alike, are worked out in
double and rounded to a float once (the original's x87 code keeps them
on its stack until then, 0x412843): a box exactly touching a slanted
plane is then a ten-thousandth outside it rather than inside, and
doesn't stick there. So are the fractions where a sweep crosses a plane:
one entering is held at 0 and one leaving at 1, and each is compared
with the fraction so far before it is rounded (0x412910); and the end
point, the start plus the fraction of the way (*from the code*).

Elite Force's engine (stvoy.exe 1.2) builds and traces patches the same
way, function for function: the grid, the planes, facets, bevels, the
three traces and the rules for crossing a plane (0x40c310 to 0x40e890)
match jk2sp.exe's but for where they are kept. Two sizes differ: each
facet is cut from a square 8192 from its middle to each side, not 65535
(0x40f360), and a facet wider than 4096 on any axis is dropped, with no
check of where it lies (0x40e060). No retail map has a facet wider than
1920, but the smaller square moves some bevel planes by a few
thousandths, so Reluva builds Elite Force's maps (Quake III's format)
with Elite Force's sizes and Jedi Outcast's (Raven's) with its own
*(from the code)*. Elite Force also works out a triangle's plane through
its cross product and normalising routines (0x40d7d0), each result
rounded to a float, where jk2sp.exe keeps them on the x87 stack. Reluva
works them in floats for both, so a plane can differ from either
original's in its last bit *(from the code)*.

### What the reader checks

Every lump lies inside the file and holds whole records; every index into
another lump is in range (node planes and children, leaf ranges, model and
brush ranges, surface shaders, vertices and indices); a patch's size
matches its vertex count; vis data covers every cluster. Errors name the
record, the field and its value, e.g. `BSP surface 0: index 2 is vertex 3
(of 3)`. The rest of the engine relies on this and doesn't check again.

#### Tolerated, as the original engine does

Some Elite Force maps hold values out of range that the original engine
accepts. Reluva corrects them the same way and counts them (`Bsp::fixes`,
shown in the map viewer and by `reluva-tool idtech3 bsp-check`):

| Value | Original behaviour | Reluva sets |
|---|---|---|
| surface lightmap ≥ lightmap count | lit by its vertex colours | lightmap −1 |
| surface fog that doesn't exist | not checked | fog −1 |
| flare (or bad surface) with vertices or indices | never used | no vertices or indices |
| unknown surface type | (ioquake3 refuses the map) | type 0, never drawn |

The original's behaviour was read from the GPL Quake III Arena renderer
(`tr_bsp.c`, `tr_shader.c`). The last row is more lenient than Quake III,
since Elite Force's engine may differ; maps that need it show up in
`bsp-check`'s counts.

## Sources and checks

All lumps are read and cross-checked; the light grid's points are read
into the same form as Raven's ([rbsp.md](rbsp.md)), one style each, a
black point marked as in a wall. Every
one of the 67 retail maps is version 46 with the
record sizes below, and 27 of them need the corrections described at the
end.

Sources: the GPL Quake III Arena source (`code/qcommon/qfiles.h`, the map
compiler and renderer) and the community's "Unofficial Quake 3 Map Specs".
The fog choices were read in `stvoyHM.exe` 1.2's and `stvoy.exe` 1.2's
code *(from the code)*, and a unit test (`idtech3.unit.formats`, "level
fog") checks Reluva's; they haven't been compared with the running game.

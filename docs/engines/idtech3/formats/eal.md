# id Tech 3: EAX Manager level files (`.eal`)

> **Status:** decoded · **Code:** `src/engines/idtech3/formats/eal.cpp`, `src/engines/idtech3/audio/eax.cpp` · **Checked on:** Jedi Outcast's 58 files, 1.02a's 17 and 1.03's 41 (December 2026) · **Confidence:** the layout confirmed; the behaviour from the code (`EaxMan.dll`) unless marked

## Overview

Creative's EAX Manager (`EaxMan.dll`, which Jedi Outcast ships) answers a
game's questions about a level's sound: which reverb environment the
listener is in, and how much the walls and obstacles between a sound and
the listener muffle it. It reads them from a file made for each level by
Creative's EAGLE tool, which Jedi Outcast keeps as `eagle/<map>.eal`
(17 levels in 1.02a's `assets1.pk3`, 41 in 1.03's `assets2.pk3`, which
changes `ns_streets`, `yavin_canyon` and `yavin_temple`). How the game
uses them is on [jk2's EAX page](../games/jk2/systems/eax.md).

A file holds reverb environments, materials (what lies between two
rooms), and a geometry: a BSP tree splitting the level into rooms, a
table of which environment each room has, a table of the material
between each pair of rooms, and boxes, obstacles inside a room.

Points are in DirectSound 3D's space, as the game hands them over: the
game's (x, z, y).

## Layout

A RIFF file, little-endian, of form `eal `. Chunks follow one another
with no padding (every size in the shipped files is even). The DLL finds
each by its tag, so their order doesn't matter.

| Chunk | Size | |
|---|---|---|
| `majv` | 4 | u32 3; a file without it is refused (0x80040004), with another value too (0x80040005) |
| `minv` | 4 | u32 0, the same |
| `exep`, `cmds`, `dfil` | 260 each | the authoring tool's paths, never read; past the 0 is left-over memory |
| `lisa` | 12 | three floats: distance, rolloff and Doppler factors *(inferred)*, mostly (1, 1, 1); the game doesn't ask for them |
| `gdfm` | 12 | diffraction: i32 the most it takes off (mB), f32 its low frequencies' ratio, i32 the angle (degrees) |
| `denv` | 112 | the default environment |
| `dsrc` | 112 | the default source settings, which the game doesn't ask for |
| `dmat` | 16 | the default material |
| `LIST` `envp` | | environments: `num ` (u32 n), `nams` (n names of 32 bytes), `lisp` (n environments of 112 bytes) |
| `LIST` `srcp` | | sources: `num `, `nams`, `fils` (n paths of 260), `srca` (n of 112); not used by the game |
| `LIST` `matp` | | materials: `num `, `nams`, `mata` (n of 16) |
| `LIST` `gemp` | | geometries: `num `, `nams`, `fils`, `gema` (the geometries one after another) |

A list whose `num ` is missing or 0 is skipped. An environment is EAX
3.0's listener properties, `EAXLISTENERPROPERTIES` in Creative's SDK:
environment, size, diffusion, room, room HF, room LF, decay time, decay
HF and LF ratios, reflections, reflections delay, reflections pan (3
floats), reverb, reverb delay, reverb pan, echo time and depth,
modulation time and depth, air absorption HF, HF and LF references, room
rolloff factor, flags. Levels are i32 mB; the rest floats, the
environment and flags u32.

A material is i32 level (mB), f32 low-frequency ratio, f32 room ratio,
u32 flags: 1 obstructs (the direct path only), anything else occludes
(3 in the files).

### A geometry

| Size | |
|---|---|
| 20 | i32 instances, rooms (R), root node, nodes, leaves (nodes + 1 in every file) |
| 4 each | the instances' source ids |
| 12 each | the instances' positions |
| 4 × R | each room's environment, −1 the default |
| 4 × R | not read by the DLL |
| 4 × (R + 1)² | the material between two rooms: row the listener's room + 1, column the sound's + 1; −2 nothing, −1 the default material, else a material |
| 44 each | the nodes: f32 a point on the plane (3), f32 its normal (3), i32 front, i32 back, 12 bytes not read; a child with bit 31 set is a leaf, by the bits below it |
| 8 each | the leaves: a word not read, i32 its room (−1 none) |
| 4 | i32 boxes |
| 28 each | the boxes: i32 room, f32 min (3), f32 max (3), sorted by room |

Instances place the authoring tool's sources in the level; the game
never asks for them.

Across the 58 files: 527 environments, 56 materials, 1,947 rooms, 16,903
nodes, 389 boxes, and one geometry each. `gdfm` is (−6000, 0.25, 90) in
54; `cairn_assembly` and `doom_comm` have −3000, `doom_shields` −2000,
`ffa_bespin` −4000 at 60 degrees. `dmat` is (0, 0.25, 1.5, 3) in all, and
the one obstructing material is `doom_shields`' "Obstruction Light"
(−800, 0.25, 0, 1).

## Behaviour

The manager's object (its interface's table at 0x1000e188) loads a file
(0x10001790), and answers three questions:

- **An environment** (0x10002580): −1 is `denv`, or EAX 3.0's Generic
  preset (0x10001470) with no file loaded; an environment by its number;
  any other number fails (0x80040001) and writes nothing.
- **The listener's** (0x10002810): the room its point is in, and that
  room's environment (−1 if the point is in no room or the number is out
  of range). With flag 1, the room and the point are kept for the next
  question; the game always sets it.
- **A sound's** (0x100028a0): obstruction 0 and its LF ratio 0,
  occlusion 0, its LF ratio 0.25 and room ratio 0.5 to begin with. Then
  the material between the listener's kept room and the sound's: one
  that obstructs sets the obstruction and its ratio, any other the
  occlusion and its two ratios; −2 sets nothing, and a number past the
  materials is the default material. If the two are in the same room,
  diffraction follows.

**The room** a point is in (0x100048c0): from the root, at each node
d = normal · (point − node's point); the front child if d ≥ −1 (the
plane is 1 unit thick, 0x10004740), else the back, down to a leaf.

**Diffraction** round the boxes of the sound's room, in the file's
order, starting from 0:

- Each box's outcodes for the kept listener point and the sound's: x
  below the box 0x20, above 0x10; y 8, 4; z 2, 1 (strictly outside). A
  box both are outside on the same side of is passed over.
- The faces the sound is outside of, in x, y, z order (0x10002bbc): the
  line from the sound to the listener is met with the face's plane, with
  no check that the point is between them, and the first face the point
  is on (its edges counting) is the one. Faces are numbered 0 z min,
  1 z max, 2 y max, 3 y min, 4 x min, 5 x max.
- From that point to an edge: along y for the x and z faces, along z for
  the y faces, to the box's min if the point is at or past the box's
  middle on that axis, else to its max. The term is the level if the
  directions from the edge to the listener and to the sound make a dot
  product ≥ 0; else, with x the dot product + 1 and t the angle ×
  0.011111111, the level × x / t (made whole towards 0) if x < t, else
  the level.
- The least of the terms is kept; once it reaches the level, it's the
  level and the boxes stop.
- If it's below 0: the obstruction is the lower of it and the
  material's, and its LF ratio the higher of `gdfm`'s and the
  material's.

The x87 values are rounded to floats where the DLL stores them.
Loading or freeing a file forgets the kept room but not the kept point.

## In Reluva

`parseEal()` reads the environments, materials and first geometry, with
the defaults above for chunks that are missing; it refuses a file that
isn't version 3.0 or whose geometry runs past its chunk. `EaxRooms`
answers the three questions as the DLL does; a tree that loops or names
nodes it hasn't ends at no room.

## Sources and checks

- The layout and the answers from `EaxMan.dll` (MD5
  `92b6f8cd172fd1e7b319c0760377f1f5`, the same in 1.02a and 1.03), at the addresses above.
- Every shipped file read with nothing left over, by a test program
  written from that reading; Reluva's answers match it on 23,200 random
  pairs of points across the 58 files, 972 of them diffracted (December
  2026). The unit test `idtech3.unit.sound` (`eax`) builds a file.
- The environments' fields as Creative's EAX 3.0 SDK documents them
  (published).

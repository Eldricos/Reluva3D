# The Haunting of Majesty Manor: the particle effect (`.eff`)

> **Status:** decoded · **Code:** `src/engines/tgb/formats/effect.cpp` · **Checked on:** the CD release's one file, read to its end · **Confidence:** layout confirmed; what the graphs do is inferred

## Overview

`ghost_hunter/data/particles/heathers_orbs.eff` (5,432 bytes) is the only
effect: the glowing orbs that drift through the rooms. Every one of the 19
rooms has it, at layer 1.

An effect has emitters, each making its own particles. This one has two.
Each value that can change with time is a **graph**: points in time, each
with a value.

## Layout

A flag is a byte, 0 or 1. A text is a u8, then as many bytes.

| Size | Field |
|---|---|
| u32 | 1 |
| (varies) | The object, as any other in a room has |
| `2DPF`, u32 | The effect; its version, 2 |
| (varies) | [Its graphs](#graphs): 15 |
| u8 | A flag: whether it's shown *(inferred)* |
| u32 | Emitters, how many, then [each one](#an-emitter) |
| u8, f32 | Whether it's playing, and for how long it has |
| 2 x u8 | Flags: whether it's being stopped |
| u32 | How it ends: 0 never, 1 it starts again, 2 it's deleted, 3 it stops |
| f32 | The seconds after which it does |

The game's effect never ends.

### The object

Its place, size, speed and the like, which the room's script sets again:

| Size | Field |
|---|---|
| `2DSO`, u32 | Its version, 11 |
| 87 | Its fields |
| `2DPM`, u32 | How it moves and collides; its version, 5 |
| u32 | Corners, how many |
| 141 | Its fields |
| 2 x f32 each | A corner |
| text | A material's name: none |
| u8 | A flag: whether it's fixed to another object. If it is, more follows |

### Graphs

A u32, how many; then each one:

| Size | Field |
|---|---|
| text | Its name: `quantity_base`, `sizex_life` |
| `2DGF`, u32 | Its version, 2 |
| f32 | How many times it runs in its longest time |
| f32 | What its values are multiplied by |
| f32 | The last time it can have: 1000, or 1 for a `_life` graph |
| f32 | The least value it can have |
| f32 | The greatest value it can have |
| f32 | The value it has when nothing sets one |
| u32 | Points, how many |
| 2 x f32 each | A point: its time and its value |

After the last, a flag; if it's 1, the name of the graph last chosen in
the editor.

Between two points the value goes evenly from one to the other (0x4eab42).
What a graph's ending says of it:

- **`_base` and `_var`:** a value, and how much is added or taken at random.
- **`_life`:** a value over a particle's life, from 0 to 1.
- **`_scale`:** a value for the whole effect, over every emitter's.

### An emitter

| Size | Field | Method that sets it |
|---|---|---|
| `2DPE`, u32 | Its version, 3 | |
| (varies) | Its graphs: 32 | |
| text | Its name | `setEmitterName` |
| 8 x f32 | A particle's corners, from the pivot | |
| f32 | For how long it has played *(inferred)* | |
| u8 | A flag, not known | |
| u8 | Whether a particle's height is its width | `setFixedAspect` |
| 2 x f32, f32 | The fixed force's direction, and its angle in degrees | `setFixedForceAngle` |
| u32 | How particles are turned: 0 along their way, 1 by a fixed angle, 2 at random | `setParticleOrientationMode` |
| f32, u8 | Along their way: an angle added, and whether they stay so | `setAlignAngleOffset`, `setAlignKeepAligned` |
| f32, f32 | At random: an angle added, and the arc it's in | `setRandomAngleOffset`, `setRandomArc` |
| f32 | The fixed angle | `setFixedAngleOffset` |
| u32 | Where particles start: 0 a point, 1 a line across, 2 a line down, 3 an area | `setEmitterType` |
| 2 x f32 | The pivot | `setPivotPoint` |
| u8 | Whether the effect's emission graphs are used | `setUseEffectEmission` |
| u8 | Whether the emission turns with the effect | `setLinkEmissionRotation` |
| u8 | Whether particles are added to what's behind | `setIntenseParticles` |
| u8 | Whether there's only one particle | `setSingleParticle` |
| 2 x u8 | Whether particles move, and turn, with the emitter | `setAttachPositionToEmitter`, `setAttachRotationToEmitter` |
| u8 | Whether the first particle is in front | `setFirstInFrontOrder` |
| u8 | The flag not known, again | |
| u8, 2 x u32 | Whether particles are blended, and OpenGL's two factors | `setBlending` |
| u8 | Whether it's shown *(inferred)* | |
| u8 | Whether the picture is an animation. If it is, more comes before its name | `setAnimationName` |
| text, u32 | The picture's name and which part of it | `setImageMap` |
| u32 | Particles in the air, how many: 0. If there are, each one follows | |

The order is confirmed, by the program's code for saving one (0x4f61b6).
What a flag does is inferred from the name of its method.

The game's two:

| Emitter | Picture | Particles |
|---|---|---|
| `orb_emitter` | `particles5ImageMap`, part 3 | From a point, 25.6 a second *(inferred)*, up to 7.5 wide, living 1.5 to 1.75 seconds |
| `glow` | `particles2ImageMap`, part 3 | 12.4 a second *(inferred)*, 65.3 wide, living 0.75 seconds |

## In Reluva

`Effect` reads a file, but not one that's fixed to another object, that
has an animation, or that was saved with particles in the air: it says so.
What's in the object is passed over. `reluva-tool tgb effect <file>`
prints an effect, and the data viewer's scripts page shows the same.
Drawing it is phase 7 of [the plan](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the file, and the program's code for
  saving each part: the object (0x514b04, 0x503a59), the effect
  (0x4f018a), a graph (0x4ea7ff) and an emitter (0x4f61b6). A field is
  named for the script method that sets it, found by the program's table
  of methods, which the program logs when asked.
- **How it was checked:** Reluva reads the file to its last byte.

## Open questions

- **How particles are made and moved** from the graphs: how many are left
  over from one frame to the next, and in what order random numbers are
  drawn.

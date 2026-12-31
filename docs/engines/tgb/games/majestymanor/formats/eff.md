# The Haunting of Majesty Manor: the particle effect (`.eff`)

> **Status:** partial · **Code:** none yet · **Checked on:** the CD release's one file · **Confidence:** inferred unless marked

## Overview

`ghost_hunter/data/particles/heathers_orbs.eff` (5,432 bytes) is the only
effect: the glowing orbs that drift through the rooms. Every one of the 19
rooms has it, at layer 1.

An effect has emitters, each making its own particles. This one has two.
Each value that can change with time is a **graph**: points in time, each
with a value.

## Layout

A u32 of 1, then parts that each start with four letters and a u32, their
version:

| Letters | Version | What | Where in the file |
|---|---|---|---|
| `2DSO` | 11 | The object, as any other in a room has | 4 |
| `2DPM` | 5 | Not known | 99 |
| `2DPF` | 2 | The effect: its graphs, 15 | 286 |
| `2DPE` | 3 | An emitter: its graphs, 32 each | 1224, 3332 |
| `2DGF` | 2 | One graph | 79 of them |

### A graph

Confirmed: all 79 read this way, each ending where the next begins or its
emitter's own fields do.

| Size | Field |
|---|---|
| u8, then as many bytes | Its name: `quantity_base`, `sizex_life` |
| 4 | `2DGF` |
| u32 | Version, 2 |
| f32 | 1.0 in every graph |
| f32 | 1.0 in every graph |
| f32 | The last time it can have: 1000, or 1 for a `_life` graph |
| f32 | The least value it can have |
| f32 | The greatest value it can have |
| f32 | The value it has when nothing sets one |
| u32 | Points, how many |
| 2 x f32 each | A point: its time and its value |

What a graph's ending says of it:

- **`_base` and `_var`:** a value, and how much is added or taken at random.
- **`_life`:** a value over a particle's life, from 0 to 1.
- **`_scale`:** a value for the whole effect, over every emitter's.

## In Reluva

Not read yet: [the plan](../PLAN.md#phases) has it in phase 4, and its
drawing in phase 7.

## Sources and checks

- **Where the facts come from:** the file. The program writes the same
  letters at 0x51e4a8 (`2DSO`), 0x508663 (`2DPM`) and 0x4f2129 (`2DPF`),
  which is where to look for the rest.
- **How it was checked:** a script of ours read every graph.

## Open questions

- **The fields between the graphs:** 298 bytes before the first, 37 and 172
  before each emitter's, and 168 at the end. They name the emitters'
  pictures (`glow`).

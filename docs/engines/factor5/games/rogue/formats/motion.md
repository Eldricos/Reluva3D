# Rogue Squadron 3D: walkers' motions (`_walk`, `_start`, ...)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/motion.cpp` · **Checked on:** English 1.3, all 10 files · **Confidence:** confirmed on the files unless marked

## Overview

How the walkers' parts move, beside their models: walking (`_walk`),
starting, stopping and falling (`_die`).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 1 |
| 4 | 4 | 12 |
| 8 | 4 | 0 |
| 12 | 4 | 28: where the parts are |
| 16 | 4 | 5 or 0, meaning unknown |
| 20 | 4 | 0 |
| 24 | 2 | How far the walker goes *(guessed)* |
| 26 | 2 | How many parts |
| 28 | 28 each | The parts |

### A part (28 bytes)

One for each of the [model's](hob.md) nodes but the first, in its order.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many keys; 0 for one that's still |
| 4 | 4 | Flags: 4, a turn for each key; 8, a position for each |
| 8 | 4 | Where the keys' times are: 2 bytes each, 4096 the whole motion |
| 12 | 4 | 0 |
| 16 | 4 | Where its scale is: three signed 16-bit numbers, 4096 is 1 |
| 20 | 4 | Where its turns are: quaternions, x, y, z, w, of the same |
| 24 | 4 | Where its positions are: three signed 16-bit numbers, 256 is 1 |

Without its flag there's one turn, or one position, for the whole motion.

## In Reluva

`factor5::parseMotion`; `reluva-tool factor5 formats` counts their parts
and keys. The viewer doesn't play them.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** the tables fill each file exactly, every
  quaternion's length is 1, times rise from 0 to 4096, and the parts are
  as many as the model's nodes less one. `factor5.unit.formats` reads one
  built in the test.

## Open questions

- The two unknown fields.
- Whether a turn replaces the node's own or adds to it. Playing one on its
  model would show it.

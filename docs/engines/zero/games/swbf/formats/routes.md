# Star Wars Battlefront: paths and routes (`PATH`, `plan`)

> **Status:** partial · **Code:** `src/engines/zero/formats/routes.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

A map's file has two things about getting around, beside its
[world](worlds.md): paths, which are lists of places with a name, mostly
where soldiers come from; and one plan, by which the computer's soldiers
and vehicles find their way.

## Layout

### Paths (`PATH`)

One chunk of `path` chunks, each with (0x614840):

| Chunk | Holds |
|---|---|
| `NAME` | Its name: `CP1SpawnPath`, `boundary1` |
| `INFO` | Three 16-bit numbers: how many nodes, 0 or 2, and 3 to 5, not worked out |
| `PROP` | The names of things nodes can have, `num_respect_bridge_flags` and `num_pause_times`, and how many do: none |
| `PNTS` | The nodes, 28 bytes each: a place (three floats) and a turn (a quaternion, w first) |

### The plan (`plan`)

`INFO` has three 16-bit numbers: how many hubs, connections and sizes of
mover (always 5). Then `NODE` has the hubs (0x4cbc60):

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | Its name |
| 16 | 12 | Its place |
| 28 | 4 | Its radius: a ball of open ground |
| 32 | 8 | The connections that meet there, by number; 0xff for none |
| 40 | 4 each | Which way to go on: for each size, for each hub |

And `ARCS` the connections, 22 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | Its name |
| 16 | 1, 1 | The hubs at its ends |
| 18 | 4 | A bit for each size that can use it. 0x20 is set in about half, for a reason not worked out |

Which way to go on is up to four choices, a byte each: the low three bits
are the connection's place among the hub's eight, and the high five its
share of 31 (0x4cbad0). The program draws a number below 31 and takes from
it the shares in turn until none is left; it goes round the choices
again rather than go back the way it came. 0 means there's no way.

### Sizes

| Bit | Mover (0x4aa9e0) |
|---|---|
| 0 | Soldiers |
| 1 to 4 | Vehicles, by their class: hovering, small, medium, huge *(guessed)* |

## In Reluva

`readPaths` and `RoutePlan` read them.

## Sources and checks

- **Where the facts come from:** the files, and the program's code at the
  addresses given.
- **How it was checked:** `reluva-tool zero open` reads all of them. In
  `nab1`, `geo1` and `hot1` every way in the tables was followed: each step
  uses a connection for that size, and all but 3 of 6,930 arrive. The unit
  tests are in `zero.unit.maps`.

## Open questions

- Where the program takes the heights of some hubs from: in the files, all
  of `bes1`'s and `kam1`'s are within a few centimetres of 0, a hundred
  metres below the platforms, and those of `bes2`'s upper floor are 17 metres
  below it. Reluva goes by how far they are across, and counts a hub under
  or over somebody as theirs.
- The 0x20 of the connections' flags, and `INFO`'s other numbers.
- `boundary1`, a path in five maps: what it does.

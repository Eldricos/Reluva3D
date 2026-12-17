# Battleship: Surface Thunder: mission scripts (`.gle`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English 1.0 release's `ai.mgf`: its 379 `.gle` files laid out as below, the second mission's gate and reward scripts read in full · **Confidence:** confirmed unless marked

## Overview

`ai.mgf` ([mgf.md](mgf.md)) holds 381 small compiled scripts, `.gle`
(and two `.slg`), which work a mission's objects: its gates, crates,
waypoints and the like. A mission's map (`.gmb`, in `Maps.mgf`) names
the script each object runs, without the `.gle`. Each script is a
graph of nodes, each a command with a number, leading to one node or
another by what the command answers. Reluva doesn't read them yet;
they were decoded to see when the second mission's gates open
([running.md](../systems/running.md#arcades-second-mission)).

## Layout

All numbers little-endian.

### The header

| Offset | Size | What |
|---|---|---|
| 0x00 | 4 | 0x2498affe in every file, a magic number *(inferred)* |
| 0x04 | 4 | 2 |
| 0x08 | 4 | 0 |
| 0x0c | 4 | The node count |
| 0x10 | 4 | The number of labels (below): 0, or from 1 to 9 in 34 files |
| 0x14 | 4 | 0 |

### The nodes

From 0x18, the nodes one after another, numbered from 0. Each is its
command's name, null-ended (`START`, `MAX RESCUE`, `GATE OPEN`,
`END`), then four 32-bit numbers: the command's argument, a second
number, the node to go to on 1 and the node to go to on 2, -1 for
none. The second number is 0 in all but 182 of the 3914 nodes; 162 of
those are `SHOWGRP`'s, 1 in the ones read.

### The labels

Where the count at 0x10 isn't 0, 80 bytes follow the nodes: 20
32-bit words. Word *n*, for *n* below the count, is the node of `LABEL
n`, where `GOTO n` goes *(inferred)*: in 30 of the 34 files the words
are exactly those nodes, and all 161 `GOTO`s in the files name a label
their file has. In the other 4 the labels' numbers skip one (0, 1 and
3 in `PatrolChase.gle`), the word for the missing one holds something
else, and the highest label is left out. The words past the count
look like memory left over from the tool that wrote the file (`d8 fa
63 00` and the like, much the same in each such file).

## Behaviour

### Commands

The program registers each command by name with its handler
(0x440660, called from 0x408b34 for `GATE OPEN` and 0x408c28 for `MAX
RESCUE`, among others). A handler returns 1 or 2:

- `MAX RESCUE` (0x4079f0) returns 1 when more rafts have been delivered
  (0xbb4204) than its argument, 2 otherwise.
- `GATE OPEN` (0x407580) sets flag 0x8000000 on the script's object if
  that is a gate (kinds 307 to 309, by 0x427870), or else on every
  gate whose group (+0xc8) is the object's; it returns 1.

### Objects' scripts

An object takes a script by name (0x405710): the numbers of its
scripts are at +0x108 and their names at +0x120, 32 bytes each, the
one in use chosen by +0x104 (0x4055a0). The scripts' states are 0x218
bytes each, from 0xc74980, with the owner object's number at +0x170.
Running an object's script (0x4057a0) points 0xc743f4 at its state,
which the handlers read.

### Examples

`OpenRightnow.gle`, on a trigger box by the second mission's first
gate, in the gate's group:

| Node | Command | Argument | On 1 | On 2 |
|---|---|---|---|---|
| 0 | `START` | 0 | 1 | -1 |
| 1 | `MAX RESCUE` | 5 | 3 | 2 |
| 2 | `END` | 0 | -1 | -1 |
| 3 | `GATE OPEN` | 0 | 4 | -1 |
| 4 | `KILL` | 0 | -1 | -1 |

It opened the gate when the sixth raft was delivered.

`OverallMissoinReward.gle` (so spelled), on the second mission's exit
gate, has three labels, at nodes 8, 16 and 21. Its 29 nodes, the 8
`END`s left out:

| Node | Command | Argument | On 1 | On 2 |
|---|---|---|---|---|
| 0 | `START` | 0 | 1 | -1 |
| 1 | `FLAG IF` | 0 | 5 | 2 |
| 2 | `MAX RESCUE` | 5 | 4 | 3 |
| 4 | `SHOWGRP` | 300 | 6 | -1 |
| 5 | `GOTO` | 2 | -1 | -1 |
| 6 | `FLAG SET` | 0 | 7 | -1 |
| 8 | `LABEL` | 0 | 9 | -1 |
| 9 | `FLAG IF` | 1 | 15 | 10 |
| 10 | `MAX RESCUE` | 17 | 12 | 11 |
| 12 | `GATE OPEN` | 0 | 13 | -1 |
| 13 | `FLAG SET` | 1 | 14 | -1 |
| 15 | `GOTO` | 1 | -1 | -1 |
| 16 | `LABEL` | 1 | 17 | -1 |
| 17 | `MAX RESCUE` | 18 | 19 | 18 |
| 19 | `SHOWGRP` | 262 | 20 | -1 |
| 21 | `LABEL` | 2 | 22 | -1 |
| 22 | `FLAG IF` | 2 | 28 | 23 |
| 23 | `MAX RESCUE` | 10 | 25 | 24 |
| 25 | `SHOWGRP` | 269 | 26 | -1 |
| 26 | `FLAG SET` | 2 | 27 | -1 |
| 28 | `GOTO` | 0 | -1 | -1 |

Read as its names say *(inferred)*: each flag marks a step done, so
the script passes over each done step to the next and stops at the
first not yet due. Past 5 rafts delivered it shows group 300's
crates, past 10 group 269's, past 17 it opens the gate, and past 18
it shows group 262's. In the run the gate opened on the frame after
the 18th delivery, by the first case of `GATE OPEN` above.

## In Reluva

Nothing reads the format yet.

## Sources and checks

- **Where the facts come from:** the scripts' bytes, side by side;
  the program's handlers for `MAX RESCUE` and `GATE OPEN`, found from
  the store that opened a gate (the run command's `-watch`), and the
  code that gives objects their scripts, read with `reluva-tool
  pe-disasm`; the objects' script names, from a `-dump` of them in the
  second mission.
- **How it was checked:** the second mission's first gate opened on
  the frame `OpenRightnow`'s `MAX RESCUE 5` came true, and its
  `Gateclose67` (`SEARCH`, then `GATE CLOSE`) shut it once the ship
  was through; the exit gate opened on the frame
  `OverallMissoinReward`'s `MAX RESCUE 17` came true.

## Open questions

- What the nodes' second number is, and what `START` and `END` do
  with their numbers; how often a script runs (each frame, or on an
  event), and where the `FLAG` commands keep their flags.
- The other commands, and the two `.slg` files, which aren't laid
  out the same.

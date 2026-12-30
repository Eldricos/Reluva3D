# Battleship: Surface Thunder: mission scripts (`.gle`)

> **Status:** partial · **Code:** `src/engines/surfacethunder/formats/script.cpp` · **Checked on:** the English 1.0 release's `ai.mgf`: its 379 `.gle` files laid out as below, the second mission's gate and reward scripts read in full · **Confidence:** confirmed unless marked

## Overview

`ai.mgf` ([mgf.md](mgf.md)) holds 381 small compiled scripts, `.gle`
(and two `.slg`), which work a mission's objects: its gates, crates,
waypoints and the like. A mission's map (`.gmb`, in `Maps.mgf`) names
the script each object runs, without the `.gle`. Each script is a
graph of nodes, each a command with a number, leading to one node or
another by what the command answers. They were first decoded to see
when the second mission's gates open
([running.md](../systems/running.md#arcades-second-mission)). The two
`.slg` files are the editor's saves of two of them
([slg.md](slg.md)).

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
none. The second number is the command's second parameter, which
most commands don't have: it is 0 in all but 182 of the 3914 nodes,
162 of them `SHOWGRP`'s, where 1 shows the group and 0 hides it. What
each command's numbers are, and how many ways it branches, is in the
command table, `supreme.sai` ([sai.md](sai.md)).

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

The commands are those of `supreme.sai` ([sai.md](sai.md)); the
program gives the ones it handles their code by name (0x440660,
called from 0x408b34 for `GATE OPEN` and 0x408c28 for `MAX RESCUE`,
among others). `START`, `END` and `LABEL` have none. A handler is
given pointers to its node's two numbers and returns 1 or 2, or -1
when it has moved the script itself. Every command is in
[scripts.md](../systems/scripts.md); those that open the second
mission's gates:

- `MAX RESCUE` (0x4079f0) returns 1 when more rafts have been delivered
  (0xbb4204) than its argument, 2 otherwise.
- `GATE OPEN` (0x407580) sets flag 0x8000000 on the script's object if
  that is a gate (kinds 307 to 309, by 0x427870), or else on every
  alive object whose group (+0xc8) is the object's, without checking
  that they're gates; it returns 1.
- `FLAG SET n` (0x440940) and `FLAG CLR n` (0x440960) set and clear
  the script's flag *n*, and `FLAG IF n` (0x440920) returns 1 when it
  is set, 2 when not. Each script has its own 20 flags, words at
  +0x120 of its state (below), kept from frame to frame.
- `GOTO n` (0x4408e0) moves the script to `LABEL n` by its label
  table, or back to its start when it has no such label, and returns
  -1.

### How a script runs

Each frame of a mission, its step (0x433990) runs the scripts of all
its objects in the order of the object table (0x401d30), each once:
watched over three frames of the second mission, the 9 running each
ran once a frame. An object's script runs while its object is alive
and has one (+0xd4 bits 0x1 and 0x8). One more script runs after
them (0x43f8e0, given 0xbb3a40 at 0x4339c6), the mission's own
*(inferred)*. 0xbb3a40 isn't a script's state but holds one: its
script from +8, run while its +0 has bit 0x2, and the list of the
mission's waypoints' groups at +4.

A run (0x4406b0) goes from the node the script stopped at, running
each node's command and going on by its answer (0x4407f0), until the
next node's command stops a script (flag 2 in `supreme.sai`); 2000
nodes in one run end it too ("INFINITE LOOP BREAK"). If that command
is `END`, the script goes back to its start, so `END` itself never
runs and the next frame begins again from `START`; any other, such as
`KILL`, is where the next frame's run starts, and is run then. So a
script is checked from the top each frame, and its flags are what
carry it from one frame to the next.

### Objects' scripts

An object takes a script by name (0x405710): the numbers of its
scripts are at +0x108 and their names at +0x120, 32 bytes each, the
one in use chosen by +0x104 (0x4055a0). The scripts' states are 0x218
bytes each, from 0xc74980, with the owner object's number at +0x170.
Running an object's script (0x4057a0) points 0xc743f4 at its state,
and the run points 0x499ad8 at the script within it, from +4: the
number of its start node at +8, its label table at +0x10, the node it
is at at +0x14, where its nodes are (20 bytes each in memory) at
+0x18, and its flags at +0x120. After them come its 20 unit
variables, at +0x178, and its 20 waypoint variables, at +0x1c8
([sai.md](sai.md#the-commands)). Some commands, `NEXT WPT` among
them, copy the script's flags and variables to the scripts of the
other objects in its object's group (0x4057e0, the group by +0x198
and +0xb8).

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

Each flag marks a step done, so each frame the script passes over
the done steps to the first not yet due, and stops at its `END`. In
the run its flags 0 and 2 were set two frames before the gate
opened, and flag 1 as it opened. Past 5 rafts delivered it shows group 300's
crates, past 10 group 269's, past 17 it opens the gate, and past 18
it shows group 262's. In the run the gate opened on the frame after
the 18th delivery, by the first case of `GATE OPEN` above.

`missionflow.gle` isn't an object's: it is Arcade's order of missions,
a `MISSION`, `MSN DONE` and `MSN GOOD` for each of 30, ending in `WIN`
after the twentieth; `missionflowCheat.gle` has only the `MISSION`s.
How the program uses them is in
[running.md](../systems/running.md#missions-past-the-twentieth).

## In Reluva

`parseScript` (`src/engines/surfacethunder/formats/script.h`) reads a
script's nodes and labels. The data viewer's *Scripts* page lists them,
node by node.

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
  `OverallMissoinReward`'s `MAX RESCUE 17` came true. Every `.gle` read
  to its last byte by the game-files test's `readers` step; the unit
  test `surfacethunder.unit.script`.

## Open questions

None open.

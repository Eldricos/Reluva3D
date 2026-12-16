# Battleship: Surface Thunder: mission scripts (`.gle`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English 1.0 release's `ai.mgf`: its 379 `.gle` files laid out as below, the second mission's gate scripts read in full · **Confidence:** confirmed unless marked

## Overview

`ai.mgf` ([mgf.md](mgf.md)) holds 381 small compiled scripts, `.gle`
(and two `.slg`), which work a mission's objects: its gates, messages,
waypoints and the like. A mission's map (`.gmb`, in `Maps.mgf`) names
the scripts its objects run, `@` before a name (`@Gateclose67`). Each
script is a graph of nodes, each a command with a number, leading to
one node or another by what the command answers. Reluva doesn't read
them yet; they were decoded to see when the second mission's gates
open ([running.md](../systems/running.md#arcades-second-mission)).

## Layout

All numbers little-endian.

### The header

| Offset | Size | What |
|---|---|---|
| 0x00 | 4 | 0x2498affe in every file, a magic number *(inferred)* |
| 0x04 | 4 | 2 |
| 0x08 | 4 | 0 |
| 0x0c | 4 | The node count |
| 0x10 | 4 | 0, or in 36 files a count from 1 to 9 (below) |
| 0x14 | 4 | 0 |

### The nodes

From 0x18, the nodes one after another, numbered from 0, to the
file's end. Each is its command's name, null-ended (`START`, `MAX
RESCUE`, `GATE OPEN`, `END`), then four 32-bit numbers: the command's
argument, a second number (0 in every node read), the node to go to
on 1 and the node to go to on 2, -1 for none. The second number is 0
in all but 221 of the 3914 nodes.

Where the count at 0x10 isn't 0, 80 bytes follow the nodes: 20
32-bit words, the first as many as the count holding node numbers,
more places to start *(guessed)*; the rest what looks like memory
left over from the tool that wrote the file (`d8 fa 63 00` and the
like, much the same in each such file).

The program registers each command by name with its handler
(0x440660, called from 0x408b34 for `GATE OPEN` and 0x408c28 for `MAX
RESCUE`, among others). A handler returns 1 or 2: `MAX RESCUE`
(0x4079f0) returns 1 when more rafts have been delivered (0xbb4204)
than its argument, 2 otherwise; `GATE OPEN` (0x407580) opens the
script's object, setting its flag 0x8000000, and returns 1. Node 0 is
`START`.

For example, `OpenRightnow.gle`, the second mission's first gate's:

| Node | Command | Argument | On 1 | On 2 |
|---|---|---|---|---|
| 0 | `START` | 0 | 1 | -1 |
| 1 | `MAX RESCUE` | 5 | 3 | 2 |
| 2 | `END` | 0 | -1 | -1 |
| 3 | `GATE OPEN` | 0 | 4 | -1 |
| 4 | `KILL` | 0 | -1 | -1 |

It opened the gate when the sixth raft was delivered.

## In Reluva

Nothing reads the format yet.

## Sources and checks

- **Where the facts come from:** the scripts' bytes, side by side;
  the program's handlers for `MAX RESCUE` and `GATE OPEN`, found from
  the store that opened a gate (the run command's `-watch`) and read
  with `reluva-tool pe-disasm`.
- **How it was checked:** the second mission's first gate opened on
  the frame its script's `MAX RESCUE 5` came true, and its
  `Gateclose67` (`SEARCH`, then `GATE CLOSE`) shut it once the ship
  was through.

## Open questions

- What the nodes' second number is; what `START` and `END` do with
  their numbers; how the program runs a script (each frame, or on an
  event) and where its state is kept (0xc743f4 points at the one
  running).
- The other commands, and the two `.slg` files, which aren't laid
  out the same.

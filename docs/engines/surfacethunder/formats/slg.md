# Battleship: Surface Thunder: script layouts (`.slg`)

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/script.cpp` · **Checked on:** the English 1.0 release's two `.slg` files in `ai.mgf`, each read to its last byte and compared node by node with the `.gle` of its name · **Confidence:** confirmed unless marked

## Overview

`ai.mgf` ([mgf.md](mgf.md)) holds two `.slg` files beside its 379
`.gle` scripts ([gle.md](gle.md)): `switchtoggle.slg` and
`switchtoggle_lock.slg`. Each is the same graph of nodes as the `.gle`
of its name, with the same commands, numbers and branches, and with
each node's place besides: what the script editor saved, from which
the `.gle` was made *(inferred)*. The game doesn't read them: nothing
in the program names `.slg`, the scripts the maps name are found as
`.gle` ([gmb.md](gmb.md)), and both of these have one
*(inferred)*. `Msn04-00.gmb`'s header names `Timer90secs.slg`, which
isn't in the archive, though `Timer90secs.gle` is.

## Layout

All numbers little-endian.

### The header

| Offset | Size | What |
|---|---|---|
| 0x00 | 4 | 0x277af7c5 in both: a mark *(inferred)* |
| 0x04 | 4 | 2, as a `.gle`'s second word |
| 0x08 | 4 | How many nodes |
| 0x0c | 8 | Two words that differ between the files and look like the editor's memory addresses (0x12f5f4, 0x4eb834): left over *(guessed)* |

### The nodes

From 0x14, 47 bytes each, numbered from 0 as the `.gle`'s are:

| Offset | Size | What |
|---|---|---|
| 0x00 | 4 | x, and |
| 0x04 | 4 | y, of where the editor drew it, on a grid of 0x40, y down: drawn there, `START` is at the top and each node leads to the ones below it *(inferred)* |
| 0x08 | 19 | Its command, NUL-ended |
| 0x1b | 4 | The command's argument |
| 0x1f | 4 | Its second number |
| 0x23 | 4 | The node to go to on 1, -1 for none |
| 0x27 | 4 | The node to go to on 2 |
| 0x2b | 4 | For an `END`, the node that leads to it; -1 for the others |

The fields from 0x1b to 0x2a are a `.gle` node's four numbers in the
same order.

### The tail

51 bytes after the nodes: a word of 0, a byte giving a length (7), and
that much text, `SetOnce` in both, in a field of 46 bytes. What it's
for isn't known; neither script has a label, and the `.gle` files have
nothing like it.

## In Reluva

`parseScriptLayout` (`src/engines/surfacethunder/formats/script.h`)
reads a `.slg`, as `parseScript` reads a `.gle`. The data viewer's
*Scripts* page draws a `.slg` as its graph, each node in its place with
lines to where it goes on 1 and on 2, and lists a `.gle`'s nodes.

```bash
reluva-tool surfacethunder page <install> scripts <out.png>
reluva-tool surfacethunder decode <install>
```

## Sources and checks

- **Where the facts come from:** the two files beside their `.gle`
  files; a search of the program for `.slg`.
- **How it was checked:** both read to their last byte; every node's
  command, numbers and branches the same as in the `.gle` of its name;
  both drawn by the viewer at their places and looked at; the
  game-files test's `readers` step; the unit test
  `surfacethunder.unit.script`.

## Open questions

- What the tail's `SetOnce` is.

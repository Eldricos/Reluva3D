# SimFarm: its archive (`MEGADATA.IDX`, `MEGADATA.EEA`)

> **Status:** partial · **Code:** none yet · **Checked on:** 1.0c for Windows, English: all 66 files · **Confidence:** confirmed unless marked

## Overview

Most of the game's data that isn't in its program: 66 files end to end in
`MEGADATA.EEA`, and their names and places in `MEGADATA.IDX`. They aren't
packed. The program finds a file by its name (35:0000).

## Layout

### The index

`MEGADATA.IDX` is a run of 20-byte entries, with no header and no count. The
file's length gives their number: 67.

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | The name, in lower case, ended by a zero; what follows the zero can be anything |
| 16 | 4 | Where the file starts in `MEGADATA.EEA` |

- A file ends where the next entry's starts: the offsets only go up.
- **The last entry isn't a file.** Its offset is the archive's length, and
  its name repeats the one before it (`card48.hc`).

### The files

| Files | What they are |
|---|---|
| `alltiles.btl`, `wethgrnd.btl`, `wethsky.btl`, `twnevent.til` | Pictures, by their names *(inferred)* |
| `card1.hc` to `card48.hc` (not every number) | The Farm Expert's cards |
| `itemtext.dat`, `events.dat`, `qmessage.dat`, `creditz.txt` | Text: the things to buy, what happens, messages, the credits |
| `rain0.dat` to `rain3.dat`, `temp0.dat` to `temp3.dat`, `wind0.dat` to `wind3.dat` | The weather, as text: lines of four numbers, for each of four climates *(inferred)* |
| `townly0.cmp`, `far_mapc.mbm`, `scenario.odt` | Not worked out |

## In Reluva

Not read by Reluva yet. The game's own program reads it as it runs.

## Sources and checks

- **Where the facts come from:** the two files, and the program's reader
  (35:0000), which opens the index, then the archive.
- **How it was checked:** all 66 files taken out by a throwaway script,
  covering the archive from its first byte to its last.

## Open questions

- What's inside the `.btl`, `.til`, `.hc`, `.cmp`, `.mbm` and `.odt` files.

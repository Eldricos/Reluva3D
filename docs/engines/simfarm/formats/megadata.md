# SimFarm: its archive (`MEGADATA.IDX`, `MEGADATA.EEA`)

> **Status:** partial · **Code:** `src/engines/simfarm/formats/archive.cpp`, `src/engines/simfarm/formats/pictures.cpp` · **Checked on:** 1.0c for Windows, English: all 66 files · **Confidence:** confirmed unless marked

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
| `alltiles.btl` | 80 [pictures](#pictures), 112x64: crops, animals, machines, buildings, troubles; the last three are blank |
| `wethgrnd.btl`, `wethsky.btl` | Four pictures each, 112x32: the land through the *Weather* window's window, and the sky |
| `twnevent.til` | 160 [tiles](#pictures) of the town's fair and ball field; the last 20 are blank |
| `far_mapc.mbm` | [Each tile's dots](#the-maps-dots) in the *Map* window |
| `townly0.cmp` | 960 numbers, 16-bit, none over 517: tiles of the town's buildings, in blocks 8 across *(inferred)* |
| `scenario.odt` | Text: grids of letters, 18 by 18, each under a line saying what it is: where on the map of regions can be chosen (`Hotpoint box`), then temperature, rain and wind; the same grids are on one line each above |
| `card1.hc` to `card48.hc` (not every number) | The Farm Expert's cards |
| `itemtext.dat`, `events.dat`, `qmessage.dat`, `creditz.txt` | Text: the things to buy, what happens, messages, the credits |
| `rain0.dat` to `rain3.dat`, `temp0.dat` to `temp3.dat`, `wind0.dat` to `wind3.dat` | The weather, as text: lines of four numbers, for each of four climates *(inferred)* |

### Pictures

A **`.btl`** file starts with 20 bytes: a number that's 1 in all three
(16-bit), a zero, a name, and at 18 how many pictures there are (16-bit).
Each picture is its size in bytes (16-bit) and its dots: two to a byte, the
left one the higher four bits, rows from the top, 112 to a row.

A **`.til`** file has no header: it's tiles of 16x16, 128 bytes each, in
four planes as [a crop's pictures](crp.md#a-picture) are.

The colours of all of them are Windows' 16, in Windows' order.

### The Map's dots

`far_mapc.mbm` is one picture of 640 by 6, two dots to a byte. Each
[tile of the farm](farm.md#the-land) has two dots by two in it, 320 tiles to
a row of them: tile `t`'s two rows are at `(t / 320 * 2) * 320 + t % 320`,
and 320 on.

### The text

`@` fills a line out, and `~` starts a new line where it's shown
*(inferred)*. `itemtext.dat` is in blocks of 8 lines of 14 characters, one
for each thing; `events.dat`'s lines are mostly of 30, and `qmessage.dat`'s
of 62.

## In Reluva

The game's own program reads it as it runs. Reluva reads it only for its
[data viewer](../README.md#the-data-viewer).

## Sources and checks

- **Where the facts come from:** the two files, and the program's reader
  (35:0000), which opens the index, then the archive.
- **How it was checked:** all 66 files taken out by a throwaway script,
  covering the archive from its first byte to its last. Every picture was
  drawn and looked at. The Map's dots were compared with the running
  game's *Map* window: 35,553 of 36,864 are the same, and the rest are where
  the window marks what's in view and what moves.

## Open questions

- What's inside the `.hc` files, and how `townly0.cmp` is laid out in blocks.

# StarCraft: where pictures sit on others (`.lo?`)

> **Status:** decoded · **Code:** `src/engines/starcraft/formats/overlay.cpp` · **Checked on:** English 1.05 with Brood War, the 96 whose names are known · **Confidence:** confirmed unless marked

## Overview

For each frame of a unit's picture, where others go on it: a shot's flash,
smoke of damage, shields. They're beside the [pictures](grp.md) in `unit\`.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Frames |
| 4 | 4 | Places in each frame |
| 8 | 4 a frame | Where the frame's places are |
| | 2 a place | x and y, a signed byte each, in pixels from the middle of the picture |

127, 127 is no place. Most files have as many frames as the picture; the
shields have 17, and the Zergs' blood 10.

## Behaviour

A picture shown mirrored has the other sign of x (0x40a38c). Which file is
which comes from [`images.dat`](dat.md), whose columns have its number in
`images.tbl`. *(from the code)*

| Column | Files | For |
|---|---|---|
| 8 | `.los` | Shields |
| 9 | `.log`, `.loa` | Attacks |
| 10 | `.lof` | Damage |
| 11 | `.lol`, `.los`, `.loo` | Special |
| 12 | `.lou` | The dust of landing |
| 13 | `.lod` | The dust of lifting off |

## In Reluva

`Overlay` reads one. Only `reluva-tool` and the tests use it: the game reads
its own. `reluva-tool starcraft describe` prints each frame's places.

## Sources and checks

- **Where the facts come from:** the files, and where `StarCraft.exe` loads
  each column.
- **How it was checked:** every file, 1.00's and 1.04's too, ends where its last place does.
  `starcraft.unit.formats` (`overlays`) reads one made in code.

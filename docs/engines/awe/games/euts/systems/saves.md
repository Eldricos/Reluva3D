# Evil Under the Sun: saved games

> **Status:** partial · **Code:** `src/engines/awe/formats/savegame.cpp` (shared, `SaveLayout::longAct`), `src/engines/awe/euts/euts.cpp` · **Checked against:** the code (`euts.exe` against `motoe.exe`); no saved game of the original's yet · **Confidence:** from the code

## Overview

Orient Express's saved games ([../../motoe/systems/saves.md](../../motoe/systems/saves.md)),
named `.ac3`: `Saved.Games\slot%d.ac3` with a `slot%d.bmp` beside it,
and `Saved.Games\quick.ac3`. The writer (`0x413d80`) writes the same
records in the same order as Orient Express's (`motoe.exe` `0x4112f5`
on), with the same types and widths, all but one: `ACTI`, the act's
row.

## How it works

The records, as Orient Express's: `DESC`, `TIME`, `DATE`, `GLBT`,
`GLBW`, `GLBM` (never other than 0: nothing sets it), `TIMR`, `INFO`,
`ACTI`, `CHAR` and `FLLW` if there are, `TAGS`, `TIMS`, `STAT`, `POSI`,
`TALK` (its act the tables' made-up `Ma`, its codes Orient Express's),
`ITEM`. The loader (`0x4147d0`) passes over a record it doesn't know.
The thumbnail is 256×192, 24-bit (`0x4363e0`), and the load screen reads
the first three records alone (`0x414fd0`).

`ACTI` (`0x414052`), 4,170 bytes with its tag (Orient Express's 2,634):

| Field | Orient Express | Evil Under the Sun |
|---|---|---|
| PreLoad | 256 characters | 512 |
| Location | 32 | 32 |
| Post Load | 256 | 512 |
| Then | Completion, Event (256 each) | three Completion cells (256 each), no Event |
| Music, weather, time of day | as Orient Express's | the same |
| Last s16 | the train moving | nothing set it: the stack's (`0x414143`); read and dropped (`0x414a7f`) |

The three completion cells are `acts.txt`'s "Completion Condition" and
its two "Cont." columns, which the game joins with `", "` (`0x4251f0`).
Its `acts.txt` has no Train Moving and no Event column.

## In Reluva

`SaveLayout::longAct` reads and writes `ACTI` so, its last s16 written
as 0; the rest is Orient Express's layout. The three completion cells
are the act's row's ([acts.md](acts.md)), saved and restored with it.

## Sources and checks

- `euts.exe`'s and `motoe.exe`'s writers compared write by write (sizes
  and counts).
- `tests/engines/awe/unit/euts.cpp`: an `ACTI` written and read back,
  1,536 bytes longer than Orient Express's.

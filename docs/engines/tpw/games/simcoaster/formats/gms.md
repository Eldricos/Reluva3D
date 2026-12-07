# SimCoaster: a player's game (`.GMS`)

> **Status:** partial · **Code:** none (not read by Reluva) · **Checked on:** a player's 21 `.GMS` files of a short game of Land of Invention, each beside its `.TPWS` · **Confidence:** inferred unless marked

## Overview

Beside each saved park ([tpws.md](tpws.md)) the game writes a `.GMS` of
the same name in the player's folder, one level above the world's
(`1Lucy/Day1.GMS` beside `1Lucy/science/Day1.TPWS`). Where the park's
state is in the `.TPWS`, the `.GMS` holds the player's game across the
worlds: the missions, which worlds are open, the options, the advisor's
and tips' memory, and the shares. Every one is 18,655 bytes, not
compressed, the same layout in all 21 *(confirmed)*.

## Layout

All numbers little-endian. Six sections, each ending with its name's
four letters backwards, at the same offsets in every file
*(confirmed)*:

| Section | From | Its tag, at | What |
|---|---|---|---|
| `STAT` | 0x0000 | 0x1135 | The roller coasters, some flags, the objectives |
| `ATMA` | 0x1139 | 0x1175 | The current mission |
| `THEM` | 0x1179 | 0x1502 | The worlds |
| `TOTD` | 0x1506 | 0x47F7 | The options, the advisor's lines, the tips of the day |
| `SHAR` | 0x47FB | 0x48B1 | The shares |
| `SPAM` | 0x48B5 | 0x48D7 | The park's day |

### `STAT`

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 1, not worked out |
| 0x04 | 4 | 12, not worked out |
| 0x14 | 256 × 16 | The roller coasters' slots: each its number (1190 the first), its world, a flag and its price (7,500); as the game's `.cos` files have them *(confirmed)* |
| 0x1014 | 4 | How many slots are used: 16 |
| 0x101E | 14 bytes | Flags, one a byte, that go from 1 to 0 as the game goes on: the first shop, the first engineer, the first sideshow and the first research, it seems *(guessed)*; 0x1028 goes to 1 on Proceed |
| 0x1045 | 5 × 48 | The objectives, below |

An objective, 48 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 1 while it's set, 2 once it's met, all zeros after Proceed *(confirmed)* |
| 4 | 4 | Its kind: 8, visitors in the park, as the mission's `ExitStatistic` *(confirmed)* |
| 8 | 4 | Its target: 40 *(confirmed)* |
| 0x18 | 4 | Its measure now: the visitors in the park, 40 when met *(inferred)* |
| 0x1C | 4 | Days since it was set, it seems: 6 on the 7th of January, 89 on the 1st of April *(guessed)* |

### `ATMA`

| Offset | Size | Field |
|---|---|---|
| 0x116D | 4 | The mission the player is on in the world: 0, then 1 after Proceed *(confirmed)* |
| 0x1171 | 4 | The world's theme: 1 |

### `THEM`

A count, 4, then a world each: Arabian, Land of Invention (`science`),
the Intro World and the water world, by their folders' names, each
followed by 215 bytes. Of those, at 0xC6 a flag, open, it seems; at
0xC8 its theme's number; at 0xD3 the missions done there: Land of
Invention's goes from 0 to 1 on Proceed (0x133D in the file)
*(confirmed)*.

### `TOTD`

| Offset | Size | Field |
|---|---|---|
| 0x1506 | 4 × 8 | The sounds' on and volume, in pairs: effects 75, music 60, speech 75, movies 100, `sound.sam`'s `DefaultVolume`s in its order *(confirmed)* |
| 0x1526 | bytes | The options' switches |
| 0x1531 | 4 × 3 | Floats 70, 280 and 10: the camera's nearest and farthest zoom and the frame rate below which the game spares its effort, `Config.sam`'s `MinZoom`, `MaxZoom` and `FPSClip` of `Config[3]` (`MinCPU` 400), the only one with 280 *(confirmed)* |
| 0x1547 | 644 × 20 | The advisor's lines, one record each: when it was last said, a flag, counts *(guessed)* |
| 0x4797 | 4, then 92 bytes | The tips of the day: their count, then one byte each, 1 once shown (tips 6, 20 and 23) *(inferred)* |

### `SHAR`

At 0x4867 the player's shares, 1,000; at 0x486F the company's name,
"SimCoaster", in UTF-16; at 0x48AD the share price, 100 *(inferred)*.

### `SPAM`

At 0x48CF the park's day of the year, 1 on 1 January: the HUD's date in
ten of the eleven screenshots *(confirmed)*. In `StaffRoomBuilt` it is
104, 13 April, a day past the HUD's 12 April, and the park's clock
([tpws.md](tpws.md#the-parks-clock)) says 12 April; so the day here is
counted a little differently, or written a moment later, not worked out.

## In Reluva

Not read. Reluva keeps a player's game in its own saves
([reluva-saves.md](reluva-saves.md)).

## Sources and checks

- **Where the facts come from:** the player's 21 `.GMS` files, made one
  after another through a short game (December 2026), each set beside
  the one before it byte by byte and against what the player said was
  done before it; the coaster slots against the game's `.cos` files; the
  objective against Land of Invention's first mission's settings.
- **How it was checked:** the day of the year against the HUD's date in
  eleven screenshots of the saves loaded; the mission and missions done
  against the save before and after Proceed.

## Open questions

- The rank and the golden tickets: not found (0x00, 0x04, 0x102C and
  0x1030 hold 1, 12, 1 and 5, unchanged).
- The flags at 0x101E, the objective's other fields, and the worlds'
  other bytes.
- Why the day of the year is a day ahead in `StaffRoomBuilt`, and in
  `Day20` (21 there, 20 by the park's clock).

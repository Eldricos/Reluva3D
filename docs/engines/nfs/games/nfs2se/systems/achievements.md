# Need for Speed II SE: achievements

> **Status:** partial · **Code:** `src/engines/nfs/nfs2se/progress.*`, `src/engines/nfs/host/progress_watch.cpp`, `src/engines/nfs/achievements/nfs2se.ini` · **Checked against:** `nfs2sen.exe` and `NFS2SEA.EXE` (US CD), read and run in the emulator · **Confidence:** from the code unless marked

## Overview

What Reluva reads of the player's progress in the running `nfs2sen.exe` or
`nfs2sea.exe`, for
[Reluva's own achievements](../../../../../common/achievements.md). The game
has none itself.

## How it works

Addresses here are `nfs2sen.exe`'s. The 3dfx program has the same data, all
of it 0x32CF0 later; its code differs, and its places are in
`progress_watch.cpp`.

Only one player's game counts (`0x4dd2e8` is 0): with two on one machine or
others over a link, no fact has a value.

### The race's facts

They have values from a race's first step until its results, and none for a
replay (`0x4dd2f4` isn't 0). The car is the first of those people drive
(`0x4dcde8` points to it); offsets are in its record.

| Fact | From | What it is |
|---|---|---|
| `race.type` | `0x4dd2d8` | 0 single race, 1 tournament, 2 knockout |
| `race.finished` | +0x280 is 2 | 1 once the player's car is over the line. One that was quit is 1 there (`0x45f840`) |
| `race.place` | +0x278 | The player's place now, 1 first |
| `race.opponents` | `0x4dd348` | How many computer racers there are: 7 on a full grid, 8 in a knockout's first round |
| `race.skill` | `0x4dd2e0` | The opponents' skill level: 0 beginner, 1 advanced |
| `race.traffic` | `0x4dd340`, less `0x4dd344` and `0x4dd348` | How many cars of traffic: all the cars, less the people and opponents. The menu has none with a full grid, nor at Proving Grounds |
| `race.laps` | `0x4dd2dc` | The race's length |
| `race.track` | `0x4dd2fc` | The track, as numbered [below](#the-record-laps) |
| `race.style` | `0x4dd2e4`, `0x4dd310` | 0 Simulation (the first is 0), 1 Arcade (the second is 1), 2 Wild |
| `race.backward`, `race.mirrored` | `0x4dd308`, `0x4dd30c` | 1 when the option is on |
| `race.car` | first dword at what +0x21C points to | The car's number. The bonus cars are 12 (`BOMBER`), 13 (`TOMBSTONE`) and 14 (`FZR2000`); higher ones are only the codes' |
| `race.top-speed` | +0x258, 8 of them (16.16 m/s) | The highest speed of the race so far, in whole km/h: each lap has its own |
| `race.lap-record` | +0x230, +0x238 | 1 once a lap was quicker than the track's record on a new install |

### The record laps

`FeData/pc/stats/*.STF` hold 31 records of 20 bytes a track, the first of
them its record lap, with the time at +12 in steps of 1/64 s. Those the game
comes with, by the race's number for the track:

| Number | Track | File | Steps |
|---|---|---|---|
| 0 | Proving Grounds | `oval` | 3168 |
| 2 | Outback | `oz` | 5654 |
| 3 | Pacific Spirit | `pac` | 7601 |
| 4 | Last Resort | `last` | 6490 |
| 5 | North Country | `nort` | 8490 |
| 6 | Mediterraneo | `med` | 6928 |
| 7 | Mystic Peaks | `myst` | 10781 |
| 8 | Monolithic Studios | `mono` | 7593 |

The menu's order becomes these numbers at `0x4060cc`, and the files' order at
`0x41a310`. The fact compares with this table, not with the player's own
files, as nothing says how those were driven.

### The facts between races

| Fact | From | What it is |
|---|---|---|
| `tournament.cars` | `0x417910`, `0x417aa6`, `0x417ad1` | As the player leaves a tournament's summary: 3 with the most points, 2 for second, 1 for third. 0 again as the next race starts |
| `knockout.won` | `0x4164ee` | 1 as the player leaves the summary of a knockout whose last round they won |

| Won | The game gives |
|---|---|
| A tournament's third place | The Bomber |
| Second | The Tombstone too |
| First | The FZR 2000 too |
| A knockout | Monolithic Studios |

How many cars are won is `0x4dde9d`, which only goes up, and the track is bit
0 of `0x4dde9c`. Both are in `config.dat` (0x2AC bytes, at `0x4dde80` in
memory), and nothing else sets them but the codes.

Both screens ask that the last race was finished (state 2), so one that is
quit wins nothing by either. The tournament's (`0x417470`) comes after its
seventh race. The knockout's (`0x416050`) comes after its eighth round, or
once the player is out, and asks for first place. The rounds go through the
tracks in the menu's order (`0x4086e6`), so the last should be at Monolithic
Studios *(inferred)*. The standings between races are other screens, and give
nothing.

### Cheats

Codes typed in the menus (`0x404df4`, called at `0x405928` and `0x40595e`),
with one player or a split screen, in a single race. The table at `0x4bfe44`
has 17 names, each letter plus 9:

| Code | What it does |
|---|---|
| `FZR2000`, `TOMBSTONE`, `BOMBER` | As if first, second or third in a tournament: that many of the cars, and picks the named one |
| `HOLLYWOOD` | Gives Monolithic Studios, and picks it |
| `PIONEER` | Sets `0x4d2500`: bit 4 of the race's codes. Records aren't kept with it. The menu then waits for a key |
| `SLIP` | `0x4d2514`: bit 8 |
| `SLOT` | `0x4dde9e`, kept in `config.dat`: bits 0x10 and 0x20 |
| `RAIN` | `0x4d250c`: bit 0x40. Nothing in `nfs2sea.exe` |
| `CHASE` | `0x4d24f8`: bit 0x100 |
| `RUSHHOUR` | `0x4d2504`: bits 0x400 and 0x1000 |
| `REXHOUR` | The same, and drives car 43 |
| `MADLAND`, `SCHOOLZONE`, `VIP` | The same with `PIONEER`'s, and drive cars 42, 20 and 35 |
| `ROADRAGE` | `0x4d2510`: bit 0x800 |
| `MAD`, `KCJONES` | Nothing in `nfs2sen.exe`; taken by `nfs2sea.exe` |
| `GO` and two digits, 18 to 51 | Drives another car |

What each bit changes in a race isn't traced. The race's codes are the word
at `0x4dd2f8`, put together as it is set up (`0x406150`), and only for a
single race. Each code that does something plays a sound (`0x42f530`), called
from 16 places in that routine; in `nfs2sea.exe` (`0x440900`), from 17.

## In Reluva

- **When:** after each step of a race that is played (`0x45d5f0`, called at
  `0x45d342`), 64 a second, on the game's own thread; after a race's loop
  (`0x45cee0`, called at `0x44f1c0`); and at the four places above where the
  game gives what a cup won.
- **How:** `GameHost::watchProgress` puts a call of Reluva's at each place,
  beside what was there. It looks at the bytes first: a program that isn't
  this release's gets no achievements.
- **Cheats:** a code ends fair play as its sound is called, before anything
  it gave can count. A race run with any of the codes' bits set ends it too.
- **The set** is `nfs2se.ini`, 16 achievements.
- `reluva-tool nfs host <install> -progress` prints the facts as they
  change, and each code typed; `-fair` leaves out what a fair session does.
  `-program` runs the 3dfx program.

### The files that decide how the game plays

A fair session needs these as a known release has them
(`nfs2se/play_files.cpp`; `reluva-tool nfs play-files <install>` prints a
digest of each kind). The one release known is the US CD.

| Kind | Files |
|---|---|
| Programs | `nfs2sen.exe`, `nfs2sea.exe`, `eacsnd.dll` |
| Tracks | All in the CD's `GameData/Tracks/se` and `pc`, and the install's `GameData/Tracks/Data/pc` and `Speeds`, but pictures, skies, lights and descriptions (`.qfs`, `.fsh`, `.hrz`, `.lgt`, `.des`) and `.bat` files |
| Cars | All in the install's `GameData/Sim`, but the same kinds |
| The list of folders | `install.win`, but for its language, the CD drive's letter, and where the sounds and movies are |

`glidedll` in `reluva.ini` is refused, being a program from elsewhere.

### What was won before

A fair session isn't shown the install's `FeData/pc/config/config.dat` and
`FeData/pc/save`, which hold the cars and the track won, the `SLOT` code, and
the tournaments and knockouts under way. Without them the game begins as new,
its options and keys with it.

## Sources and checks

- **Where the facts come from:** both programs, disassembled.
- **How it was checked:** the `nfs.unit.progress` tests, on made-up memory
  and files; the `play-files`, `progress` and `progress_glide` steps of the
  [game-files test](../TESTING.md#the-game-files-test). In December 2026,
  with `host -progress -fair` and the road driver
  ([road-driver.md](../research/road-driver.md)): a one-lap race won, its
  place and lap those the driver reported; a tournament and a knockout each
  brought to their end by pokes (the races counted as run, the points, the
  track), giving 3 for the most points, 2 for second, and the knockout for
  its last round won but not for one lost; and two rounds won in a knockout,
  giving nothing between them. A race on the Outback with every option
  changed had them all in its facts. In Reluva itself, a two-lap race at
  Proving Grounds finished in a fair session earned the first achievement;
  an install without two of the cars' files was refused one.
- **Confidence:** from the code, unless said otherwise.

## Open questions

- What each code's bits change in a race.
- No person has earned the set by playing yet.

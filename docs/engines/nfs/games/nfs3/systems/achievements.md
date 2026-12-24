# Need for Speed III: achievements

> **Status:** partial · **Code:** `src/engines/nfs/nfs3/progress.*`, `src/engines/nfs/host/progress_watch.cpp`, `src/engines/nfs/achievements/nfs3.ini` · **Checked against:** `nfs3.exe` (Classics), read and run in the emulator · **Confidence:** from the code unless marked

## Overview

What Reluva reads of the player's progress in the running `nfs3.exe`, for
[Reluva's own achievements](../../../../../common/achievements.md). The game
has none itself.

## How it works

Only one player's game counts (`0x6fd3b0` is 0): with two on one machine or
others over a link, no fact has a value.

### The race's facts

They have values from a race's first step until its results. The car is the
first of those people drive (`0x5efa48`); its record's fields are in
[physics.md](physics.md).

| Fact | From | What it is |
|---|---|---|
| `race.type` | `0x6fd3b8` | 0 single race, 1 tournament, 2 knockout, 3 hot pursuit |
| `race.finished` | +0x2C4 is 3 | 1 once the player's car is over the line. A racer arrested for good is 4, one out of a knockout 2 |
| `race.place` | +0x2BC | The player's place now, 1 first |
| `race.opponents` | `0x6fd520` | How many computer racers there are: 7 on a full grid, 1 in a hot pursuit |
| `race.laps` | `0x6fd4b4` | The race's length: 2, 4 or 8 |
| `race.aggressive` | `0x6fd4f0` | 1 with aggressive opponents |
| `race.backward`, `race.mirrored`, `race.night`, `race.weather` | `0x6fd4c0`, `0x6fd4c4`, `0x6fd4c8`, `0x6fd4cc` | 1 when the option is on |
| `race.top-speed` | +0x2B8 (m/s) | The highest speed of the race so far, in whole km/h |
| `race.lap-record` | +0x234, +0x240, `0x6fd4ac` | 1 once a lap was quicker than the track's record on a new install ([below](#the-record-laps)) |
| `pursuit.cop` | +0x200, bit 0x20 | 1 when the player drives for the police |
| `pursuit.tickets` | +0x2C8 | The tickets the player has. One more than the laps is an arrest |
| `pursuit.arrests` | +0x2CC | The racers the player has stopped as the police |

### The record laps

`FeData/stats/records.dat` holds each track's record lap at 4 + 532 × the
track, in steps of 1/64 s. Those it comes with:

| Track | Steps | Track | Steps | Track | Steps |
|---|---|---|---|---|---|
| Hometown | 5765 | Rocky Pass | 11409 | Aquatica | 11785 |
| Redrock Ridge | 9579 | Country Woods | 11009 | The Summit | 14576 |
| Atlantica | 9171 | Lost Canyons | 11696 | Empire City | 8906 |

The fact compares with these, not with the player's own file: without one
the game starts with no records, and any lap would be the first.

### The facts between races

| Fact | From | What it is |
|---|---|---|
| `tournament.level` | `0x44e2fb`, `0x6fd470` | From the results of a tournament's last race, if the player has the most points: 1 at the Beginner level, 2 at Expert. 0 again as the next race starts |
| `knockout.level` | `0x44e235`, `0x6fd470` | The same for a knockout, if the player isn't out in its last race |
| `pursuit.tracks-won` | `0x6fd2b2` | On how many of the nine tracks the player has won a hot pursuit |
| `pursuit.tracks-cleared` | `0x6fd2b0` | On how many the player, as the police, has stopped all six racers |

After a race the game gives what it won (`0x44e1a0`, called at
`0x44efe7`). Not after one that was quit: a player who hasn't finished or
been arrested is then put in state 1 (`0x4ce794`), and anyone in state 1
skips it (`0x4cef80`). So a race left while leading wins nothing.

| Won | The game gives |
|---|---|
| A tournament | The Jaguar; at Expert also the Mercedes |
| A knockout | Empire City; at Expert also the El Niño |
| A hot pursuit on all nine tracks as a racer | The pursuit El Niño |
| All nine as the police | The pursuit Diablo |

The cars are bits of `0x6fd2a8` (El Niño 1, Mercedes 2, Jaguar 4, pursuit
Diablo 8, pursuit El Niño 0x10) and Empire City is `0x6fd2ac`. They and the
two sets of tracks (a bit for each) are in `config.dat`. Nothing else
writes them but the cheat codes, and the defaults' zeros (`0x4723f0`).

### Cheats

Codes typed in the menus, with no window open over them, in a single race
or a hot pursuit's (`0x4524e0`, called at `0x44a31c`). The table at
`0x5594e4` has 21 names, each letter plus 9:

| Code | What it does |
|---|---|
| `ELNINO`, `MERC`, `JAG`, `DCOP`, `ECOP` | Each gives a car: El Niño, Mercedes, Jaguar, pursuit Diablo, pursuit El Niño |
| `CARS` | Gives all five |
| `EMPIRE` | Gives Empire City, and picks it |
| `GOFAST`, `TDRIVE`, `MONKEY`, `RUSHHOUR`, `BULLHORN`, `MADLAND` | Bits 1, 2, 4, 8, 0x10 and 0x20 of `0x6fd4fc`, for the next race. What they change: [physics.md](physics.md), [tracks.md](../formats/tracks.md) |
| `GO` and two digits, up to 21 | Drives another car: `TDRIVE`'s bit, with the number in `0x6fd500` |
| `SLIP`, `CHASE`, `KCJONES`, `REXHOUR`, `SCHOOLZONE`, `VIP`, `ROADRAGE` | Nothing: taken in silence (`0x452868`). `MADLAND` is in the table a second time so |

Each code that does something plays a sound (`0x4181d0`), called from 14
places in that routine. One for a car the player already has does nothing. The command line has options too, among them
debugging ones; Reluva always gives it the program's name alone.

## In Reluva

- **When:** after each step of a race that is played (`0x4c48d0`, called at
  `0x4c53e1`), 64 a second, on the game's own thread; not for a replay,
  whose steps are called from other places. And once after `0x44e1a0`,
  for what the race won.
- **How:** `GameHost::watchProgress` puts a call of Reluva's at each place,
  beside what was there. It looks at the bytes first: a program that isn't
  this release gets no achievements.
- **Cheats:** a code ends fair play as its sound is called, before anything
  it gave can count. A race run with any bit of `0x6fd4fc` set ends it too.
- **The set** is `nfs3.ini`, 19 achievements.
- `reluva-tool nfs host <install> -progress` prints the facts as they
  change, and each code typed; `-fair` leaves out what a fair session does.

### The files that decide how the game plays

A fair session needs these as a known release has them
(`nfs3/play_files.cpp`; `reluva-tool nfs play-files <install>` prints a
digest of each kind). The CD's are the same as the install's.

| Kind | Files |
|---|---|
| Programs | `nfs3.exe`, `eacsnd.dll` |
| Renderers | `voodooa.dll`, `voodoo2a.dll`: the release's, or the CD's Voodoo3 patch |
| Tracks | All in `GameData/Tracks` but pictures and skies (`.qfs`, `.fsh`, `.hrz`) |
| Cars | All in `GameData/CarModel` and `FeData/plac` but sounds and speech (`.bnk`, `ipspch*.viv`). A car's look and its `carp.txt` are in the one `car.viv`, so a repainted car is refused too |
| The list of folders | `install.win`, but for its language, the CD drive's letter, and where the sounds and movies are |

The one release known is the US Classics. `glidedll` in `reluva.ini` is
refused, being a program from elsewhere.

### What was won before

A fair session isn't shown the install's `FeData/config/config.dat` and
`FeData/save`, which hold the cars and the track won, and the tournaments
and knockouts under way; nor its `records.dat`, unless it is the one the
game came with.
Without them the game begins as new, with its own defaults: it asks for a
name, and its options and keys start afresh.

## Sources and checks

- **Where the facts come from:** `nfs3.exe`, disassembled; the fields and
  options as [physics.md](physics.md) has them.
- **How it was checked:** the `nfs.unit.progress` tests, on made-up memory
  and files; the `progress` step of the [game-files test](../TESTING.md#the-game-files-test),
  which types each code. In December 2026, with `host -progress -fair`: a
  Hometown race driven to its end by a program (`-drive`; cut to one lap by
  a poke), its place and top speed those of the game's results; and races
  ended by pokes, their type, track and place also poked, for what
  follows a won pursuit, knockout and tournament. A fair session was also
  started in Reluva itself, and ended by typing `ELNINO`.
- **Confidence:** from the code, unless said otherwise.

## Open questions

- No person has earned the set by playing yet.

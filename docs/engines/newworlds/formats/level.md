# Star Trek: New Worlds: mission lists and progress (`level.dat`, `kapla.rse`, `game.ini`)

> **Status:** decoded · **Code:** `src/engines/newworlds/formats/levels.cpp`, `src/engines/newworlds/formats/campaign.cpp` · **Checked on:** the retail install's files, and STNW.exe's readers · **Confidence:** confirmed unless marked

## Overview

Loose text files in the game folder: `level.dat` (1,134 bytes, CRLF
lines) lists the missions by their short names, `olevel.dat` and
`kapla.rse` are lists in the same format, and `game.ini` holds the screen
size and each side's campaign progress. The short name is a mission's key
across the files, and STNW.exe's own tables give the rest of a mission
([exe-tables.md](exe-tables.md#levels)).

## Layout

### The lists

```text
// format for levels displayed in the main menu
// parser short name, max players, text description
// --------------------------------------------
F1,2,Power Corrupts
K1,2,The Insult
...
```

One mission per line: short name, maximum players, title. `//` starts a
comment; some comments are disabled missions (an early `J1,6,Defiant`, and
the bonus missions C9-C11). 37 missions are listed, plus those 4:

| Short names | Missions |
|---|---|
| `F1`-`F14`, `K1`-`K14`, `R1`-`R14` | Federation, Klingon and Romulan campaigns (not every number; 12 and 14 are "Death Rattle" and "The Finest Hour" for all three) |
| `J1`-`J9` | joint missions, 3 players |
| `Test` | "Constraints" |
| `E1`-`E3` | "ECTS missions" (a trade show): Heisenberg, Excalibur, Constitution |
| `C1`, `C4`-`C8` | the tutorials (C1, 1 player); `C9`-`C11` the commented-out bonus missions |

### What the short name ties together

The short name is the mission's key across the files:

- **its map:** `map/<name>.gmf` in one planet archive (`F1` → `map/f1.gmf`).
- **its text:** `str/eng/miss/` in the side's misc archive: `F1` → `fed01.stb`,
  `K1` → `klg01.stb` (`klimisc`), `R1` → `rom01.stb` (`rommisc`), `J1` →
  `jnt01fed.stb`, `jnt01klg.stb` and `jnt01rom.stb`, one per side. All the
  C missions share `cvr03.stb`: training ("Duty first.", C1), the five
  tutorials (C4-C8) and C9-C11, in level.dat's order in the file, though by
  id "Slaver's Run" (C9, ids 57-61) sits between the fourth and fifth
  tutorials. The tables'
  titles match level.dat's ("A Piece of paper." for "A Piece of Paper").

The maps found so far:

| Planet archive | Maps | Briefings describe |
|---|---|---|
| `icewrld.cat` | `f1`, `j1`, `k7`, `r8`, `k12`, `r12` (+ `kurt64`) | ice world (F1), snow-covered world (J1) |
| `deswrld.cat` | `f2`, `r9`, `j7` (+ `demo1`) | desert world (F2) |
| `alpwrld.cat` | `f3`, `j3`, `f12` (+ `coverd1`-`3`) | forest world (F3), temperate world (F12) |

Across all six planet archives and the three sides' mission text
(`fedmisc`, `klimisc`, `rommisc`), each map's briefing names its kind of
world, and the kinds go with the archives:

| Planet archive | Briefings call it | Missions |
|---|---|---|
| `icewrld` | ice, snow, snow-covered, bleak | F1, J1, K7, K12, R8, R12 |
| `deswrld` | desert | F2, R9, J7 |
| `alpwrld` | forest, temperate | F3, F12, J3 |
| `alnwrld` | dust | F8, K1, R2, J4, J8, J9 |
| `redwrld` | barren (R1: "type 6") | J2, K8, R1 |
| `vlcwrld` | volcanic | K2, J6 (and `k4`, not in level.dat) |

No map exists for F14, K14 or R14 ("The Finest Hour"): each side's briefing
names the same world as its mission 12 ("Death Rattle"), and K14 is played
on `k12.gmf` (a mine position reported in a recording of it lies on that
map's deposits, [play-k14.md](../research/play-k14.md)), so 14 reuses 12's map. The joint missions (J) have one table per side
(`jnt01fed`, `jnt01klg`, `jnt01rom`, …) with the same briefing world.
`kurt64`, `demo1`, `demo3`, `volc1` and `coverd1`-`3` aren't in level.dat.

### The other lists: `olevel.dat` and `kapla.rse`

Two more files in the same format sit beside it. STNW.exe's campaign and
multiplayer lists are read from `kapla.rse`, not `level.dat` (0x419340;
[front-end.md](../systems/front-end.md#the-front-end)). `olevel.dat` (1,241 bytes, presumably "old level") is `level.dat`
with the bonus missions enabled under other short names (`U9`-`U11` instead
of `C9`-`C11`) and six more; `kapla.rse` (1,346 bytes) has the same, three
odd test entries (`U2,2,LOSTYOU`, `U3,3,LOSTME`, `U3,2,WHATARUE`) and the six
renamed:

| Short name | `olevel.dat` | `kapla.rse` | Planet archive |
|---|---|---|---|
| `D1` | Forest of Brad | Head to Head: Lupercal Jade | `alpwrld` |
| `D2` | Ice of Brad | Head to Head: Nemphos | `icewrld` |
| `D3` | Volcano of Brad | Head to Head: Lestrigon | `vlcwrld` |
| `D4` | Desert of Brad | Head to Head: Karalute | `deswrld` |
| `D5` | Alien of Brad | Head to Head: Xix Xix | `alnwrld` |
| `D6` | Red of Brad | Head to Head: Pellion Red | `redwrld` |

That names the six planet types, one per world archive; the archive column
follows from the names (and, for `alpwrld`, from F3's "forest world" being
in it). No `d1`-`d6` maps are in the three planet archives seen.

### `game.ini`

```text
[STNW]
GAMEXRES= 640
GAMEYRES=480
FedLevel=1
KliLevel=2
RomLevel=3
TauLevel=4
MetLevel=5
HubLevel=6
```

The screen size, and one line per alignment (0-5): the three playable
races, then the native races (the Taubat, the Metar and the Hubrin).
STNW.exe reads it with GetPrivateProfileString (0x5c0b90); it also knows a
`HIDDENWORLDS` line, which two cheats write, and `SIXMULTIPLAYERS`.

#### Campaign progress

Each line holds the furthest level the side has reached.

- **Level numbers:** a level's place in level.dat, counting from 1 and
  skipping comment lines (F1 1, K1 2, R1 3, F2 4, ...). The level-flow table
  at 0x659f60 is indexed and filled with the same numbers.
- **Startup (0x418d80):** the values are read into 0x6abe20 (Federation),
  0x6abe24 (Romulan), 0x6abe28 (Klingon), then 0x6abe2c-0x6abe34.
- **Mission list (0x419380):** for each level.dat line, the launcher offers
  the level to the chosen race if its number is at most that race's value.
  The tutorial list is always offered, and the flag at 0x6abe18 offers
  everything.
- **After a win (0x4ded6c):** the next level for the side played is taken
  from the flow table, and 0x4de3b0 rewrites that side's line in place
  (`%s=%d`) if the number is higher.

The game folder's `game.ini` of a fresh install (above) is what the
numbers start at: 1, 2 and 3 are F1, K1 and R1, each race's first level.
They aren't player numbers, as this page once guessed.

## In Reluva

`src/engines/newworlds/formats/levels.cpp` reads the lists and ties a
short name to its map, string table and sides (`missionMapNames`,
`missionTableName`, `missionSides`); `src/engines/newworlds/formats/campaign.cpp`
reads and writes `game.ini`'s progress as the exe does, from the
launcher's front end ([front-end.md](../systems/front-end.md)). The data
viewer's missions page goes through `level.dat`'s missions in its order,
commented-out ones included (marked "not listed"), and the map page's
title names each map's mission. `reluva-tool newworlds level-info
<level.dat> [planet.cat...]` lists the missions, with the archives holding
their maps. A translation pack's titles are written into copies of the
lists, the rest of each line kept ([translation.md](../systems/translation.md)).

## Sources and checks

- **Where the facts come from:** the files themselves (October 2026);
  the progress lines and the lists the game reads from STNW.exe (startup
  0x418d80, the mission list 0x419380 and 0x419340, after a win 0x4ded6c).
- **How it was checked:** every short name in the lists finds its map
  (but 14, as above) and its string table (`level-info`).

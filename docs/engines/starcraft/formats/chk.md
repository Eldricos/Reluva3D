# StarCraft: maps (`.scm`, `scenario.chk`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/scenario.cpp` · **Checked on:** English 1.05 and a US CD, all 69 installed and 31 campaign maps · **Confidence:** published unless marked

## Overview

A map is an archive of its own ([mpq.md](../../../common/mpq.md)) with
`staredit\scenario.chk` and the sounds it plays. A campaign's map is a
folder on the CD instead, with the same file.

## Layout

Sections, one after another: a name of 4 bytes, a size of 4, and that many
bytes. StarCraft's maps have the same 30, and
Brood War's own those with an `x` too *(confirmed)*. A later section of
a name goes over an earlier one, but units, pictures and triggers add up. A
size can be negative, to go back; maps made hard to edit do that.

Those Reluva reads:

| Section | Bytes | What |
|---|---|---|
| `VER ` | 2 | The version it's for: 59, the first; 63, for either game from 1.04 on; 205, Brood War. 1.05 with Brood War takes those and refuses 64 and 206, which are later versions' *(confirmed)* |
| `ERA ` | 2 | [Terrain](terrain.md), in its low 3 bits: 0 badlands, 1 platform, 2 install, 3 ashworld, 4 jungle *(confirmed)* |
| `DIM ` | 4 | Width and height in tiles *(confirmed)* |
| `OWNR` | 12 | Each player: 0 nobody, 3 to be rescued, 5 the computer, 6 a person, 7 neutral |
| `SPRP` | 4 | The numbers of the map's name and description in `STR` *(confirmed)* |
| `STR ` | | The map's texts, a list as a [`.tbl`](tbl.md)'s *(confirmed)* |
| `MTXM` | 2 a tile | The ground, in rows *(confirmed)* |
| `UNIT` | 36 a unit | The units there at the start |
| `TRIG`, `MBRF` | 2,400 each | [What happens, and the briefing](trigger.md) *(confirmed)* |

### The other sections

Their sizes are those seen in the maps *(confirmed)*.

| Section | Bytes | What |
|---|---|---|
| `TYPE`, `IVER`, `IVE2` | 4, 2 and 2 | Which version of the game and the editor it's for |
| `VCOD` | 1,040 | A code the game checks the map with |
| `IOWN` | 12 | `OWNR`, as the editor keeps it |
| `SIDE` | 12 | Each player's race: 0 Zerg, 1 Terran, 2 Protoss, 5 chosen by the player |
| `COLR` | 8 | Each player's colour |
| `FORC` | 20 | The force of each of 8 players; 4 names, 2 each; 4 bytes of flags |
| `TILE`, `ISOM`, `DD2 ` | 2 a tile, 8 for each two tiles, 8 each | The ground and its doodads, as the editor keeps them |
| `THG2` | 10 each | Sprites on the ground: which, x, y, 2 each; player; a byte not used; 2 of flags |
| `MASK` | 1 a tile | Which players can't see it yet |
| `MRGN` | 20 each | 64 locations, or 255: left, top, right and bottom, 4 each; its name, 2; heights it leaves out, 2 |
| `UPRP`, `UPUS` | 1,280 and 64 | 64 settings for units that triggers make, and which are used |
| `PUNI`, `PUPx` | 5,700 and 2,318 | Which units, and which upgrades' levels, each player may have |
| `UPGR`, `PTEC`, `PTEx` | 1,748, 912 and 1,672 | Upgrades and technologies each player has or may have |
| `UNIS`, `UNIx` | 4,048 and 4,168 | Units' settings, below |
| `UPGS`, `UPGx`, `TECS`, `TECx` | 598, 794, 216 and 396 | What upgrades and technologies cost |
| `WAV ` | 2,048 | The names of 512 sounds in the map, 4 each |
| `SWNM` | 1,024 | The names of 256 switches, 4 each |

### A unit

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its number |
| 4 | 2 | x of its centre, in pixels *(confirmed)* |
| 6 | 2 | y |
| 8 | 2 | Which: its row in `units.dat` |
| 10 | 2 | How it's joined to another unit |
| 12 | 4 | Which of the settings below are used |
| 16 | 1 | Player |
| 17 | 3 | Hit points, shields and energy, in hundredths |
| 20 | 4 | Minerals or gas in it |
| 24 | 2 | Units in it |
| 26 | 2 | Cloaked, burrowed and the like |
| 28 | 4 | Not used |
| 32 | 4 | The number of the unit it's joined to |

### Units' settings

`UNIS`, 4,048 bytes, has a map's own values for the units, a column after
another as in [`units.dat`](dat.md): 228 bytes that say whether a unit keeps
the game's; hit points (4 bytes each), shields (2), armour (1), build time,
minerals, gas and the name's number (2 each); then 100 weapons' damage and
bonus (2 each). Reluva doesn't read it.

## In Reluva

`Scenario` reads what the table above has; a map without `ERA`, `DIM`,
`OWNR`, `SPRP`, `STR` or `MTXM` fails. `reluva-tool starcraft map` prints a
map's name, description, size and players, and draws its ground with a
square for each unit. Verify Game Files reads every installed map.

## Sources and checks

- **Where the facts come from:** the
  [Staredit Network's description of `scenario.chk`](http://www.staredit.net/wiki/index.php/Scenario.chk),
  read in [StarCraft AI's copy](https://starcraftai.com/wiki/CHK_Format).
- **How it was checked:** every map was read, and The Hunters drawn: its
  minerals, its eight starts and its ground are where they belong.
  `starcraft.unit.formats` (`map`) reads maps made in code.

## Open questions

- What most flags are for: the forces', the sprites', and a unit's.

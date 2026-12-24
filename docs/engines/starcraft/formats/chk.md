# StarCraft: maps (`.scm`, `scenario.chk`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/scenario.cpp` · **Checked on:** English 1.05 and a US CD, all 69 installed and 31 campaign maps · **Confidence:** published unless marked

## Overview

A map is an archive of its own ([mpq.md](../../../common/mpq.md)) with
`staredit\scenario.chk` and the sounds it plays. A campaign's map is a
folder on the CD instead, with the same file.

## Layout

Sections, one after another: a name of 4 bytes, a size of 4, and that many
bytes. All the maps here have the same 30 *(confirmed)*. A later section of
a name goes over an earlier one, but units, pictures and triggers add up. A
size can be negative, to go back; maps made hard to edit do that.

Those Reluva reads:

| Section | Bytes | What |
|---|---|---|
| `VER ` | 2 | The version it's for: 59, the first *(confirmed)* |
| `ERA ` | 2 | [Terrain](terrain.md), in its low 3 bits: 0 badlands, 1 platform, 2 install, 3 ashworld, 4 jungle *(confirmed)* |
| `DIM ` | 4 | Width and height in tiles *(confirmed)* |
| `OWNR` | 12 | Each player: 0 nobody, 3 to be rescued, 5 the computer, 6 a person, 7 neutral |
| `SPRP` | 4 | The numbers of the map's name and description in `STR` *(confirmed)* |
| `STR ` | | The map's texts, a list as a [`.tbl`](tbl.md)'s *(confirmed)* |
| `MTXM` | 2 a tile | The ground, in rows *(confirmed)* |
| `UNIT` | 36 a unit | The units there at the start |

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

- The other sections: triggers, briefings, places, forces, and what may be
  built.

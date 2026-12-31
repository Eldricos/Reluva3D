# StarCraft: tables of units and the rest (`.dat`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/data_table.cpp` · **Checked on:** English 1.05, all 11 files · **Confidence:** from the code unless marked

## Overview

`arr\` has 11 tables with the numbers behind the rules: units, weapons,
upgrades, technologies, orders, sounds, portraits, maps, and the three
that lead from a unit to its picture.

## Layout

A file is one column after another, with nothing to say what they are.
`StarCraft.exe` has a list for each table of its columns' sizes and rows,
and fills them in turn (0x446230). Its lists come to exactly the sizes of
the patch's files. `StarDat.mpq` has version 1.00's, with fewer rows.

| Table | List | Columns | Rows | Bytes |
|---|---|---|---|---|
| `units` | 0x4f9170 | 54 | 228 | 19,876 |
| `weapons` | 0x4f9520 | 24 | 130 | 5,460 |
| `flingy` | 0x4eb6b0 | 7 | 209 | 3,135 |
| `sprites` | 0x4f4228 | 6 | 517 | 3,229 |
| `images` | 0x4f23d0 | 14 | 999 | 37,962 |
| `upgrades` | 0x4f9408 | 12 | 61 | 1,281 |
| `techdata` | 0x4f8970 | 11 | 44 | 836 |
| `orders` | 0x4f3348 | 19 | 189 | 4,158 |
| `sfxdata` | 0x4f4098 | 5 | 1,144 | 10,296 |
| `portdata` | 0x4f3710 | 6 | 110 | 1,320 |
| `mapdata` | 0x4f29e0 | 1 | 65 | 260 |

Some columns have only part of the rows: in `units`, 96 are for buildings,
from row 106, and 106 for the units before them; in `sprites`, 387 are from
row 130 on *(inferred)*.

### What the columns are

`data_table.cpp` has every column, those whose meaning is known with a
name. Columns are counted from 0.

| Table | Columns | How they're known |
|---|---|---|
| `units` | Shields 7, hit points 8 (in 256ths), armour 27, minerals 40, gas 41, build time 42 | The same as most of the campaign maps' `UNIS` sections ([chk.md](chk.md)); the rest of those keep an older version's values *(inferred)* |
| `units` | Moving picture 0, subunit 1, has shields 6, ground weapon 17 and hits 18, air weapon 19 and hits 20, flags 22, sight 24, armour upgrade 25, ready sound 29, size in the editor 36, portrait 39, supply given 45 and used 46 (in halves), scores 49 and 50 | Values that fit well-known units *(inferred)* |
| `weapons` | Name 0, damage 14, bonus 15 | Names from `stat_txt.tbl`; the maps' `UNIS` |
| `weapons` | Moving picture 1, least range 4, range 5 (pixels), upgrade 6, cooldown 16, factor 17, icon 23 | Values that fit well-known weapons *(inferred)* |
| `upgrades` | Minerals 0 and more a level 1, gas 2 and 3, time 4 and 5, icon 7, name 8, race 9, levels 10 | Names from `stat_txt.tbl`; the rest *(inferred)* |
| `techdata` | Minerals 0, gas 1, time 2, energy 3, icon 6, name 7, race 8 | The same |
| `orders` | Name 0 | From `stat_txt.tbl` |
| `flingy`, `sprites`, `images` | Sprite 0; image 0; picture 0, in `images.tbl` | From the marine's row in each to `terran\marine.grp` |
| `images` | Script 7, in [`iscript.bin`](iscript.md); shields 8, and the places for attacks 9, damage 10, special 11, landing 12 and lifting off 13 ([overlay.md](overlay.md)) | Where the program loads each *(from the code)* |
| `sfxdata`, `portdata`, `mapdata` | File 0; idle 0 and talking 1; folder 0 | In the [list](tbl.md) of the same name |

Weapon 130 and unit 228 stand for none.

## In Reluva

`DataTable` reads the 1.05 patch's tables, and refuses one of another size.
`reluva-tool starcraft table` prints one.

## Sources and checks

- **Where the facts come from:** the lists in `StarCraft.exe`, the files'
  values, and the campaign maps.
- **How it was checked:** each table was read to its end.
  `starcraft.unit.formats` (`tables`) reads one made in code.

## Open questions

- The columns without a name.
- Version 1.00's lists, which its own `StarCraft.exe` has.

# Galaxy Angel: tables (`IIDX`)

> **Status:** decoded · **Code:** `src/engines/ikusa/galaxyangel/formats/table.cpp` · **Checked on:** version 1.00, all 1,252 tables · **Confidence:** confirmed unless marked

## Overview

Much of what the game knows is in tables: which files to use, where things
go on the screen, what the battles and models are made of. A table has
sections, each with values found by a number or by a key, all of them
text. 33 are in `gadat000`, 12 in `gadat001`, 331 in `gadat002` and 876 in
`gadat020` ([archives.md](archives.md#what-the-archives-hold)).

## Layout

Read by `CIdxRead`, in `IksBase.dll` (0x620022b0). Four parts, one after
the other, to the file's last byte:

| Size | What |
|---|---|
| 4 | `IIDX` |
| 4, then 8 each | the number of sections, then the sections |
| 4, then 24 each | the number of values, then the values |
| 4, then that many | the text's size, then the text: strings, each ending in a zero |

Offsets of text are from the first string.

### A section

In order of the hash.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the hash of its name |
| 4 | 4 | its name's offset |

### A value

In order of the key, then of the section, both unsigned.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the hash of its section's name |
| 4 | 4 | its key: a number, or the hash of a name with the top bit set |
| 8 | 4 | the number again, or 0xffffffff if it has a name |
| 12 | 4 | its name's offset; 0 if it has a number |
| 16 | 4 | the value's offset |
| 20 | 4 | the value's size, its zero included |

### The hash

The same as [an archive entry's id](archives.md#an-entrys-id), but with the
name as it is, not made lower case (0x62001e70).

### The map: `tbi_01.tbl` to `tbi_10.tbl`

In `gadat001`; the program's name for them is `%s%stbi_%02d.tbl`
(`GA.exe`, 0x4107ac), its second part empty. Between scenes the player
walks about the ship, and these say what waits in each room: 222 sections,
named by deck, room and a number, `2_0_0001` *(inferred)*.

| Value | What *(inferred)* |
|---|---|
| `ID` | [the number](scripts.md#a-scenes-number) of the scene to go to |
| `TIME` | when it's there, by the story's clock: `15:00,16:00` |
| `ON_01`..., `OFF_01`... | the flags (`flg0404`) it needs set, and those that take it away |
| `CHAR01` to `CHAR06` | who is in the room |
| `SPEAKER`, `FACE`, `COM_1` to `COM_3` | what's said of the room, and by whom |

Tables 2 to 8 and 10 lead to the scenes of the chapters of those numbers.
In 1 and 9 every `ID` is 1 and the rooms' texts only say who is in what
mood, which looks like the makers' trying things out.

### A battle: `mp01_1_1.tbl`

22, in `gadat002`. A script starts one by its number
([scripts.md](scripts.md#leaving-the-scripts)), whose four hexadecimal
digits are the four in the name (`GA.exe`, 0x4169bc) *(from the code)*:
0x1021 is `mp10_2_1.tbl`.

| Section | What *(inferred)* |
|---|---|
| `STAGE` | the battle: 30 to 35 how it's won and 36 to 38 how it's lost, as text for the player; 93 its music; 20 probably its time limit; 50... the pilots' tables, 60... the ships', 70 the weapons', 77... models, 84... conversations, 120... effects |
| `SCENE` | models and lights around it |
| `AW_UNIT`, `EF_UNIT` | the player's side; the enemy |
| `LF_UNIT`, `MF_UNIT`, `MO_UNIT` | others |

A ship has the numbers from 100, 120, 140 and so on: its own name, its
kind, its pilot, its model's frame, where it starts as a 4 x 4 matrix, and
its orders among them.

### Movies: `movie.tbl`

In `gadat000`. Section `MOVIE`: a movie's number, 0 to 32 without 12, 13
and 25, and its file; `PATH`, their folder. The scripts' `\Movie` gives the
number.

### The scripts': `id.tbl`, `s_offset.tbl`

In `gadat001`. `id.tbl` has a section for each block, `ID_0203`, with its
name (`CODE`) and script (`FILENAME`), 800 in all. Two of its scripts
don't exist: `a011.scn`, and `01x0.scn`, which is really `0190.scn`.

`s_offset.tbl` has a section for each script, with the byte at which each
block and label starts. Seven of its 1,519 are wrong or empty.

## Behaviour

A section is found by its name's hash (0x620024d0), then a value in it by
its number (0x620025c0) or its name (0x62002720), each by halving the list
*(from the code)*.

Values are text whatever they hold: `640`, a file's name, a name to be
filled in (`save\ga%02d.sav`), or lists in braces, as in `{207,368}`. A
section often gives the archive its files are in as one value,
`dat\gadat032.pak+`, and their names as others.

## In Reluva

The game's own code reads them. Reluva's reader is for the
[data viewer](../TESTING.md#the-data-viewer) and `reluva-tool ikusa`. It
reads a table whole, checks every hash, and gives its text as UTF-8.

## Sources and checks

- **Where the facts come from:** `IksBase.dll` and `GA.exe`, at the
  addresses given, and the tables.
- **How it was checked:** a script read all 1,252 tables, with their 21,579
  sections and 319,790 values. Every one ends where its counts say, is in
  the order given, and has the hash of its name for every section and
  every named value. All 22 battles are started by a script, and every
  scene the map leads to is one of the scripts' blocks, by the rule in
  [scripts.md](scripts.md#a-scenes-number).

## Open questions

- What the other tables' values are for. Few have been looked at.
- Whether a table can also be plain text: the library has code that
  reads lines of `[section]` (0x62001eb0). No such table is among the
  files.

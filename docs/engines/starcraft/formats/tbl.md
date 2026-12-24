# StarCraft: lists of texts (`.tbl`)

> **Status:** decoded · **Code:** `src/engines/starcraft/formats/scenario.cpp` · **Checked on:** English 1.05 and a US CD, all 26 files · **Confidence:** confirmed unless marked

## Overview

Texts by number. `rez\stat_txt.tbl` has the names of units, weapons and the
rest, and the buttons' texts; `rez\gluall.tbl` the menus'. Those in `arr\`
name the files that the [tables](dat.md) give by number, each looked for in
a folder of its own:

| List | Folder |
|---|---|
| `images.tbl` | `unit\` |
| `sfxdata.tbl` | `sound\` |
| `portdata.tbl` | `portrait\`, with a number and `.smk` after it |
| `mapdata.tbl` | None: each is a campaign map's folder |

A map's own texts, its `STR` section, are the same kind of list
([chk.md](chk.md)).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How many texts |
| 2 | 2 each | Where each starts, from the start of the file |
| | | The texts, each ended by a 0 |

Texts are numbered from 1; 0 is for none. Bytes under 0x20, but for the
line's end, colour a text and place it on the screen *(inferred)*.

## In Reluva

`readStrings` reads one; `plainText` leaves out the bytes under 0x20.
`reluva-tool starcraft strings` prints a list.

## Sources and checks

- **Where the facts come from:** comparing the files.
- **How it was checked:** each was read, and the names of files they give
  are in the archives. `starcraft.unit.formats` (`strings`) reads one made
  in code.

## Open questions

- What each byte under 0x20 does.

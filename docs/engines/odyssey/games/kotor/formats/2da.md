# Knights of the Old Republic: tables (`.2da`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 515 tables (209 names) · **Confidence:** confirmed unless marked

## Overview

The rules' tables: classes, feats, skills, Force powers, items,
appearances, animations, sounds, the key bindings and the rest, each a
grid of text cells with named columns and labelled rows. 515 tables of 209
names, all in a binary form whose version is `V2.b`, resource type 2017.
Every name is in `data/2da.bif`; 153 are also in both `rims/global.rim`
and `rims/miniglobal.rim` ([where they are](#where-they-are)).

BioWare's 2DA document describes only the text form, `2DA V2.0`, with
cells parted by spaces and `****` for an empty one *(published)*. None is
in the install, and the binary layout here was worked out from the files.
The program's check of a table's first 8 bytes takes `2DA V2.b` and
`2DA V2.0` both, and sets a flag for the first (0x41d410)
*(from the code)*. So it may still read the text form *(inferred)*.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 9 | `2DA V2.b` and a line feed |
| 9 | | The column labels, each followed by a tab; a NUL after the last one's tab ends the list |
| | 4 | Rows, u32 |
| | | The row labels, each followed by a tab |
| | 2 × rows × columns | Each cell's offset into the strings, u16, row by row |
| | 2 | Size of the strings in bytes, u16 |
| | | The strings |

Nothing follows the strings in any table.

### The strings

- Each string ends in a NUL. A text is there once however many cells hold
  it, in the order the cells first use it, and every string is used.
- An empty cell is the empty string. No cell is `****`, the text form's
  blank; 113,546 of the 313,749 cells in the 515 copies are empty.
- With offsets and size in 16 bits, a table's strings can't pass 65,535
  bytes *(inferred)*. The most, globalcat's, are 17,629.

### The row labels

In 189 tables the rows are labelled 0 to one less than their count. In
20 they aren't:

- **From 1:** categories, iprp_spellcost, stringtokens, visemes.
- **Numbers with gaps or repeats:** ambientsound, combatanimations,
  effecticon, environment, iprp_resistcost, visualeffects.
- **Words:** bindablekeys (`key0`...), dialogtokens, droiddischarge,
  keymap (`action200`...), loadscreens, modulesave (the modules' names),
  movies, plot, swingsounds.
- **Numbers with prefixes:** weapondischarge (`217`, `3_217`,
  `40_288`...).

### The tables parted by NULs

In both `rims/global.rim` and `rims/miniglobal.rim`, 13 tables have a NUL
wherever the others have a tab, after each column label and each row
label: appearance, appearancesndset, baseitems, bodybag, doortypes,
genericdoors, heads, inventorysnds, placeableobjsnds, placeables,
portraits, soundset and traps. The column list still ends with its own
NUL, so it ends with two. With the tabs put back, each is byte for byte
its copy in `2da.bif`. A reader takes either byte as a label's end.

### Where they are

| Where | Tables |
|---|---|
| `data/2da.bif` | 209: every name |
| `rims/global.rim` | 153 |
| `rims/miniglobal.rim` | The same 153 |

56 names are only in `2da.bif`. Apart from the 13 parted by NULs, a
name's three copies are byte for byte the same.

### The largest

| Table | Rows | Columns | Bytes | Strings' bytes |
|---|---|---|---|---|
| appearance | 509 | 80 | 98,610 | 14,429 |
| globalcat | 1,185 | 2 | 27,210 | 17,629 |
| feat | 125 | 60 | 24,280 | 8,265 |
| spells | 132 | 53 | 21,091 | 6,069 |
| aliensound | 299 | 2 | 17,268 | 14,953 |
| baseitems | 92 | 61 | 16,076 | 3,894 |
| placeables | 232 | 17 | 15,912 | 7,007 |
| animations | 394 | 15 | 15,742 | 2,309 |

The sizes are of `2da.bif`'s copies; its 209 tables come to 428,476
bytes. After appearance and
baseitems, the most columns are feat's 60, spells' 53 and classes' 49.

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files. BioWare's *2DA File Format*
  (`2DA_Format.pdf`) for the text form and what `****` means
  *(published)*. The program's check of the version was read in
  `swkotor.exe` at the address given.
- **How it was checked:** a throwaway reader over every copy, 515 tables:
  each label's end, every cell's offset (each at a string's start), the
  size of the strings against the file's end, the strings' order and
  uniqueness. The copies were compared byte for byte, and those parted by
  NULs again with their tabs put back. The counts are its own.

## Open questions

- Which copy of a table the program reads, the global archives' or
  `2da.bif`'s: the order of search, for [phase 2](../PLAN.md#phases).
- Whether the program looks rows up by label anywhere, or only by their
  place.
- Whether it still reads the text form, which its check lets through.

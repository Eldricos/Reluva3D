# Knights of the Old Republic: sound sets (`.ssf`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 316 SSF files (106 names), `soundset.2da` and the 1,958 creature blueprints · **Confidence:** confirmed unless marked

## Overview

A sound set holds what a creature says when things happen in play. In
Neverwinter Nights these are battle cries, grunts, cries of pain and the
like *(published)*. Each slot names a string in
[the string table](tlk.md), whose entry holds the line's text and its
sound. Resource type 2060.

- 316 files of 106 names: 106 in `data/templates.bif`, 105 in each of
  `rims/global.rim` and `rims/miniglobal.rim`, the same bytes as
  `templates.bif`'s; 11 names are in mixed case in the RIMs
  (`DarkJedi`). `n_trandoshan` is only in `templates.bif`.
- A creature's blueprint (UTC, [GFF](gff.md#the-kinds)) picks its set by
  `SoundSetFile`, a row of `soundset.2da`, whose `resref` column names
  the file *(inferred)*.

The version is `V1.1`. BioWare's SSF document describes Neverwinter
Nights' `V1.0`, which is laid out otherwise
([against BioWare's document](#against-biowares-document)).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `SSF V1.1` |
| 8 | 4 | Offset of the slots: 12 in all |
| 12 | 4 × slots | The slots, to the end of the file |

There is no count: the slots run to the file's end. 292 files have 40
slots (172 bytes), 24 have 49 (208 bytes): the three copies of
`darkjedi`, `drdassassin`, `drdmkone`, `drdprobe`, `katarn`, `kinrath`,
`player` and `sithtroop`.

### A slot

An i32 string reference, or −1 for none. Every one but −1 is less than
49,138, the string table's count. Of the 3,189 slots set in the 316
files, 3,108 name entries that have the string table's sound flag and a
sound's resref, 78 the flag and an empty resref, and 3 neither. So the
sound is the string table's *(inferred)*.

### The slots used

Of the 106 sets, counting each name once:

| Slots set | Sets |
|---|---|
| 0 | 5 |
| 1 | 8 |
| 6 | 29 |
| 9 | 30 |
| 10 | 1 |
| 12 | 18 |
| 14 | 1 |
| 22 | 2 |
| 27 | 1 |
| 28 | 11 |

| Slot | Sets that set it |
|---|---|
| 0, 1, 2 | 62 each |
| 3, 4, 5 | 31 each |
| 6, 7, 8 | 14 each |
| 9, 10 | 92 each |
| 11, 12, 13 | 93 each |
| 14 | 15 |
| 15 | 93 |
| 16 | 15 |
| 17 | 14 |
| 18 | 23 |
| 19 | 14 |
| 20 | 13 |
| 21 to 27 | 14 each |
| 33 | 2 |

Slots 28 to 32 and 34 to 48 are set in no file. What each slot is for
isn't in the files; the runs of three that are set together look like
three takes of one call *(guessed)*.

### `soundset.2da`

90 rows, with the columns `label`, `resref`, `strref`, `gender` and
`type`; row 0 is `None`, with no resref. The 89 others each name an SSF.
17 SSFs aren't in the table: `c_ithorian`, `c_sebulba`, `darkjedi`,
`drdassassin`, `drdmkone`, `drdprobe`, `katarn`, `kinrath`,
`n_darth_revan`, `n_drdmk4`, `n_drdprotocol`, `n_drdturt`, `n_drdwar`,
`p_malesoldier`, `p_trask`, `player` and `sithtroop`. `soundsettype.2da`
names five types, Player, Henchman, NPC-full, NPC-part and Monster, for
the `type` column *(inferred)*. The column is empty in every row.

Of the 1,958 creature blueprints, 1,955 have a `SoundSetFile`: 1,424 a
row with an SSF, 531 the value 65535, no set *(inferred)*.

### Against BioWare's document

BioWare's `V1.0` has a 40-byte header (signature, version, entry count,
table offset and 24 bytes of padding), a table of offsets, one for each
entry, and entries of a 16-byte sound resref and a string reference
*(published)*. `V1.1` keeps the signature, version and an offset, and
has none of the rest: no count, no padding, no offsets and no resrefs,
only the string references. The document gives Neverwinter Nights' 49
entries their meanings; whether this game's slots mean the same isn't
known.

## In Reluva

Not read yet: [phase 10](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files, `soundset.2da`,
  `soundsettype.2da` and the creature blueprints; BioWare's *Sound Set
  File Format* (`SSF_Format.pdf`) and *Talk Table* (`TalkTable_Format.pdf`)
  documents for `V1.0` and the sound flag *(published)*.
- **How it was checked:** a throwaway reader over all 316 files: the
  header, the offset, the size against whole slots, every string
  reference against the string table and its entry's flags and sound;
  the copies compared byte for byte; `soundset.2da`'s resrefs against
  the files, and every blueprint's `SoundSetFile` against the table. The
  counts are its own. `swkotor.exe` has no `SSF ` as text.

## Open questions

- What each slot is for, and which the program plays when.
- Whether the program reads slots 40 to 48, which only eight sets have.
- What the program does with the 81 slots whose entry has no sound.

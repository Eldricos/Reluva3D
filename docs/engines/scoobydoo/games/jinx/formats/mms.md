# Scooby-Doo! Jinx at the Sphinx: scripts (`Mummy.mms`)

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scripts.cpp` · **Checked on:** `Mummy.mms` read to its end, and its scenes drawn and played from it (December 2026) · **Confidence:** from the code unless marked

## Overview

The game's objects, its scenes, their parts, its items and the pictures
and sounds they use, are in one MMFW resource file
([mmfw.md](mmfw.md)), `Mummy.mms`, with 1,666 entries. It is
little-endian, unlike the other kinds, and has the files' header and
offsets but no names and times: the scripts' table follows the offsets,
then the entries. What the entries do in the game is on
[the scripts' page](../systems/scripts.md).

## Layout

### The table

Read at `0x41a180`, after the offsets. Each part follows the last with
no gap; in `Mummy.mms` they start at `0x1a28`, 6930, 9056, 15720 and
19052, and the first entry at 71663.

| Size | Field |
|---|---|
| 2 | 12, or the program refuses the file |
| 2 | The text's code page, less 10000, a Macintosh one: `0xffff`, none ([The text](#the-text)) |
| 2 | The Windows code page the text needs: `0xffff` |
| 4, 4, 2 | Given with each entry `MMScriptLoader` reads (`0x4198cc`, at `0x18` to `0x20` of what it gives back): 1, 1665 and 0 |
| 2 | The number of classes, 104 |
| 2 × that | Each class's record size in bytes, from 4 to 204 ([The entries](#the-entries)) |
| | The classes' names: [a name table](#the-name-tables) |
| 4 × *n* | Each entry's number of records |
| 2 × *n* | Each entry's class, a number into the two lists above |
| | The entries' names: a name table |

1665 is *n* − 1, the last entry's number *(guessed)*.

The names of the classes are those of the game's objects:
`LogicStatement`, `Sequence`, `ExitMolecule`, `CommonInteractionScene`,
`BoatPuzzleCounterweight` and 94 more are used. The entries are named
too: entry 0 is `theMummyApplication`, the rest are scenes, their
parts, the game's items and the pictures and sounds they use, such as
`theBoatPuzzleGameScene` and `bpFishCountSpooky02`. What they hold, as
far as it's been read, is in [the scripts](../systems/scripts.md).

### The text

Where the first code page isn't `0xffff`, the program turns the text
after an entry's records (`0x4199bd`) from that Macintosh code page,
10000 more than the number, into the one Windows uses, by way of
Unicode. If Windows' code page isn't the second, it stops at opening
the file with "Incorrect language in script file" (`0x41979f`). `Mummy.mms` asks for neither, so its text
is read as it is.

### The name tables

| Size | Field |
|---|---|
| 2 | The number of names |
| 4 | The size of the names' pool, in bytes |
| 4 × that number | Each name's offset in the pool |
| The pool's size | The names, each ending in a zero byte |

The program keeps the offsets and the names only when the file is
opened with the flag that keeps the pictures' first byte
([pictures](mmp.md#the-first-byte)); else it skips them (`0x41a39a`).

### The entries

An entry is its number of records, each of its class's size, one after
the other, which adds up for 1,531 entries *(inferred)*. The other 135
hold more after their records: the 134 `Animation` entries their own
name, each ending in a zero byte, and the one `SceneSplashScreen`,
`theMoviesScene`, the names of the three films it plays
(`TLCLOGO.AVI`, `WBLOGO.AVI`, `IBSLOGO.AVI`), which its records name
by where each starts: 0, 12 and 23. What an animation's records hold is
in [the scripts](../systems/scripts.md#animations).

In a record, numbers are 16 or 32 bits, little-endian, and the
records' classes give no names to their fields. Each class's fields,
as the code reads them, are in [the classes](mms-classes.md). What was
found by reading them:

- **A reference to another entry** is a 32-bit number, minus the
  entry's number: `0xfffffbb0` is entry 1104. −1 is entry 1,
  `Daphne_A`: `daphneAAvatar` names her animation so, and the game draws
  her at the dig site with it *(confirmed)*. As −1 also fills many fields
  that aren't references, a field not known to be one isn't taken to
  name entry 1. The boat puzzle's baskets and barrels, which once
  read as 16-bit references (`0xfffb`), are points
  ([the classes](mms-classes.md)) *(from the code)*.
- **A picture or a sound** is a 16-bit number and a 16-bit file: 0 or
  10000, the number at `0x18` of `Mummy.MMP` or `Mummy.MMA` and of
  `HD.MMP` or `HD.MMA` ([mmfw.md](mmfw.md#the-header)). Reluva finds the
  pictures and sounds the scenes name so ([the scripts](../systems/scripts.md)).
- **Weights** are 32-bit floats: the boat puzzle's fish weigh
  `0x3e800000`, `0x3f000000`, `0x3f800000` and `0x40000000`, a quarter,
  half, one and two pounds, as their names say.
- **Points and rectangles** put the horizontal first, unlike the other
  files: an exit's rectangle is left, top, right, bottom, in the
  screen's 640 by 480.

## In Reluva

- `src/engines/scoobydoo/formats/scripts.cpp` (`ScriptFile`) reads the
  table: the classes, and each entry's name, class and number of
  records, and reads an animation into frames. It doesn't turn the text,
  as `Mummy.mms` asks for none. `reluva-tool scoobydoo mms-classes <file>`
  lists the classes, `reluva-tool scoobydoo mms-dump <file> [entry...]`
  the entries and their records, and `reluva-tool scoobydoo
  mms-animation <file> <entry>...` animations as frames.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s reader for the table, at
  the addresses given, read with `reluva-tool pe-disasm`; the records
  read off `Mummy.mms` with a script of our own, and their meanings
  checked by playing ([the scripts](../systems/scripts.md)).
- **How it was checked:** the file read to its end by `mms-dump`; its
  scenes drawn and played by `mms-scene` and `mms-scene-play`;
  `scoobydoo.unit.scripts` on bytes built in the test.

## Open questions

- What the program does with the 1, 1665 and 0 it gives with each
  entry. No code found reads them back: not the reference manager
  (`MMStandardReferenceManager`), nor any code that reads those three
  places together.
- The records' fields, most of which have no names: see
  [the scripts](../systems/scripts.md).

# Galaxy Angel: tables (`IIDX`)

> **Status:** decoded · **Code:** none yet · **Checked on:** version 1.00, all 1,252 tables · **Confidence:** confirmed unless marked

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

## Behaviour

A section is found by its name's hash (0x620024d0), then a value in it by
its number (0x620025c0) or its name (0x62002720), each by halving the list
*(from the code)*.

Values are text whatever they hold: `640`, a file's name, a name to be
filled in (`save\ga%02d.sav`), or lists in braces, as in `{207,368}`. A
section often gives the archive its files are in as one value,
`dat\gadat032.pak+`, and their names as others.

## In Reluva

Not read yet.

## Sources and checks

- **Where the facts come from:** `IksBase.dll`, at the addresses given.
- **How it was checked:** a script read all 1,252 tables, with their 21,579
  sections and 319,790 values. Every one ends where its counts say, is in
  the order given, and has the hash of its name for every section and
  every named value.

## Open questions

- What each table's values are for. Few have been looked at.
- Whether a table can also be plain text: the library has code that
  reads lines of `[section]` (0x62001eb0). No such table is among the
  files.

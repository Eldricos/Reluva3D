# Mysterious Journey II: archives (`.rez`)

> **Status:** decoded · **Code:** none yet · **Checked on:** English 1.01, all six archives, 3,595 files · **Confidence:** confirmed unless marked

## Overview

An archive is a tree of folders with files stored as they are: no
compression and no encryption. The install has six
([files.md](files.md#what-the-archives-hold)), given to the engine in
order on its command line. All numbers are little-endian, and all offsets
count from the start of the archive.

## Layout

The header, the files' contents one after another, then the folders' lists
of entries, the root's last.

### Header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 127 | Text: two lines of 60 characters filled with spaces, `RezMgr Version 1 Copyright (C) 1995 MONOLITH INC.` and `LithTech Resource File` (blank in `Engine.REZ`), with a line end before, between and after; then 0x1a |
| 0x7f | 4 | 1: the version *(inferred)* |
| 0x83 | 4 | The root folder's list: its offset |
| 0x87 | 4 | Its size in bytes |
| 0x8b | 4 | Unknown: 0x0040c9d8 in `Engine.REZ`, 0x03020302 in the others; perhaps never set *(guessed)* |
| 0x8f | 4 | Where the contents end and the lists begin |
| 0x93 | 4 | When it was made, in seconds since 1970 *(inferred)* |
| 0x97 | 4 | 0 |
| 0x9b | 4 | The longest folder name's length, with its zero |
| 0x9f | 4 | The longest file name's length, with its zero, without its type |
| 0xa3 | 4 | 0 |
| 0xa7 | 1 | 1 |
| 0xa8 | | The first file's contents |

### A folder's list

Entries one after another, with no count: the list ends at its size.
Folders come before files. After each list but the root's come as many
zeros as it has bytes.

| Offset | Size | A folder's entry |
|---|---|---|
| 0x00 | 4 | 1 |
| 0x04 | 4 | Its list's offset |
| 0x08 | 4 | Its list's size |
| 0x0c | 4 | A time |
| 0x10 | | Its name, ended by a zero |

| Offset | Size | A file's entry |
|---|---|---|
| 0x00 | 4 | 0 |
| 0x04 | 4 | Its contents' offset |
| 0x08 | 4 | Its size |
| 0x0c | 4 | A time |
| 0x10 | 4 | A number: from 10,000,000 up in `Engine.REZ`, 0 in the others |
| 0x14 | 4 | Its type, what would follow the dot, backwards and filled with zeros: `XTD` for `DTX` |
| 0x18 | 4 | A count of keys, always 0 |
| 0x1c | | Its name without the type, ended by a zero |
| | | A description, ended by a zero; always empty |
| | | The keys, 4 bytes each *(guessed)* |

- **Names** are in capitals, with digits, spaces and signs such as `&`.
  A few hold the bytes 0xb3 and 0xf3, Polish letters (ł, ó) in Windows-1250
  *(inferred)*.
- **An empty file** has offset 0 and size 0. `Game.rez` has four, all
  textures.
- **No name is twice** in one archive.

## In Reluva

Not read yet: the plan's phase 6 ([PLAN.md](../PLAN.md)).

## Sources and checks

- **Where the facts come from:** the archives' bytes. No description or
  code of the format was used.
- **How it was checked:** a script read all six. Every list ends exactly
  at its size, the files' contents follow each other with no gap from 0xa8
  to the offset at 0x8f, the root's list ends the archive, and the two
  longest names are as the header says.

## Open questions

- Which archive wins where two have the same file, or whether the `Save`
  folder, named among them, does.
- What the count of keys and the description are for: no file has any.

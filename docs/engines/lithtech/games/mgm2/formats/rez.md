# Mini Golf Master 2: the archive (`.REZ`)

> **Status:** partial · **Code:** `src/engines/lithtech/formats/rez_archive.cpp` · **Checked on:** the English release's one archive, 1,901 files · **Confidence:** confirmed unless marked

## Overview

One file holding a tree of folders. The game has one, `MINIGOLF.REZ`. The
engine is told of each archive, or of a plain folder to use as one, by a
`-rez` on its command line
([running.md](../systems/running.md#starting-it)).

## Layout

All numbers are little-endian and 32-bit. The files come first, then the
folders, the root's last.

### The header

| Offset | Size | Field |
|---|---|---|
| 0 | 127 | Text: a line end, `RezMgr Version 1 Copyright (C) 1995 MONOLITH INC.` and `LithTech Resource File`, each padded to 60 characters with a line end after, then 0x1a |
| 127 | 4 | Version: 1 |
| 131 | 4 | Position of the root folder |
| 135 | 4 | Its size in bytes (311) |
| 139 | 4 | Not known: 0x002f002e |
| 143 | 4 | Where the files end and the folders start |
| 147 | 4 | When it was made, in seconds since 1970 *(inferred)* |
| 151 | 4 | 0; not known |
| 155 | 4 | 17: the longest folder name's length, with the NUL after it *(inferred)* |
| 159 | 4 | 28: the same of the files' names *(inferred)* |
| 163 | 4 | 0; not known |
| 167 | 1 | 1; not known |

The first file's bytes follow at 168. An empty file gives its position as
0.

### A folder

Entries end to end, to the folder's size. Each starts with its kind.

A folder within it, kind 1:

| Size | Field |
|---|---|
| 4 | 1 |
| 4 | Position |
| 4 | Size in bytes |
| 4 | Time, in seconds since 1970 |
| to a NUL | Name |

A file, kind 0:

| Size | Field |
|---|---|
| 4 | 0 |
| 4 | Position |
| 4 | Size in bytes |
| 4 | Time, in seconds since 1970 |
| 4 | An id, 10,000,000 and up; several files share one |
| 4 | Extension, its letters in reverse, padded with NULs |
| 4 | How many keys follow (0 in every file) |
| to a NUL | Name, without its extension |
| to a NUL | Description (empty in every file) |
| 4 each | The keys |

Names are in capitals. Nothing is compressed or encrypted, and no two files
overlap.

## In Reluva

`RezArchive` reads the folders and gives any file by its name, for Verify
Game Files and `reluva-tool lithtech rez <archive>`, which lists and reads
every file. It refuses an archive whose folders or files run past its end. The original's own code is to read it once the game is hosted.

## Sources and checks

- **Where the facts come from:** the archive itself, its numbers compared
  with its positions, counts and names.
- **How it was checked:** every folder read to its last byte, and every file
  extracted. 1,214 of them start as textures do, 59 as models, 163 as
  worlds.

## Open questions

- The fields marked not known, and what the ids are for.

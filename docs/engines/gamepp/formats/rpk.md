# Game++: archives (`.rpk`)

> **Status:** decoded · **Code:** none yet; `src/engines/gamepp/detection.cpp` checks the two ends · **Checked on:** US retail 1.0, both of its archives · **Confidence:** confirmed unless marked

## Overview

The game's data is in two archives in `Resource/forcecommand/`:
`forcecommand.rpk` (9,554 files in 2,025 folders) and `Voice Lines.rpk`
(3,421 sounds in one). Their files aren't compressed.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | The mark: `Ronin PakFile`, CR, LF, 0 |
| 16 | 4 | S, the files' total size |
| 20 | S | The files, one after another, with nothing between |
| 20 + S | | The directory |
| | 16 | The mark again |

### The directory

| Size | Field |
|---|---|
| 4 | 0 |
| 4 | Number of names |
| | Each name: its id (4), its length (4), its characters |
| 24 | The top folder: 16 bytes of 0, its date (8) |
| 4 | Number of folders |
| 28 each | A folder: its number, from 2 (4); 0 (8); its name's id (4); its parent folder's number, the top being 1 (4); its date (8) |
| 4 | Number of files |
| 32 each | A file: 0 (8); its name's id (4); its folder's number (4); its date (8); its offset from the archive's start (4); its size (4) |
| 4 | Unknown; perhaps a checksum *(guessed)* |
| 4 | The directory's size, as a negative number: what to go back by, from the last mark, to its start |

### Dates

| Size | Field |
|---|---|
| 2 | Year |
| 1 each | Month, day, hour, minute, second, hundredth of a second, by their values *(inferred)* |

## In Reluva

No reader yet: it's the plan's [next phase](../PLAN.md). Verify Game Files
checks the marks and the size.

## Sources and checks

- **Where the facts come from:** the two archives.
- **How it was checked:** both were read with these tables to the last
  byte. The files' sizes add up to S, each folder's and file's name and
  parent are there, and the files follow one another with no gap. The
  pictures, sounds and text among them open as what they are.
- **Confidence:** confirmed for the layout; inferred and guessed where
  marked.

## Open questions

- The 4 bytes before the directory's size.

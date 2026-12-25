# Test Drive: the program (`TDEGA.EXE`)

> **Status:** partial · **Code:** none yet · **Checked on:** 1.1's EGA disk · **Confidence:** from the code unless marked

## Overview

The EGA game's program, 66,517 bytes, written in Microsoft C and
assembler. The five stages' roads are in it, not in files of their own, so
Reluva will read them from the player's copy.

`TD.EXE` asks which screen the computer has, and starts it with an
argument it looks for (`DS:0xde`): started alone, it leaves at once.

## Layout

### Packed

An MZ executable packed by Microsoft's EXEPACK, 81,424 bytes unpacked. The
program's own start, stack and size are in EXEPACK's header, before its
code; the bytes are unpacked from the end back, runs (`0xb0`) and copies
(`0xb2`), the lowest bit marking the last; the relocations follow the words
`Packed file is corrupt`, in 16 lists by segment.

Addresses in these pages are in the program unpacked: code from 0, data as
its place in the data segment, which starts at `0xc9a0`.

### The roads

Each stage is a string of bytes, one for each stretch of road, ended by
`0xff`. `DS:0x6361` has where the five start. A byte is a kind of road.

| Stage | Starts at | Stretches |
|---|---|---|
| 1 | `DS:0x2d28` | 2,097 |
| 2 | `DS:0x355a` | 2,913 |
| 3 | `DS:0x40bc` | 2,845 |
| 4 | `DS:0x4bda` | 2,674 |
| 5 | `DS:0x564d` | 3,347 |

The kinds are 110 records of 4 signed bytes at `DS:0x2b70`, ending where
the first road starts (`0x20cc`, `0x420e`):

| Offset | Field |
|---|---|
| 0 | -1, but 34 to 41 in kinds 98 to 105: not worked out |
| 1 | Curve, -20 to 20 |
| 2 | Slope: 0, or 8, 16, 32 or 64 either way *(inferred)* |
| 3 | What stands, lies or drives there, or 0 |

The car starts 45 stretches in. A stretch is 90 units long. What's 40
stretches ahead is brought into play as it comes into reach (`0x4241`).

### The disk check

At `0x8dc7`: it looks for a sector of the game's own disk that ordinary
copying doesn't reproduce, on the hard disk or the floppy. In the copy
worked from, jumps step over its disk reads at `0x8edb`, `0x8f1e` and
`0x8f42`, 35,073 to 35,176 bytes into the packed file. Who changed it isn't
known.

## In Reluva

Its start and size tell the release. Nothing in it is read yet, and the
disk check won't be there.

## Sources and checks

- **Where the facts come from:** the program, disassembled; for the disk
  check, also [DOS Days](https://dosdays.co.uk/topics/Games/game_td.php).
- **How it was checked:** it unpacks to its end, with 47 relocations read.
  Every road's bytes are under 110, the number of kinds.

## Open questions

- What each value of a kind's last byte puts on the road, and what its
  first byte is for.

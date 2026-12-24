# Star Trek: Starfleet Academy: fonts (`.AAF`, `.FON`)

> **Status:** decoded · **Code:** `src/engines/stacademy/formats/fonts.h` · **Checked on:** English 1.00, all 15 files · **Confidence:** published for `.AAF`, inferred for `.FON`, unless marked

## Overview

`FONT0` to `FONT4` with smooth edges (`.AAF`), and `FONT0` to `FONT9`
without (`.FON`, nothing to do with Windows' own).

## Layout

### Smooth fonts (`.AAF`)

Big-endian, as in Fallout.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `AAFF` |
| 4 | 2 | The tallest character's height |
| 6 | 2 | The gap between characters |
| 8 | 2 | A space's width |
| 10 | 2 | The gap between lines |
| 12 | 256 × 8 | Each character: width, height (words), and where it is from 0x80c on (u32) |
| 0x80c | | A byte a pixel, from the top left: how much of it is covered |

A shorter character stands on the line's bottom. The levels are 0 to 7
here, with eight pixels of 8 in `FONT0`; Fallout's go to 9.

### Plain fonts (`.FON`)

Little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many characters (128 or 256) |
| 4 | 4 | The height |
| 8 | 4 | The gap between characters |
| 12 | 8 | Pointers of the program that wrote it, of no meaning |
| 20 | n × 8 | Each character: width, and where it is after this table |
| | | A bit a pixel, the highest first, each row filled to a byte |

## In Reluva

`readAaf` and `readFon` give the same `Font`. 7 is taken as full. The
viewer's Pictures page shows them.

## Sources and checks

- **Where the facts come from:** the published
  [description](https://fodev.net/files/fo2/aaf.html) of Fallout's `.AAF`,
  which the program's loader (0x412100) follows; `.FON` from the files.
- **How it was checked:** each file is as long as its characters come to,
  and they were looked at.

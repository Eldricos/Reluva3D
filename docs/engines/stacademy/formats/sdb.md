# Star Trek: Starfleet Academy: tables of strings (`.SDB`)

> **Status:** decoded · **Code:** `src/engines/stacademy/formats/strings.h` · **Checked on:** English 1.00, all 32 files, 4,136 strings · **Confidence:** confirmed

## Overview

What is said in the missions and scenes, a file for each: `M01EN.SDB` and
so on. The language is in the name.

## Layout

Big-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `SDBA` |
| 4 | 4 | 1 |
| 8 | 4 | How many strings |
| 12 | 4 each | Where each is in the file |

A string is its length with its NUL (u32), the letters, and zeros to 4
bytes.

## In Reluva

`readStrings`. The viewer's Text page and `reluva-tool stacademy show`
list them.

## Sources and checks

- **Where the facts come from:** the files, and the program's loader
  (0x528026).
- **How it was checked:** every file read whole.

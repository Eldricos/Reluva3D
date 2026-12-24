# Star Trek: Starfleet Academy: star systems (`.SYS`)

> **Status:** partial · **Code:** `src/engines/stacademy/formats/systems.h` · **Checked on:** English 1.00, all 71 files · **Confidence:** from the code unless marked

## Overview

`SYSTEMS` in `data.dat`: where a system is, and the sun, planets and moons
in it. The missions and the navigation screen go to them by name.

## Layout

An IFF file, big-endian: `FORM`, the length, `SFAS`, then chunks, each a
name, a length, and its data filled to an even size. Numbers are 32 bits. A
text is its length with its NUL, the letters, and zeros to 4 bytes.

| Chunk | Data |
|---|---|
| `NAME` | The system's name |
| `QSS ` | 9 numbers: three used whole, and two threes of which the program takes the low 4 bits. The quadrant, sector and subsector *(inferred)* |
| `SUN ` | 3 floats, a number (open question), its object, its name |
| `PLAN` | A number that's skipped, its place (3 floats), a number (open question), its object, its name, 6 floats (open question) |
| `MOON` | The same, of the last planet before it |
| `BELT` | The same. In none of the files: the program can read it |

An object is a definition's `Name` ([definitions.md](definitions.md)):
`planet 9`, `sun 2`.

## In Reluva

`readSystem`; the viewer's Text page and `reluva-tool stacademy show` list a
system's bodies.

## Sources and checks

- **Where the facts come from:** the files, and the program's two loaders:
  names and places only (0x524020), everything (0x525b40).
- **How it was checked:** every chunk of every file is as long as what's
  read from it.

## Open questions

- What the 6 floats are: they look like an orbit's.
- The number after the place, and which numbers of `QSS` are which.

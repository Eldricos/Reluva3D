# StarCraft: pictures and palettes (`.pcx`)

> **Status:** decoded · **Code:** `src/engines/starcraft/formats/pictures.cpp` · **Checked on:** English 1.05 and a US CD, all 145 files · **Confidence:** confirmed unless marked

## Overview

ZSoft's PCX format, version 5, always with 256 colours in one plane. Whole
screens and parts of the menus, and small ones that hold tables of colours:
`tileset\<name>\` has nine for each tileset.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 10 |
| 1 | 1 | Version: 5 |
| 2 | 1 | 1: packed |
| 3 | 1 | Bits a pixel: 8 |
| 4 | 8 | First column and row, last column and row |
| 65 | 1 | Planes: 1 |
| 66 | 2 | Bytes a row |
| 128 | | The rows |
| 769 from the end | 1 | 12 |
| 768 from the end | 768 | The palette: red, green and blue, 0 to 255 |

A byte of 0xc0 or more gives, in its low 6 bits, how often the next one is
repeated; any other is a pixel.

## In Reluva

`readPcx` reads the pixels and the palette. `reluva-tool starcraft picture`
writes one as a PNG, or uses its palette for a `.grp`.

## Sources and checks

- **Where the facts come from:** ZSoft's published format, and comparing
  the files' headers.
- **How it was checked:** every file was read, and the title screen looked
  at. `starcraft.unit.formats` (`pcx`) reads one made in code.

## Open questions

- What the tilesets' own nine are each for.

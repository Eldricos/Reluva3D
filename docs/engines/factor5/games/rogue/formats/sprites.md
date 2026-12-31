# Rogue Squadron 3D: sprites (`_IMGS`, `_spr`, `_TM`, ...)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/picture.cpp` · **Checked on:** English 1.3, all 86 files · **Confidence:** confirmed unless marked

## Overview

Files of named pictures: the cockpit's overlays (`ov/`), the menus' parts
(`frontend/`), explosions (`_IMGS`), weapons' fire (`weapon_spr`),
particles, shadows and engine glows (`_TM`). Their names end in too many
ways to list: Reluva takes for sprites what's in `data` and is no other
kind.

## Layout

Pictures, one after another to the end of the file:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The size of what follows |
| 4 | 52 | The picture's record |
| | | Its pixels, palette and name, wherever the record says |

The next starts on a multiple of 4.

### The record (52 bytes)

[Materials](hmt.md) have it too, for their textures.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the pixels are, from the record's start (in materials, the file's) |
| 4 | 28 | 0 |
| 32 | 4 | Where the palette is, or 0 |
| 36 | 4 | Where the name is, ending in a zero |
| 40 | 2 | Width |
| 42 | 2 | Height |
| 44 | 1 | 1 |
| 45 | 1 | Differs, meaning unknown |
| 46 | 1 | Format, as [a picture's](picture.md#formats) |
| 47 | 1 | Flags, below |
| 48 | 4 | The see-through colour: red, green, blue, 0 |

| Flag | Meaning |
|---|---|
| `0x80` | Alpha: in the colours of formats 0, 1 and 3; for 4 and 5, a plane of it as deep as the greys, after them |
| `0x40` | One colour is see-through, the one at 48 |
| `0x08` | Format 2: a plane of 4-bit alpha after the pixels |
| `0x04` | Format 2: a plane of 8-bit alpha |

## In Reluva

`factor5::parseSprites` and `parsePictureRecord`. The data viewer's
*Sprites* page shows a file's pictures with their names.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** pixels, palettes and names fill each file, with
  nothing over, and the pictures were looked at a page at a time.
  `factor5.unit.formats` reads files built in the test.

## Open questions

- The byte at 45, and the flags' lowest bits, which some textures set.

# Paganitzu: tiles, digits and other small pictures

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/pictures.cpp` · **Checked on:** all four releases, 37 files · **Confidence:** confirmed unless marked

## Overview

The rooms, the menus and the acted scenes are built of tiles of 16 x 16
pixels. Every set comes twice: for EGA's 16 colours and for CGA's 4.

| Use | Part 1 | Part 2 | Part 3 |
|---|---|---|---|
| The rooms, and what moves in them | `.012`, `.013` | `.012`, `.013` | `.012`, `.013` |
| The menus and the frames around text | `.010`, `.011` | `.010`, `.011` | `.010`, `.011` |
| Digits, for the panel beside the room | `.014`, `.015` | `.014`, `.015` | `.014`, `.015` |
| Acted scenes; in Part 3 the [other world's](../systems/al.md#the-other-world) rooms | `.016`, `.008` | `.016` to `.021` | `.016`, `.017` |
| A fire and a pair of eyes, on a story picture | | `.009` | |

The first of each pair is EGA's, and the second CGA's. Part 2's `.009` has
no CGA kind. The uses are as the programs load them *(from the code)*.

## Layout

A file of [saved memory](bsave.md) holding an array: the pictures one after
another, each taking the same room whatever its size needs.

| Picture | Pixels | Bytes each | How many in a file |
|---|---|---|---|
| A tile | 16 x 16 | 138 | 100; 96 in Part 1's `.008` and `.016` |
| A digit, 0 to 9 | 5 x 6 | 34 | 10 |
| The fire's frames | 33 x 16 | 326 | 4 |
| The eyes' frames | 37 x 5 | 106 | 4, after the fire |

Each is as BASIC's `GET` keeps a piece of the screen:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The width: in pixels for EGA, in bits, twice the pixels, for CGA |
| 2 | 2 | The height |
| 4 | | The rows, from the top, each of whole bytes |

In EGA's, a row is four planes one after another, the colour's lowest bit
first. In CGA's, it's two bits a pixel. The leftmost pixel is in a byte's
highest bits in both. What's left of the picture's bytes isn't used.

## Behaviour

EGA's pictures are in its 16 fixed colours. CGA's are in black, green, red
and brown, in all three parts' rooms.

Which tile is which thing in a room is on the [rooms](rooms.md) page.

## In Reluva

`readPictures` gives a file's pictures as palette indices, and
`displayColors` the colours. `reluva-tool paganitzu picture` draws a file on
one sheet, ten to a row, and the data viewer's second page shows them all.

## Sources and checks

- **Where the facts come from:** Microsoft's published description of `GET`;
  ModdingWiki's [graphics
  page](https://moddingwiki.shikadi.net/wiki/Paganitzu_Graphics_Format), by
  K1n9_Duk3; the files. The uses are from each program's `BLOAD` statements.
- **How it was checked:** every file reads to its end. The rooms drawn
  with them match the original's screen ([rooms](rooms.md#sources-and-checks)),
  for EGA and CGA, and so do the panel's digits, which read the score off
  it.

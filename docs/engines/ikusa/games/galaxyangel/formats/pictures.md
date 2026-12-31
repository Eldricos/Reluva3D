# Galaxy Angel: pictures and animations

> **Status:** decoded · **Code:** `src/engines/ikusa/galaxyangel/formats/picture.cpp` · **Checked on:** version 1.00, all 5,705 pictures and animations · **Confidence:** confirmed unless marked

## Overview

The backgrounds, portraits and screens' parts, in `gadat030` to `gadat042`
([archives.md](archives.md#what-the-archives-hold)). A file starts with
four letters that say what it is:

| Letters | What |
|---|---|
| `T32 `, `4444`, `1555` | A still picture with clear parts, 32-bit or 16-bit |
| `TBM ` | A still picture with none |
| `TAN ` | A picture of several frames |
| `PRM ` | A plain shape |
| `RAT ` | An animation: other pictures, moved about |

Numbers are little-endian, 32-bit unless marked. Places and sizes are in
pixels of the 640 x 480 screen.

The models' textures, in `gadat020`, are ordinary BMP files, but for six in
DirectX's `DDS `. Taken as letters, their first bytes can look like a kind
of their own (`BM8`, `BM6`): the third is the size's.

## Layout

### Still pictures

Read by `Iks2DGrp.dll` (0x62095b80; `TBM `, 0x62098920).

| Offset | Field |
|---|---|
| 0 | `T32 `, `4444`, `1555` or `TBM ` |
| 4 | flags, not worked out |
| 8 | an id, by which a screen's code finds it *(inferred)* |
| 12, 16 | where it goes: x, y |
| 20, 24 | width, height |
| 28 | number of pieces |
| 32 | `TBM ` only: bits to a pixel, 16 or 24 |
| 36 | `TBM ` only: 0 |
| 32, or 40 in `TBM ` | the offset of each piece |

A piece is a texture's worth, at most 256 x 256:

| Offset | Field |
|---|---|
| 0, 4 | where it goes in the picture: x, y |
| 8, 12 | width, height |
| 16 | the pixels: rows from the top, each padded to a multiple of four bytes |

| Kind | A pixel |
|---|---|
| `T32 ` | bytes blue, green, red, alpha |
| `4444` | 16 bits: alpha, red, green, blue, four each from the top |
| `1555` | 16 bits: alpha 1, red 5, green 5, blue 5 |
| `TBM `, 16 bits | red 5, green 6, blue 5 |
| `TBM `, 24 bits | bytes blue, green, red |

What no piece covers is clear. 1,398 pictures have such parts. 147 of the
`TBM ` files have two bytes too many at the end.

### `TAN `: several frames

`Iks2DGrp.dll`, 0x62097590. Eight in each of `gadat032` and `042`.

| Offset | Field |
|---|---|
| 4 | flags |
| 8, 16 | 1; 0 |
| 12 | number of frames |
| 20 | id |
| 24, 28, 32, 36 | x, y, width, height |
| 40 | the offset of the steps |
| 44 | the offset of each frame, a whole still picture |

The steps are a count, a 0, then for each a frame's number and how long
it's shown, in milliseconds.

### `PRM `: a shape

`Iks2DGrp.dll`, 0x6208f290. Fifteen in each of the two archives, all 72
bytes, all the whole screen in half-clear white.

| Offset | Field |
|---|---|
| 4 | flags |
| 8 | id |
| 12 | colour: alpha, red, green, blue from the top byte |
| 16 | how its points join: 5, Direct3D's strip of triangles |
| 20 | number of points, 4 |
| 24, 28, 32, 36 | x, y, width, height |
| 40 | each point's x and y |

### `RAT `: an animation

`Iks2DGrp.dll`, 0x62091f59. 479 in each of the two archives.

| Offset | Size | Field |
|---|---|---|
| 4 | 2 | frames a second: 60 |
| 6 | 1 | bit 0 is used, what for isn't known; the rest is left over from memory *(inferred)* |
| 7 | 1 | not used |
| 8 | 4 | length, in frames |
| 12 | 2 | the frame it holds at, once in |
| 14 | 2 | the last frame; 0 for the length less one |
| 16 | 4 | id |
| 20 | 4 | number of objects |
| 24 | 56 each | the objects |

| Offset | An object's field |
|---|---|
| 0 | its picture's file, in the same archive: 32 bytes, a zero after it, then whatever was in memory |
| 32 | the object it moves with, or -1 |
| 36 | an earlier object whose picture it shares, or -1 |
| 40 | flags: bit 3, it goes round and round by itself |
| 44 | -1, or a number handed on with the name; not worked out |
| 48, 52 | the point it turns and stretches about: x, y |

Then, for each object: its number, how many keys it has, and the keys, 40
bytes each, in order of frame:

| Offset | A key's field |
|---|---|
| 0 | frame |
| 4 | colour its pixels are multiplied by: alpha, red, green, blue from the top byte |
| 8, 12, 16 | turn about x, y and z, in degrees |
| 20, 24 | stretch across and down, in per cent |
| 28 | a number sent to the window on reaching it (message 0x4849), or -1 |
| 32, 36 | x, y |

## Behaviour

Between two keys everything changes evenly (0x62092c70), but for the
colour's green and blue, which stay the earlier key's *(from the code)*.

`gadat041` and `042` hold what `031` and `032` do, for a screen in 16-bit
colour *(inferred)*.

## In Reluva

The game's own code draws them. Reluva's reader is for the
[data viewer](../TESTING.md#the-data-viewer) and `reluva-tool ikusa`: it
decodes every still picture and frame, and reads the animations but
doesn't play them. It doesn't decode the six `DDS ` textures.

## Sources and checks

- **Where the facts come from:** `Iks2DGrp.dll`, at the addresses given,
  and the files.
- **How it was checked:** every one is read to its last byte, but for the
  `TBM ` files with two bytes more. Every picture an animation names is in
  its archive. The colours were looked at on a sheet of each kind, not
  compared with the game running.

## Open questions

- The flags, and an object's number at 44.
- What the messages an animation sends make the program do.
- The names of 257 of the pictures and animations in each of `gadat032`
  and `042`: nothing in the files has them.

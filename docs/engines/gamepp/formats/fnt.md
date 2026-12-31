# Game++: fonts (`.fnt`)

> **Status:** decoded · **Code:** `src/engines/gamepp/formats/text.cpp` · **Checked on:** US retail 1.0, both fonts · **Confidence:** confirmed unless marked

## Overview

Two fonts, in `Fonts/`: where each character is in the font's pictures,
which are textures named after it, `_0_<name>.bmp` to `_2_<name>.bmp` in
`Subsystems/RE3D/Textures/`.

## Layout

All numbers are little-endian, 4 bytes each.

| Count | Field |
|---|---|
| 1 | 3, the version *(inferred)* |
| 2 | The first character, 32, and how many, 224 |
| 1 | The characters' height in pixels: 37 |
| 1 | 32; not worked out |
| 224 | Each character's picture, −1 for none |
| 224 | Each one's width; 0 for one the font hasn't |
| 224, 224 | Each one's x and y in its picture |

Characters are in Windows-1252 *(inferred)*. How they're set is in
[scene.md](../systems/scene.md#text).

## In Reluva

`readFont` reads one, and the data viewer shows every character of it.
The pictures are BMPs packed with RLE8, which `image::decodeBmp` reads.

## Sources and checks

- **Where the facts come from:** the two files and their pictures.
- **How it was checked:** both are read to the last byte, and their
  characters come out whole and in order in the viewer.
  `gamepp.unit.text` tries made-up ones, whole and damaged.
- **Confidence:** confirmed.

## Open questions

- The fifth number.

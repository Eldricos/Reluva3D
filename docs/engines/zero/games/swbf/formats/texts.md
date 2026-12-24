# Star Wars Battlefront: texts and fonts (`Locl`, `font`)

> **Status:** decoded · **Code:** `src/engines/zero/formats/texts.cpp` · **Checked on:** English 1.0, all 6 languages and 5 fonts · **Confidence:** confirmed unless marked

## Overview

The game's words in each language, and the fonts they're drawn in. Both
are in `core.lvl`.

## Layout

### Texts (`Locl`)

`NAME` is the language. `BODY` holds the texts, one after another:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The text's key, hashed ([ucfb.md](ucfb.md#hashed-names)) *(inferred)* |
| 4 | 2 | The size of all of this, these 6 bytes included; 0 ends the texts |
| 6 | the rest | UTF-16, ending in 0 and padded with 0 |

There are 14,555 in all, 2,428 of them English.

### Fonts (`font`)

| Chunk | Holds |
|---|---|
| `NAME` | Its name |
| `HEAD` | 6 bytes: how many characters (2 bytes), how many pictures, the height of a line, and 2 zeroes |
| `FTEX` | Its pictures, for each a `NAME` and a [texture](textures.md) |
| `FBOD` | Its characters, 24 bytes each |

A character:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Which, in UTF-16 |
| 2 | 1 | Which picture it's in |
| 3 | 1 | How far the next one is |
| 4 | 4 | Its left, right, top and bottom edges on the line, a byte each |
| 8 | 16 | Its left, right, top and bottom in the picture, 0 to 1, as 32-bit floats |

Distances are in pixels. Every font has the same 226 characters.

## In Reluva

`readLocalization` and `readFont` read them. The data viewer's Text and
Fonts pages show them.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** all of them read to their end, and the data
  viewer draws the fonts' characters whole and evenly spaced. The unit
  tests are in `zero.unit.textures`.

## Open questions

- What the keys were before they were hashed.

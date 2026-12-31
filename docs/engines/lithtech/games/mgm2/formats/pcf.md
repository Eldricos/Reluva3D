# Mini Golf Master 2: fonts (`.PCF`)

> **Status:** decoded · **Code:** `src/engines/lithtech/formats/font.cpp` · **Checked on:** the English release, all 18 · **Confidence:** confirmed unless marked

## Overview

Where each letter is in a PCX picture that has them all in one row. The
picture is beside it in the same folder.

## Layout

1,308 bytes, little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 256 | The picture's name, then zeros |
| 256 | 512 | Each letter's width, 16 bits, by its code; 0 if there's none |
| 768 | 512 | Each letter's left edge in the picture, 16 bits |
| 1,280 | 4 | The palette index that isn't drawn; that colour is (255, 0, 255) in every one |
| 1,284 | 12 | Floats: 1, infinity, 1; not known |
| 1,296 | 4 | A space's width |
| 1,300 | 4 | The widest letter's width |
| 1,304 | 4 | The letters' height |

## In Reluva

- `readFont` (`formats/font.cpp`); the picture is read by the shared
  [PCX reader](../../../../../common/video/pcx.md).
- **Data viewer:** the Fonts page shows every letter, and a sentence.
- `reluva-tool lithtech fonts <archive>` reads every one.

## Sources and checks

- **Where the facts come from:** the files, compared with their pictures.
- **How it was checked:** all 18 read, and one's letters drawn whole and in
  order.

## Open questions

- The three floats.

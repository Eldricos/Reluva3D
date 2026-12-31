# LEGO Chess: the texture lists (`.loc`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/scene.cpp` · **Checked on:** the English release, 87 of 89 files (December 2026) · **Confidence:** from the code

## Overview

A folder's textures: a set of pages, each a bitmap, with the smaller
pictures the makers packed on them. The faces' texture numbers
([fmp.md](fmp.md)) are pages of the lists in the model's own folder. Beside
most is a `.txt` that says the same for a person to read, which the
program doesn't use.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | how many pages |
| 4 | 4 | the first page's texture number |
| 8 | 4 | how many pictures are packed on them |
| 12 | 32 | the set's name |
| 44 | 4 | where the pages are |
| 48 | 4 | where the pictures are |

A page, 8 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | its key colour, red highest; none unless the top byte is set (0x454c17) |
| 4 | 4 | the number of its alpha's bitmap, 0 for none |

A packed picture, 6 bytes: its page (16 bits), then a byte each for its
left, its top, its width less one and its height less one.

## Behaviour

A page's bitmap is the set's name and four digits, from 0:
`cut0003.BMP` (0x454aa0). Its alpha is another bitmap of the set, of the
same size, whose blue says how solid each pixel is (0x44a0e6). A face's
flags say whether the key colour or the alpha is used
([fmp.md](fmp.md#a-surface)).

## In Reluva

`TextureList` reads a file; `GameData::findTexture()` finds a number's
page, and `readPage()` its picture with its key colour or alpha. Most of the
bitmaps have two unused bytes before their pixels, which the shared
reader allows for ([bitmaps.md](../../../common/graphics/bitmaps.md)).

## Sources and checks

- **Where the facts come from:** the program, at the addresses above, and
  the makers' `.txt` files beside the lists, which agree with them.
- **How it was checked:** every page's and every alpha's bitmap is there,
  and each texture number in one list only; `legochess.unit.scenes` and
  `legochess.unit.game_data`.
- **Two files aren't read,** those in `western/scene1/BGModels`
  ([msh.md](msh.md#sources-and-checks)).

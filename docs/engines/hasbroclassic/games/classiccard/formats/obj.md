# Parker Brothers Classic Card Games: pictures (`.obj`, `.spr`)

> **Status:** decoded · **Code:** `src/engines/hasbroclassic/formats/pictures.cpp` · **Checked on:** all 21,187 pictures in the English CD's 178 files, unpacked, and some compared with what the program draws (December 2026) · **Confidence:** confirmed unless marked

## Overview

Every picture in the game: the screens' backgrounds, cards, buttons and
characters (`.obj`, 169 files in `Anim/` and `Menu/`), and the fonts'
letters (`.spr`, 9 files in `Fonts/`). Both are the same: a table of
pictures of 256 colours, each packed as runs, with the
[palette](col.md) kept apart.

The characters' animations are named `char<character><expression>.obj`:
`char101.obj` is the first character's first expression. There are ten
characters and twelve expressions, and a `00` for the first nine.

## Layout

### The file

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | How many pictures, *n* |
| 0x04 | 4 | Where the table starts: 0x20 in every file |
| 0x08 | 4 | The table's size: 8 × *n* |
| 0x0c | 4 | Where the pictures start: straight after the table |
| 0x10 | 4 | The pictures' size, up to the file's end |
| 0x14 | 12 | 0 in every file |
| 0x20 | 8 × *n* | The table: each picture's offset from where the pictures start, then its size, 4 bytes each. In every file they follow one another with no gaps |

### A picture

| Offset | Size | Field |
|---|---|---|
| 0x00 | 2 | Where its left edge goes on the 800 by 600 screen |
| 0x02 | 2 | Where its top edge goes |
| 0x04 | 2 | Its width |
| 0x06 | 2 | Its height |
| 0x08 | 4 | 0 in every picture |
| 0x0c | 4 | Its rows' size: the picture's size less this header |
| 0x10 | 8 | 0 in every picture |
| 0x18 | | Its rows, from the top |

Every picture's place and size fit within 800 by 600.

### A row

Each row is runs, up to a 0:

| Byte | Then | What |
|---|---|---|
| 0x00 | | The row's end |
| 0x01–0x7f | 1 byte | That many pixels of the one colour that follows |
| 0x80 | 1 byte | As many see-through pixels as the byte that follows |
| 0x81–0xff | the byte less 0x80 | That many pixels, a colour each |

A row's runs come to the picture's width exactly. The only exceptions are
27 pictures of no width and one row, holding a single pixel (in
`char809.obj` and others), which stand for an empty picture *(inferred)*.

## Behaviour

The program loads a file into one of a set of numbered places, its
*areas*, and a [menu](mnu.md#which-pictures-a-menu-uses) names its
pictures by the area and a number in it. A game's screen, its cards and
its animations are three files in areas 8, 9 and 10 (`0x5615d1`)
*(from the code)*.

Each game's file has its own drawings, but the dialogs' are at the same
numbers in all nine: 705 is the box, and 707, 710 and 713 its buttons.

## In Reluva

`PictureFile` reads a file's table and headers, and unpacks a picture as
it's asked for, with an alpha of 0 where it's see-through. A run past the
picture's width or the file's end is an error.

- The data viewer's Pictures page shows each picture at its own place.
- `reluva-tool hasbroclassic pictures` unpacks every one, or saves one.
- The [fonts](fnt.md) and the viewer's [menus](mnu.md) are drawn with
  them.

## Sources and checks

- **Where the facts come from:** the files, compared with one another. No
  published write-up was found, and the program's own reader hasn't been
  traced.
- **How it was checked:** the game-files test's `data` step unpacks every
  picture ([TESTING.md](../TESTING.md#the-game-files-test)), and
  `hasbroclassic.unit.pictures` reads made-up ones, good and bad. Pictures from `Cribbage.obj`, `hearts.obj`, `freepark.obj`,
  `solitaire.obj` and `Rummy.obj`, drawn at their own places with
  `Classic.col`, matched the running program's screen pixel for pixel
  where nothing was drawn over them.

## Open questions

- The fields that are always 0.

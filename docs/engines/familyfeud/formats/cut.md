# Family Feud: pictures (`.cut`)

> **Status:** decoded · **Code:** `src/engines/familyfeud/formats/pictures.h` · **Checked on:** all 11 files of the release at hand · **Confidence:** confirmed unless marked

## Overview

The game's pictures, for CGA's screen of 320 x 200 in four colours. The files have no header: where a picture is,
its size and its place on the screen are in `menu.exe`, some in tables
([menu-exe.md](menu-exe.md#pictures-of-people)) and some in the code that
draws it.

| File | Bytes | What it holds |
|---|---|---|
| `logo.cut` | 8,064 | The title |
| `board.cut` | 10,240 | The board and the studio (below) |
| `monox.cut` | 768 | The board's three strips again, for the game started with `mono` |
| `champ.cut` | 4,480 | The champions' screen |
| `ban.cut` | 3,360 | Two banners, for the audience's cheer and its groan |
| `f1.cut`, `f2.cut` | 10,560 and 10,336 | The ten people at the desks |
| `dadf.cut`, `momf.cut`, `brof.cut`, `sisf.cut` | 3,200, 3,296, 3,328 and 2,784 | The two who face off, by which member of the family it is |

## Layout

### A picture

Its rows, each of whole bytes: four pixels to a byte, two bits each, the
leftmost pixel the highest two. **The even rows come first, then the odd
ones,** as CGA's memory has them (`0x3e61`). So every picture has an even
number of rows, and starts on an even one: the drawing code halves both,
and one placed on an odd row is drawn a row higher.

The colours are CGA's palette 0 in its bright form:

| Value | Colour | Red, green, blue |
|---|---|---|
| 0 | black | 0, 0, 0 |
| 1 | green | 85, 255, 85 |
| 2 | red | 255, 85, 85 |
| 3 | yellow | 255, 255, 85 |

### The pictures placed by the code

Sizes and places are in pixels.

| File | Offset | Size | Drawn at | What | By |
|---|---|---|---|---|---|
| `logo.cut` | 0 | 224 x 144 | 48, 30 | The title | `0x38a8` |
| `board.cut` | 0 | 320 x 70 | 0, 0 | The board | `0x6112` |
| | 0x15e0 | 128 x 8 | the board's places | A place whose answer is covered | `0x3f12` |
| | 0x16e0 | 128 x 8 | the board's places | A place this question doesn't use | `0x3f12` |
| | 0x17e0 | 128 x 8 | the board's places | A place opened | `0x3fc0` |
| | 0x18e0 | 160 x 40 | 80, 120 | The family's desk | `0x3abf` |
| | 0x1f20 | 72 x 40 | 120, 64 | The face-off's podium | `0x3923` |
| | 0x21f0 | 8 x 24 | 152, 104 | Its post | `0x393f` |
| | 0x2220 | 64 x 32 | the strikes' places | What a strike leaves of the board: a mask, ANDed | `0x4008` |
| | 0x2420 | 64 x 32 | the strikes' places | A strike, then ORed | `0x4008` |
| | 0x2620 | 48 x 40 | 60, 120 | The desk for Fast Money | `0x3c17` |
| `champ.cut` | 0 | 320 x 56 | 0, 0 | The champions | `0x539c` |
| `ban.cut` | 0 | 248 x 30 | 36, 100 | The cheer | `0x3ca8` |
| | 0x744 | 200 x 30 | 60, 100 | The groan | `0x3ca8` |

- **The strikes' places** are on row 24, at 128 for one; 64 and 192 for
  two; 64, 128 and 192 for three.
- **The banners** are given row 101, and so are drawn from row 100.
- **`monox.cut`** is read over `board.cut`'s three strips, from 0x15e0 on,
  when the game is started with `mono` (`0x3633`). *(from the code)*

### `f1.cut` and `f2.cut`: the people

One run of pictures over the two files, read into memory one after the
other: family 1's father, mother, brother, sister and boy, then family 2's.
Each person's frames follow one another, all of a size.
`menu.exe` has how many, their size and their place.

### `dadf.cut` and its like: a face-off

Two halves of the same size: the member in family 1's clothes, then in
family 2's. Each half holds the pieces that make up the figure standing,
and those drawn over it as a family rings in. Which is where is in
`menu.exe`.

In `sisf.cut`, 288 bytes are drawn by nothing: 656 to 752 of each half, 944
to 1,008 of the first and 944 to 976 of the second.

## In Reluva

- **Read** by `readPicture` (`src/engines/familyfeud/formats/pictures.cpp`),
  which refuses a picture that runs past its file or off the screen.
  `GameData` (`src/engines/familyfeud/game_data.h`) opens the files and
  checks their sizes.
- **The viewer's** Pictures page shows each, with its file and place.
- **`reluva-tool familyfeud pictures <folder> [out folder]`** lists them,
  and writes each as a PNG.

## Sources and checks

- **Where the facts come from:** the drawing code in `menu.exe` (`0x3e61`),
  the routines above that call it, and its tables.
- **How it was checked:** every byte of every file is in one of the 144
  pictures, but for `sisf.cut`'s 288. The original's own routines, run by
  themselves, draw 137 different pictures from the files, all the same as
  Reluva's to the pixel
  ([how](../TESTING.md#against-the-originals-own-code)). Three of its
  screens in DOSBox, the title and each family at its desk, are the same
  too, colours included. Pictures made up in `familyfeud.unit.pictures`
  and `familyfeud.unit.game_data`.

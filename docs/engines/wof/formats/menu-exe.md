# Wheel of Fortune: the program (`MENU.EXE`)

> **Status:** decoded · **Checked on:** the 1987 release's one file · **Confidence:** confirmed unless marked

## Overview

The whole game is one program for DOS, packed with Microsoft's EXEPACK.
It also holds what the data files don't: the game's text, the wheel's
values, the hostess's picture sizes, and the tunes.

## Layout

All numbers are little-endian.

### The file

- **An MZ header,** then the packed image. The real start is the
  unpacker's, in the segment the header's entry names (`0x0eba`).
- **The unpacker's table** is at that segment's start:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The program's own entry offset (`0x9798`) |
| 2 | 2 | Its entry segment (0) |
| 4 | 2 | Room for a segment, filled as it runs |
| 6 | 2 | The unpacker's own size in bytes, with its table and relocations |
| 8 | 2 | The program's stack offset |
| 10 | 2 | Its stack segment |
| 12 | 2 | The unpacked size, in paragraphs of 16 bytes |

- **The packed image** is read from its end down, past any `0xff` bytes.
  Each block ends with a command byte, and before that a 16-bit count
  with its high byte last:

| Command | Meaning |
|---|---|
| `0xb0` | Repeat the byte before the count, that many times |
| `0xb2` | Copy the bytes before the count |
| either, plus 1 | The same, and it's the last block |

- **The relocations** follow the unpacker's one message: 16 lists, one for
  each 64 KB of the image, each a 16-bit count and that many offsets.
  This file has 17 in all.

### The unpacked program

137,120 bytes. The first segment holds all the code; an address in these
pages is an offset in it. The data segment starts at `0x1ef30`, loaded by
the start-up code (`0x97ae`).

| Addresses | What |
|---|---|
| `0x0010` to `0x4b2d` | The game: 86 functions |
| `0x4b44` to `0x4dbd` | The timer, the keyboard and the speaker |
| `0x4dd0` to `0x9784` | A graphics library, with floating-point routines |
| from `0x9784` | Microsoft's C runtime |

### Tables in its data

| Offset | What |
|---|---|
| `0x0158` | The ten categories' names: a pointer each |
| `0x016c` | Four bytes, one for each row of a puzzle ([answers.md](answers.md)) |
| `0x0170` | The computer players' 14 names: a pointer each |
| `0x018c` | The title screen's board: a pointer for each of its four rows |
| `0x0456` | The hostess's 20 pictures: width in bytes, height and offset, 16 bits each ([pictures.md](pictures.md)) |
| `0x04ce` | The wheel: 24 values of 16 bits for each of three rounds ([playing.md](../systems/playing.md#the-wheel)) |
| `0x0586` | The five vowels, in the order the computer tries them |
| `0x058c` | The 21 consonants, the same |
| `0x0d7e` to `0x117e` | The tunes and effects ([sound.md](../systems/sound.md)) |

The tables' texts are ended by a 0. The categories and the title's rows are
as wide as the board, 13 letters, with spaces to place them.

## In Reluva

- `src/engines/wof/formats/program.cpp` unpacks the player's own copy, with
  [mz.md](../../../common/mz.md)'s code, and reads the tables above. Any
  other text is read by its offset.
- **The offsets hold for this one program.** Every table is checked for
  being one: the names are capitals, the two orders of letters make the
  alphabet, the tunes end. Any other program is refused, and said not to be
  the 1987 release's.
- `reluva-tool wof program` prints the wheels, the tunes' lengths and every
  text with its offset.

## Sources and checks

- **Where the facts come from:** the unpacker's code and table in the file,
  and the program's code.
- **How it was checked:** unpacking ends exactly at the image's start, and
  the relocations at the unpacker's end. The unpacked program was then
  run, through a whole game.

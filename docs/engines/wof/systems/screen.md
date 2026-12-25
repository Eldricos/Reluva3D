# Wheel of Fortune: the screen

> **Status:** not started · **Checked against:** pictures of the running original, and the code · **Confidence:** from the code unless marked

## Overview

One screen of 320x200 in four colours. The puzzle board and the hostess are
in its top half; the wheel, the scores and what's asked are below.

## How it works

Places are in pixels from the top left. Times are in ticks, 64 to a second.

### Colours

The CGA's mode 4, with its palette 0 in the bright colours (`0x13c9`)
*(confirmed)*:

| Number | Colour |
|---|---|
| 0 | Black |
| 1 | Light green |
| 2 | Light red |
| 3 | Yellow |

The mode's pixels aren't square: on a monitor of the time the 320x200 filled
a 4:3 screen, so each is a fifth taller than it's wide *(published, for
text at the same 320x200)*.

### Letters

- They're drawn dot by dot from the PC's own 8x8 letters, at `F000:FA6E` in
  its BIOS (`0x843c`). They aren't in the game's files *(confirmed: none
  show without them)*.
- The place given for a letter is its left column and its last row
  *(inferred)*.

### The board

`0x1003`:

- 4 rows of 13 squares, 16 pixels apart across and 15 down, the first at
  (56, 28), each 12x12 inside.
- An empty square has 15 dots at random places, the same in every one. One with a
  letter still hidden is light red; once shown it's yellow with a black
  letter.
- Two overlapping yellow ovals frame it, drawn by the graphics library.
- The letters not yet called are in a line under it, from A at (1, 110), 8
  apart, with the category at (220, 110). A letter called is blacked out.

### The hostess

Her [pictures](../formats/pictures.md) are placed in steps of 4 pixels
(`0x283d`). She stands at the board's left, 8 pixels in, or at its right.

- **Showing a letter** (`0x1500`): she starts from the side she's on and goes
  along the columns, each from the top row down. At each place the letter
  is: the square turns yellow with a ding, and 16 ticks later she walks
  there, 8 ticks for each 4 pixels. She turns it, the letter shows, and 64
  ticks after she got there she goes on.
- Then she walks off on the side she was going to, so she changes sides with
  each letter that's there.
- **As the wheel spins** she claps, changing every 16 ticks.

### The rest

| What | Where |
|---|---|
| The wheel | 72x72 at (0, 124) |
| The wedge at the pointer | 20x75 at (72, 122) |
| The scores: name, round and total | Rows 10 apart, the first at 147 |
| Free spins | A figure at the right of the score |
| Seconds left | Above the scores, at (115, 120) |
| Messages, two lines at most | A box of 210x19 at (96, 177) |

## In Reluva

Not done yet. What it needs from the rest of Reluva is there:
[the colours](../../../common/graphics/cga.md),
[the letters](../../../common/graphics/pc-font.md), which are Reluva's own
and so differ from the PC's, and
[the 4:3 shape](../../../common/graphics/screen-shape.md).

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
  The shape of the pixels is from Wikipedia's
  [Color Graphics Adapter](https://en.wikipedia.org/wiki/Color_Graphics_Adapter),
  read December 2026, which gives 1:1.2 for the 40-column text mode's
  320x200.
- **How it was checked:** pictures of a whole game in the original, run by
  `tools/wof-re/pc.py`, show the board, the hostess and the rest as said.
  Its letters there were from another font.

## Open questions

- How the graphics library rounds the ovals and their filling. It's to be
  worked out when they're drawn, and compared with the original's memory.

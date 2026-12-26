# Avoid the Noid: pictures (`.XYZ`, `.XXZ`)

> **Status:** decoded · **Code:** `src/engines/noid/formats/picture.cpp` · **Checked on:** version 1.1, all 674 pictures and masks in 28 files · **Confidence:** layout confirmed; behaviour from the code unless marked

## Overview

Everything seen is a picture in one of these files: the title and other
whole screens, the floors, what stands on them (`BACKGR.XYZ`), figures and
signs (`FONT.XYZ`), the message boxes, the phone's scene (`PHONE.XYZ`), and
the sprites (`MAN.XXZ` the player's, `NOID.XXZ` the Noids'). All but
`PHONE.XYZ` are [packed](packed.md); this is what's inside.

## Layout

Pictures one after another, to the end of the file, each as Borland's
`getimage` stores one for the EGA. Numbers are little-endian.

| Size | Field |
|---|---|
| 2 | Width less 1. All are multiples of 8 |
| 2 | Height less 1 |
| height x 4 x width / 8 | The rows. Each is four planes of a bit a pixel, highest bit on the left: the bit worth 8 in the colour, then 4, 2 and 1 |
| 2 | Not used |

### Masks

In a `.XXZ` file each picture is followed by its mask (`03be:05c9`): one
plane, as many rows as the picture, 1 where the sprite is clear. Its header
is a picture's too, so its height is a quarter of the real one, rounded up,
to make room for the rows; what's left over isn't used. No sprite has a
colour where it's clear.

`BACKGR.XYZ` has masks that are whole pictures, after the picture they're
for: a key's, a sign's and a van's.

### `BACKGR.XYZ`

| Pictures | What |
|---|---|
| 0 to 3 | A door: open on the right, on the left; shut on the right, on the left |
| 4, 5 | A key, and its mask |
| 6, 7 | An open trap door's hole, and its front edge |
| 8 | Not found in use *(inferred)* |
| 9 to 14 | The street's sign and van, each with its mask, then its doorway; the roof's |
| 15, 16 | A phone at rest, and ringing |
| 17 to 21 | The status bar, in five pieces |
| 22, 25 | In the status bar: a pizza, and a Noid Avoider |
| 23, 24 | Floor 29's locked door, in turn |

### `FONT.XYZ`

| Pictures | What |
|---|---|
| 0 to 9 | The digits of the status bar |
| 10 to 19 | The digits of the boxes |
| 20 | A blank, that blinks where [the access code](../systems/screens.md#typing-the-access-code) is typed |

## Behaviour

- **Colours** are the EGA's 16 as it starts with them: nothing changes the
  palette *(confirmed)*. With a CGA there are [four](#with-a-cga).
- **Whole pictures** replace what's there (`0d24:000a`).
- **Pictures with a mask** take two steps: the screen keeps the bits of
  colour the mask has too (`0de1:0008`), then the picture's are added
  (`0d95:0006`).
- **Sprites** replace what's there but where they're clear (`0d6e:0018`).
- **Sideways** everything moves in steps of 4 pixels: a position is rounded
  down to one *(confirmed)*. A sprite partly off the screen at the side,
  by more than 3 pixels on the right, moves in steps of 8 (`0d6e:0064`)
  *(confirmed)*.
- **A part of a screen,** for a fade or to put back what was there, is
  copied by whole bytes, 8 pixels each: one more than its width asks for,
  and another if it starts in the second half of one (`0dc1:0000`)
  *(confirmed)*.

### With a CGA

The files have no pictures for it. The program makes each its own as it
loads it (`03be:0bd5`), two bits a pixel, four pixels to a byte:

| EGA's colours (`0c5c:000a`) | CGA's |
|---|---|
| 0, 2, 6, 8 | 0, black |
| 3, 9, 10, 11 | 1, light cyan |
| 4, 5, 12, 13 | 2, light red |
| 1, 7, 14, 15 | 3, white |

- **Red, not magenta.** The game asks for the BIOS's mode 5
  (`03be:0009`), whose third colour is red on a CGA with a colour monitor.
  An EGA or VGA shows the same mode in magenta. Both were seen in DOSBox
  *(confirmed)*.
- **A mask** is clear where the EGA's is.
- **Sideways** a sprite moves in steps of 4 pixels wherever it is
  (`0c83:0028`, `0ca6:000e`) *(confirmed)*.
- **A part of a screen** is copied by bytes of 4 pixels: one more than its
  width asks for only if that's a multiple of 4, and a row more than its
  height, unless that's 0 (`0d63:001e`) *(confirmed)*.

### With a Hercules

It draws on a screen in memory with the pictures made for the CGA, and
copies the whole of it to the card's 720x348 dots (`0d55:0000`)
*(confirmed)*:

- Each pixel is two dots side by side: its colour's two bits, the higher on
  the left. So cyan and red are both grey, lit on the right and on the left.
- Each even row, from 0, is there once, and each odd row twice. That makes
  640x300 dots, from dot 40 of line 24 on, with black around them.

## In Reluva

- `noid::Console::refresh` lays out the Hercules's dots.
- `noid::toCga` makes the CGA's pictures of the EGA's. The screen drawn on
  knows its card (`noid::Card`), and with it what a byte is.
- `noid::readPictures` and `noid::readSprites`; `copyPicture`,
  `maskPicture`, `addPicture`, `invertPicture` and `drawSprite` draw them,
  and `copyArea` copies a part of a screen.
- The data viewer's Pictures page shows every one; `reluva-tool noid
  pictures` saves them all.

## Sources and checks

- **Where the facts come from:** the files; the program's loader
  (`03be:009f`) and drawing routines.
- **How it was checked:** every file is read to its last byte, and every
  picture was looked at. Floors 13 to 21 and 28 to 30, drawn by Reluva with
  their doors, keys and furniture, are the same to the pixel as DOSBox's
  screen, above the status bar. The other screens differ only where the
  player, Noids and rockets stand.
  As a CGA's, a whole game's pictures are DOSBox's to the pixel
  ([building](../systems/building.md#sources-and-checks)). A Hercules's dots
  are laid out in every film of it as they are here.
- `noid.unit.pictures` tests the readers and the drawing on pictures made
  in code, and the `contents` step of `noid.gamedata` reads the game's.

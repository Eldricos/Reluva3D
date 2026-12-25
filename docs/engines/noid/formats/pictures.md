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
  palette *(confirmed)*.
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

## In Reluva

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
- `noid.unit.pictures` tests the readers and the drawing on pictures made
  in code, and the `contents` step of `noid.gamedata` reads the game's.

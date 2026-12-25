# Clue: Master Detective: pictures and the font (`.EGA`, `.CGA`, `CHARSET`)

> **Status:** partial · **Code:** none yet · **Checked on:** the English release, all 13 files · **Confidence:** confirmed unless marked

## Overview

Four screens, the cards and the figures, each as one file for EGA and one
for CGA, and one font for both. The drawings for CGA are its own: its title
is another picture. Only how the figures are coloured isn't known yet.

## Layout

Every EGA picture is 16 colours, in four planes of one bit a pixel: blue,
green, red, bright. In a byte the leftmost pixel is the highest bit. CGA's
are two bits a pixel, four pixels a byte, uncompressed, their lines in
order (not in CGA's two halves).

### The screens

`TITLE`, `ALIVE`, `DEAD` and `BOARD`, 320x200.

- **`.CGA`:** 16,000 bytes, 80 to a line.
- **`.EGA`:** run-length coded, 32,000 bytes once expanded: 160 to a line,
  its four planes of 40 bytes one after another.

| Byte | What it does |
|---|---|
| 0x01 to 0x7f | The next byte, that many times |
| 0x81 to 0xff | That many less 0x80 bytes follow, copied as they are |

Each expanded line is then XORed with the one before it. The game reads up
to 32,000 bytes of the file, and expands them at 0bf8:0a36, called from
0152:20ac.

### The cards

`CARDS`: 31 cards of 40x56, one after another. Card 0 is the back, then
come the 12 rooms, the 10 suspects and the 8 weapons. The suspects are 13 to
22: Mustard, Plum, Green, Brunette, Peach, Peacock, Rose, Scarlet, White,
Gray.

- **`.EGA`:** 1,120 bytes a card, each plane whole (280 bytes) before the
  next.
- **`.CGA`:** 560 bytes a card.

The game reads the whole file at once (0152:1f24).

### The figures

`SPRITES`: 182 figures of 32x32, 256 bytes each: the suspects walking, some
with a weapon, and last the body. The game reads the whole file at once
(0152:16ab).

- **`.EGA`:** two planes, 128 bytes each, so four values a pixel. The game
  colours them for the suspect: Prof. Plum's is blue, Mr. Green's green
  *(seen, not traced)*.
- **`.CGA`:** two bits a pixel.

### The font

`CHARSET`: 127 characters of 8x8, by ASCII code from 0, a byte a line. The
game asks for 1,024 bytes (0ca8:149b); the file has 1,016, so the last
character, 0x7f, has none.

## In Reluva

Not read yet: phase 2 of [PLAN.md](../PLAN.md).

## Sources and checks

- **Where the facts come from:** the files, and the code at the addresses
  given.
- **How it was checked:** against `EGACLUE.EXE` in DOSBox, pixel by pixel.
  `TITLE`, `ALIVE` and `DEAD` are the same on all 64,000. `BOARD` differs only
  where the menus, the suspects and the marks are drawn over it. The ten
  suspects' cards on the set-up screen are the same but for the pointer.
  Each `.EGA` screen expands to exactly 32,000 bytes. The other cards, the
  figures, the font and the CGA files were drawn by a script and looked at.

## Open questions

- The figures' colours: which value gives which colour, for each suspect.
  They're drawn at 0bf8:0789.
- Which figure is which: the order of the suspects, the steps and the
  weapons.

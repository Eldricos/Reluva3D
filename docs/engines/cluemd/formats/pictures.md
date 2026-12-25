# Clue: Master Detective: pictures and the font (`.EGA`, `.CGA`, `CHARSET`)

> **Status:** decoded · **Code:** `src/engines/cluemd/formats/pictures.h` · **Checked on:** the English release, all 13 files · **Confidence:** confirmed unless marked

## Overview

Four screens, the cards and the figures, each as one file for EGA and one
for CGA, and one font for both. The drawings for CGA are its own: its title
is another picture.

## Layout

Every EGA picture is 16 colours, in four planes of one bit a pixel: blue,
green, red, bright. In a byte the leftmost pixel is the highest bit. CGA's
are two bits a pixel, four pixels a byte, uncompressed, their lines in
order (not in CGA's two halves).

EGA's colours are its usual sixteen. CGA's four are black, green, red and
brown: mode 4's first palette, not bright (`CGACLUE.EXE`, 0baf:01fa).

### The screens

`TITLE`, `ALIVE`, `DEAD` and `BOARD`, 320x200.

- **`.CGA`:** 16,000 bytes, 80 to a line.
- **`.EGA`:** run-length coded, 32,000 bytes once expanded: 160 to a line,
  its four planes of 40 bytes one after another.

| Byte | What it does |
|---|---|
| 0x01 to 0x7f | The next byte, that many times |
| 0x81 to 0xff | That many less 0x80 bytes follow, copied as they are |

A count of 0 does nothing: 0x80 is one byte, 0x00 has the byte to repeat
after it all the same *(from the code)*. No run goes past its line's end.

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

`SPRITES`: 182 figures of 32x32, 256 bytes each. The game reads the whole
file at once (0152:16ab). Each suspect has 18, in the order of their cards:

| Figures | What |
|---|---|
| 0 to 2 | Walking left |
| 3 to 5 | Walking right |
| 6, 7 | Walking up |
| 8, 9 | Walking down |
| 10 to 17 | Holding each weapon, in the order of their cards |

Then come the victim standing, 180, and lying, 181.

- **`.EGA`:** two planes, 128 bytes each, so four values a pixel. 0 is
  see-through. The other three are colours of the suspect's own, from a table
  at ds:03f8 (used at 0152:18d8):

  | Suspect | 1 | 2 | 3 |
  |---|---|---|---|
  | Mustard | 6 | 7 | 14 |
  | Plum | 1 | 7 | 9 |
  | Green | 2 | 7 | 10 |
  | Brunette | 8 | 7 | 6 |
  | Peach | 4 | 7 | 12 |
  | Peacock | 3 | 7 | 11 |
  | Rose | 5 | 7 | 13 |
  | Scarlet | 8 | 7 | 4 |
  | White | 15 | 7 | 0 |
  | Gray | 8 | 15 | 7 |
  | The victim | 8 | 7 | 6 |

- **`.CGA`:** two bits a pixel, drawn as they are, but 0 is see-through
  (`CGACLUE.EXE`, 0156:183a and 0156:18eb).

### The font

`CHARSET`: 127 characters of 8x8, by ASCII code from 0, a byte a line. The
game asks for 1,024 bytes (0ca8:149b); the file has 1,016, so the last
character, 0x7f, has none.

## In Reluva

- **Read** by `readScreen`, `readCards`, `readFigures` and `readFont`, all
  into pictures of a byte a pixel, with `palette` for each display.
- **Viewer:** *Screens*, *Cards* and *Figures*, each for EGA and CGA, and
  *Font*.
- **Commands:** `reluva-tool cluemd pictures` reads them all, and writes each
  file as a PNG.

## Sources and checks

- **Where the facts come from:** the files, and the code at the addresses
  given.
- **How it was checked:** against `EGACLUE.EXE` in DOSBox, pixel by pixel.
  `TITLE`, `ALIVE` and `DEAD` are the same on all 64,000. `BOARD` differs only
  where the menus, the suspects and the marks are drawn over it. The ten
  suspects' cards on the set-up screen are the same but for the pointer.
  Each `.EGA` screen expands to exactly 32,000 bytes. Of the figures, 14 of
  Plum's and Green's, walking each way, were found on the game's screen with
  every pixel the same.
- **CGA:** `CGACLUE.EXE`'s `TITLE`, `ALIVE` and `DEAD`, in DOSBox, are the
  same on all 64,000 pixels too, and so are its `BOARD`, 19 of its cards (the
  back, the suspects and the weapons) and four of its figures, in the screens
  compared for [interface.md](../systems/interface.md#cga).
- **Looked at only:** the other figures and cards.
- **Tests:** `cluemd.unit.pictures`, on pictures made in the test, and
  `cluemd.gamedata.data`, on the game's own
  ([TESTING.md](../TESTING.md)).

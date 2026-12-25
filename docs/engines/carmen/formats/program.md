# Carmen Sandiego: the program (`CARMEN.EXE`)

> **Status:** partial · **Code:** `src/engines/carmen/formats/program.cpp`, `src/engines/carmen/formats/font.cpp`, `src/common/mz.cpp` · **Checked on:** version 1.1 (119,257 bytes, MD5 `7a9c0d1ad2785a5ae860d84e33b53cff`) · **Confidence:** confirmed unless marked

## Overview

Besides its code, the program holds part of the game's data: about 175
texts, its tables and its font. Reluva reads them from the player's own
copy, at places that are right for this version only.

## Layout

### The packed file

A [DOS program packed with EXEPACK](../../../common/mz.md). Unpacked, it's
118,288 bytes, with 1,798 relocations; it starts at 138d:03ec, with its
stack at 1e57:1000.

### The unpacked program

Real mode code, from Microsoft's C, with no overlays. Addresses in these
pages are segment:offset in the unpacked program, with its start at segment
0. Its data segment (DS) is 17d6. The modules, by segment, and what each
does *(from the code)*, are in
[REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-programs-modules).

### The texts

About 175 strings, 8.5 KB, in the data segment: what the staff say, the
letters, messages during a case, labels and errors. Each ends in 0 and is
written out in full, its lines ended by `\r`. Some have C's `%s` and `%d`
in them, for a name or a number.

`reluva-tool carmen texts` lists all there may be, 312, with where they
are: the names of files, C's own messages and some chance ones too.

| Place | What |
|---|---|
| DS:1ee4 | The game's title and version, shown by Ctrl-V (0349:0108) |
| DS:01a5 | The copyright on the title screen, after its © |
| DS:00f0 | The line over the building |
| DS:2014 | The question whether to leave the building |
| DS:4985, DS:4989 | A question's two answers |
| DS:42c4 | "Press any key to continue" |
| DS:1ea0, DS:1ebb | What Tab says of the mouse and of the keyboard |
| DS:1ece, DS:1ed8 | What Ctrl-S says of the sound |
| DS:1f18 to DS:1fff | The [roster's window](../systems/building.md#the-rosters-window) |
| DS:208c | What the Hall of Fame says when it's empty |
| DS:2532 to DS:273d | The desks and their duty rosters |
| DS:276c | San Francisco, on the Chronoskimmer |
| DS:2a34 to DS:2a7b | What the [Chronoskimmer](../systems/chronoskimmer.md) says as it checks itself |
| DS:2b75 | The USA with its article, for the alert |
| DS:2c8b to DS:2ee3 | The alert, and the trips |
| DS:2811 to DS:2865, DS:3152, DS:31a2 | Giving a case up, saving it, and going home |
| DS:0356 to DS:03ce, DS:0d9b | Searching; "Continue" is at DS:2a06 |
| DS:300a to DS:30ef | The evidence computer and its warrants |
| DS:0daa to DS:0f22 | The Capture Robot |
| DS:03db to DS:08f2 | What the Chief says at the end of a case |
| DS:3218 to DS:36ff | Personnel: what Diane says, the form, and the names it doesn't take |

Some go together, one for each floor or button, and are found by a table of
their offsets:

| Table | Texts | What |
|---|---|---|
| DS:1fcc | 4 | The buttons of the roster's window |
| DS:2060 | 4 | What floors 2 to 5 are called |
| DS:2548 | 4 | What each floor's agent says if nobody belongs there |
| DS:2550 | 4 | How each greets |
| DS:273e | 4 | What each says with the Chronoskimmer. The agent's name and rank go in as in a file's text ([text.md](text.md#in-a-string)) |
| DS:3514 | 4 | Their names |

A menu is a byte, how many buttons it has words for, and then those, the
bottom button's first *(confirmed)*:

| Place | Menu |
|---|---|
| DS:277a | Search |
| DS:279a | Data |
| DS:27b2 | Abort |
| DS:2ef9, DS:2f3d, DS:2f83, DS:2fbe | The dossiers' four pages |

### The font

In the data segment, at DS:3aea. DS:4d02 leads to it.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the first character: 0x1f |
| 1 | 1 | the last: 0x87 |
| 2 | 2 | 7: the rows above the line letters stand on |
| 4 | 2 | 2: the rows below it |
| 6 | 2 | 1: the rows between two lines |
| 8 | 2 | 1: the space after each character |
| 10 | 2 each | where each of the 105 characters is, from the font's start |

A character:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | height, in rows from the top of its line; 0 for a space |
| 2 | 2 | width |
| 4 | 2 | the bytes in a row; 0 for a space |
| 6 | | the rows, one bit a pixel, highest bit first, each a whole number of bytes |

Character 0x1f is ø, as in the copyright's Brøderbund (DS:01a5).
Characters 0x7f to 0x87 are drawings, such as an arrow, and not letters
*(inferred)*.

### The palette

At DS:435e, a [palette](pictures.md#a-palette) of the 16 standard EGA
colours, loaded as the game starts (0857:252e) *(from the code)*. It's what
is on the screen before any set of pictures, and the one `BUBBLE.DAT`'s
pictures are drawn in.

### The mouse pointer

In a segment of its own, 1771, from its start:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 each | the point in it that points: -1 rows down, then -1 columns across, so just outside its corner |
| 4 | 2 each | 16 rows, 16 pixels each, the highest bit the leftmost: 0 where the arrow is, with its edge |
| 36 | 2 each | 16 rows more: 1 inside the edge |

It's drawn in black, then colour 14 inside.

### The title's colours

At DS:154, 26 colours of three bytes, red, green and blue from 0 to 63,
which run through the title's letters
([systems/title.md](../systems/title.md#the-name)).

### The beep

In a segment of its own, 1793, at offset 8: a [sound for the
speaker](sounds.md#for-the-pc-speaker) of three notes, like those in the
files, for [what can't be done](../systems/sound.md#the-programs-own-beep).

### The ranks

At DS:3b8, seven bytes: how many cases an agent has solved when they go up
from each rank: 1, 6, 15, 25, 35, 50 and 80 (0166:0975).
The ranks' names are text 8003 ([text.md](text.md#where-the-texts-are)).

### The encyclopedia's pages

At DS:1048, 24 numbers of two bytes: the pages that [the
test](../systems/career.md#the-test) for a new rank asks about (0166:189d),
in the order of their words in text 9020.

### The hours

At DS:2e84, seven bytes, the middle of the hours a case can have at each
rank, and at DS:2e8c seven more, how many more or fewer it can be: 34 and 6,
34 and 8, 39 and 7, 44 and 6, 48 and 5, 52 and 4, 55 and 3 (0560:1568).

### Animations

Scripts that move up to five sprites, whose pictures are a set's
(0857:1524):

| Place | What | Its set |
|---|---|---|
| DS:14bc | The title's letters | 40 |
| DS:1967 | The Lab | 200 |
| DS:1762, DS:1845, DS:1924 | The Lounge: a drink, one spilt, and none | 220 |
| DS:12b2 | The scanner's ray | 780 |
| DS:12dd, DS:1358, DS:1383, DS:13ae, DS:1b80, DS:1abd, DS:1bef | The seven henchmen | 400, and each 20 on |
| DS:1429, DS:14d7, DS:1592, DS:15c1, DS:15f8, DS:167b | The six accomplices | 560, and each 20 on |
| DS:1a02 | The Capture Robot, put together | 900 |
| DS:1c1a, DS:1c3d, DS:1c78, DS:1cab, DS:1d35, DS:1d8b | The thief found: turning, looking about, twice, and running left, right, and to a stop | 960, or 980 for a woman |
| DS:1cea, DS:1d6c | The Capture Robot, flying in, and after them | 920 |
| DS:1df2, DS:1e49 | The robot coming down over them, and going up | 900 |

| Offset | Size | Field |
|---|---|---|
| 0 | 2 each | the area of the screen it's in: top, left, bottom, right |
| 8 | 1 | how the sprites are drawn: 2, without the pixels of colour 0 |
| 9 | 1 | 0: over what the screen has; else the area is first filled with this colour less 1 |
| 10 | 4 each | the steps: what to do, and three bytes for it. A 0 ends them |

| Step | Then | What it does |
|---|---|---|
| 1 | sprite, first, last | Has the sprite go through these of the set's pictures, round and round; 255 for no picture |
| 2 | sprite, `i16` | Puts its left side this far from the area's |
| 3 | sprite, `i16` | Puts its foot this far above the area's |
| 4 | sprite, `i8`, `i8` | Moves it so far right and up at each frame |
| 5 | count, ticks | Shows so many frames, each for so many ticks |
| 6 | count | How many times step 7 is to go back |
| 7 | `i8` | Goes so many steps on or back, while there are times left |
| 8 | `i16` | Waits so many ticks |
| 9 | | Calls one of the program's functions *(from the code)*. None of the scripts above has it |
| 10 | | Shows the whole area as it was before the animation, at once, which takes its pictures off again *(confirmed)* |
| 11 | sprite, colour | 0: draws it with every pixel; -1: without those of colour 0; else as a shape, in this colour less 1 |
| 12 | which, whether to wait | Plays a [sound](../systems/sound.md#what-plays-when), and waits till it's over. 254 only waits, and 255 stops them |
| 13 | sprite, mode | Sets how its pixels are combined with those there *(from the code)*. The Lounge and the Capture Robot have it, and look the same without it *(confirmed)* |

### The suspects

At DS:1154, 16 records of 8 bytes *(from the code)*:

| Offset | Size | Field |
|---|---|---|
| 0 | 5 | the suspect's traits: which string of each of [texts](text.md#where-the-texts-are) 9000 to 9004, from 1 |
| 5 | 1 | which palette of `CAR4.DAT`'s 800 the portrait is in: 5 in all |
| 6 | 2 | where the name is, in the data segment |

The portraits are 850 to 865 of `DOSSIERS.DAT`, in the same order; the
first suspect's is 866 instead for an agent of rank 6 (02fb:00ca).
Each stands in its colours *(confirmed)*.

## Behaviour

*(from the code)*, but for what's said to have been seen.

- **A character takes** its width and the space after it (0857:4cf1). One
  the font doesn't have takes no room and isn't drawn.
- **Lines** are 10 rows apart: those above, below and between
  (0857:562d). A line ends at `\r`, or where it's full: at its last space
  or after its last `-` (0857:55c5).
- **For the display** the font is written out again as the game starts;
  for VGA, a byte for each pixel (0857:a778).
- **Where lines are broken** and set in their area is in
  [systems/screen.md](../systems/screen.md#text-in-its-area), and the keys
  that work anywhere are there too.

## In Reluva

`carmen::Program` unpacks the program and takes the font, the palette, the
pointer, the title's colours and animation, and the texts from it by their
places, which `releases()` in `src/engines/carmen/detection.cpp` holds for
each release. The texts and tables above have theirs there: each of the
others is added with the part of the game that shows it. `animate` plays the
animations, but for steps 9 and 13.

## Sources and checks

- **Where the facts come from:** the file, its unpacking code read and
  followed, its unpacked data, and the code at the addresses above.
- **How it was checked:** all 105 characters fill the font's bytes
  exactly, and lines written with `reluva-tool carmen font` read as they
  should. The game-files test reads both again
  ([TESTING.md](../TESTING.md#the-game-files-test)).

## Open questions

- Whether the game has other fonts: some screens' lettering may be
  pictures.
- The program's tables, each as its part of the game is worked out.

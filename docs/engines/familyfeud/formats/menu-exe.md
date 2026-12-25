# Family Feud: the program's data (`menu.exe`)

> **Status:** decoded · **Code:** `src/engines/familyfeud/formats/program.h` · **Checked on:** the one release at hand · **Confidence:** from the code unless marked

## Overview

`menu.exe` is the whole game: 69,372 bytes of 16-bit DOS code, built with
Lattice C 3.00 and not packed. It also holds what the game has no files
for: where its pictures are, its tunes, and some of its words. Reluva reads
these from the player's copy as it starts, as they can't be in the
repository.

Only what the engine reads is described here.

## Layout

Offsets are from the start of the program's data segment, which is 0xdb70
from the start of its code, and so 0xdd70 from the start of the file.
Numbers are 16-bit words. Places and sizes across are in bytes of four
pixels, and down in rows.

### Pictures of people

| Offset | Size | What |
|---|---|---|
| 0x14fa | 10 of 10 bytes | The people ([cut.md](cut.md#f1cut-and-f2cut-the-people)): how many frames, y, x, rows, bytes to a row |
| 0x155e | 10 words | Where each one's first frame is in the two files |
| 0x1572 | 10 words | Each one's first frame, counted over all ten. Nothing reads it |
| 0x1586 | 2 of 8 words | By family, the frames in which the others turn to the one who answers: four for those on one side, four for the other |
| 0x15a6 | 2 of 7 words | By family, the frames of being glad |
| 0x15c2 | 2 of 7 words | By family, the frames of being sorry |

A frame in these is counted from 0 over all ten people's, in the order of
the files (`0x3da2`).

### Pictures of a face-off

For the father, mother, brother and sister, in this order; the boy never
faces off. Used at `0x3914`.

| Offset | Size | What |
|---|---|---|
| 0x15de | 4 words | Each one's file's size |
| 0x15e6 | 4 words | How many moves each has: 6, 4, 6, 6 |
| 0x15ee | 4 words | The number of each one's first move |
| 0x15f6 | 13 of 12 bytes | The pieces of each, standing: three each, and the sister four |
| 0x1692 | 2 of 22 of 14 bytes | The moves: those drawn as family 1 rings in, then as family 2 does |

A piece is y, x for family 1, rows, bytes to a row, its offset in either
half of the file, and x for family 2.

A move is y, x, rows, bytes to a row, its offset in a half, which half (0
or 1), and a word that's compared and then changes nothing. The two who
face off move together, so a family's moves are of both halves.

### Tunes

A tune is notes of two words: what the PC's timer is divided by (1,193,182
Hz over it is the pitch; 0 is a rest), and a length. A length of 0 ends
the tune, and −1 starts it again. *(confirmed)*

How long a note lasts, in ticks of the game's 64 Hz clock, follows from its
length and the tempo, which the code that plays the tune gives:

```text
ticks = ((length + 1) * 64 + tempo / 2) / tempo
```

in whole numbers, the result kept to 8 bits. The 1 is there because the
game tells −1 from the others by adding 1 to it, and goes on with the sum
(`0x7a4b`). *(confirmed)*

| Tune | Offset | Tempo | Played by |
|---|---|---|---|
| Title | 0x114 | 0x2b | `0x3dd` |
| Theme, which loops | 0x84 | 0x28 | `0x16c8` |
| Top Answer | 0x878 | 0x81 | `0x19b6` |
| Answer | 0x9f0 | 0x23 | `0x19c5` |
| Last Answer, the Top One | 0x93c | 0x81 | `0x1982` |
| Last Answer | 0x900 | 0x23 | `0x19a1` |
| Reveal | 0xe32 | 0x40 | `0x2ad5` |
| Wrong Answer | 0xa50 | 0x40 | `0x1b71` |
| Face-Off | 0x27c8 | 0x5a | `0x6071` |
| Ask | 0x1c5a | 0xb4 | `0x43b6` |
| Second | 0x1ca6 | 0x40 | `0x44b4` |
| Key | 0xa0c | 0x40 | `0x1dce` |

The names are Reluva's, by when each is played. The program has 21 tunes,
nine of them copies of these to the byte.

### Words

| Offset | What |
|---|---|
| 0x479 | Pointers to the five members' names, father to boy (`0x05a8`) |
| 0x4a2 | Pointers to the five names the computer's family may have ([champions.md](../systems/champions.md#names)) |
| 0x4e0 | Pointers to the six ways a question opens, the first of them empty ([ff.md](ff.md)) |
| 0x516 | Pointers to 14 texts of two letters: a letter, and what it's exchanged for in an answer that isn't right as it's typed |
| 0x58e | Pointers to 18 texts of four letters: the same for pairs of letters |

A pointer to an empty text ends each of the last two tables. The answer matcher
uses them ([answers.md](../systems/answers.md#the-tries)).

The messages have no table: each is where the code that shows it says. They
end with a 0.

| Offsets | What | Shown by |
|---|---|---|
| 0x2536, 0x2545, 0x254e, 0x255a, 0x255d, 0x2579, 0x258f | The credits: publisher, the word under it, title, its mark, and three lines of copyright | `0x54a4` |
| 0x1cb5 | How many families | `0x46cf` |
| 0x5bf, 0x5c9 | Family 1, family 2 | `0x0445` |
| 0x2090, 0x20b3, 0x20e5, 0x20f6, 0x2109, 0x213c, 0x2122 | Returning champions; the list's title and its three lines of help; typing a name; a name that's taken | `0x47c9` |
| 0x5d3, 0x5fd, 0x5da, 0x5e3, 0x618 | A round's number, the survey's two lines, the second cut around the number of answers, and any key | `0x0461` |
| 0x62a, 0x635, 0x63c | The face-off, and what rounds 3 and 4 are worth | `0x0461` |
| 0xa68 | What follows a family's name on its desk | `0x1734` |
| 0x261a, 0x262b, 0x263e | Whose turn, whose chance to steal, who takes over | `0x5c2a` |
| 0xa6b, 0xa80 | Play or pass, in two lines | `0x1c2f` |
| 0xa96, 0xaa0 | What the computer chose | `0x1e69` |
| 0x25a7 | Used already | `0x5666` |
| 0x643, 0x658, 0x66e, 0x683 | Who hasn't won, its points, who goes on, and to what | `0x1360` |
| 0xe56, 0xe63 | Which member plays first, and which now | `0x231f` |
| 0xe6e | What comes before the computer's family's name in its excuse | `0x27ef` |
| 0xe82, 0xe99, 0xe73, 0xeb6 | The first excuse; the third of these follows the name | `0x27ef` |
| 0xee3, 0xed4, 0xf00; 0xf2a, 0xf19, 0xf44 | The second and the third; the middle one follows the name | `0x289b` |
| 0x25c3, 0x25e2, 0x25f6 | The $10,000, the total with it, and the total without | `0x573c` |
| 0x698 | Another game | `0x1658` |

## In Reluva

- **Read** by `Program` (`src/engines/familyfeud/formats/program.cpp`), at
  the offsets above. They're the known release's, and nothing in the file
  says which release it is, so each table is checked for making sense:
  pictures that are on the screen and in their files, frames there are,
  texts of the right length that the fonts can show, tunes that end. If one doesn't, the program is
  refused, with a message saying which.
- **The viewer's** Tunes and Words pages show what's here.
- **`reluva-tool familyfeud tunes <folder>`** prints the tunes, and `check`
  reads everything.

## Sources and checks

- **Where the facts come from:** the code in `menu.exe`, at the addresses
  given.
- **How it was checked:** the original's own routines, run by themselves:
  its music interrupt plays all 21 tunes in the pitches and ticks above,
  and its drawing routines draw the people's and the face-off's pictures as
  Reluva reads them
  ([how](../TESTING.md#against-the-originals-own-code)). A program made up
  in `familyfeud.unit.program`, whole, with each table spoilt, and damaged.

## Open questions

- What the last word of a face-off's move was for.
- Where another release has its tables.

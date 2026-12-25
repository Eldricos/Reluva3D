# Test Drive: the program (`TDEGA.EXE`)

> **Status:** partial · **Code:** `src/engines/testdrive/formats/program.cpp`, `program_texts.cpp` · **Checked on:** 1.1's EGA disk · **Confidence:** from the code unless marked

## Overview

The EGA game's program, 66,517 bytes, written in Microsoft C and
assembler. The five stages' roads are in it, not in files of their own, and
so are the words, the letters, the colours and the notes.

`TD.EXE` asks which screen the computer has, and starts it with an
argument it looks for (`DS:0xde`): started alone, it leaves at once.

## Layout

### Packed

A DOS program packed by Microsoft's EXEPACK
([dos-exe.md](../../../common/dos-exe.md#exepack)), 81,424 bytes unpacked.

Addresses in these pages are in the program unpacked: code from 0, data as
its place in the data segment, which starts at `0xc9a0`.

### The roads

Each stage is a string of bytes, one for each stretch of road, ended by
`0xff`. They lie one after another, and straight after the last, at
`DS:0x6361`, are five words with where each starts. A byte is a kind of
road.

| Stage | Starts at | Stretches |
|---|---|---|
| 1 | `DS:0x2d28` | 2,097 |
| 2 | `DS:0x355a` | 2,913 |
| 3 | `DS:0x40bc` | 2,845 |
| 4 | `DS:0x4bda` | 2,674 |
| 5 | `DS:0x564d` | 3,347 |

The kinds are 110 records of 4 signed bytes at `DS:0x2b70`, ending where
the first road starts (`0x20cc`, `0x420e`):

| Offset | Field |
|---|---|
| 0 | -1, but 34 to 41 in kinds 98 to 105: not worked out |
| 1 | Curve, -20 to 20 |
| 2 | Slope: 0, or 8, 16, 32 or 64 either way *(inferred)* |
| 3 | What stands, lies or drives there, or 0 |

The car starts 45 stretches in. A stretch is 90 units long. What's 40
stretches ahead is brought into play as it comes into reach (`0x4241`).

### What stands or drives there

A kind's last byte. For a sign it's the whole byte (`0x4221`), for the
others its low six bits (`0x467d`):

| Value | What |
|---|---|
| 1 | A radar trap, 40 stretches further on |
| 5, 6, 7 | The sign for a speed limit of 30, 55 or 65 miles an hour |
| `0x10` to `0x14` | An oncoming car, one of five |
| `0x18` to `0x1c` | A car going our way, one of five |
| `0x20` to `0x23` | On the road: oil, a pothole, gravel or a rock, by their pictures |
| 2, 3, 4, 8 | A sign that only the drawing uses: a bend to the right, one to the left, a winding road, a gas station in a mile (`0x2a54`) |
| `0x82` to `0x88` | The same signs as 2 to 8, on the left of the road. The roads have the three limits so, each next to the one on the right that counts |
| 9 to `0x0e`, `0x8e` | Nothing is drawn for them; the roads have only 13 and 14 |

The top two bits are how seldom a radar trap or a car is there: always, or
three, two or one times in four. For what lies on the road, which is always
there, they're its place across the road. What each does is in
[driving.md](../systems/driving.md).

### The letters

Letters of 8 by 8 pixels, a byte a row, the leftmost pixel in the top bit:
93 of them from `DS:0x6b44`, from the space to `|` by ASCII. `DS:0x6e2c`
has where each is, by ASCII from 0, the first 32 being none. The brackets,
the backslash and `^` are symbols of the game's own instead. They're drawn
at `0x4bd0`, in the colours set at `0x6c85`.

### The marks on the cliff

16 pairs of bytes at `DS:0x203e`, for one stretch each, over and over
(`0x29ff`): a kind, 0 to 5, or more for none, and how far up it is
([road-drawing.md](../systems/road-drawing.md#whats-on-the-road-and-beside-it)).

### The cracks

How the windscreen breaks, in seven moments (`0x3986`): seven bytes at
`DS:0x2532`, how many lines each adds, and seven words at `DS:0x2539`, where
each one's points are. A point is two bytes, across in twos and down. The
first moment's are a middle and where its lines go out to, the others' two
for each line.

### What's said at the road's end

At `DS:0x1ff7` for the first four stages, and at `DS:0x2019` for the last
(`0x34d9`, `0x34fd`), each ended by a 0.

### The words

Every line of text the game shows, but for those that are pictures, each
ended by a 0 in the data segment. Its place, and the row it goes on, are in
the code that draws it:

- **In the middle of a row** (`0x9507`): the questions, the headings, the
  credits and what's said at the road's end.
- **By a table** of three places each: the remarks at the gas station, in
  two lines for each of five speeds, and the warnings (`0x1b36`).
- **With numbers,** for C's `sprintf` to fill in (`%d`, `%2d`, `%02d` and
  `%ld`): the average, the time and the points.

What each is for is in [screens.md](../systems/screens.md).

### The colours

16 bytes at `DS:0xcc`, one for each of the screen's colours, and a 17th for
its border: [the palette](pes.md#the-palette). The EGA's usual ones, at
`DS:0x637c`, are set with the screen's mode, and these after (`0x4d84`).

### The notes

At `DS:0x6452`, the timer chip's divisor for each note a
[tune](tdsnd-snd.md) can have, 16 bits each: 0 for silence, then 92 up by
semitones. The last few are all 568.

### The random numbers

256 bytes at `DS:0x6522`, with the place in them at `DS:0x6520`: what the
driving starts from, changed as it's used
([driving.md](../systems/driving.md#random-numbers)).

### The disk check

At `0x8dc7`: it looks for a sector of the game's own disk that ordinary
copying doesn't reproduce, on the hard disk or the floppy. In the copy
worked from, jumps step over its disk reads at `0x8edb`, `0x8f1e` and
`0x8f42`, 35,073 to 35,176 bytes into the packed file. Who changed it isn't
known.

## In Reluva

Its start and size tell the release. `readProgram` finds the roads, their
kinds, the words, the letters, the colours, the notes, the random numbers
and what's drawn along the road by what they look like, not by these
addresses, so that an unknown release reads too:

- **the roads** are five strings of bytes under 110, one after another,
  with a table after them of where each starts, which also tells where the
  data segment is;
- **the letters** are a table of 32 empty words, then of places 8 apart;
- **the colours** are 16 bytes that could be colours, at least 14 of them
  different, and a black border, that aren't the EGA's usual ones;
- **the notes** are a 0, and at least 71 numbers that each fall by a
  semitone;
- **the random numbers, the marks, the cracks and the words** are where the
  code that uses them says, which is found by its instructions.

A folder whose program doesn't have all of them isn't taken for the game.
None of it is in Reluva: it's read from the player's copy each time. The
data viewer has pages for the roads and for the letters and colours, and
`reluva-tool testdrive export` writes the roads as a table, and the words.
The disk check isn't there.

## Sources and checks

- **Where the facts come from:** the program, disassembled; for the disk
  check, also [DOS Days](https://dosdays.co.uk/topics/Games/game_td.php).
- **How it was checked:** it unpacks to its end, with 47 relocations read.
  Every road's bytes are under 110, the number of kinds. In the viewer
  each stage's curves make a road that could be driven, and the letters
  read as letters.

## Open questions

- What a kind's first byte is for.
- What 13, 14 and `0x8e` were for: 13 is on two stretches, and each of the
  others on three.

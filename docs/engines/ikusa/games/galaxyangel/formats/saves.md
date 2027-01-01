# Galaxy Angel: saved games and settings (`.sav`)

> **Status:** partial · **Code:** `src/engines/ikusa/galaxyangel/formats/saved_game.cpp` · **Checked on:** version 1.00, games and settings it saved and loaded in Reluva · **Confidence:** confirmed unless marked

## Overview

`save\ga00.sav` keeps the settings, with what has been seen in any game;
`save\ga01.sav` on are the saved games, one for each row of their list. Each is
first written as a `.tmp`, then renamed.

## Layout

A file is packed the way a
[compressed entry of an archive](archives.md#a-compressed-entry) is: `Z0`, the
size and CRC-32 of what's in it, both big-endian, then raw deflate. After
that come eight bytes more, as in a gzip file: the CRC-32 and the size again,
little-endian. The game does without them, but its zlib (1.1.3) needs at least
a byte there: without one, a saved game can be taken for an empty place,
depending on how it was compressed.

Inside, every number is little-endian.

### The settings

0x90 bytes. An older kind, `GAS0`, of 0x84, is read too
*(from the code)*.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `GAS1` |
| then | 4 each | the speed of the text: 0 slow, 1 normal, 2 fast |
| | | the speed of automatic clicks: the same |
| | | effects on the screen: 0 off, 1 on |
| | | colours of textures: 16 or 32 bits |
| | | models' detail: 0 high, 1 middle, 2 low; the middle one *(inferred)* |
| | | the music's volume, in hundredths of a decibel below full: 700 at its loudest |
| | | whether it's muted |
| | | the voices', 179 to 2520, and whether they're muted |
| | | the effects', 658 at their loudest, and whether they're muted |
| 0x40 | | bits for what has been seen *(inferred)*: they're set as the story goes on |

### A saved game

881 bytes with the six pilots every one has. The names of the variables are
those [the scripts](scripts.md) use.

| Size | Field |
|---|---|
| 4 | `GAP0` |
| 16 | when it was saved, as Windows' `SYSTEMTIME` |
| 4 | the size of what's next: 28 |
| 4 | the chapter, 1 to 11 (w098). It's the number of the [map's table](tables.md) too |
| 4 | the part of it (w102): with the chapter, the name in the list |
| 4 | the scene it goes on with (w101) |
| 8 | not known |
| 4, 4 | w100, w099 |
| 4 | 0x1cc: the size of what's next as the program keeps it, longer than it is here |
| 256 | flg0000 to flg2047, a bit each, the lowest first |
| 10 | the `b2` variables, two bits each |
| 20 | the `b4` ones, four |
| 40 | the `b8` ones, eight |
| 40 | w004 to w013 |
| 40 | w014 to w023 |
| 4 | not known |
| 4, then that many | not known: two blocks, each with its size first |
| 8 | not known: 1 and 0 |
| 4 | the size of what's next: 3 |
| 1, 1, 1 | the story's clock: the day (w097), the hour, the minute |
| 4 | the size of what's next: 92 |
| 92 | w024 to w026, then 20 more *(seen, not traced)* |
| 4, 4 | how many pilots, and the size of each, 48 |
| 48 each | a pilot |

### A pilot

12 numbers. The scripts have them as w027 to w095: 11 each for the first
five, in the order 0, 2, 1, 3, 5, 4, 6, 7, 9, 10, 11 *(from the code)*.

| Number | What | Named |
|---|---|---|
| 3 | her mood: each answer adds one or two to it, or takes one away. [She fights by it](../systems/battles.md#what-decides-them) | w030, w041, w052, w063, w074 |
| 1 | her moods so far, since 4 last changed: 3 is added to it, and cleared, by `9999.scn` (IDS2000) | w029, w040, w051, w062, w073 |
| 4 | how much she likes the player: 28 to 58 by the last battle, with answers picked by chance. 1 is added to it eleven times in the scripts, unless it's below 0 (IDS2001) | w032, w043, w054, w065, w076 |
| 6 | all that answers have added *(inferred)* | w033, w044, w055, w066, w077 |
| 9, 10 | the damage she did in the last battle, and in all *(inferred)* | |
| 11 | the enemies she has destroyed *(inferred)* | |
| others | not known. A new game has 80 for 5 | |

The order is Milfeulle, Ranpha, Mint, Forte, Vanilla.

## Behaviour

- A game is saved from the page between two parts of a chapter, and loaded
  from there or the title screen. Both lists have the same rows, and ask
  before they do it. An empty one can't be loaded.
- A game loaded goes on with its scene from the start. Nothing in the file
  says where in a scene it was.
- flg0791 to flg0795 are set when a pilot is chosen in chapter 7, and lead to
  her own chapters 9 to 11; with flg1350 as well, to her ending.

## In Reluva

The game reads and writes these files itself, in Reluva's folder for its
saves ([running.md](../systems/running.md#in-reluva)). `ikusa run -from`
writes one, to start the game at any scene
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md)); nothing else in Reluva
uses them. The same saved game written again has the same bytes inside, but
packed in stored blocks.

## Sources and checks

- The layout is from the code that saves and loads them in `GA.exe`, and the
  calls it makes of `IksBase.dll`'s for packing.
- Games saved by the program were read, and ones Reluva wrote were loaded by
  it, at scenes of every chapter.
- Each setting was changed on the settings screen and the file compared
  before and after. Run again, the game showed them as they'd been left.

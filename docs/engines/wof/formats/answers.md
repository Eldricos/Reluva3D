# Wheel of Fortune: puzzles (`ANSWERS.DAT`)

> **Status:** decoded · **Checked on:** the 1987 release's one file, all 1,008 puzzles · **Confidence:** confirmed unless marked

## Overview

The puzzles, and which of them have been played. The game writes to it each
time one starts, so no two players' copies are the same.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How many puzzles: 1,008, little-endian |
| 2 | 32 | A bit for each game's four puzzles, set once they've been used; the first is bit 0 of the first byte |
| 34 | 166 | Zeros; nothing reads them *(from the code)* |
| 200 | 52 each | The puzzles |

The file is 200 + 52 × 1,008 = 52,616 bytes.

### A puzzle

Four rows of 13 characters, as they stand on the board. Every byte of a row
is XORed with one of four in the program, a row each (`0x016c` in
[its data](menu-exe.md)). What's left is capital letters, spaces, `-` and
`'`, but for the very first byte, which is the category:

- `A` is the first of the program's ten category names, `J` the last. The
  game takes the byte's difference from `A`, and its low four bits
  (`0x0d77`).
- The board's first square is therefore always empty.

## Behaviour

- **A game takes four puzzles in a row:** one for each round, then the
  bonus round's. So there are 252 games in the file.
- **Which four** (`0x4384`): a random game from 0 to 251, then the next
  one not used, going round from the last to the first. Its bit is set and
  the 32 bytes written back at once. When all are used, they're all
  cleared and a new random one is taken.
- **The first game is predictable.** The random numbers start the same each
  time the program does ([playing.md](../systems/playing.md#random-numbers)),
  so the first pick is always 239, and what's played is the first unused
  one from there.

## In Reluva

`src/engines/wof/formats/puzzles.cpp` reads them, and can change the marks.

- **What's refused:** a file whose size isn't what the count says, and a
  puzzle with anything but the letters above or with a category past `J`.
  Verify Game Files says so too: the file can't be checked by its contents,
  as the game writes to it.
- **The puzzles used are saved** in Reluva's own folder for the game, each time
  the original would write them. `ANSWERS.DAT` itself is never written to, nor
  copied: `USED.DAT` there has only its first 34 bytes, the count and the marks.
  Until there is one, those of the player's copy hold. If the copy's count
  is another, they're for other puzzles, and aren't used.
- **A `USED.DAT` that isn't whole** is refused by name as the game starts,
  rather than lost by going on without it.
- `reluva-tool wof puzzles` lists them, with those that have been played, and
  the data viewer's Puzzles page shows them a game at a time.

## Sources and checks

- **Where the facts come from:** the code that picks and reads a puzzle
  (`0x4384`, `0x0d77`), compared with the file.
- **How it was checked:** all 1,008 decode to letters, spaces, `-` and `'`,
  with a category from `A` to `J`. A game played in the original showed the
  four expected, and set the expected bit. With no bits set, two runs with
  different clocks, speeds and players both took 239. With all of them set,
  they were cleared and one was taken, the same that Reluva takes.

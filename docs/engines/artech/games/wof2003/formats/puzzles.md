# Wheel of Fortune 2003: puzzles (`Regular.bin`, `Bonus.bin`)

> **Status:** decoded · **Code:** `src/engines/artech/formats/puzzles.cpp` · **Checked on:** the English release's two files, 2,999 puzzles · **Confidence:** seen, not traced unless marked

## Overview

The puzzles, beside the program: `Regular.bin`, 2,499 for the main
game, and `Bonus.bin`, 500 for the Bonus Round. Each is what the board
shows, its category, and, for some, the Bonus Question asked after it.

## Layout

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The number of puzzles, high byte first |
| 2 | 38 | `"\xafh/l records +reclen+37+2 BYTES"`, NULs to the end: a note from whoever wrote the file, "h/l" the count's byte order |

`Regular.bin` ends with its last record; `Bonus.bin` has 2 bytes more.

### Records

From byte 40, 175 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | 0, but `"\r\n"` in the first record of each file |
| 2 | 52 | The board: rows of 12, 14, 14 and 12 cells, a character a cell, NUL for one left blank |
| 54 | 1 | The category (below) |
| 55 | 120 | The Bonus Question's answers, NUL-ended: three, split by `/`, the right one marked with a `*` before it (`ALUMINUM/EPEE/*FOIL`); empty if it has none |

The middle rows are one cell longer at each end than the top and
bottom ones, as the show's board is. Each row holds whole words: where
one row's last cell and the next one's first both hold letters, as in
36 puzzles, they are two words (LIVIN' LA VIDA / LOCA) *(inferred)*.

### Categories

The names the board shows, a table of 53 in the program (0x47e3f8)
*(from the code)*:

| | | | |
|---|---|---|---|
| 0 Phrase | 1 Person | 2 People | 3 Title |
| 4 Landmark | 5 Place | 6 Thing | 7 Quotation |
| 8 Event | 9 Fictional character | 10 Fictional place | 11 Places |
| 12 Star & role | 13 Person/title | 14 Occupation | 15 Husband & wife |
| 16 Same name | 17 Before & after | 18 Family | 19 Clue |
| 20 Foreign word | 21 Artist/song | 22 Title/author | 23 Slang |
| 24 The 60's | 25 Nickname | 26 Classic TV | 27 Fictional characters |
| 28 Fill in the blank | 29 Next line please | 30 Proper name | 31 Proper names |
| 32 Show biz | 33 Slogan | 34 The 70's | 35 The 80's |
| 36 The 90's | 37 Things | 38 Where are we? | 39 Who is it? |
| 40 Who said it? | 41 Author/title | 42 Song/artist | 43 Around the house |
| 44 Fill in the number | 45 On the map | 46 Rhyme time | 47 Events |
| 48 Headline | 49 Where are they? | 50 Puzzler | 51 Surprise question |
| 52 Person or People | | | |

`Regular.bin` uses 40 of them, `Bonus.bin` 16. The first puzzles are
Around the house's: ALUMINUM FOIL.

### Bonus Questions

Only puzzles of some categories have one: Clue (36 puzzles), Fill in the
blank (32), Fill in the number (26), Next line please (22), Slogan (17),
Where are we? (15), Who is it? (14), Who said it? (12), and a few
others one each. In a Clue puzzle the board holds the clue ("A WRAP FOR
LEFTOVERS OR A FENCING SWORD") and the answers what it describes. One
puzzle, Regular 109, has `//`: three empty answers, none right.

## In Reluva

`artech::parsePuzzles` reads a file. The data viewer shows each puzzle
on a board, with its category and answers; `reluva-tool artech puzzles`
lists them a line each.

## Sources and checks

- **Where the facts come from:** the two files, and the program's
  category names (0x47e3f8). The category byte is taken to index that
  table because the categories it gives fit their puzzles throughout
  (ALUMINUM FOIL, Around the house; the Clue puzzles' clues).
- **How it was checked:** both files read to their ends; every board
  character printable ASCII; `artech.unit.formats` on files built in
  the test.

## Open questions

- How the game chooses puzzles, and whether it notes those already
  played.
- What Regular 109's empty answers do in the game.
- `Bonus.bin`'s 2 bytes after its last record.

# Paganitzu: saved games and high scores (`.SAV`, `.SCO`)

> **Status:** partial · **Code:** `src/engines/paganitzu/formats/saves.cpp`, `src/engines/paganitzu/part1/saved_game.cpp` · **Checked on:** a player's seven saved games and three tables of scores · **Confidence:** confirmed unless marked

## Overview

A part keeps up to five saved games beside its files, `P1_GAME1.SAV` to
`P1_GAME5.SAV` for Part 1, and its best scores in `P1_HIGH.SCO`.

## Layout

### A saved game

[Saved memory](bsave.md) of the game's variables from `0x3618` on: 1,630
bytes in Part 1, 1,898 in Part 2 and 2,974 in Part 3. All three have these,
counted in words from the first:

| Word | Field |
|---|---|
| 1 | Al's cell, from 1; the saved room has 67 there |
| 2 | The way out's cell |
| 3 | The room's number |
| 7 to 12 | The score, a digit each, the ones first |

What else is known of Parts 2 and 3 is where Al's lives are, a digit each, in
words 14 and 15 *(seen, not traced)*, and the room's cells, in words 20 to
211.

The rest of Part 1's, in which a list's first word is for its number 1, and
digits have the ones first:

| Word | Field |
|---|---|
| 5 | How many creatures the room has |
| 14, 15 | The room's number again, in digits |
| 17 to 208 | The room's cells, as in the [rooms](rooms.md), as they were left |
| 209, 210 | The [wig](../systems/al.md#the-wig): the cell it lies in, or 0; and 0 before the curse, 1 worn, 2 lost |
| 245 to 259 | [Creatures](../systems/creatures.md), up to 15: each one's cell |
| 261 to 275 | A spider's side, as the step to it: 1, -1, 16 or -16 |
| 277 to 291 | The way a spider goes, likewise |
| 293 to 307 | A creature's kind: 0 none, 1 spider, 3 snake, 4 spikes |
| 309 to 323 | 1 for a spider half way through a step |
| 325 to 336 | 1 for spikes whose spear is rising |
| 338 to 349 | The cell a spear has come to |
| 351 on | The gems' cells, for their sparkle |
| 544 on | The cells of water and pipes' ends, for their flow |
| 736 | 1 while the room is dark |
| 738 to 740 | The bonus, in digits |
| 742, 743 | Keys left, in digits |
| 770 to 774 | Points being counted into the score, in digits |
| 776, 777 | Lives, in digits |
| 779 to 790 | The first [pad](../systems/al.md#pads) of each pair, 71's to 82's |
| 792 to 803 | The second |
| 804, 805 | How many gems and how many waters the lists have |
| 806 | The bonus, as a number |
| 807 | 0; 1 after a pad has moved Al, until he tries to move; 100 when he's dead |
| 808, 809 | The two places in the list of waters that were shown last |
| 810 | How far the room's [hints](../systems/room-events.md#hints) have come |
| 811 | 1 if Al looks right, 0 left |
| 812 | The step Al took last: 1, -1, 16 or -16 |
| 813 | How far the room's inscription has come |
| 814 | [Passes](../systems/game-loop.md#a-pass-and-its-two-halves) since the bonus last fell, 0 to 2 |

The program doesn't use words 0, 4, 211 to 243 and 744 to 768, nor the one
before each list, its number 0. *(from the code)*

### High scores

Text: the five names, then the five scores, each on a line, the best first.
A score has a space on each side, as BASIC prints numbers.

## Behaviour

The original takes a saved game from another room if word 3 is changed, and
starts that room when asked to begin it again.

Part 1 checks nothing it loads: a saved game may hold any room, with
anything in it. It carries the digits of the score and the lives as it does in
play, and takes one off the bonus. Lists and places left over from another room
stay until something writes over them.

## In Reluva

`readState` and `writeState` read and write Part 1's saved games, every
variable of them, so each of Reluva and the original loads the other's. Reluva
refuses a file of another length, or with Al or the way out outside the room.
Words the program doesn't use are written as 0.

`SaveSlots` has the menu's five places. Reluva writes in its own folder of
saves, never beside the game's files. A place empty there shows the original's
saved game of that number, if the game's folder has one, and can load it.

`readSavedGame` reads what the three parts share and the room's cells.
`readHighScores` and `writeHighScores` are for the scores, which `ScoreTable`
keeps in Reluva's own folder too; until it has some, the game's own are shown.
`reluva-tool paganitzu room` draws the room of a saved game and prints the
rest.

## Sources and checks

- **Where the facts come from:** `paga1.002`, where it saves, loads and
  starts a room; the files.
- **How it was checked:** in all seven saved games, word 1 is the only cell
  with 67, and word 2 a way out. The scores of each part's first, `046128`,
  `050396` and `033959`, are what the original shows after loading it.
  About 70 saved games of Part 1 were then made up, loaded in the original,
  played for a moment and saved again; every word came out as
  [the rules](../systems/game-loop.md) say.
- **Reluva's own:** `paganitzu.unit.saved_games`, which also changes every word
  of a file in turn, and
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).

## Open questions

- The other variables of Parts 2 and 3. They come with the reading of their
  code ([PLAN.md](../PLAN.md#phases), phases 6 and 7).

# Paganitzu: saved games and high scores (`.SAV`, `.SCO`)

> **Status:** partial · **Code:** `src/engines/paganitzu/formats/saves.cpp` · **Checked on:** a player's seven saved games and three tables of scores · **Confidence:** confirmed unless marked

## Overview

A part keeps up to five saved games beside its files, `P1_GAME1.SAV` to
`P1_GAME5.SAV` for Part 1, and its best scores in `P1_HIGH.SCO`.

## Layout

### A saved game

[Saved memory](bsave.md) of the game's variables from `0x3618` on: 1,630
bytes in Part 1, 1,898 in Part 2 and 2,974 in Part 3. These are known so
far, counted in words from the first:

| Word | Parts | Field |
|---|---|---|
| 1 | All | Al's cell, from 1; the saved room has 67 there |
| 2 | All | The way out's cell |
| 3 | All | The room's number |
| 7 to 12 | All | The score, a digit each, the ones first |
| 14, 15 | 1 | The room's number again, a digit each *(from the code)* |
| 14, 15 | 2, 3 | Al's lives, a digit each *(seen, not traced)* |
| 17 to 208 | 1 | The room's cells, as in the [rooms](rooms.md), as they were left |
| 20 to 211 | 2, 3 | The same |

### High scores

Text: the five names, then the five scores, each on a line, the best first.
A score has a space on each side, as BASIC prints numbers.

## Behaviour

The original takes a saved game from another room if word 3 is changed, and
starts that room when asked to begin it again.

## In Reluva

`readSavedGame` and `readHighScores` read what's above; Reluva writes
neither yet. `reluva-tool paganitzu room` draws the room of a saved game and
prints the rest.

## Sources and checks

- **Where the facts come from:** `paga1.002`, where it saves, loads and
  starts a room; the files.
- **How it was checked:** in all seven saved games, word 1 is the only cell
  with 67, and word 2 a way out. The scores of each part's first, `046128`,
  `050396` and `033959`, are what the original shows after loading it.

## Open questions

- The other variables, among them the moving creatures' places. They come
  with the reading of the game's code ([PLAN.md](../PLAN.md#phases),
  phase 3).

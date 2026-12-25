# Clue: Master Detective: the saved game (`CLUEGAME.CLU`)

> **Status:** partial · **Code:** none yet · **Checked on:** no file yet: the code that writes it, in the English release's `EGACLUE.EXE` · **Confidence:** from the code unless marked

## Overview

*Save Game* writes `\CLUEGAME.CLU`, at the top of the drive, so there's one
to a drive. It's the game's own memory as it stands, in two pieces.
Written at 042c:0093, read at 042c:0147.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 3,568 | The memory from ds:3702 |
| 3,568 | 701 | The memory that the pointer at ds:36fe gives |

The first piece fits 28 bytes and then ten players of 354 bytes, from
ds:371e *(inferred)*. At 15 in each player is a table of 11 rows of 30
bytes, one byte for each card, cleared at 06f5:2374: what a computer player
has noted *(inferred)*.

## In Reluva

Not read or written yet: phase 6 of [PLAN.md](../PLAN.md).

## Sources and checks

- **Where the facts come from:** `EGACLUE.EXE`, at the addresses given.
- **How it was checked:** not yet, against a file the game wrote.

## Open questions

- The fields of the first 28 bytes and of a player.
- What the 701 bytes are: the game's history *(guessed)*.

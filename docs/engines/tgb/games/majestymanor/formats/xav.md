# The Haunting of Majesty Manor: saves (`.xav`, `.sav`)

> **Status:** decoded · **Code:** `src/engines/tgb/cipher.cpp`, for the encryption · **Checked on:** saves of both programs, each read by the other · **Confidence:** confirmed

## Overview

What the game keeps for each player, written in its own folder,
`ghost_hunter/data/savefiles/`. Scripts write each file as lines of text
in a `.tmp` file, encrypt it into a `.xav`, and delete the `.tmp`.

| File | What |
|---|---|
| `playernames.xav` | The players, and how far each is |
| `<n>RA.xav` to `<n>RE.xav` | Player *n*'s rooms, one file for each of the five that a set can have |
| `playersettings.sav` | The volumes, plain text, for all players |

The CD has a `playersettings.sav`. The others are made as they're needed.

## Layout

The encryption is the pictures' ([xpng.md](xpng.md#layout)), with the
same key. The text is made up to whole blocks of 16 bytes with zeros, or
nothing if it's whole already. They're still there once it's decrypted,
where a script reads up to the first. Inside are lines of text.

### `playernames.xav`

A first line for a date, which stays empty. Then a line for each player:
name, number and `$set` ([days.md](../systems/days.md)), with tabs between
them.

### A room's file

A line each, in this order:

| Lines | What |
|---|---|
| 1 | The room's name |
| 1 | Seconds left |
| 1 | Whether the set is done, and this is its bonus round |
| 1 | Bonus points |
| 15 | Bonus points of each day |
| 1 | Hints left |
| 1 | Whether hints have been explained |
| 1 | Whether the lightning is still to come |
| 4 | The numbers of the suspects who won't be cleared, 1 to 15 |
| 4 | Their rooms |
| 1 | The room's battery, or an empty line |
| 1 | How many things have been found |
| 1 | How many were on the list |
| As many | The list; an empty line for each that's been found |
| As many as found | Those found |
| 1 | `---end of file---` |

The lines from the seconds to the suspects' rooms are the same in each
file of a set.

### `playersettings.sav`

The player's name, and the volumes of channels 1 to 5, 0 to 1
([sound.md](../systems/sound.md#how-loud)).

## In Reluva

The game's scripts write and read them, with `Cipher`
(`src/engines/tgb/cipher.cpp`), in Reluva's saves folder for the game.
Saves go both ways: the files can be copied between that folder and the
original's.

## Sources and checks

- **Where the facts come from:** `ghost_hunter/gameScripts/fileio.cs`, its
  code listed; the original running.
- **How it was checked:**
  - A game was begun in Reluva and left on day 5 with one room done. The
    original went on with it from Reluva's files, did a second room and
    saved. Reluva went on from the original's files and did a third. Each
    time the rooms, the lists, the time and the volumes were as they'd
    been left.
  - The original encrypted and decrypted 34 files of ours, of 2 to 35
    bytes.

## Open questions

None.

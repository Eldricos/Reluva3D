# The Haunting of Majesty Manor: saves (`.xav`, `.sav`)

> **Status:** partial · **Code:** none yet · **Checked on:** a players' list the original wrote · **Confidence:** from the code unless marked

## Overview

What the game keeps for each player, written in its own folder,
`ghost_hunter/data/savefiles/`. Scripts write each file as lines of text
in a `.tmp` file, encrypt it into a `.xav`, and delete the `.tmp`.

| File | What | Confidence |
|---|---|---|
| `playernames.xav` | The players' names | confirmed |
| `<n>RA.xav` to `<n>RE.xav` | Player *n*'s rooms, one file for each of the five rooms open at once | inferred |
| `<n>playersettings.sav` | Player *n*'s settings, plain text | inferred |

The CD has one `playersettings.sav`, without a number.

## Layout

The encryption is the pictures' ([xpng.md](xpng.md#layout)), with the
same key. Inside are lines of text. What each line of a room's file holds
hasn't been worked out yet.

## In Reluva

Not read yet: [the plan](../PLAN.md#phases) has saves in phase 8, where
the game's own scripts write and read them. Reluva will keep them in its
saves folder, not in the game's.

## Sources and checks

- **Where the facts come from:** `ghost_hunter/gameScripts/fileio.cs.dso`,
  its functions and the names in them; the original running.
- **How it was checked:** `playernames.xav`, written by the original for a
  player made for the test, decrypts to that name.

## Open questions

- **What a room's file holds,** line by line, and what is random each time
  a room is opened.
- **Which settings** are in `playersettings.sav`.

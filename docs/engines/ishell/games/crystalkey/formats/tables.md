# The Crystal Key: tables (`.tab`)

> **Status:** decoded · **Code:** `src/engines/ishell/game/element.cpp` · **Checked on:** version 1.1, `Content/gmsv.tab` · **Confidence:** confirmed

## Overview

A table of text. The game's only one, `gmsv.tab`, holds its ten saved
games, a row each.

## Layout

Lines end with CR, and fields are separated by tabs.

| Line | What |
|---|---|
| 1 | an empty field, the number of columns, the number of rows |
| 2 | the columns' names |
| 3 | the columns' types: `INTEGER` or `STRING` |
| then | the rows |

`gmsv.tab` has 75 columns and 10 rows. `tID` is the slot, `tDesc` its
name, `<Empty>` if it's free. Each column is named after the cookie it
keeps.

## In Reluva

`Table` (`src/engines/ishell/game/element.h`) reads and writes one. A
table saved goes to the player's saves folder and is read from there from
then on; the game's own stays as it came.

Beside it goes `gmsv.tab.times`, Reluva's own: a line for each row changed,
with its number and when, in seconds since 1970. The launcher lists the
newest save first, and the table doesn't say which that is. Without this
file the saves are listed with no time.

### Going on from a saved game

A row is listed if `tID` is its number, `tDesc` isn't `<Empty>`, and
`tcurrentQTVR` is one of the worlds (`out`, `gate`, `plat`, `ship`, `jung`,
`city`). To go on from one, Reluva takes the game's own way, with nothing
shown or heard:

1. `001_LogoVars.k`, which sets the cookies a game starts with.
2. `001_Choice.k`, the menu, then `menuChoice` set to `restore`, as the
   menu's own choice does.
3. `001_Restore.k`, with the slot in the cookie `x` and the token
   `restoreGame`, as its *Restore* button sends. It copies the row to the
   cookies and goes back to the menu.
4. The menu, seeing `restore`, opens `005_Game.k`.

If the game doesn't get there, the start fails and the launcher says so.

## Sources and checks

- **Where the facts come from:** the file, and the documents named above.
- **How it was checked:** `ishell.unit.runtime` reads one and writes it
  back the same; `ishell.unit.saves` lists the saves of one, whole and
  damaged; `ishell.engine` goes on from one. Saves of the first, second
  and fourth worlds, and of the ship, came back in the right place.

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

## Sources and checks

- **Where the facts come from:** the file.
- **How it was checked:** `ishell.unit.runtime` reads one and writes it
  back the same.

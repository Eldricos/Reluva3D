# Family Feud: the champions (`champs.lst`)

> **Status:** decoded · **Code:** `src/engines/familyfeud/formats/player_files.h` · **Checked on:** the one file at hand, and 18 made up · **Confidence:** confirmed unless marked

## Overview

The families with the highest winnings, ten at most. The game writes it as
a family wins its way in, and does without it if it isn't there.

## Layout

Text. For each champion, the best first:

| Part | What |
|---|---|
| a line | The family's name, ended by CR and LF |
| a number and a space | Its winnings, in dollars |

So every name but the first has a space before it, the one after the last
number.

## Behaviour

Read at `0x47d2` and written at `0x5215`. In memory a champion is 20 bytes:
16 for the name with the 0 that ends it, and 4 for the winnings.

- **One space** at the start of a name is dropped, and no more.
- **A longer name** is cut at 16 letters, or at 15 if a space was dropped.
- **A name of 16 letters** leaves no room for its 0. The name then runs on
  into the winnings, which the game shows and writes as letters. The file at
  hand has such a one: after its 16 letters come the bytes 9f 86 01, which
  are its winnings, 99,999, as a number in memory. The game itself lets
  nobody type 16 letters, so the name was likely put there by hand
  *(inferred)*.
- **A name with no letters** ends the list, as does the end of the file.
- **What isn't a number** counts up to the first character that isn't a
  digit.

## In Reluva

- **Read and written** by `readChampions` and `writeChampions`
  (`src/engines/familyfeud/formats/player_files.cpp`). A name keeps 16
  letters at most, and never runs on
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#bugs-fixed)).
- **`reluva-tool familyfeud record <champs.lst>`** prints one.
- The game doesn't use them yet.

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
  ModdingWiki's page ([listed](../REVERSE_ENGINEERING.md#sources)) agrees
  on the layout.
- **How it was checked:** the original's own reader, run by itself, makes
  the same of 19 files, good and odd
  ([how](../TESTING.md#against-the-originals-own-code)). What it made of
  them is in `familyfeud.unit.player_files`.

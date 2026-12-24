# Star Wars: Starfighter: object classes (`.c3po`)

> **Status:** partial · **Code:** `src/engines/starfighter/formats/class_file.cpp` · **Checked on:** English (US) 1.0, 592 files · **Confidence:** confirmed on the files unless marked

## Overview

The kinds of object and weapon in the game, each with its settings: hit
points, model, flight model, weapons. All are in `common.pak`: 478 objects
and 114 weapons.

## Layout

All numbers little-endian; every text ends with a NUL.

| Size | Field |
|---|---|
| 21 | `LucasArts Class File` |
| 3 | `1a 04 00` |
| 1 | 1 for an object, 2 for a weapon |
| ... | The class' name |
| ... | The class it's made from |

### An object's

| Size | Field |
|---|---|
| ... | Its model (a `.pmdl`), or an empty text |
| 1 | How many levels |
| ... | Each level: a class' name, then its settings |
| 1 | How many groups of weapons |
| ... | Each group: its name (`lasers`), a count (1), and for each weapon its name, its class and the part of the model it fires from |
| 1 | 0 in every file |

### A weapon's

Two lists of settings: the weapon's, then the shot's *(inferred)*.

### Settings

A count (1 byte), then for each its name, its type (2 bytes), a byte that
goes with the type, and its value:

| Type | The byte | Value |
|---|---|---|
| 1 | 8 | A whole number, 4 bytes |
| 2 | 10 | A 32-bit float |
| 3 | 1 | Text |
| 4 | 3 | Yes (1) or no (0), 1 byte |

## In Reluva

`readClassFile()`; the viewer's Classes page lists what each holds. The game
isn't changed by it.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** `reluva-tool starfighter read` reads all 592 to the
  end, 3,966 settings and 182 weapons.

## Open questions

- The byte that goes with the type, and the last 0.

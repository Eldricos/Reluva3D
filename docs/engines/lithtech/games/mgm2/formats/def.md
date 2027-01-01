# Mini Golf Master 2: courses (`.DEF`)

> **Status:** partial · **Code:** `src/engines/lithtech/formats/font.cpp` · **Checked on:** the English release, all 18 · **Confidence:** confirmed unless marked

## Overview

A course's name, sign and music, and where its progress is kept, as text.
Each is in its course's folder, beside its worlds.

## Layout

A line `[Course Info]`, then a line for each value: `name = "value"`. Blank
lines and tabs don't matter.

| Name | In | Value |
|---|---|---|
| `name` | 18 | The course's name, as shown |
| `logo` | 18 | Its sign, a PCX in the same folder |
| `theme` | 18 | Its music *(inferred)* |
| `completed`, `belowpar`, `perfect` | 18 | The variables that keep how it was finished ([cfg.md](cfg.md)) |
| `unlock`, `unlock_val` | 18 | The variable that opens it, and the value it needs: the fifth course of each cup needs 1 in `belowpar_` of the fourth, the others 0 in a variable that stays 0 |
| `locked_msg` | 5 | What's said while it's closed *(inferred)*. Pirate Island and Medieville, which are always open, have one too |

## In Reluva

- `readCourse` (`formats/font.cpp`) gives the values in their order.
- **Data viewer:** the Courses page shows them, and the sign.
- `reluva-tool lithtech courses <archive>` reads every one.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** all 18 read, with no line left over. Mushy Fields
  closed with Jurassic Gardens finished, and open with it finished under
  par, in Course Selection.

## Open questions

- How `unlock_val` is compared.

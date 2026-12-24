# Star Wars: Starfighter: settings, catalogs and fonts

> **Status:** decoded · **Code:** `src/engines/starfighter/formats/tables.cpp` · **Checked on:** English (US) 1.0, 197 files of settings, 76 catalogs, 36 fonts · **Confidence:** confirmed on the files unless marked

## Overview

| Files | Count | What they are |
|---|---|---|
| `.scene`, `.flt`, `.info` | 37, 158, 2 | Settings: scenes, flight models, packfiles |
| `.font` | 36 | A font's letters, in the same layout |
| `.catalog` | 76 | Sounds and speech, with the words that are said |
| `.con`, `.page`, `.ctrl`, `.game`, `.credits` | 450 | Scripts, menus' pages, controls, the campaigns, the credits |

The last are commands in a language of the game's own, not gone into: the
game's program runs them.

## Layout

### Settings

A line each, `name = value`; `//` starts a comment. A `.flt` can start from
another (`extends`).

### Fonts

Settings, with `Height`, the pictures (`Texture1`...), and a line for each
letter, `Char65` for A in Windows-1252:

| Place | Value |
|---|---|
| 1 | Which of the pictures, from 0 |
| 2, 3, 4 | The pixels left empty before it, its width, and those after *(inferred)* |
| 5 to 8 | Its left, top, right and bottom on the picture, of 1 |

### Catalogs

Comma-separated, in Windows-1252, with quotes round a text that has commas:
`ItemID`, `Text`, `SoundResID` (the sound's name without its ending),
`IsPauseable`, `Priority`, `LoopCount`, `Volume`, `VolumeCategory`,
`Balance`, `IsStreamed`, `IsQueueable`, `PlayTimeout`. The first line names
the columns.

`testloop.catalog` has no such line, and its ten lines have the sound's name
in the seventh column and what seem to be the rest after it: an older order
*(inferred)*. Reluva takes its columns as if they were the others'.

## In Reluva

`readSettings()`, `readFont()` and `readCatalog()`. The viewer's Fonts page
sets out a font's letters, its Sounds page shows the words of a line of
speech, and its Texts page has every text file as it is.

## Sources and checks

- **Where the facts come from:** the files' text.
- **How it was checked:** `reluva-tool starfighter read` reads all of them;
  the fonts' letters, set out by their widths, are spaced as text is.

## Open questions

- What the numbers in a catalog do: which volume is loudest, and what a
  higher priority wins over.

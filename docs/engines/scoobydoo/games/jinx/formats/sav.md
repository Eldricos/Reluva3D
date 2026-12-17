# Scooby-Doo! Jinx at the Sphinx: saved games (`.sav`)

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/saves.cpp` · **Checked on:** the 140 saves made in runs, every one read, and fields changed on purpose in the game (December 2026) · **Confidence:** the layout from the code; what the fields hold confirmed or inferred, as marked

## Overview

Each player has one save, `<name>.sav`, in the save folder in My
Documents ([running.md](../systems/running.md#playing-it)). The program
makes it when the difficulty is chosen, and writes it again when the
game is quit (0x43cc70). It holds the game's state object, written by
its method at 0x4311f0 and read back by 0x430f60, then a list the
game's own part of that object adds (written at 0x401370, read at
0x401300). The file is little-endian.

## Layout

Each list is a 4-byte count, then that many values. On reading, the
program keeps at most the count given here; a longer list it would read
wrong, so Reluva refuses one.

| Size | Field |
|---|---|
| 4 | 6, the version: the program refuses any other (0x430f79) |
| 4 + 2 × *n* | The name, at most 10 letters ([The name](#the-name)) |
| 4 + *n* | The flags, 91 of them, a byte each ([The flags](#the-flags)) |
| 4 + 4 × *n* | The variables, 26 of them ([The variables](#the-variables)) |
| 4 + 4 × *n* | The toolbar's items, at most 4, by their numbers in the scripts |
| 4 + *n* | The scenes seen, 52 bytes, one a scene ([The scenes seen](#the-scenes-seen)) |
| 4 + 4 × *n* | At most 5 values; none seen filled |
| 4 | `0xdeaddead`, or the program refuses the file (0x4311c9) |
| 4 + 4 × *n* | The Sphinx door's hieroglyphs, at most 5 ([The hieroglyphs](#the-hieroglyphs)) |

A new game's save is 303 bytes and 2 for each letter of the name (311
for `fred`, 309 for `bob`); each item in the toolbar adds 4.

### The name

Each letter is 2 bytes, numbered as the script's `theLetterMap` numbers
the Sign In screen's letters: *a* to *z* are 6 to 31, *0* to *9* 32 to
41, and a space 42. `fred` is 11 23 10 9 *(confirmed)*.

### The flags

Bytes of 0 or 1, set by number through 0x430e00 and read through
0x430e40. The camp's handler for the Scooby Snack sets flag 5
(0x44dece), and `Scooby.ini`'s `StartingScene` flag 79 (0x40267c)
*(from the code)*; the saves made after the Snack was given have flag 5
set, and the new games' don't. Whether these are the scripts' flags, numbered the same, isn't
settled: the save made with the Sphinx's door open doesn't have flag 71
set, which the scripts test for it
([scripts.md](../systems/scripts.md#items-flags-and-variables)).

### The variables

Numbers of 4 bytes, set through 0x430e20 and read through 0x430e50.
Those matched so far:

| Number | What it holds | How it is known |
|---|---|---|
| 0 | The Scooby Snacks | 1 in a new game, as the toolbar shows (0x430d77), and 3 in the save made with three *(confirmed)* |
| 2 | Where it was saved, by the scenes' numbers ([below](#the-scenes-numbers)) | Each save came back in its scene *(confirmed)* |
| 3 | The level: 0 *Spooky*, 1 *Spookier*, 2 *Spooktacular* | `StartingLevel` sets it (0x402729), and the mystery is set up by it (0x4013f5) *(from the code)* |
| 4 | The Music volume, 0 to 1,024 | 921 to start with (0x430d85) |
| 5 | The Dialog volume | 1,024 to start with (0x430d8f); dragging the Dialog slider made it 419 *(confirmed)* |
| 6 | The Sound Effects volume | 1,024 to start with (0x430d95) |
| 7 | The culprit: 0 Helmut, 1 Starry, 2 Ishmael, 3 Joseph, 4 the Turnbuckles | `Scooby.ini`'s `Culprit` sets it (0x401547), and two games made with Joseph named had 3 *(confirmed)* |
| 8 | 5 in a new game (0x401552) | The finale's suspect named, perhaps *(guessed)* |
| 9 to 13 | The five clues the mystery gives, by the clues' numbers | They matched the five clues a game gave *(confirmed)*. In three games, four pointed to the culprit and one to another suspect *(seen, not traced)* |
| 14 | 8, the treasure's clue (`finalTreasureClue`) | In every save *(seen, not traced)* |
| 16, 17 | 3 and 4 at *Spooky*, 4 and 5 at *Spookier*, 5 and 5 at *Spooktacular* | Set with the mystery by the level (0x401419, 0x401423) *(from the code)*; what for isn't known |
| 20 | The Scooby Snacks still needed to go into the Sphinx | [scripts.md](../systems/scripts.md#items-flags-and-variables) |

The culprit is chosen at random, 0 to 4, by the program's random
numbers (0x401531, 0x42b950), unless `Scooby.ini`
names one *(from the code)*.

### The scenes seen

A byte a scene, by its number: 1 once the player has been there
*(inferred)*. A new game's first save has none set; by the market's,
the camp (12), the town (21), the Sphinx's front (34) and rear (33) and
the mini computer (37) are. Scenes the game never puts the player in,
such as the Sign In screen, are never set.

### The hieroglyphs

The script entries of the hieroglyphs placed in the Sphinx door's
puzzle *(seen, not traced)*. The save made as the door opened at
*Spooky* holds three, `sdpHieroglyphSpooky01`, `06` and `09`; the later
ones hold the same three and -1 twice, and the others five -1s.

### The scenes' numbers

The program's names for them, which `Scooby.ini`'s `StartingScene`
takes (the table at 0x4a23f0), by number:

| Numbers | Scenes |
|---|---|
| 0 to 11 | `SCENE_STARTUP`, `SCENE_SPLASH_SCREENS`, `SCENE_TITLE_SCREEN`, `SCENE_LEVEL`, `SCENE_QUIT`, `SCENE_SIGN_IN`, `SCENE_FINALE`, `SCENE_CREDITS`, `SCENE_MAIN_MENU`, `SCENE_SOUND_OPTIONS`, `SCENE_SUSPECT_AND_CLUES`, `SCENE_DIARY` |
| 12 to 21 | `SCENE_GAME_CENTER` (the camp), `SCENE_SOUVENIR_SHOP`, `SCENE_PYRAMID_CENTER`, `SCENE_PYRAMID_ENTRANCE`, `SCENE_PYRAMID_INTERIOR`, `SCENE_PYRAMID_CHASE`, `SCENE_SERVANTS_CHAMBER`, `SCENE_FOOD_FIGHT`, `SCENE_KINGS_CHAMBER`, `SCENE_TOWN` (the market) |
| 22 to 29 | `SCENE_RUG_BOOTH`, `SCENE_RUG_BOOTH_GAME`, `SCENE_PIZZERIA`, `SCENE_PIZZERIA_FOUNTAIN`, `SCENE_REDEMPTION_GAME`, `SCENE_BOAT_TRIP`, `SCENE_BOAT_DOCK`, `SCENE_BOAT_PUZZLE` |
| 31 to 38 | `SCENE_DIG_SITE`, `SCENE_SPHINX_DOOR_PUZZLE`, `SCENE_SPHINX_REAR`, `SCENE_SPHINX_FRONT`, `SCENE_SPHINX_INTERIOR`, `SCENE_SPHINX_HIDDEN_CHAMBER`, `SCENE_MINI_COMPUTER_GAME`, `SCENE_MAP` |
| 39 to 51 | The demo's scenes, then `SCENE_EXIT_GAME` (50) and `SCENE_BRAND` (51) |

30 has no name.

## In Reluva

- `src/engines/scoobydoo/formats/saves.cpp` (`readSavedGame`) reads a
  save, checking its version, counts and end mark, and names its
  scenes, suspects and levels.
  `reluva-tool scoobydoo save-dump <file.sav>` shows one. Reluva doesn't
  write saves: the game does.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s writer and reader of the
  state, the code that sets up a new mystery (0x4013e0) and reads
  `Scooby.ini`, at the addresses given, read with `reluva-tool
  pe-disasm`; saves made in runs, compared before and after a change
  made in the game.
- **How it was checked:** every save made in runs read by `save-dump`;
  `scoobydoo.unit.saves` on bytes built in the test.

## Open questions

- What the flags are, and whether they are the scripts'.
- What variables 1, 8, 15 to 19 and 21 to 25 hold, and the list of at
  most 5 that is never filled.

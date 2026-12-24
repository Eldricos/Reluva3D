# The Mystery of the Mummy: achievements

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/progress.*`, `src/engines/phoenixvr/play_files.*`, `src/engines/phoenixvr/achievements/shmummy.ini` · **Checked against:** the game's scripts (English), played in Reluva · **Confidence:** from the code (the game's own scripts, and `game.exe`) unless marked

## Overview

What Reluva's engine tells of the player's progress, for
[Reluva's own achievements](../../../../../common/achievements.md). The game
has none itself, and keeps no score. This page gives the story away.

## How it works

Each level's script has variables of its own, which its saved games keep
([saves.md](saves.md)). Every fact is read from those, so a loaded game has
the same facts as when it was saved. The same name can mean another thing
in another level (`SAFE_STATUS` is a different safe in levels 1 and 2), so a
fact has a value only in its own level, and none in the menus.

### The facts

| Fact | Level | From | What it is |
|---|---|---|---|
| `story.level` | any | the level played | 1 to 5 |
| `story.finished` | 5 | `M8`, the warp | 1 at `warpG3.vr` with the last machine set off, whose test plays the last movies and runs `Exit_Game` |
| `museum.safe` | 1 | `SAFE_STATUS` | 1 opened, 2 the diamond pressed, 3 the key taken |
| `museum.sarcophagus` | 1 | `SARCO_STATUS` | 1 the padlock broken, 2 the silver key taken |
| `museum.mirror` | 1 | `MUMMY_VISITED` | 1 once the mummy has shown in the mirror |
| `museum.seals` | 1 | `LOCK_EC` | 1 once the door of four seals is open |
| `upstairs.library` | 2 | `LOCK_AJ` | 1 once the library's door is unlocked, with the key behind the last of seven books |
| `upstairs.keyhole` | 2 | `LOCK_DD` | 1 once the lavender door is unlocked, its key pushed out and drawn under it |
| `upstairs.mosaic` | 2 | `MOSAIC_STATUS` | How many of the four pieces are back in the bedroom's floor |
| `upstairs.scarab` | 2 | `SCARAB_STATUS` | 1 the drawer's puzzle done, 2 the fan used, 3 the scarab taken |
| `upstairs.safe` | 2 | `SAFE_STATUS` | The study's safe: 1 its panel open, 2 the scarab on it, 3 and 4 opened, 5 and 6 its two letters taken |
| `upstairs.slider` | 2 | `OFFICE_KEY_ENIGM_VISIBLE` | 1 once the key behind the sliding tiles is taken |
| `upstairs.sand` | 2 | `BATH_SAND`, `SALON_SAND` | In how many of the two places the sand has been looked at: the bath, once its water is let out, and the empty stand |
| `upstairs.prowler` | 2 | `ESCAPE_SEEN` | 1 once someone has been seen leaving, from the study's window |
| `upstairs.papers` | 2 | `TEXT_...` | How many of the level's 11 papers are among the letters |
| `cellar.wine` | 3 | `WINE_SOLVED` | 1 once the wine cellar's puzzle is done |
| `cellar.elements` | 3 | `PUZZLE_STORE_STATUS` | 1 with water, fire, air and sand in their places |
| `cellar.mirrors` | 3 | `PUZZLE_MIRROR_STATUS` | 1 with the four mirrors set |
| `cellar.papers` | 3 | `TEXT_...` | How many of the level's 10 papers are among the letters |
| `ruins.scorpions` | 4 | `I_BUCKET2` | 1 once the second bucket has been emptied on them |
| `ruins.levers` | 4 | `hall_enigma_solved` | 1 once the hall's three levers are right |
| `ruins.letters` | 4 | `LETTER_VICTORY` | 1 once the letters' board has its sentence ([puzzles.md](puzzles.md#the-letters-board)) |
| `ruins.clock` | 4 | `CLOCK_SOLVED` | 1 once the clock is open |
| `ruins.papers` | 4 | `TEXT_...` | How many of the level's 7 papers are among the letters; one is in the bag, and read by a click on it in the inventory ([items.md](items.md#the-bag)) |
| `tomb.grid` | 5 | `GRIDDLERS` | 1 once the picture grid is solved: 1.5 or over there |
| `tomb.chests` | 5 | `LOCK_BOX`, `LOCK_BOX1` to `4`, `LOCK_BOX6` | How many of the six chests have been forced. Two hold nothing |
| `tomb.machine` | 5 | `M1`, `M4` to `M8` | How many of the last machine's seven parts are in it; the lamp is only taken last |
| `tomb.seconds` | 5 | `BOMB` | How long the gauge has run, in seconds. It ends the level at 7,200, and starts again at 0 with the lamp |

The papers are only to be had in their own level, so a level left without
them has to be loaded again for them.

### Cheats

| What | Does |
|---|---|
| A, in level 2's slider | Goes past it to its key ([controls.md](controls.md)) |
| S, in level 4 | Goes to the hall, past what comes before it |
| Hot spot 5 of level 5's grid | Runs `Griddlers_Cheat`, which sets about two cells in five right ([puzzles.md](puzzles.md#the-griddlers)) |

No other script uses `Set_Jump_Key` or `Griddlers_Cheat`. The original's
developer's mode, behind a code, isn't in Reluva
([panorama.md](panorama.md#the-developers-mode)).

## In Reluva

- **When:** at the end of each step of the game, and before each movie: the
  game quits once its last movies are over, too late for a message.
- **Saved games:** loading one interrupts the session, and nothing is judged
  until the level's `Load_Context` has run, so what a save holds earns
  nothing. A level reached by playing on does.
- **Cheats:** in a fair session the two jump keys and `Griddlers_Cheat` do
  nothing. A and S are easy to press by mistake, so they don't end fair play.
  In a casual one they work as in the original.
- **The set** is `shmummy.ini`, 30 achievements. Those that give the story
  away keep their descriptions hidden until they're earned.
- `reluva-tool phoenixvr play -progress` plays lists of moves and prints the
  facts as they change and the achievements earned
  ([TESTING.md](../TESTING.md#a-playthrough-by-hand)).

### The files that decide how the game plays

A fair session needs these as a known release has them (`play_files.cpp`;
`reluva-tool phoenixvr play-files <install>` prints a digest of each kind),
in the game's folder and its five levels'. A file added or missing counts
too.

| Kind | Files |
|---|---|
| Scripts | Every `.lst`: 7 |
| Hot spots | Every `.tst`: 247 |
| `game.exe` | The picture the grid is to make and the letters' board are read from it |

The one release known is the English CD's, whose folder, import and install
have the same. A `game.exe` changed to play without the CD is refused.
Pictures aren't looked at, so one with a puzzle's answer drawn on it isn't
found.

## Sources and checks

- **Where the facts come from:** the scripts of the five levels, which set
  the variables; `I_BAG`'s letter, from `game.exe` ([items.md](items.md)).
- **How it was checked:** the `phoenixvr.unit.progress` tests, on a made-up
  game; and the `play-files` and `progress` steps of the
  [game-files test](../TESTING.md#the-game-files-test), where the whole game
  played without a window earned all 30. In December 2026, in Reluva itself,
  a fair session earned `somebodys-home` and `case-closed` by the mouse,
  from saves made without a window, loading them earned nothing, the second's
  message showed over the last movies, and a copy with one hot spot's file
  changed was refused.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet. Whether an hour is a fair
  measure for `time-to-spare` isn't known either.

# Clue: Murder at Boddy Mansion: achievements

> **Status:** partial · **Code:** `src/engines/clue/game/progress.*`, `src/engines/clue/game/case_record.*`, `src/engines/clue/game/case_journal.*`, `src/engines/clue/play_files.*`, `src/engines/clue/achievements/` · **Checked against:** the US and UK games (2.0) and the US 2.2, played in Reluva; `Clue.exe` 2.2's code for its cheats · **Confidence:** from the code unless marked

## Overview

What Reluva's engine tells of a game, for
[Reluva's own achievements](../../../common/achievements.md). The original
has none. The rules, the board and the computer players are Reluva's, so
the facts come straight from them.

## How it works

Every fact is about the case being played, and has a value only in a game
of one person against computer players. With several at one computer each
could see the others' cards, and over a network they could be told.

| Fact | What it is |
|---|---|
| `case.won` | 1 once the player has accused rightly, before the window that shows the answer |
| `case.suspect` | Who the player is: 1 Miss Scarlet, 2 Colonel Mustard, 3 Mrs. White, 4 Mr. Green, 5 Mrs. Peacock, 6 Professor Plum |
| `case.guilty` | 1 if the murderer is the player's own suspect |
| `case.opponents` | How many computer players, 2 to 5 |
| `case.easiest-opponent` | The lowest level among them: 0 Novice, 1 Normal, 2 Expert |
| `case.no-die` | 1 in a game of No Die Roll |
| `case.suggestions` | How many suggestions the player has made. None in a game from a save that doesn't tell |
| `case.bluffs` | How many of them named two or more of the player's own cards |
| `case.summoned` | How many were made at the start of a turn, without moving, in a room another's suggestion brought the player to |
| `case.all-right` | How many were right in all three |
| `case.rooms` | How many different rooms the player has suggested in |
| `case.passages` | How many of the two secret passages the player has taken, either way |
| `case.touched` | How many different things in the rooms have reacted to the player ([sounds.md](sounds.md)) |

A suggestion counts once every opponent has been asked. Earlier, the
message for one right in all three would tell the player so before the
others did.

### Cheats

`Clue.exe` 2.2 takes words on its command line, after `-` or `/` (read at
0x405200):

| What | Does |
|---|---|
| `roll6` | Every roll of the die is a six (0x425832) |
| `skipintro`, `skipdeal`, `skipsuggest`, `skipaccuse`, `skipprison` | Leave out a video each |
| `windowed`, `fullscreen`, `showfps`, `dontUseRegistry` | Nothing in the game itself |

Two sets of keys were found in its code too:

- In one of its menu windows (0x413170), `3` to `6` choose how many play, and
  `R` starts a game at once with names already filled in. That sets a
  game up, and helps nobody win it.
- A window takes `1` to `8` as what the die rolled (0x43BA00), but only
  with a key state that a keyboard doesn't send with them. *(From the code;
  not tried.)*

Reluva's engine has none of these, nor developer settings, so there's
nothing to turn off.

## In Reluva

- **When:** after each frame.
- **What a save keeps:** the counts are saved with the game
  ([saves.md](saves.md)). Loading a game interrupts the session, so what the
  save holds earns nothing by itself.
- **Going back:** a case lost shows the answer, and each suggestion tells
  something. So a fair session writes down how far each saved case has been
  played: how many turns the player has ended, and suggestions and
  accusations made (`cases.txt` beside the saves). Loading a save from
  before the last of these drops the session to casual, and so does a
  save the file doesn't know. Moving about, looking and clicking things
  don't count. A player who leaves without saving can't go on fairly from
  the older save, whether they meant to or not.
- **What can't be stopped:** a save is text that names the answer, and a
  player can read it, or put back an old copy of the whole folder.
- **The sets** are `clue.ini` and `clue-uk.ini`, the same 23 achievements, but
  that the UK's name the suspects as its game does: Miss Scarlett and Rev.
  Green.
- `reluva-tool clue progress <game folder>` plays six cases by clicking the
  board and the game's own windows, as someone who knows the answer, and
  prints the achievements each earns.

### The files that decide how the game plays

A fair session needs `clue.lvl` as a known release has it
(`play_files.cpp`; `reluva-tool clue play-files <game folder>` prints its
digest): the mansion, which gives the squares, the doors and the passages.
It is the copy the game would read, from beside `Clue.exe`, an install or
the CD. Everything else in the game's folder is pictures, sounds and words,
and `Clue.exe` itself is only read to tell the release.

| Release | |
|---|---|
| 2.0 | The CD's, for the US and the UK alike, and an install's |
| 2.2 | The patch's, with the billiard table moved |

## Sources and checks

- **Where the facts come from:** Reluva's own rules
  ([playing.md](playing.md), [ai.md](ai.md)); the cheats, `Clue.exe` 2.2's
  code.
- **How it was checked:** the `clue.unit.progress` tests and `clue.engine`'s
  fair play test, on made-up files, and the `play-files` and `progress`
  steps of the [game-files test](../TESTING.md#the-game-files-test), whose
  six cases earn the whole set. In December 2026, in Reluva itself, a fair
  session's rightly accused case earned `case-closed`, `no-beginners`,
  `a-person-of-few-words` and `scarlet-investigates`, the first message over
  the window with the answer. Loading that case's save afterwards dropped the
  session to casual, and an install with a changed `clue.lvl` was refused.
- **How hard they are:** 200 cases of each kind played by a program that
  works out all it can from what it's told, on the 2.0 board. It won 57 to
  82% against Novices, about half against Normal players, 49% against two
  Experts and 22 to 30% against five. Of its wins, a quarter took three to
  six suggestions or fewer, depending on the table.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet.

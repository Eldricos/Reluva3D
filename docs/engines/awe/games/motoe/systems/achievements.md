# Murder on the Orient Express: achievements

> **Status:** partial · **Code:** `src/engines/awe/motoe/progress.*`, `src/engines/awe/motoe/play_files.*`, `src/engines/awe/achievements/motoe.ini` · **Checked against:** the game's scenes and text (English 1.0), played in Reluva · **Confidence:** from the code (the game's own scripts) unless marked

## Overview

What Reluva's engine tells of the player's progress, for
[Reluva's own achievements](../../../../../common/achievements.md). The game
has none itself, but it keeps a score of its own. This page gives the
story away.

## How it works

The game keeps its story in tags, items and conversations heard, all of
them in its saved games ([saves.md](saves.md)). Every fact is read from
those, so a loaded game has the same facts as when it was saved.

### The facts

| Fact | From | What it is |
|---|---|---|
| `story.act` | the act | Ten times its number, plus its letter: 11 is 01A, 52 is 05B, 81 is 08A |
| `story.finished` | the conversation `dia_lastdecision`, part C | 1 once Antoinette has said which solution the police will hear; the last movie follows |
| `market.cleaver` | the conversation `dia_cleaver`, tag `wrongcleaver` | Klaus's question about the cleavers: 1 answered right at once, 2 after a wrong answer |
| `market.parasol` | tag `finishparasol` | 1 once the Princess has a parasol |
| `train.eavesdropped` | tag `eavesdrop04a` | How many conversations have been heard through the doors with the water glass, 0 to 5 |
| `train.heat` | tag `heatfixed` | 1 once the pipe is mended |
| `train.radio` | tag `barnabymovie` | 1 once Barnaby has been reached on the ham radio. `barnabyhamdone`, for the end of his answers, is set far later |
| `mountain.wolves` | tags `wolf1gone`, `wolf2gone` | How many wolves have been scared off, 0 to 2 |
| `mountain.hut` | tag `hutparasol` | 1 once the parasol has opened the hut from inside |
| `puzzle.ashes` | tags `ashes_hatframedone`, `triedicetongs` | The burnt paper between the hat frames: 1 done with the curling tongs, 2 with the ice tongs tried before |
| `puzzle.torn-letter`, `puzzle.box`, `puzzle.safe` | tags `solved_tornletter`, `puzzlebox_solved`, `safe_solved` | 1 once solved ([puzzles.md](puzzles.md)) |
| `evidence.clues` | tag `winclues` | 1 once the first search is over with nothing missed ([below](#poirots-challenge)) |
| `evidence.passports` | items | How many of the 19 passports `has all passport` wants |
| `evidence.fingerprints` | items | How many of the 19 people's cards `has all fingerprint` wants |
| `evidence.matches` | tags `<card>=<card>` | How many of the prints found have been matched under the magnifier, 0 to 11. The stiletto's and the books' match nobody |
| `evidence.shoes` | tag `shoecompare` | How many pairs of shoes the footprint's cast has been held to, 0 to 13 |
| `evidence.documents` | tags of the scrapbook's Documents page | How many of its eight are there: the two threatening letters, the Bible passage, the letters to a friend, from Ratchett, of confession and the chatty one, and the torn letter |
| `challenge.accepted` | tag `hardon` | 1 if Poirot's challenge was accepted |
| `challenge.score` | tag `challengescore` | The game's own score for it |
| `solution.reached` | tags `firstsolutiondone`, `secondsolutiondone`, `thirdsolutiondone` | How many of the three solutions are over |
| `solution.mistakes` | twelve `fail...` tags | How many of their questions have had a wrong answer |

### Poirot's challenge

In act 05A Poirot offers a challenge: solve the crime with as little of
his help as can be. The game counts a point for each thing done without
him, and he passes judgement at the end if it was accepted
(`dia_endchallenge`): at 24 or more, 17, 12 and 9.

- **Eleven points come before act 8:** the clues, the burnt paper's three
  tools and its tongs, the heat, the passports, the fingerprints, the
  shoes, Matteo's print, the investigation, Masterman's past, and Barnaby.
- **Thirteen come in act 8** for right answers, each only if that question
  had no wrong one before. So 24 is a game without a slip.
- **The game's own slips:** the "small dark man" gives its point only
  after a wrong answer (`(tag faildarkman)`, where the others have
  `(!tag ...)`), so that a wrong answer there gives 25. "When he
  apologized to me", about Hardman, gives its point and then asks again.
  Either can make up for a point lost elsewhere. Reluva keeps them.
- The passports, the fingerprints and the shoes each allow one report made
  too soon (`<2`). The points are counted without the challenge too, but
  some of the slips aren't, so the facts are only worth asking for with
  `challenge.accepted`.

### Cheats

The game has a developer mode, hidden behind a code. F12 opens the
yes/no box named `code` (`0x4166ef`), and typing `semagewa` into it
(compared at `0x432d05`) clears `[0x48b084]`, which starts at 1. Then:

| What | Does |
|---|---|
| F | Shows the frame rate (`0x41652c`) |
| Ctrl+S, Ctrl+T, Ctrl+A | Turn three switches over (`0x416610`) |
| Digits and A to H, in the main menu | Set the act a new game starts at (`0x416725`) |
| Ten hidden buttons in the main menu, with the condition `!master` (`0x408409`) | Load the developers' own saved games, `Text/Scripts/slot<n>.ac2` |

The Calais Coach's compartment 9 also has a hotspot that gives act 7's
clues all at once. Its condition is `debug`, which the game answers as `0`
(`0x4082ac`), so nobody can click it.

## In Reluva

- **When:** at the end of each update of the scene page, once the scripts,
  conversations and characters have moved on
  (`ScenePage::judgeAchievements`). Not before a game is started, nor
  while a saved one is put in place, which interrupts the session: what it
  holds earns nothing.
- **Cheats:** Reluva has no code box, so the developer mode can't be turned
  on, and `master` always holds. Nothing in the game can end fair play.
- **The set** is `motoe.ini`, 24 achievements. Those from act 7 on keep
  their descriptions hidden until they're earned.
- `reluva-tool awe game-run <install> -play <route> -progress` plays a route
  and prints the facts as they change and the achievements earned.

### The files that decide how the game plays

A fair session needs these as a known release has them
(`motoe/play_files.cpp`; `reluva-tool awe play-files <install>` prints a
digest of each kind). A file added or missing counts too.

| Kind | Files |
|---|---|
| Scenes | Every `.ac2` and `.ac1` in `Locations`, `Cutscenes` and `Interface/Scenes`: 394 |
| Story text | Every `.txt` and `.ac2` in `Text` but `Text/Movies` (subtitles) and `fonts.txt`: 609 |

The one release known is English 1.0. A translation made by players changes
the text files, so it is refused.

## Sources and checks

- **Where the facts come from:** the scripts in the game's scenes,
  dialogue and tables, which set the tags; the developer mode, from
  `motoe.exe`, disassembled.
- **How it was checked:** the `awe.unit.progress` tests, on a made-up game;
  and the `play-files` and `progress` steps of the
  [game-files test](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game),
  whose route earns 18 of the set, the same 18 when it's saved and loaded
  after every action. In December 2026 that route was also played with its
  mistakes put right: it earned all 24, with a score of 24. In Reluva
  itself, a fair session earned the first by the mouse, and a copy with one
  text file changed was refused.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet.

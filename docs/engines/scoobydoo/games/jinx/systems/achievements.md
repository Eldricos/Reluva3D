# Scooby-Doo! Jinx at the Sphinx: achievements

> **Status:** partial · **Code:** `src/engines/scoobydoo/host/mystery_progress.*`, `src/engines/scoobydoo/host/progress_watch.*`, `src/engines/scoobydoo/host/play_files.*`, `src/engines/scoobydoo/achievements/` · **Checked against:** the English CD release's program, its code and as it plays in Reluva · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a mystery from the game's own program, for
[Reluva's own achievements](../../../../../common/achievements.md). The
original has none. This page gives the story away.

## How it works

Every fact is about the mystery of the player signed in. It has a value
only once a level has been chosen, which is when the program sets the
mystery up. Most are the program's own flags and variables, which it also
saves; [formats/sav.md](../formats/sav.md#the-flags) says what sets each.

| Fact | What it is | Where |
|---|---|---|
| `level` | 0 *Spooky*, 1 *Spookier*, 2 *Spooktacular* | The level's variable |
| `snacks` | Scooby Snacks held | Their variable |
| `fruit` | Pieces caught since coming to the fruit stall. No value anywhere else | The Snacks gained there |
| `clues` | Clues found, 0 to 5, without the final one | Flags 67 to 71 |
| `suspects` | Suspects met, 0 to 5 | Flags 73 to 77 |
| `prizes` | The prize machine's prizes won, 0 to 4 | Flags 80 to 83 |
| `solved` | 1 once the suspect named is the culprit | Variables 7 and 8 |
| `statue-found`, `statue-given` | 1 once the green statue is picked up, and given to Helmut Pith | Flags 87, 12 |
| `snack-given` | 1 once the Snack that takes the gang to the Sphinx is given | Flag 5 |
| `daphne-lost` | 1 while Daphne is lost in the pyramid | Flag 78 |
| `diary-read`, `flashlight`, `map-traced`, `stone-found` | 1 once Thelma's journal is read, the flashlight lent, the map traced, the Poinsettia Stone dug up | Flags 4, 86, 1, 2 |
| `door-open`, `sphinx-lit`, `scarab-won`, `final-clue` | 1 once the Sphinx's door is open, its inside lit, the scarab's other half won, the final clue found | Flags 63, 50, 80, 72 |
| `computer.won`, `fish.won`, `rugs.won`, `bottles.won` | 1 once Starry's computer, the boat's pulleys, Joseph's rugs or the bottle game is won | Variables 22, 23, 24, 21 |
| `computer.mistakes`, `fish.mistakes`, `rugs.mistakes`, `bottles.mistakes`, `door.mistakes`, `prizes.mistakes` | Mistakes made in the puzzle since it was last come to | Counted by Reluva ([below](#mistakes)) |

The program's stage keeps the player's state at `+0x180` and the place the
player is at, by [its number](../formats/sav.md#the-scenes-numbers), at
`+0x184` (0x43ca30, 0x4027fa). In the state, `+0x20` points to the flags,
a byte each (0x430e40), and `+0x2c` to the variables, 4 bytes each
(0x430e50). Variable 14, the final clue, is 8 in every mystery
(0x401814), and not before one is set up.

### When they're read

Between the program's messages, at most every 10 ms. Reluva also has the
program tell it as a player signs in, at two calls of its own: a new
player's (0x44ef7c) and a saved one's (0x44efd2). What was read before is
forgotten there, so nothing a save already holds is earned by loading it.

### Mistakes

The program keeps no count of them, so Reluva counts the calls it makes
when one happens:

| Puzzle | What counts | The call |
|---|---|---|
| Starry's computer | *Test Data* with the landmarks out of order | 0x452bf9 |
| Joseph's rugs | Two rugs that don't match | 0x4593b1 |
| The boat's pulleys | A barrel made too heavy | 0x4478af |
| The Sphinx's door | A wrong symbol | 0x45c5b4 |
| The prize machine | *Stop* where there is no prize | 0x457c51 |
| The bottle game | A wrong note | 0x454e89 |

A program with anything else at these eight calls isn't followed, and the
log says so.

### Cheats

None found. The keys the program looks up (its table at 0x4a4b50) are
those for typing, the arrows and F1 to F12, and of them only Escape does
anything outside the Sign In screen. Shift and Control are only asked for
beside those.

[`Scooby.ini`](running.md#scoobyini-and-the-sound-screen) isn't a cheat
in play, but can name the culprit, so a fair session does without it.

Naming suspects one after another from a save doesn't work: the program
deletes the save as a suspect is named (0x45d3cc), and a wrong name goes
on to the credits.

## In Reluva

- **Settings a fair session refuses:** *Culprit*, unless it is *Chosen at
  Random*; a starting scene set in `reluva.ini`, whatever the build; and
  a `Scooby.ini` in the game's folder. The one in the save folder is
  Reluva's own to write or take away.
- **What can't be stopped:** a puzzle can be left and come back to, which
  starts its count of mistakes again.
- **The set** is `jinx.ini`: 28 achievements.

### The files that decide how the game plays

A fair session needs these as a known release has them (`play_files.cpp`;
`reluva-tool scoobydoo play-files <game folder>` prints their digests):

| Kind | File |
|---|---|
| Program | `Scooby.exe` |
| Scripts | `Mummy.mms`, the rules of every scene; one in the save folder is what the program would open first, so it is the one checked |

The English CD release is known, as imported from the CD or an install.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  given, and the scripts.
- **How it was checked:** the `scoobydoo.unit.achievements` tests, whose
  made-up mystery earns the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `progress`. In
  December 2026 each of the 28 was earned in the game itself with
  `reluva-tool scoobydoo play -progress`, many of them from saves changed
  to start at the place, the fruit stall's by a program that aimed, and
  each count of mistakes was seen to rise. Naming the wrong suspect earned nothing. In
  Reluva itself, a fair session earned `green-statue` with its message,
  and was refused with a changed `Mummy.mms`, with a `Scooby.ini` in the
  game's folder and with a *Culprit* chosen.
- **How hard the fruit stall is:** it throws 25 pieces at every level. A
  program that worked out where each would land caught 13, 11 and 7 of
  them at *Spooky*, *Spookier* and *Spooktacular*, in one game each.
- **How hard the rugs are:** at *Spooky*, with twelve rugs, turning them
  up in order and remembering them takes at most six pairs that don't
  match.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet.
- How often a person can catch the 10 pieces `something-to-crow-about`
  asks for.

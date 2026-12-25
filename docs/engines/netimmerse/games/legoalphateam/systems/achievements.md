# LEGO Alpha Team: achievements

> **Status:** partial · **Code:** `src/engines/netimmerse/alphateam/mission_progress.*`, `src/engines/netimmerse/alphateam/play_files.*`, `src/engines/netimmerse/achievements/` · **Checked against:** the English retail CD's program, its code and as it plays in Reluva · **Confidence:** from the code unless marked

## Overview

What Reluva reads of the missions from the game's own program, for
[Reluva's own achievements](../../../../../common/achievements.md). The
original has none. This page gives the ending away.

## How it works

| Fact | What it is |
|---|---|
| `mission` | The mission being played, or played last: the figures of its [id](missions.md), so 1010 is M1010. 0 before the first |
| `tries` | How often GO was given in it |
| `hints` | Hints taken in it |
| `solved` | The same number once the mission is solved, until another one is loaded. 0 otherwise |
| `streak` | Different missions solved one after another, each with one GO and no hint. A second GO or a hint in any mission ends it. The training missions have no part in it |
| `failed` | 1 while "Team Member Down!" is up |

`tries` and `hints` belong to the mission, not to one visit: Start Over,
or leaving for HQ and coming back, keeps them. They begin again after the
mission is solved. The game saves neither, so quitting also forgets them.

None of the facts has a value until the interface code is in memory.

### Where they are

All of them come from the interface's behaviour DLL, `PE0300.DLL`. The
game unpacks it from `Bhvr.pac` and maps it with a loader of its own, at
an address that isn't always the same. So Reluva looks for it at every
multiple of 64 KB, by its header: the time it was linked (0x39a1ff91) and
its size (0xb5000). Offsets are from where it's mapped; addresses are at
the DLL's own base, 0x10000000.

| What | Where |
|---|---|
| The space loaded: a mission's id, `MM` (HQ), `DEMO01`, `CREDITS` | A string at `+0x9ee58`, its text's pointer at `+0x9ee5c` |
| The space's object, a new one for each load | `+0x9ef30` |
| Whether GO is given | The byte at `+0x9f03a`, set at 0x10044feb and cleared at 0x10044c65. It is also set in the attract sequence and in replays |
| Hints left | `+0x9f03c`, from the puzzle's `HintCount` (0x100588bd), one less for each hint (0x1004633a) |
| The interface's own data | From `+0x9f674`: a map at `+0x43c` with one entry |

And in the interface's own data:

| Offset | What |
|---|---|
| `+0x88` | 1 during an instant replay |
| `+0x8b` | 1 while a hint is being shown; cleared where the hints left go down |
| `+0x6b0` | What the last menu was asked for: `ExitViaPortal` where it leads to another space |
| `+0x6b9` | 0 while a menu is up, 1 while none is |
| `+0x6c0` | The last menu's name: `RewardMenu` for "We did it!", `AbortMenu` for "Team Member Down!" |

A mission is solved when `RewardMenu` comes up. Some show no menu:

- **The last, M4070,** goes straight to the space `CREDITS` when solved.
- **The training missions, M0010 to M0040,** go on by themselves too: the
  program leaves the menu out of all four (0x1004c37e). Leaving one by its
  own menu, Skip Training Mission among its choices, asks for
  `ExitViaPortal` and doesn't count.

Left alone, the "We did it!" menu starts an instant replay by itself, and
the program doesn't tell it from one asked for. So a replay earns nothing,
and the GO it gives isn't counted.

### When they're read

As each frame is shown.

### Cheats

- **A password for the makers' Puzzle Editor.** The backquote key begins
  a word typed for the interface; `NIBLIK` and Enter turn the editor on
  or off (0x10027ee7, 0x10027d33). It is in the retail game. With it
  on, the makers' other keys work too, and a button marked `LL` is added.
  Confirmed by typing it in M1020 and M1030.
- **`Config.txt`.** The game's folder has one for the installer's
  settings. The program also reads its makers' from it, among them
  `PuzzleEditor`, `UIFile` (another layout for the interface) and the
  folders the puzzles, models and archives come from.
- **Files outside the archives.** Where a file is both in an archive and
  in the game's folder, the program reads the newer, so a changed puzzle
  can be put beside the game.
- **`Game.txt`** says how far each Adventure has got, and can be edited.

## In Reluva

In a fair session:

- **The backquote key** doesn't reach the game, which has no other use
  for it.
- **`Config.txt`** may set only `DiscPath`, `DisplayDescription`,
  `DisplayGUID`, `MouseSupport`, `MusicSupport` and `SoundSupport`.
  Anything else in it is refused.
- **Puzzles (`.puz`), models (`.fin`, `.nif`), `UILayout.txt` and
  `CategoryUnits.txt`** beside the game are refused. Textures, fonts and
  sounds aren't: they don't change how a mission plays.
- **The `Game.txt` of the game's own folder** isn't read, so an Adventure
  begins in the session's own saves.

What can't be stopped: a mission's solution can be learned in a casual
session, or from a hint, and then given with one GO after starting the
game again.

The set is `legoalphateam.ini`: 27 achievements.

### The files that decide how the game plays

A fair session needs these as a known release has them (`play_files.cpp`;
`reluva-tool netimmerse play-files <game folder>` prints their digests).
One in the save folder is what the program would open first, so it is the
one checked.

| Kind | Files |
|---|---|
| Program | `LEGOATeam.exe` and every `.dll`, 11 files |
| Archives | Every `.pac`, 8 files: the program opens all there are, and any could hold any file |

The English retail release is known, as installed from its CD.

## Sources and checks

- **Where the facts come from:** the code of `PE0300.DLL`, at the
  addresses given, and the game's memory as it ran.
- **How it was checked:** the `netimmerse.unit.achievements` tests, whose
  made-up missions earn the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `progress`.
  In December 2026, `at-run -progress` earned 23 of the 27 in the game
  itself, the missions by their solved layouts and the first training by
  its whole tour; skipping that tour earned nothing. The other four, the
  later trainings and `ten-in-a-row`, were earned only in the made-up
  missions: those trainings have no solved layout. In Reluva itself, a
  fair session earned `team-member-down` with its message, ignored the
  password that a casual one took, and didn't see the Adventure in the
  game's own folder. It was refused with a changed `Etc.pac`, with a
  puzzle beside the game and with `PuzzleEditor` in `Config.txt`.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet.
- How hard the missions chosen for one GO are for a person.

# Jedi Knight: achievements

> **Status:** partial · **Code:** `src/engines/sith/host/episode_progress.*`, `src/engines/sith/host/fair_play.*`, `src/engines/sith/host/play_files.*`, `src/engines/sith/achievements/` · **Checked against:** the US 1.0 release's `JK.EXE`, its code and as it runs in Reluva, and its archives' scripts · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a player's progress from the game's own program, for
[Reluva's own achievements](../../../../../common/achievements.md). The
original has none. This page gives the story's choice away. What is the same
in *Mysteries of the Sith* is on
[its page](../../mots/systems/achievements.md); this one has the rest.

## How it works

The facts are those of
[Mysteries of the Sith](../../mots/systems/achievements.md#how-it-works),
with these differences:

| Fact | What it is |
|---|---|
| `level`, `levels-done` | Levels are numbered 1 to 21, as the game numbers them, on either side |
| `side` | 1 on the light side, 2 on the dark side, 0 before the choice |
| `powers`, `mastered` | Without Protection and Deadly Sight, which no star is spent on |
| `pure-power` | 1 while the player has either of those two |
| `guns` | How many of these are carried: the Bryar pistol, stormtrooper rifle, bowcaster, repeater, rail detonator and concussion rifle |

### Where they are

In `JK.EXE`'s memory:

| What | Where |
|---|---|
| Not 0 in a multiplayer game | `0x832628` |
| The local player's number | `0x83199c` |
| What each player holds | A float for each bin of `items.dat`, 24 bytes apart, from `0x8c4d28`; players `0x13b4` apart (`0x4c9350`) |
| The difficulty | `0x8ee670`, from 0 |
| The episode | `0x552b68`: its type (1 single player), how many steps it has, the current one, and the list of them (`0x40dc50`) |
| Which of its screens the program is in | `0x552b88`: as in Mysteries of the Sith, and 11 the choice of a side (the table at `0x525478`) |
| 1 while a level is ready to play | `0x552b94` |

The bins: 2 to 10 the weapons, 21 to 24 the neutral Force powers, 25 to 28
the light side's, 29 Protection, 30 to 33 the dark side's, 34 Deadly Sight,
70 to 72 and 100 on as in Mysteries of the Sith.

### The episode's steps

Each is a line of [`episode.jk`](../formats/episode-jk.md), 0x40 bytes in memory:

| Offset | What |
|---|---|
| `+0x0` | Its number |
| `+0x8` | The level's number |
| `+0xc` | 0 a level, 1 a cut scene, 2 the choice of a side (`0x403120`) |
| `+0x10` | Its file |
| `+0x38` | The number of the step after it, -1 at the end |
| `+0x3c` | The step after a level that is lost, and the dark side's first one after the choice (`0x40dc60`) |

So the steps aren't played in the order they are listed. Reluva follows them
from the start: a level is done once a step past it is reached. A step that
only losing leads to, the ship's crash in level 15, gives `level`,
`levels-done` and `side` no value.

**The choice** comes after level 14. A player with powers of only one side
goes to that side. With both or neither, the powers' ranks and the part of
the bystanders killed decide it (`0x406570`).

**A saved game keeps its step**
([jks.md](../formats/jks.md#after-the-header)), so one from levels 17 to 19,
whose files both sides use, comes back on the side it was saved on
*(confirmed)*.

### The two powers without stars

At rank 8, a player whose four powers of one side are all at rank 4, with no
neutral power and none of the other side's, is given Protection or Deadly
Sight, at rank 4 (`0x407040`). That takes 16 stars. The levels' scripts give
that many without any secret area by the end of level 18, which is also when
they make the player rank 8.

### When they're read

As each frame is shown. Reluva is told of a saved game restored at the
game's three calls to do so (`0x4da75b`, `0x4da9dd`, `0x4dab47`, of
`0x4dab70`), and nothing is earned by what it brings.

### Cheats

- **The words typed in play**, 18 of them
  ([hosting.md](hosting.md)): looked up at `0x41fd60`.
- **`-devMode`**, which opens the makers' menus; Reluva's *Level Select*
  setting puts it on the command line.
- **The console's own commands**, as in Mysteries of the Sith: `endlevel`
  works only in a multiplayer game (`0x41fef0`), and the makers' others are
  added only if one of the program's debug flags is set as it starts
  (`0x4edca1`), which none is.

## In Reluva

A fair session is as [Mysteries of the
Sith's](../../mots/systems/achievements.md#in-reluva): the cheats' words do
nothing (the jump at `0x41fdee` always taken), players and saved games in the
install's own folder aren't seen, and *Level Select*, a `commandline` and
changed or added files are refused.

The set is `jk.ini`: 44 achievements.

### The files that decide how the game plays

| Kind | Files |
|---|---|
| Programs | `JK.EXE` and `SMACKW32.DLL` |
| Episodes | Every archive in `Episode`, 3 files |
| Archives | Every archive in `Resource`, 2 files |

The US 1.0 release is known, from an install and from its CDs alike.
`reluva-tool sith play-files <install>` prints the files' digests. An
install made with CD 1's smaller sounds, `RES1LOW.GOB`, isn't known.

## Sources and checks

- **Where the facts come from:** `JK.EXE`'s code, at the addresses given,
  its memory as it ran, and the archives' `episode.jk`, `items.dat` and
  scripts.
- **How it was checked:** the `sith.unit.achievements` tests, whose made-up
  games earn the whole set on the two sides, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `play-files`,
  `progress` and `fair`. In December 2026, `host -progress` followed
  both sides to their ends, each level ended by its cheat: the levels'
  achievements came in turn, *Clean Hands* with level 14, that side's own
  end with level 21, and nothing else but what the dark side's powers,
  given by a cheat, had earned. A saved game with every gun, loaded from
  inside a fresh level, earned nothing. In Reluva itself, a fair session
  answered `thereisnotry` with *Console command thereisnotry not
  recognized.*, and a game with a file added and *Level Select* on was
  refused for both.
- **Confidence:** from the code. A secret area found, a bystander killed,
  the two powers earned by stars and the game finished on Hard haven't been
  seen with these facts.

## Open questions

- No person has earned the set by playing yet, and its points are a guess
  at how hard each is.

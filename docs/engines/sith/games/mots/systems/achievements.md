# Mysteries of the Sith: achievements

> **Status:** partial · **Code:** `src/engines/sith/host/episode_progress.*`, `src/engines/sith/host/fair_play.*`, `src/engines/sith/host/play_files.*`, `src/engines/sith/achievements/` · **Checked against:** the US 1.0 release's `JKM.EXE`, its code and as it runs in Reluva, and its archives' scripts · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a player's progress from the game's own program, for
[Reluva's own achievements](../../../../../common/achievements.md). The
original has none.

## How it works

| Fact | What it is |
|---|---|
| `difficulty` | 1 Easy, 2 Medium, 3 Hard: the player's, chosen as they were made |
| `level` | The level being played, 1 to 14 in the episode's order |
| `levels-done` | How many levels come before where the episode stands: 0 in the first, 14 at the finale |
| `secrets`, `secrets-left` | The level's secret areas found, and still to find. A level without any has no `secrets-left` |
| `goal-1` to `goal-5` | 1 once that objective of the level's is done, in the order of the game's *Objectives* |
| `bystanders` | The harmless people, and those on the player's side, that the player has killed since the game began, by the game's own count: a droid is half of one. Rounded up |
| `powers`, `mastered` | How many Force powers the player has, and how many at their highest rank, 4 |
| `side`, `pure-power` | Always 0: they are [Jedi Knight's](../../jk/systems/achievements.md) |
| `guns` | How many of these are carried: the Bryar pistol, stormtrooper rifle, repeater, rail detonator, concussion rifle, Blastech pistol and carbonite gun |

`level`, the secrets and the objectives have a value only in a level, its
pause menu included. The others keep theirs through the cut scenes and the
screens between levels. None has one in the main menu, in a multiplayer
game, in an episode a player has added, or while a level or a saved game
loads.

### Where they are

In `JKM.EXE`'s memory:

| What | Where |
|---|---|
| Not 0 in a multiplayer game | `0x8d4d28` |
| The local player's number | `0x8d40a0` |
| What each player holds | A float for each bin of `items.dat`, 24 bytes apart, from `0x9aa028`; players `0x13b4` apart (`0x517b80`) |
| The difficulty | `0x9d3a10`, from 0 |
| The episode | `0x5ad3f8`: its type (1 single player), how many steps it has, the current one, and the list of them (`0x40fd50`), followed as [Jedi Knight's](../../jk/systems/achievements.md#the-episodes-steps) is |
| A step of the episode | 0x40 bytes: at `+0xc` 0 for a level and 1 for a cut scene, at `+0x10` its file |
| Which of its screens the program is in | `0x5ad418`: 5 play, 6 the pause menu, 7 the level's end, 9 the Force powers, others cut scenes and menus (the table at `0x57d4f0`) |
| 1 while a level is ready to play | `0x5ad424` (`0x403fc1`) |

The bins are those of the game's scripts: 21 to 39 the Force powers but for
30 and 32, 70 and 71 the secret areas found and in the level, 72 the
bystanders killed, 100 on the objectives (bit 2: done), 121 on the weapons.

### The Force powers

The player's rank is a third of the stars gained, 8 at most (`0x407db0`),
and sets how many powers of each kind there is room for (`0x57d770`): in all
4 neutral ones, and 2 from each of the other three columns, so ten.

The game's second part has a new player character, who starts with other
powers: the first level of it sets every power again.

### When they're read

As each frame is shown. What a saved game brings with it earns nothing:
Reluva is told as the game starts to restore one and once it has, at its
three calls to do so (`0x529a0b`, `0x529d4d`, `0x529eb7`, of `0x529ee0`).
Starting a level again restores the save the game made as it began.

### Cheats

- **Sixteen words typed in play** ([README.md](../README.md#its-cheats)).
- **`-devMode`**, which opens the makers' menus; Reluva's *Level Select*
  setting puts it on the command line.
- **The console's own commands.** `endlevel` works only in a multiplayer
  game (`0x4233d0`), and `kill` kills the player. The makers' others are
  added only if one of the program's debug flags is set as it starts
  (`0x53c7ad`), which none is.

## In Reluva

In a fair session:

- **The cheats' words do nothing.** The program looks a word up and jumps
  past the cheat when there is none (`0x4232a9`); it always jumps there.
- **Players and saved games in the install's own folder**, or on a CD,
  aren't seen, so everyone starts anew in the session's own saves.
- ***Level Select* on, or a `commandline` in `reluva.ini`, is refused.**

The other settings stay: a wider view, a higher frame rate and a
controller are allowed. Achievements for powers come as the stars are
placed, before *Ok*.

What can't be stopped: a saved game can be edited, but what it holds earns
nothing by being loaded.

The set is `mots.ini`: 34 achievements.

### The files that decide how the game plays

A fair session needs these as a known release has them (`play_files.cpp`;
`reluva-tool sith play-files <install>` prints their digests):

| Kind | Files |
|---|---|
| Program | `JKM.EXE` |
| Episodes | Every archive in `Episode`, 4 files |
| Archives | Every archive in `Resource`, 2 files |

The US 1.0 release is known, from an install and from its CD alike.

The game looks for a file beside its program and in `Resource` before its
archives, so a folder of data there (`cog`, `Resource/3do`), an
`episode.jk`, or a folder in `Episode` is refused too, as is data in the
CD's `GAMEDATA/RESOURCE`. So a game with an episode added, a multiplayer
one too, can only be played casually.

## Sources and checks

- **Where the facts come from:** `JKM.EXE`'s code, at the addresses given,
  its memory as it ran, and the archives' `episode.jk`, `items.dat` and
  scripts.
- **How it was checked:** the `sith.unit.achievements` tests, whose made-up
  game earns the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `play-files`,
  `progress` and `fair`. In December 2026, `host -progress` followed the
  whole episode, each level ended by its cheat: the 14 levels' achievements
  came in turn, *Clean Hands* with the seventh, and nothing else. A power
  raised to four stars on the game's screen gave *Focus*. A quicksave of the
  second level loaded from inside the first earned nothing, nor did starting
  a level again. In Reluva itself, a fair session answered `gameover` with
  *Console command not recognized.*, a casual one showed "Base Under Siege"
  for it, and a game with an episode and a script added, *Level Select* on
  and a `commandline` was refused for each.
- **Confidence:** from the code. A secret area found, a bystander killed,
  the rancor beaten and the game finished on Hard haven't been seen with
  these facts.

## Open questions

- No person has earned the set by playing yet, and its points are a guess
  at how hard each is.

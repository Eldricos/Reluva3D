# Elite Force: achievements

> **Status:** partial · **Code:** `src/engines/idtech3/eliteforce/sp_progress.*`, `src/engines/idtech3/eliteforce/play_files.*`, `src/engines/idtech3/achievements/` · **Checked against:** 1.2 with the Expansion Pack, and 1.2's paks with 1.1's DLLs, as they run in Reluva; the game's scripts · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a player's progress in single player, for
[Reluva's own achievements](../../../../../common/achievements.md). The
original has none. This page gives parts of the story away. Holomatch has
no achievements.

## How it works

The game keeps a list of objectives with the player, and its scripts mark
each done or failed. The achievements are judged by those, and by which
level the player is on.

### The facts

| Fact | What it is |
|---|---|
| `level` | The story's level, 1 to 45 in the order they are played; no value anywhere else |
| `skill` | `g_spskill`: 0 Easy and Normal, 1 Challenging, 2 Difficult |
| `hirogen` | The tutorial's Hirogen (objective 0) |
| `foster`, `odell`, `csatlos` | Who is saved: objectives 1, 2 and 3 |
| `imod` | The I-MOD taken back (6) |
| `harvesters` | The Harvesters driven off Voyager (58) |
| `isodesium` | The isodesium gathered (71) |
| `range` | On a firing range's level, how many enemies it has (15, 20 or 25) once its objective is done (16), 0 before |
| `brig` | 1 in the brig (`_brig`) |
| `credits` | 1 once the closing credits are asked for (`ui_closingcredits`) |
| `tour-holodeck`, `tour-transporter`, `tour-deck-15`, `tour-astrometrics`, `tour-codes`, `tour-shuttle`, `tour-done` | The tour's objectives 2, 4, 5, 6, 7, 8 and 38 |
| `tour-figures` | How many of the nine Hazard Team figures are found (11 to 19) |
| `tour-secrets` | How many of 11 other hidden things are (21 to 29, 32 and 33) |
| `warlord`, `proton`, `seven` | Three holodeck programs' own objectives (34, 35 and 37) |

An objective's fact is 0 while it is open, 1 done and 2 failed. The
story's have no value in Virtual Voyager, and the tour's none outside it
(`cg_virtualvoyager`) or without the Expansion Pack.

### Where they are

Each objective is two 32-bit numbers in the player's record (the `client`
of entity 0): whether the menus show it, and how it stands.

| What | Expansion Pack | 1.1 |
|---|---|---|
| The story's 72 objectives, in the record | `+0x2ac` | `+0x2ac` |
| Virtual Voyager's | `+0xaa4` | |
| The names scripts call them by | `0x200d1ba0` | `0x200cc248` |
| A script setting one | `0x200a5af0` | |
| All cleared, for a holodeck program | `0x200a5c80` | |

**Virtual Voyager is done** (`0x200a5990`) when its objectives 0, 2, 4, 5,
6, 8, 20 to 29 and 32 are. The nine figures together mark 20. The game
then gives the objectives it counted the standing 5, but for 22 and 29, so
`tour-secrets` counts any standing but 0.

**Two hidden things can't be found.** The Heretic II and Soldier of Fortune
boxes have objectives of their own (30 and 31), and no script or code marks
either.

**The firing range** has three programs, each on its own level
(`_holodeck_highnoon`, `_holodeck_camelot` and `_holodeck_temple`). All
three mark the same objective, so the level tells them apart.

**Seven of Nine's program**, `_holodeck_minigame`, isn't in the holodeck's
list: a console on deck 15 starts it
(`efuix86.dll`, `0x4002e44c`).

### When they're read

After each server frame. A saved game loaded, or a level started any way
but by a level change, earns nothing by what it brings. The levels'
objectives last from one to the next in the session cvars
([sp-interface.md](sp-interface.md#between-levels)).

### Cheats

- **Commands the game answers only with `sv_cheats` on:** `give`, `god`,
  `undying`, `notarget`, `noclip`, `setviewpos`, `levelshot` and
  `setobjective`. The engine sets it for `devmap`, and clears it for `map`
  (`0x424200`).
- **Settings of the makers'** that change play without it: `g_speed`,
  `g_gravity`, `g_knockback`, `timescale`, the third-person view, and the
  `d_` ones that stop or blind the characters.

## In Reluva

Reluva has no console to type at, but a key can be bound to a command, and
`efconfig.cfg` can set any cvar. So in a fair session:

- `sv_cheats` is 0 (elsewhere in Reluva it is 1), and the settings above are put back as each level
  starts. Gravity is kept with a saved game, so a loaded one's stays
  (`keepRulesFair()`);
- saved games in the install's own folder aren't seen;
- choosing a mod in the menus, or downloading a pak from a Holomatch server,
  makes the session casual;
- a mod in the settings, a changed or added pak or DLL, and loose data that
  the game would read before its paks', are refused at the start.

The set is `stvef.ini`: 36 achievements, 12 of them only for the Expansion
Pack.

### The files that decide how the game plays

| Kind | Files |
|---|---|
| Game code | `efgamex86.dll` and `efuix86.dll`, of the version played |
| Paks | Every `.pk3` of `baseEF`, in the install and in the save folder; not `pak3.pk3` with *Use the Expansion Pack* off |

Two releases are known: 1.2, and 1.2 with the Expansion Pack. 1.2's digests
are those of an import from the CD's `pak0.pk3` and the patch's installer.
1.0 and 1.1 aren't known: patch them. `reluva-tool idtech3 play-files
<install>` prints the files' digests (`-noexpansion` without the Expansion
Pack).

## Sources and checks

- **Where the facts come from:** the DLLs' code, at the addresses given,
  the player's record as the game ran, and the scripts and entities of the
  levels.
- **How it was checked:** the `idtech3.unit.achievements` tests, whose
  made-up game earns the whole set, and the
  [game-files test](../TESTING.md#automated-checks)'s `play-files`,
  `progress` and `fair`. In December 2026, `reluva-tool idtech3 sp-play` went
  through all 45 levels on Difficult by `maptransition`, with Foster marked
  saved by a cheat on the first: each mission's achievements came as it
  ended, and Foster was still saved at the end. On the tour, going down to
  deck 15 earned its achievement by the game's own script. In a fair session
  the cheats answered *Cheats are not enabled on this server.*
- **Confidence:** from the code. Except deck 15's, the objectives haven't
  been seen marked by play, only by the game's own cheat for it.

## Open questions

- No person has earned the set by playing yet, and its points are a guess
  at how hard each is.
- Difficulty is judged only as a mission ends, so one begun on Easy and
  ended on Difficult counts as Difficult.

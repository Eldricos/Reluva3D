# Star Trek: Generations: achievements

> **Status:** partial · **Code:** `src/engines/stgenerations/game/progress.*`, `src/engines/stgenerations/play_files.*`, `src/engines/stgenerations/achievements/stgenerations.ini` · **Checked against:** the game's story and mission scripts (English, 2 CDs), run in Reluva · **Confidence:** from the code (the game's own scripts) unless marked

## Overview

What Reluva's engine tells of the player's progress, for
[Reluva's own achievements](../../../common/achievements.md). The game has
none itself, and keeps no score. This page gives the story away.

## How it works

The story ([story.md](../formats/story.md)) keeps which away missions and
space combats were won and lost, and which stars Soran has destroyed. A
saved game holds these, so they are the same once it's loaded. The rest is
read from the mission or the combat being played, and has no value outside
it.

### The story's facts

| Fact | What it is |
|---|---|
| `story.ending` | 0 none yet. 1 the mission aboard the Enterprise won, but Picard left behind. 2 the same, and he got away. 3 space combat 9 won, which ends the story there |
| `story.stars-lost` | How many stars Soran has destroyed. The second ends the story, so it is 0 or 1 in any that's finished |
| `story.difficulty` | The easiest difficulty a mission or a combat was played at since the story began: 0 Captain, 1 Lieutenant, 2 Ensign. None before the first |
| `missions.<name>` | 0 not played, 1 lost, 2 won |
| `battles.won`, `battles.lost` | How many different space combats have been won, and lost |
| `battles.patrols-won` | How many of the 12 fleets that roam the map (combats 13 to 24) have been beaten |

The missions, by the number `ActionGame` gives them:

| Name | Number | Where | Reached |
|---|---|---|---|
| `amargosa` | 1 | The observatory | Always |
| `arvada` | 2 | Arvada II | With Amargosa won, or by chance after a lost star |
| `halee` | 3 | Halee II | With Arvada won, or by chance after a lost star |
| `qurash` | 5 | The Q'urash | With Arvada or Halee lost, then space combat 3 won |
| `antilios` | 6 | Antilios I | By chance after Halee or the Q'urash, else later |
| `bersus` | 7 | Bersus V | With Antilios or space combat 4 lost, among others |
| `galorndon-core` | 9 | Galorndon Core, as Troi | With space combat 6 lost, among others |
| `epsion` | 10 | Epsion II | With space combat 4 or Bersus won |
| `veridian` | 12 | Veridian III | With space combat 25 or 9 lost |
| `enterprise` | 13 | The Enterprise | With Veridian won |
| `amargosa-return` | 14 | The observatory again | With space combat 8 lost |
| `galorndon-core-return` | 15 | Galorndon Core, as Riker | With space combat 7 lost after the first time there |

So no one story passes by all of them. The best one won has five away
missions, and ends with space combat 9.

`IfClue` tells endings 1 and 2 apart. The Enterprise's script
(`ENTERP`, object `0xe004`) sets an outcome when it ends with Soran's plan
stopped and Picard still there, and none when he gets to the escape pods
(`0xe003`).

### The missions' facts

| Fact | From | What it is |
|---|---|---|
| `mission.accomplished` | The mission | 1 once its objectives are met |
| `mission.health` | The mission | The player's health, 50 at most |
| `amargosa.survivors` | `AMARGOS1`, local 0 of object `0xe004` | How many of the seven survivors have been beamed up |
| `amargosa.probe` | `AMARGOS1`, globals 11 and 5 | 0 the probe not launched, 1 sent into the star, 2 a planet, 3 the Enterprise, 4 nothing |
| `antilios.trilithium-destroyed` | `ANTILIOS`, global 40 | How many of the four stores of trilithium Soran leaves behind have been shot (objects `0x2090` to `0x2093`) |

Global 5 is the target chosen at the launcher's panel (object `0x4072`),
which steps through the star (3), its planets (4 to 6), the Enterprise (1)
and *No target selected* (2).

### A combat's facts

| Fact | What it is |
|---|---|
| `battle.result` | 0 while it's fought, 1 won, 2 lost, 3 the Enterprise destroyed |
| `battle.systems-damaged` | How many of the Enterprise's systems, past her four shields, her schematic shows as damaged |

### Cheats

| What | Does |
|---|---|
| Loading or saving over a game named `paradigm shift` in the sixth row, or `now thats class!` in the fourth | Sets a flag each in the original ([frontend.md](../research/frontend.md)), to do with quitting and with a new game. What they do isn't traced |

Reluva's engine has neither, so there's nothing to turn off. No others have
been found.

## In Reluva

- **When:** after each frame, and before each step of the story: the last
  movies come before the credits, too late for a message.
- **Saved games:** loading one interrupts the session, so what a save holds
  earns nothing. Saves from before version 8 don't say how hard the story
  was played, and count as Ensign.
- **Difficulty** can be changed on the bridge, not in a mission or a combat,
  so it's noted as each starts.
- **Developer settings:** the keys that walk through walls or turn the
  lights off need developer features, which a fair session's build doesn't
  have. `story=` and `combat=`
  ([README.md](../README.md#developer-settings)) work from `reluva.ini` in
  any build, so with either set a fair session is refused.
- **The set** is `stgenerations.ini`, 25 achievements. Those that give the
  story away keep their descriptions hidden until they're earned.
- `reluva-tool stgenerations play --progress` prints the achievements
  earned, and `--signal` sends a mission's object an event, to try a part of
  it without playing up to it.

### The files that decide how the game plays

A fair session needs these as a known release has them (`play_files.cpp`;
`reluva-tool stgenerations play-files <game folder>` prints a digest of
each kind). Each is the copy the game would read, from the install or a CD.
A file added or missing counts too.

| Kind | Files |
|---|---|
| Story | `STELLAR.DAT`'s `STATES.INI` and `UNIVERSE.INI` |
| Away missions | Each one's `GAME.LV2` and `GAME.BIN`: 12 of each |
| Space combats | All of `COMBAT.DAT` but its sounds and texts: 608 |

The one release known is the English one on two CDs, the same from an import
or from the install beside its CDs. Other pictures and sounds aren't looked
at, and nor is `sgens.exe`, which Reluva only reads the credits from.

## Sources and checks

- **Where the facts come from:** `STATES.INI`, and the missions' scripts
  (`reluva-tool stgenerations script`).
- **How it was checked:** the `stgenerations.unit.progress` tests, on a
  made-up game, and the `play-files` and `progress` steps of the
  [game-files test](../TESTING.md#with-the-games-files). There the story's
  own script earned 19 with the results given, and the missions' own scripts
  four more, their objects sent events. The last two came from space combat 1,
  fought and won with the keys. In December 2026, in Reluva itself, a fair
  session loaded a save made just before the Enterprise's ending, which
  earned nothing, and then earned `brought-down-gently`,
  `every-star-shining` and `undefeated` as it ended, the messages showing
  over the last movie. A copy with one mission's script changed was refused.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet. Whether the seven survivors
  can always be reached, and how hard Captain is all the way, isn't known.

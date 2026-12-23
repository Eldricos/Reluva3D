# Star Trek: Deep Space Nine - Harbinger: achievements

> **Status:** partial · **Code:** `src/engines/stharbinger/game/progress.*`, `src/engines/stharbinger/achievements/ds9harbinger.ini` · **Checked against:** the game's scripts, run in Reluva · **Confidence:** from the code unless marked

## Overview

What Reluva's engine tells of the player's progress, for
[Reluva's own achievements](../../../common/achievements.md). The game has
none itself. This page gives the story away.

## How it works

The original keeps the story in its script variables, one value each by
name for the whole game, which are saved with it
([formats/saves.md](../formats/saves.md)). How a fight ended is only put in
a variable that the next one uses again.

### The story's facts

| Fact | From the variables | What it is |
|---|---|---|
| `puzzle.runabout` | `puz01` is 4 | 1 once the overload in OPENING is stopped: CHPPUZ sets it when all three tiles are in |
| `puzzle.cipher` | `kdpuz1`, `kddaxsolv` | 1 when the player solves COLPUZ, until the next talk with Dax about it; 2 if Dax's computer solved it (DAX05X) |
| `logs.leads` | `skdevices` + `skclarlog` + `skrefrac` + `sktriscan` | How many of the four leads have been read in Karrig's logs, 0 to 4. DAX05X adds up the same four |
| `simulator.retries` | `holoreps` | How many times HOLOSUIT has started the simulation again after a loss |
| `puzzle.transporter` | `transpuz` | How many of TUBPUZ's three conduits carry power. CRASH sets it back to 0 when it's entered from anywhere but the puzzle |
| `story.kira-safe` | `skbeam` is 2 | 1 once COM050 has beamed her away. 1 in the variable is only Odo's advice (VOODO020) |
| `citadel.drone-hit` | `dronedead` isn't 0 | 1 while the last drone met has been shot; the next one sets it back. Every corridor scene has it |
| `citadel.power` | `mpoweron` | 1 when POWER is left with the four rooms' power on; turning a reactor off sets it back |
| `puzzle.gate` | `mdrsolve` | 1 once LCOR's four symbols are right |
| `citadel.tactical-gone` | `havikdead` | 1 once the shot in HABRM1 has hit |
| `citadel.control-restored` | `krsyrheal` | 1 once SYR010's hologram has had its Child speak |
| `story.left-citadel` | `planetdun` | 1 once the player says to go (SYR010) |

### The fights' facts

Each fight's fact is 0 until it ends, and again when it's begun again; 1
lost; 2 survived; 3 won, what had to be destroyed being so. They come from
the results of [action sequences](../formats/action-sequences.md): 65534
and 65533 are lost, 0 survived, 32768 won.

| Fact | `ACTIONSEQ` | The fight | What goes on with the story |
|---|---|---|---|
| `fight.simulator`, `fight.simulator-2` | 4, 26 | The holosuite's simulation, in two parts | 2 or 3 |
| `fight.station` | 5 | The drones' attack on the station (OPS) | 2 or 3 |
| `fight.harbinger`, `fight.harbinger-2` | 25, 31 | Past the Harbinger, in two parts | 2 or 3 |
| `fight.citadel` | 6 | The way into the Citadel | 3 only: with the door whole, the runabout crashes |
| `fight.nemesis`, `fight.nemesis-2` | 27, 30 | The Defiant against the Nemesis; the second part only if the first left it whole | 3 only |

| Fact | What it is |
|---|---|
| `fight.damage` | The most damage taken at any time in the last fight, 0 to 100; both parts count as one. Damage repairs itself as a fight goes on, so it can end lower |
| `fight.difficulty` | The menu's difficulty in the last fight: 0 Ensign, 1 Lieutenant, 2 Captain. The lower one, if it was changed between two parts |
| `story.epilogue` | 1 once the epilogue begins (`ACTIONSEQ` 23), which is only after the Nemesis is destroyed |

`fight.damage` and `fight.difficulty` have no value before the first fight.
The fights' facts aren't in saved games: they begin again when a game is
started or loaded.

## In Reluva

- **When:** after each game step, 20 ms, once the step is whole
  (`Game::tickAchievements`), and not before a game has been started or
  loaded. Starting or loading one interrupts the session, so what a saved
  game already holds earns nothing.
- **The fights** are told to `Progress` by `Game::startArcade`,
  `updateArcade` and `finishArcade`. The menu can't be opened during one.
- **The set** is `ds9harbinger.ini`, 21 achievements. Those from the way
  into the Citadel on keep their descriptions hidden until they're earned.
- **Fair play:** what it checks is in
  [formats/discs.md](../formats/discs.md#the-files-that-decide-how-the-game-plays)
  and [research/cheats.md](../research/cheats.md).
- `reluva-tool stharbinger progress <game folder>` looks for the variables
  in the game's own list of them (`DS9.LVM`).

**What a set can't ask:** anything over a whole playthrough that the game
doesn't keep, such as never having been shot down, or every fight at one
difficulty. A player can also go back to a save from before a loss, so
`simulator.retries` counts only the losses in the game as it is loaded.

## Sources and checks

- **Where the facts come from:** the scene and dialogue scripts, listed by
  `reluva-tool stharbinger script` and `dialogue`.
- **How it was checked:** the `stharbinger.unit.progress` tests, on a game
  made in code. In December 2026, on the English release's own scripts,
  each scene was started with the variables its place in the story has and
  played by a program: every achievement was earned, and *Code Breaker*
  wasn't when Dax solved the cipher. The action sequences were also fought
  by the program at each difficulty: doing nothing loses every one, and
  perfect aim at every frame gets through every one.
- **Not checked:** earning them in a playthrough, by hand.

## Open questions

- How hard the fights' achievements are for a person, above all *Once Is
  Enough* and the two at Captain difficulty. The program's aim says little:
  shooting four times a second and hitting 85 times in 100, it held the
  station at Captain in 3 of 6 tries but never destroyed the Nemesis, at
  any difficulty, and it can't lead a target with torpedoes.

# Star Trek: New Worlds: saves and savestates

> **Status:** partial · **Code:** `src/engines/newworlds/game/savestate.cpp`, `src/engines/newworlds/ui/mission.cpp` · **Checked against:** the original's front end and play (no save or load anywhere), and the player's own account · **Confidence:** seen, not traced unless marked

## Overview

Star Trek: New Worlds has no saved games: a mission is always played from
its start, and the campaign keeps only how far each race has got, in
`game.ini` ([level.md](../formats/level.md#campaign-progress)). The
launcher says so in place of offering to resume. Reluva has savestates of
its own: the whole state of a mission being played, saved and loaded, so
that headless runs and the tests can check that play carries on exactly
after a load.

## How it works

### In the game

Neither the front end nor play offers a save or load: the front end's
dialogs ([front-end.md](front-end.md#the-front-end)) have none, and the
player who checked the original confirmed it has none. The campaign's
progress is written to `game.ini` after a win (0x4ded6c, 0x4de3b0)
*(from the code)*.

### Savestates

Reluva's own, not the game's:

- **What can be saved:** only a mission being played, and not one that's
  over (`Mission::canSave`).
- **What a savestate holds:** which mission and side, the Cadet box, the
  flow (playing or not), and the capacity the mission started from
  (`CarriedCapacity`; [economy.md](economy.md#the-economy)), then the sim's
  parts, each with a `syncState` of its own: the world, the economy, the
  computer's sides, the field work, the script effects, research, the fog,
  repairs and the mission script, then the play screen's log and panels.
  Each part saves only what play changes; the rest is made again as the
  mission starts.
- **Loading** starts the mission afresh, as play starts it (its opening
  voice already heard, so not played again), then puts each part back. A
  load that fails after it began leaves the mission played from its start
  again.
- **The serializer** (`src/engines/newworlds/game/savestate.h`) runs one
  list of each part's state either way, saving or loading; a loader checks
  every count and enum against what's left and fails on anything out of
  range.

## In Reluva

`save::Serializer` (`src/engines/newworlds/game/savestate.cpp`) and each
part's `syncState`; `Mission::syncState` (`src/engines/newworlds/ui/mission.cpp`)
saves and loads a mission. They are not wired to the launcher's saves:
the launcher shows the game's own restriction instead
(`src/engines/newworlds/newworlds.cpp`). `reluva-tool newworlds play-check
-r` loads a savestate halfway into a second run of each mission, which
must carry on exactly as the first. Tests:
`tests/engines/newworlds/unit/world.cpp`.

## Sources and checks

- **Where the facts come from:** the original's front end and play; the
  player's account that the original has no saves; Reluva's code.
- **How it was checked:** `play-check -r` over every mission and side (all
  59 savestates the same at the end, November 2026).

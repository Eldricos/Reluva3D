# Star Trek: New Worlds: the game tick

> **Status:** done · **Code:** `src/engines/newworlds/game/mission_sim.cpp` · **Checked against:** the exe's code, and recordings timed against it · **Confidence:** from the code unless marked

## Overview

Everything in play moves on in ticks of 50 ms, 20 a second, whatever the
frame rate: combat, movement, the economy, the scripts and the camera.

## How it works

### The game tick

The game runs 20 ticks a second (high confidence).
- **The loop:** 0x52bd80 runs once a frame. While the clock (timeGetTime) is past the next tick's due time, it runs a tick (0x52d260), so a slow frame catches up.
- **Each tick:** 0x52d260 runs the script nodes with the tick number, then the world and the players. It counts the tick (+0x339) and moves the due time on by `[0x634b70] / speed`.
- **The tick length:** `[0x634b70]` is 50 ms. Only the multiplayer dialogs change it, to 50 or 66.
- **Speed:** +0x335 is 1 by default. Six flags (0x84f044–0x84f058, read at 0x4e5f9a–0x4e601c) would set it to 1–6, but nothing in the release writes them or points at them. Not even the play screen's key table (0x66a6a0, 28 keys, dispatched from 0x55f4fe) does, while the flags beside them all have writers. A developer control whose key was taken out: the game always runs at speed 1.
- **Script seconds:** script timers are built as 16 ticks a period unit (0x58490e). The timer tick (0x5b1a40) compares them with the same tick counter, so a script second is 0.8 s (`kScriptSecond`).
- **Per-frame work:** 0x52d590 (the ambient sounds' check at 0x52d803 among it) runs each frame, but only once a tick has passed since its last run. So its 1-in-100 chance comes about 20 times a second, as Reluva's does.

Reluva's 20 a second stands. Its script objects (`script_effects.cpp`) ticked 16 a real second; they now tick 20, and count meteors' periods and "standing" in script seconds of 16 ticks.

### The simulation clock

Whole ticks only, each a combat tick and then a tick's movement, so shots
lead a target by one tick's motion and time cut finer or coarser plays the
same. The game's script second is 16 of its 50 ms ticks, so 0.8 s: script
timers, fail delays and the computer's orders' delays count in these. The
raids' and watches' delays are raw ticks. The play screen's own frames are
at most 62 a second.

## In Reluva

`MissionSim` (`src/engines/newworlds/game/mission_sim.cpp`) steps the
world in whole 50 ms ticks, whatever time the caller passes, so the
launcher can draw at 30 to 60 frames a second
(`src/engines/newworlds/newworlds.cpp`). `reluva-tool newworlds
play-check` runs missions headless on the same ticks.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** the galaxy's and star system's turns (256 ticks
  in 12.8 s) in recordings of F12 and J2
  ([research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md)).

# The Mystery of the Mummy: the gauge and the timers

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/timers.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; the scripts; game.exe run under emulation with a script changed · **Confidence:** confirmed unless marked

## Overview

Two things move a script's variables with time, every frame, in the
frame's hook (0x427210), which starts each frame before the hot spots
are tested (0x43a9b5). It runs whenever it is set (0x43fb93), a menu
shown or not, and calls the gauge (0x41c580) and the timers
(0x41ccf0) after the panels' buttons and the events (0x40b240), so the
timers go on under a menu, as in Reluva:

- **the gauge**, a capsule on the right of the screen that fills while a
  bomb or a torch burns; full, the player dies;
- **the timers**, a variable taken to a value in so many seconds, with an
  event each frame and one at the end: the scripts' animations every so
  often, and level 4's clock.

## How it works

### The gauge

`Gauge_Show(progress, seconds[, warp])` (0x41c940) wants the two words.
It keeps, at 0x48c4c0:

| Where | What |
|---|---|
| 0x48c4c0 | shown |
| 0x48c4c4 | the variable it fills, from what it is to 1 |
| 0x48c4d4 | the warp it goes to when full, or none |
| 0x48c4e4 | the event it runs when full with no warp: 1000 (the torches': −2) |
| 0x48c4e8, 0x48c4ec | its screen slot, 100, and its pictures, 11 |
| 0x48c4f0 | the seconds it takes to fill (the second word's value) |
| 0x48c4f4 | the seconds since it was shown, as it counts them |
| 0x48c4f8 | the time it last moved |
| 0x48c500 | the torches' callback {0x401640, 0, 0, 0} (0x41f942), or none, {0, 0, 0, −1} (0x41c9ec), 16 bytes |

The variable isn't set: the scripts set it to 0 first (`BOMB_SALON=0`,
`Gauge_Show(BOMB_SALON,300)`). Its pictures are the game's, loaded the
first time it's shown (0x41c870): `data\timer\timerappear\CapsuleRotateCrop0000.tga`
to `0010.tga` as the sprite `gaugeappear`, and
`data\timer\timerdown\gauge00.tga` to `gauge10.tga` as `gauge`, each
28 x 101, shown in screen slot 100 by its middle at (626, 160). Shown,
it puts `gaugeappear`'s first frame up, then its last, held.
`Gauge_Hide` doesn't read its words (`gauge_hide(BOMB)` is
`Gauge_Hide()`): it is no longer shown, all else kept.

Each frame (0x41c580):

1. Not shown, its slot is emptied.
2. With any panel but the frame (2), its button (1) or the plain one
   (10), or none at all (−1, 0x47ce18), the time isn't counted, and its
   slot is emptied (0x41c5cb): the menus and the inventory stop it.
3. With the variable at 1, nothing more.
4. The time since it last moved, by the renderer's clock (its now, +0x14,
   less the time it kept at 0x48c4f8, made seconds by
   +0x18), is added to the seconds since shown;
   below 3, nothing more, and it hasn't moved. So the times added grow
   each frame, and it moves first some tenths of a second after it's
   shown, not 3 seconds; the seconds since shown are then ahead of the
   time, by as much more as the first frames were short. Run, the
   original's torches' gauge was at its seconds since shown over 1200
   exactly, Reluva's 2.85 seconds short of it: the original's first
   frame there was over 3 seconds of its clock, Reluva's a sixtieth
   *(inferred)*. Run at 1,000 MHz, its frames shorter, the
   original's salon gauge was behind by 2.58 seconds, Reluva's by 2.85
   ([research/running.md](../research/running.md#what-was-seen)).
5. The variable goes up by the time since it last moved over the seconds
   it takes, to 1 at most.
6. `gauge`'s frame is 10 times the variable, cut to a whole number: 10
   only when full.
7. With a callback, the callback is given the seconds since shown.
8. Full, or the callback said 2: with no warp and the event −1 or over,
   `Event(event, 2)` of the warp; else the warp is gone to. It is still
   shown, but full, so it isn't run again.

Level 4's `Gauge_Show(BOMB,25)` and `Gauge_Show(BOMB_SALON,300)` have
`[test]:1000` in each warp: the gauge hidden, `DEATH_TYPE` set and
`Sh_Goto_Warp(warp_c_dead.vr)`. Level 5's `gauge_show(BOMB,7200,warpA_dead2.vr)`
gives two hours for the level, its warp the explosion.

A level's end hides it (0x41c510, at 0x40b78b), with the reset of the
puzzles. A saved game keeps it all but the time it last moved, which a
load sets to the time then (0x40f3c0, [save.md](../formats/save.md)).

### The torches

Level 3's torches use the gauge (0x41f895): lit, `BOMB_TORCH` is set to
0 and the gauge shown for 1200 seconds (engine +0x528, set when the game
starts, 0x408d82), its event −2, its warp `warp_c_dead.vr` and its
callback 0x40cbe0, which gives the warning, puts the torches out once
the oil lamp is made, and says 2 when the time is up
([items.md](items.md#the-torches)). Nothing of the torches is reset
between levels or for a new game. *(inferred)* That seems not to matter,
as only level 3 has them.

### The timers

`Timer_Start(variable, seconds, target, endEvent, frameEvent)` (0x41d050)
wants the five words, each but the first a value. It adds a timer after
the others, a name already used or not (0x48c51c, 0x20 bytes each). The
variable moves by 1 in `seconds`, towards the target: down if it starts
over it. `Timer_Stop(variable)` takes out the last one started for the
variable, with no event (0x41d1e0).

Each frame (0x41ccf0), by the time since its own last frame, menus or
not:

1. From the last to the first, each one whose variable is at its target
   is taken out, and its end event run.
2. From the last to the first, each one's variable is moved on, if the
   script has it; one that goes past its target is put at it, taken out,
   and its frame event then its end event run.
3. From the first to the last, each one left runs its frame event.

The events are `Event(n)` of the warp: what a click on test *n* runs.
Level 5's `ANIM2=0`, `timer_stop(ANIM2)`, `timer_start(ANIM2,5,1,54,55)`
plays an animation five seconds on, whose test 54 starts the timer
again for twenty. Level 4's clock moves three weights at a tenth of a
second each, `Timer_Start(POSW1,0.1,POSWD1,33,34)`, test 34 drawing them
each frame and 33 counting the ones done. A level's end lets the timers
go (0x41c510); a saved game doesn't keep them.

### The listeners

`Listen_Anim(variable, event)` (0x402b90), with both words, adds a
listener after the others (20 bytes each at 0x48b584, the count at
0x48b580) and sets the variable to 0. Each frame, after the timers
(0x402a70), the first listener whose variable isn't 0 is taken out and
`Event(event, 2)` run: one a frame. `Stop_Listen_Anim(variable)`
(0x402cc0) takes out the last of that name. A level's end lets them go
(0x402a00, from 0x40b81d). They listen to animations, as `Play_Animbloc`
sets their variables at their end. Level 5's fan in `warpAl` is the only
one at work: each turn of it halves `STEAM`, below 0.2 made 0, and plays
it again while `STEAM` is above 0, so it slows and stops. Level 4's
scorpion in `warpccb` would listen only from its own event 33, which
nothing runs. No script has more than one listening, so the original
was run under emulation with `logos.lst` changed to listen to two
variables and set both at once: `Event(1, 2)` ran on one frame and
`Event(2, 2)` on the next (0x438fd0 from 0x402aeb), in the order they
were added. With a third listening to the first's variable and then
stopped, its event never ran: the last of the name is the one taken
out.

## In Reluva

`src/engines/phoenixvr/game/timers.cpp`: `Gauge` keeps the gauge and
moves its variable a frame at a time, the seconds since shown counted
as the original counts them; `Timers` keeps the timers and runs their
events through the game. `src/engines/phoenixvr/game/game.cpp` has the
commands, shows the pictures, runs both after the hot spots each step,
then the listeners, and saves and loads the gauge. In the window each
step is given the time since the one before, by the clock, as the
original's gauge goes by its clock, not by its frames: a slow machine
draws fewer frames, not a slower gauge, and the time a movie played in a
step counts too, as only the gauge's starts and a load mark the clock
again (0x41ca31, 0x41f958, 0x41fdd8, 0x40f466). The sprites' frames, the messages and the
timers go by the same time there *(guessed)*. Without a window
(`reluva-tool phoenixvr play`) each step is a thirtieth of a second, so
the playthroughs come out the same each time. The torches'
callback is in `src/engines/phoenixvr/game/items.cpp`.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#puzzles-the-gauge-and-the-timers));
  the gauge's pictures; the scripts of levels 3 to 5.
- **How it was checked:** the unit tests (`phoenixvr.unit.puzzles`,
  `phoenixvr.unit.game`): the gauge's first move, its frames, paused by a
  menu, full once; the timers up and down, their events in order, one at
  its target, one stopped, one started by an event; in a script, the
  gauge's event 1000, its slot emptied, and a save and load of it; the
  listeners, one a frame in order, the last of a name stopped never
  run, as the original ran them under emulation. In
  Reluva: a save of level 1's hall given a gauge of 20 seconds by hand,
  loaded from the main menu: the capsule on the right edge, emptying as
  the seconds went. In the window: level 4's gauge run out in real time
  to `LoadBack`, and level 5's bomb of 15 seconds beaten by the door.
